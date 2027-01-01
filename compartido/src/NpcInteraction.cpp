#include <m2/net/NpcInteraction.h>
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstring>
#include <string_view>
namespace m2::net {
namespace {
std::uint16_t U16(const unsigned char* p){return p[0]|(std::uint16_t(p[1])<<8);}
std::uint32_t U32(const unsigned char* p){return p[0]|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}
bool Text(const std::string& s){return std::all_of(s.begin(),s.end(),[](unsigned char c){return c>=32||c=='\n'||c=='\r'||c=='\t';});}
std::string Trim(std::string s){const auto first=s.find_first_not_of(" \t\r\n"),last=s.find_last_not_of(" \t\r\n");return first==s.npos?std::string{}:s.substr(first,last-first+1);}
constexpr std::size_t MaxQuests=1024;
constexpr unsigned QuestWidths[]={1,31,17,4,17,4,25};
std::string QuestText(const unsigned char* data,std::size_t length){
    const auto* end=static_cast<const unsigned char*>(std::memchr(data,0,length));
    std::string text(reinterpret_cast<const char*>(data),end?end-data:length);
    for(char& ch:text)if(static_cast<unsigned char>(ch)<32 || ch==127)ch=' ';
    return Trim(std::move(text));
}
bool ReadQuestLetter(std::string_view arguments,bool remove,GameQuestLetter& letter){
    letter.remove=remove;
    while(!arguments.empty()){
        const auto separator=arguments.find('|');
        const auto field=arguments.substr(0,separator);
        const auto valueAt=field.find(';');
        if(valueAt==field.npos)return false;
        const auto key=field.substr(0,valueAt),value=field.substr(valueAt+1);
        if(key=="idx"){
            unsigned id=0;
            const auto result=std::from_chars(value.data(),value.data()+value.size(),id);
            if(result.ec!=std::errc{} || result.ptr!=value.data()+value.size() || id==0 || id>65535)return false;
            letter.id=static_cast<std::uint16_t>(id);
        }else if(key=="name"){
            letter.title=QuestText(reinterpret_cast<const unsigned char*>(value.data()),std::min<std::size_t>(value.size(),256));
        }
        if(separator==arguments.npos)break;
        arguments.remove_prefix(separator+1);
    }
    return letter.id && (remove || !letter.title.empty());
}
bool ReadItems(const unsigned char* p,GameShopTab& tab){
    // Current PC/server packet uses six socket int32s and seven packed
    // attributes: 4+4+1+1+24+21 = 55 bytes. display_pos is unused by the PC.
    for(auto& item:tab.items){item={U32(p),U32(p+4),p[8]};if((item.vnum==0)!=(item.count==0))return false;p+=55;}return true;
}
}
// The PC sends a 65-byte zero-terminated buffer. Reject invalid UTF-8
// and line/control characters instead of truncating a character or an answer.
bool ValidQuestAnswer(const std::string& text){
    if(text.empty()||text.size()>64||text.find_first_not_of(' ')==text.npos)return false;
    for(std::size_t i=0;i<text.size();){
        const unsigned char first=text[i++];
        if(first<32||first==127)return false;
        if(first<128)continue;
        if(first<0xc2||first>0xf4)return false;
        const unsigned count=first<0xe0?1:first<0xf0?2:3;
        if(text.size()-i<count)return false;
        const unsigned char second=text[i];
        if((first==0xe0&&second<0xa0)||(first==0xed&&second>=0xa0)||
           (first==0xf0&&second<0x90)||(first==0xf4&&second>=0x90))return false;
        for(unsigned j=0;j<count;++j)if((text[i++]&0xc0)!=0x80)return false;
    }
    return true;
}
bool DecodeNpcDialogue(const void* input,std::size_t size,GameDialogue& output,std::string& error){
    const auto fail=[&](){error="Diálogo del servidor incompatible";return false;};
    if(!input||size<7||size>32768)return fail();const auto* p=static_cast<const unsigned char*>(input);
    if(U16(p)!=0x0910||U16(p+2)!=size||U16(p+5)!=size-7||p[4]>5)return fail();
    std::string script(reinterpret_cast<const char*>(p+7),size-7);if(!Text(script)||script.find('\0')!=script.npos)return fail();
    GameDialogue next;next.skin=p[4];std::size_t pos=0;unsigned commands=0;
    while(pos<script.size()){
        const auto start=script.find('[',pos);
        if(start==script.npos){next.text+=script.substr(pos);break;}
        next.text+=script.substr(pos,start-pos);const auto end=script.find(']',start+1);
        if(end==script.npos||end-start>8192||++commands>1024)return fail();
        const auto token=script.substr(start+1,end-start-1);const auto space=token.find(' ');
        const auto command=token.substr(0,space),arguments=space==token.npos?std::string{}:token.substr(space+1);
        if(command=="ENTER")next.text+='\n';
        else if(command=="CLEAR"||command=="CLEAR_TEXT"){next.text.clear();next.choices.clear();next.next=next.done=false;next.prompt=QuestPrompt::None;}
        else if(command=="NEXT"){next.next=true;next.done=false;}
        else if(command=="DONE"){next.done=true;next.next=false;}
        else if(command=="QUESTION"){
            if(!next.choices.empty()||arguments.empty())return fail();
            std::size_t begin=0;
            while(begin<arguments.size()){
                const auto finish=arguments.find('|',begin);const auto part=arguments.substr(begin,finish==arguments.npos?arguments.size()-begin:finish-begin);
                const auto separator=part.find(';');if(separator==part.npos||separator==0||separator>3||next.choices.size()>=64)return fail();
                const auto number=part.substr(0,separator);
                if(!std::all_of(number.begin(),number.end(),[](unsigned char c){return c>='0'&&c<='9';})||std::stoul(number)!=next.choices.size()+1)return fail();
                const auto label=Trim(part.substr(separator+1));if(label.empty()||label.size()>512)return fail();next.choices.push_back(label);
                if(finish==arguments.npos)break;begin=finish+1;if(begin==arguments.size())return fail();
            }
        }else if(command=="QUESTBUTTON"||command=="QUESTBUTTON_CLOSE"){
            GameQuestLetter letter;
            if(ReadQuestLetter(arguments,command=="QUESTBUTTON_CLOSE",letter))next.questLetters.push_back(std::move(letter));
        }else if(command=="LETTER"){
            const auto value=arguments.find("value;");if(value!=arguments.npos)next.text+=arguments.substr(value+6);
        }else if(command=="INPUT"||command=="SELECT_ITEM"){
            if(!arguments.empty()||next.prompt!=QuestPrompt::None)next.unsupported=true;
            next.prompt=command=="INPUT"?QuestPrompt::Text:QuestPrompt::Item;
        }else if(command=="CONFIRM_WAIT"||command=="RUN_CINEMA")next.unsupported=true;
        // Color, delay, images and camera effects do not change the bounded
        // text/options flow here. Arbitrary markup is never invoked as code.
        pos=end+1;
    }
    if(next.prompt!=QuestPrompt::None&&(next.next||next.done||!next.choices.empty()))next.unsupported=true;
    if(next.unsupported)next.prompt=QuestPrompt::None;
    next.text=Trim(next.text);next.visible=next.skin!=0&&(next.prompt!=QuestPrompt::None||!next.text.empty()||!next.choices.empty()||next.next||next.unsupported);
    output=std::move(next);error.clear();return true;
}
std::size_t QuestInfoSize(unsigned flags){
    if(flags&~0x7fu)return 0;
    std::size_t size=7;
    for(unsigned bit=0;bit<7;++bit)if(flags&(1u<<bit))size+=QuestWidths[bit];
    return size;
}
// GameClient's frame parser has already consumed precisely the fields in flags.
void ApplyQuestInfo(const unsigned char* packet,GameQuestJournal& journal){
    const auto id=U16(packet+4);
    const auto flags=packet[6];
    if(!id || !flags)return;
    if((flags&1) && !packet[7]){
        if(journal.entries.erase(id))++journal.revision;
        return;
    }
    auto found=journal.entries.find(id);
    if(found==journal.entries.end()){
        if(journal.entries.size()>=MaxQuests)return;
        found=journal.entries.try_emplace(id).first;
    }
    auto& quest=found->second;
    if(flags&1){
        auto letter=std::move(quest.letterTitle);
        quest={};
        quest.letterTitle=std::move(letter);
    }
    quest.hasInfo=true;
    const unsigned char* data=packet+7+(flags&1);
    for(unsigned bit=1;bit<=5;++bit){
        if(!(flags&(1u<<bit)))continue;
        const auto width=QuestWidths[bit];
        switch(bit){
            case 1:quest.title=QuestText(data,width-1);break;
            case 2:quest.clockName=QuestText(data,width-1);break;
            case 3:quest.clockEnd=std::chrono::steady_clock::now()+std::chrono::seconds(std::max(0,static_cast<std::int32_t>(U32(data))));break;
            case 4:quest.counterName=QuestText(data,width-1);break;
            case 5:quest.counter=static_cast<std::int32_t>(U32(data));break;
        }
        data+=width;
    }
    ++journal.revision;
}
void ApplyQuestLetters(const std::vector<GameQuestLetter>& letters,GameQuestJournal& journal){
    for(const auto& letter:letters){
        auto found=journal.entries.find(letter.id);
        if(letter.remove){
            if(found==journal.entries.end() || found->second.letterTitle.empty())continue;
            if(found->second.hasInfo)found->second.letterTitle.clear();
            else journal.entries.erase(found);
        }else{
            if(found==journal.entries.end()){
                if(journal.entries.size()>=MaxQuests)continue;
                found=journal.entries.try_emplace(letter.id).first;
            }
            if(found->second.letterTitle==letter.title)continue;
            found->second.letterTitle=letter.title;
        }
        ++journal.revision;
    }
}
int DialogueCancelChoice(const GameDialogue& dialogue){
    for(std::size_t i=dialogue.choices.size();i>0;--i){auto label=Trim(dialogue.choices[i-1]);
        for(auto& c:label)if(static_cast<unsigned char>(c)<128)c=char(std::tolower(static_cast<unsigned char>(c)));
        if(label=="cerrar"||label=="cancelar"||label=="salir"||label=="cancel"||label=="close"||label=="exit")return int(i-1);
    }return -1;
}
bool DecodeNpcShop(const void* input,std::size_t size,GameShop& output,std::string& error){
    const auto fail=[&](){error="Tienda del servidor incompatible";return false;};
    if(!input||size<5||size>16384)return fail();const auto* p=static_cast<const unsigned char*>(input);
    if(U16(p)!=0x0810||U16(p+2)!=size)return fail();GameShop next=output;
    if(p[4]==0||p[4]==10){
        const bool extended=p[4]==10;
        if(size<(extended?10u:9u))return fail();const auto owner=U32(p+5);if(!owner)return fail();
        const unsigned tabs=extended?p[9]:1;
        if(!tabs||tabs>3||size!=(extended?10u+tabs*2233u:2209u))return fail();
        next={};next.owner=owner;next.open=true;next.revision=output.revision+1;next.tabs.resize(tabs);
        const unsigned char* item=p+(extended?10:9);
        for(auto& tab:next.tabs){
            if(extended){const auto end=static_cast<const unsigned char*>(std::memchr(item,0,32));tab.name.assign(reinterpret_cast<const char*>(item),end?end-item:32);
                if(!Text(tab.name)||item[32]>1)return fail();tab.currency=item[32];item+=33;}
            if(!ReadItems(item,tab))return fail();item+=2200;
        }
    }else if(p[4]==1){if(size!=5)return fail();next={};next.revision=output.revision+1;}
    else if(p[4]==2){
        if(size!=61||!next.open||p[5]>=next.tabs.size()*40)return fail();
        const auto* item=p+6;GameShopItem value{U32(item),U32(item+4),item[8]};
        // CShop::BroadcastUpdateItem clears only vnum on a private sale.
        if(!value.vnum)value={};
        else if(!value.count)return fail();
        next.tabs[p[5]/40].items[p[5]%40]=value;++next.revision;
    }else if(p[4]==3){if(size!=9)return fail();}
    else if(p[4]<=11){if(size!=5)return fail();}
    else return fail();
    output=std::move(next);error.clear();return true;
}
}
