#include <m2/net/Inventory.h>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace m2::net;
void Check(bool b,const char* message){if(!b)throw std::runtime_error(message);}
using Bytes=std::vector<unsigned char>;
void U16(Bytes& p,unsigned at,unsigned v){p[at]=v;p[at+1]=v>>8;}
void U32(Bytes& p,unsigned at,unsigned v){for(unsigned n=0;n<4;++n)p[at+n]=v>>(8*n);}
Bytes Frame(unsigned h,unsigned size){Bytes p(size);U16(p,0,h);U16(p,2,size);return p;}
int main(){try{
    for(unsigned id:{72723u,72724u,72725u,72726u,72727u,72728u,72729u,72730u,76004u,76005u,76021u,76022u}){
        InventoryItem flask;flask.count=1;flask.vnum=id;flask.sockets={0,2500000,10000000};
        Check(ElixirRemaining(flask)==75,"elixir capacity");
        auto active=flask;active.sockets[0]=1;
        Check(ElixirToggled(flask,active)&&ElixirToggled(active,flask),"toggle in both directions");
        ++active.sockets[1];
        Check(ElixirToggled(flask,active),"server healed while activating");
        auto tick=active;++tick.sockets[1];
        Check(!ElixirToggled(active,tick),"healing alone is not confirmation");
        ++active.sockets[2];
        Check(!ElixirToggled(flask,active),"different capacity");
        flask.sockets[2]=0;
        Check(!ValidElixir(flask),"zero capacity");
        flask.sockets={0,-1,100};
        Check(!ValidElixir(flask),"negative usage");
        flask.sockets={0,101,100};
        Check(!ValidElixir(flask),"overdrawn");
    }
    Check(!IsAutoElixir(72722)&&!IsAutoElixir(72731)&&!IsAutoElixir(27003),"other items");
    InventoryAction use;
    Check(!use.BlocksMelee(),"idle inventory");
    use.pending=true;use.kind=ItemAction::Use;
    for(unsigned item=27000;item<=27007;++item){
        use.useVnum=item;
        Check(use.BlocksMelee()==(item==27000||item==27007),"basic potions only");
    }
    use.useVnum=27003;
    for(auto kind:{ItemAction::Buy,ItemAction::Sale,ItemAction::Move,ItemAction::Sync,ItemAction::Sort,ItemAction::Expand,ItemAction::Quote}){
        use.kind=kind;
        Check(use.BlocksMelee(),"non-use operation blocks melee");
    }
    InventoryItem gear;gear.vnum=19;gear.count=1;gear.sockets[0]=28030;gear.attributes[0]={5,7};
    Check(ReviewableTradeItem(gear)&&TradeReviewLines(gear)==3,"gear summary, stone and bonus");
    gear.attributes[1]={71,-3};
    Check(ReviewableTradeItem(gear)&&TradeReviewLines(gear)==4,"negative bonus shown");
    gear.sockets[1]=55;Check(!ReviewableTradeItem(gear),"unknown payload blocked");
    gear.sockets[1]=0;gear.count=2;Check(!ReviewableTradeItem(gear),"stacked gear blocked");
    gear.count=1;gear.vnum=27001;Check(!ReviewableTradeItem(gear),"decorated potion blocked");
    gear.sockets.fill(0);
    for(unsigned vnum:{13000u,14000u,15000u,16000u,17000u,18000u}){
        gear.vnum=vnum;Check(ReviewableTradeItem(gear),"accessory bonuses");
        gear.sockets[0]=1;Check(!ReviewableTradeItem(gear),"refinement socket not a stone");gear.sockets[0]=0;
    }
    InventoryItem stack;stack.vnum=27001;stack.count=5;stack.flags=4;
    Check(CanSplitTradeStack(stack,1)&&CanSplitTradeStack(stack,4),"partial bounds");
    for(unsigned n:{0u,5u,6u,256u})Check(!CanSplitTradeStack(stack,n),"invalid partial amount");
    for(unsigned mask:{1u<<13,1u<<15}){stack.antiFlags=mask;Check(!CanSplitTradeStack(stack,2),"forbidden split");}
    stack.antiFlags=stack.flags=0;Check(!CanSplitTradeStack(stack,2),"non stackable");
    GameInventory i;std::string error;auto p=Frame(0x0511,66);p[4]=2;U16(p,5,270);U32(p,7,19);p[11]=1;U32(p,21,0x80000000u);p[45]=1;U16(p,46,0xfffe);
    Check(ApplyInventoryPacket(p.data(),p.size(),i,error)&&i.items.size()==1,"equipment SET");
    auto* item=FindInventoryItem(i,{1,270});Check(item&&item->vnum==19&&item->sockets[0]==(-2147483647-1)&&item->attributes[0].value==-2,"alias normalization and signed six sockets/seven attrs");
    auto saved=i;U16(p,5,348);Check(!ApplyInventoryPacket(p.data(),p.size(),i,error)&&i.revision==saved.revision,"bad position is atomic");
    p[4]=5;U16(p,5,1151);Check(ApplyInventoryPacket(p.data(),p.size(),i,error),"last dragon soul slot separate");
    U16(p,5,1152);Check(!ApplyInventoryPacket(p.data(),p.size(),i,error),"DS bound");
    p[4]=6;U16(p,5,347);Check(ApplyInventoryPacket(p.data(),p.size(),i,error)&&FindInventoryItem(i,{1,347}),"last belt alias");
    p[4]=1;U16(p,5,269);p[11]=200;Check(ApplyInventoryPacket(p.data(),p.size(),i,error)&&InventoryItemCount(i,19)==200,"last main slot and stack count");
    auto update=Frame(0x0514,53);update[4]=1;U16(update,5,269);update[7]=199;U32(update,8+20,123);
    Check(ApplyInventoryPacket(update.data(),update.size(),i,error)&&FindInventoryItem(i,{1,269})->sockets[5]==123,"all six sockets on UPDATE");
    U16(update,5,5);saved=i;Check(ApplyInventoryPacket(update.data(),update.size(),i,error)&&i.items.size()==saved.items.size()&&i.unknownUpdates==1,"unknown update cannot invent an item");
    auto del=Frame(0x0510,7);del[4]=2;U16(del,5,269);Check(ApplyInventoryPacket(del.data(),del.size(),i,error)&&!FindInventoryItem(i,{1,269}),"DEL alias clears anchored item");
    p.resize(65);Check(!ApplyInventoryPacket(p.data(),p.size(),i,error),"truncated SET rejected");
    Check(ApplyInventoryCommand("InventoryState 9 270 270 9 0 1",i,error)==1&&i.ready&&i.capacity==270,"max capacity authoritative");
    saved=i;Check(ApplyInventoryCommand("InventoryState 9 271 270 9 0 1",i,error)==-1&&i.capacity==saved.capacity,"bad capacity atomic");
    Check(ApplyInventoryCommand("InventoryState 0 90 270 9 5000 0",i,error)==1&&!i.ready,"not ready is not treated as ready");
    Check(ApplyInventoryCommand("SellBatchPreview 4294967295 1 200 195 12",i,error)==1&&i.sale.total==195,"real quote uint32 token");
    Check(ApplyInventoryCommand("SellBatchPreview 1 46 46 1 0",i,error)==-1&&i.sale.token==0xffffffffu,"bad quote atomic");
    Check(ApplyInventoryCommand("SellBatchResult 1 56656e7461204f4b",i,error)==1&&!i.sale.valid&&i.lastResultOk&&i.action.message=="Venta OK","decoded result, no text executed");
    Check(ApplyInventoryCommand("InventoryResult 0 00",i,error)==-1,"NUL result forbidden");
    Check(ApplyInventoryCommand("InventoryState 0 90 270 9 5000 1 trailing",i,error)==-1,"extra arguments rejected");
    Check(ApplyInventoryCommand("OtherCommand whatever",i,error)==0,"unrelated command ignored");
    std::cout<<"PASS inventory: authoritative SET/UPDATE/DEL, aliases, bounds, socket/attribute preservation and quoted sales\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
