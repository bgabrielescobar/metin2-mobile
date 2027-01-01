#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
namespace m2::net {
struct ItemPosition {
    std::uint8_t window=1;std::uint16_t cell=0;
    bool operator<(const ItemPosition& b)const{return window<b.window||(window==b.window&&cell<b.cell);}
    bool operator==(const ItemPosition& b)const{return window==b.window&&cell==b.cell;}
};
struct ItemAttribute {std::uint8_t type=0;std::int16_t value=0;bool operator==(const ItemAttribute& b)const{return type==b.type&&value==b.value;}};
struct InventoryItem {
    std::uint32_t vnum=0,flags=0,antiFlags=0;std::uint8_t count=0;
    std::array<std::int32_t,6> sockets{};std::array<ItemAttribute,7> attributes{};
    bool operator==(const InventoryItem& b)const{return vnum==b.vnum&&flags==b.flags&&antiFlags==b.antiFlags&&count==b.count&&sockets==b.sockets&&attributes==b.attributes;}
};
// PC constinfo.py and uitooltip.py. Only families present in the LAN catalog.
inline bool IsAutoElixir(std::uint32_t v){
    return (72723<=v&&v<=72730)||v==76004||v==76005||v==76021||v==76022;
}
inline bool ValidElixir(const InventoryItem& item){
    const auto& s=item.sockets;
    return IsAutoElixir(item.vnum)&&item.count==1&&(s[0]==0||s[0]==1)&&
        s[1]>=0&&s[2]>0&&s[1]<=s[2];
}
inline int ElixirRemaining(const InventoryItem& item){
    return ValidElixir(item)?int(100LL*(item.sockets[2]-item.sockets[1])/item.sockets[2]):-1;
}
inline bool ElixirToggled(InventoryItem before,const InventoryItem& after){
    if(!ValidElixir(before)||!ValidElixir(after)||after.sockets[1]<before.sockets[1])return false;
    before.sockets[0]=1-before.sockets[0];
    before.sockets[1]=after.sockets[1];
    return before==after;
}
// Compact trade review supports known stone IDs and explicit bonus values.
// Other socket payloads (timers, pet state, etc.) have different semantics.
inline bool ReviewableTradeItem(const InventoryItem& item){
    if(!item.vnum||!item.count)return false;
    const bool gear=item.count==1&&((item.vnum>=10&&item.vnum<9000)||
                                   (item.vnum>=11000&&item.vnum<13000));
    // Helmets, shields, bracelets, shoes, necklaces and earrings can have
    // bonuses. Accessory socket values encode refinement/timers, not stones.
    const bool accessory=item.count==1&&item.vnum>=13000&&item.vnum<19000;
    for(auto socket:item.sockets){
        if(!socket)continue;
        if(!gear)return false;
        if(socket==1||socket==2||socket==28960)continue;
        const auto type=socket%100;
        if(socket<28000||socket>28643||!(type==0||type==4||type==8||type==12||(type>=30&&type<=43)))return false;
    }
    for(auto bonus:item.attributes){
        if(!bonus.type&&!bonus.value)continue;
        if((!gear&&!accessory)||!bonus.type||bonus.type>72||!bonus.value)return false;
    }
    return true;
}
inline bool CanSplitTradeStack(const InventoryItem& item,unsigned amount){
    return amount&&amount<item.count&&(item.flags&(1u<<2))&&
           !(item.antiFlags&((1u<<13)|(1u<<15)))&&ReviewableTradeItem(item);
}
inline unsigned TradeReviewLines(const InventoryItem& item){
    unsigned lines=1;
    for(auto socket:item.sockets)if(socket)++lines;
    for(auto attr:item.attributes)if(attr.type||attr.value)++lines;
    return lines;
}
struct InventorySale {bool valid=false;std::uint32_t token=0,stacks=0,units=0,total=0,bonus=0;};
enum class ItemAction:std::uint8_t {None,Sync,Move,Buy,Quote,Sale,Sort,Expand,Use};
struct InventoryAction {
    ItemAction kind=ItemAction::None;bool pending=false;
    std::uint32_t queued=0,sent=0,completed=0,rejected=0,timeouts=0;
    std::array<std::uint32_t,9> sentByKind{};
    std::string message;
    std::uint32_t useVnum=0;
    bool BlocksMelee()const{
        return pending && !(kind==ItemAction::Use && useVnum>=27001 && useVnum<=27006);
    }
};
struct GameInventory {
    // Windows 1/2/6 alias the same main/equipment/belt cells. Dragon souls
    // remain separate (window 5); other windows are outside this inventory.
    std::map<ItemPosition,InventoryItem> items;
    std::uint32_t revision=0,sets=0,updates=0,deletes=0,unknownUpdates=0;
    bool capacityKnown=false,ready=false,lastResultOk=false;
    unsigned rank=0,capacity=90,nextPrice=0,statePackets=0,resultPackets=0,salePreviews=0,saleResults=0;
    InventorySale sale;
    InventoryAction action;
};
bool NormalizeItemPosition(ItemPosition&);
const InventoryItem* FindInventoryItem(const GameInventory&,ItemPosition);
unsigned InventoryItemCount(const GameInventory&,std::uint32_t vnum);
bool ApplyInventoryPacket(const void*,std::size_t,GameInventory&,std::string& error);
// 0: unrelated command, 1: applied, -1: malformed known command. Never executes code.
int ApplyInventoryCommand(const std::string&,GameInventory&,std::string& error);
}
