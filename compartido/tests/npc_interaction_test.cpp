#include <m2/net/NpcInteraction.h>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace m2::net;using Bytes=std::vector<unsigned char>;
void Check(bool good,const char* text){if(!good)throw std::runtime_error(text);}
void U16(Bytes& p,unsigned off,unsigned value){p.at(off)=value&255;p.at(off+1)=value>>8;}
void U32(Bytes& p,unsigned off,unsigned value){for(unsigned i=0;i<4;++i)p.at(off+i)=value>>(8*i);}
Bytes Frame(unsigned h,unsigned size){Bytes p(size);U16(p,0,h);U16(p,2,size);return p;}
Bytes Script(std::string s,unsigned skin=1){auto p=Frame(0x0910,7+unsigned(s.size()));p[4]=skin;U16(p,5,unsigned(s.size()));std::copy(s.begin(),s.end(),p.begin()+7);return p;}
int main(){try{
    std::string error;GameDialogue d;auto p=Script("[COLOR r;1|g;1|b;1]Hola[ENTER]Tienda[QUESTION 1;Ver productos|2;Cancelar]");
    Check(DecodeNpcDialogue(p.data(),p.size(),d,error)&&d.visible&&d.text=="Hola\nTienda"&&d.choices.size()==2&&DialogueCancelChoice(d)==1,"real markup and zero-based cancel choice");
    auto old=d;p=Script("[QUESTION 1;Comprar|2;Mejorar]");Check(DecodeNpcDialogue(p.data(),p.size(),d,error)&&DialogueCancelChoice(d)==-1,"closing cannot implicitly choose a purchase or upgrade");
    p=Script("Texto[NEXT]");Check(DecodeNpcDialogue(p.data(),p.size(),d,error)&&d.next&&!d.done,"pause uses next response");
    p=Script("[DONE]",0);Check(DecodeNpcDialogue(p.data(),p.size(),d,error)&&!d.visible&&d.done,"invisible done closes only dialogue");
    p=Script("Antes[CLEAR]Despues[DONE]");Check(DecodeNpcDialogue(p.data(),p.size(),d,error)&&d.text=="Despues"&&d.done,"clear and done flow");
    p=Script("Nombre[INPUT]");Check(DecodeNpcDialogue(p.data(),p.size(),d,error)&&d.prompt==QuestPrompt::Text&&d.visible&&!d.unsupported,"text input");
    p=Script("[SELECT_ITEM]");Check(DecodeNpcDialogue(p.data(),p.size(),d,error)&&d.prompt==QuestPrompt::Item&&d.visible,"selection without caption");
    p=Script("[INPUT][CLEAR]Listo[DONE]");Check(DecodeNpcDialogue(p.data(),p.size(),d,error)&&d.prompt==QuestPrompt::None&&!d.unsupported,"clear prompt");
    for(auto s:{"[INPUT][NEXT]","[SELECT_ITEM][QUESTION 1;OK]","[SELECT_ITEM][INPUT]","[INPUT][DONE]","[CONFIRM_WAIT]","[RUN_CINEMA]"}){
        p=Script(s);Check(DecodeNpcDialogue(p.data(),p.size(),d,error)&&d.unsupported&&d.prompt==QuestPrompt::None,"mixed and unknown controls blocked");
    }
    Check(ValidQuestAnswer(std::string(62,'x')+"\xc3\xb1")&&!ValidQuestAnswer(std::string(63,'x')+"\xc3\xb1"),"byte budget");
    Check(!ValidQuestAnswer("")&&!ValidQuestAnswer("  ")&&!ValidQuestAnswer("a\nb")&&!ValidQuestAnswer(std::string("x\0b",3))&&
          !ValidQuestAnswer("\xc0\x80")&&!ValidQuestAnswer("\xf4\x90\x80\x80")&&!ValidQuestAnswer("\xed\xa0\x80")&&!ValidQuestAnswer("\xe2\x82"),"malformed input");
    for(const auto& s:{"[QUESTION 2;Bad]","[QUESTION 1;A|1;B]","[QUESTION 1;A|]","[QUESTION 1;]","[ENTER"}){
        p=Script(s);old=d;Check(!DecodeNpcDialogue(p.data(),p.size(),d,error)&&d.text==old.text&&d.unsupported==old.unsupported,"malformed markup leaves prior page unchanged");
    }
    p=Script(std::string("abc\0def",7));Check(!DecodeNpcDialogue(p.data(),p.size(),d,error),"NUL script rejected");
    p=Script("texto");U16(p,5,123);Check(!DecodeNpcDialogue(p.data(),p.size(),d,error),"source size must match frame");
    GameShop shop;p=Frame(0x0810,2209);p[4]=0;U32(p,5,123);U32(p,9,27001);U32(p,13,0xffffffffu);p[17]=200;
    Check(DecodeNpcShop(p.data(),p.size(),shop,error)&&shop.open&&shop.tabs.size()==1&&shop.tabs[0].items[0].price==0xffffffffu&&shop.tabs[0].items[0].count==200,"six-socket shop layout preserves uint32 price and stack count");
    auto previous=shop;auto bad=p;bad[17]=0;Check(!DecodeNpcShop(bad.data(),bad.size(),shop,error)&&shop.revision==previous.revision,"invalid item is atomic");
    p=Frame(0x0810,10+3*2233);p[4]=10;U32(p,5,123);p[9]=3;
    for(unsigned i=0;i<3;++i){unsigned off=10+i*2233;std::fill(p.begin()+off,p.begin()+off+32,'A'+i);p[off+32]=i%2;U32(p,off+33,27001+i);p[off+41]=1;}
    Check(DecodeNpcShop(p.data(),p.size(),shop,error)&&shop.tabs.size()==3&&shop.tabs[2].name.size()==32&&shop.tabs[1].currency==1,"extended three tabs and full-length names");
    p=Frame(0x0810,61);p[4]=2;p[5]=119;U32(p,6,12345);p[14]=2;
    Check(DecodeNpcShop(p.data(),p.size(),shop,error)&&shop.tabs[2].items[39].vnum==12345,"extended last slot update");
    U32(p,6,0);U32(p,10,100);
    Check(DecodeNpcShop(p.data(),p.size(),shop,error)&&!shop.tabs[2].items[39].vnum&&
          !shop.tabs[2].items[39].count&&!shop.tabs[2].items[39].price,"sold slot clears stale count and price");
    U32(p,6,12345);p[14]=0;
    Check(!DecodeNpcShop(p.data(),p.size(),shop,error),"nonempty update still requires a count");
    p[14]=2;
    p[5]=120;previous=shop;Check(!DecodeNpcShop(p.data(),p.size(),shop,error)&&shop.revision==previous.revision,"out of bounds update rejected");
    p=Frame(0x0810,5);p[4]=1;Check(DecodeNpcShop(p.data(),p.size(),shop,error)&&!shop.open&&shop.tabs.empty(),"server end clears catalog");
    p[4]=90;Check(!DecodeNpcShop(p.data(),p.size(),shop,error),"unknown shop subheader rejected");
    p=Frame(0x0810,9+40*43);p[4]=0;U32(p,5,1);Check(!DecodeNpcShop(p.data(),p.size(),shop,error),"three-socket legacy size cannot alias current six-socket protocol");
    std::cout<<"PASS NPC: bounded dialogue, choices, explicit cancel, shops, extended tabs and atomic rejection\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
