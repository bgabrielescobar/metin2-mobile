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
struct InventorySale {bool valid=false;std::uint32_t token=0,stacks=0,units=0,total=0,bonus=0;};
enum class ItemAction:std::uint8_t {None,Sync,Move,Buy,Quote,Sale,Sort,Expand,Use};
struct InventoryAction {
    ItemAction kind=ItemAction::None;bool pending=false;
    std::uint32_t queued=0,sent=0,completed=0,rejected=0,timeouts=0;
    std::array<std::uint32_t,9> sentByKind{};
    std::string message;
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
