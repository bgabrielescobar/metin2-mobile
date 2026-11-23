#include <m2/net/Inventory.h>
#include <algorithm>
#include <cstring>
#include <sstream>
#include <vector>
namespace m2::net {
namespace {
std::uint16_t U16(const unsigned char* p){return p[0]|(std::uint16_t(p[1])<<8);}
std::uint32_t U32(const unsigned char* p){return p[0]|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}
void Details(const unsigned char* p,InventoryItem& item){for(auto& value:item.sockets){const auto bits=U32(p);std::memcpy(&value,&bits,4);p+=4;}
    for(auto& value:item.attributes){value.type=*p++;const auto bits=U16(p);std::memcpy(&value.value,&bits,2);p+=2;}}
int Hex(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;}
}
bool NormalizeItemPosition(ItemPosition& p){
    if(p.window==1||p.window==2||p.window==6){if(p.cell>=348)return false;p.window=1;return true;}
    return p.window==5&&p.cell<1152;
}
const InventoryItem* FindInventoryItem(const GameInventory& i,ItemPosition p){if(!NormalizeItemPosition(p))return nullptr;const auto it=i.items.find(p);return it==i.items.end()?nullptr:&it->second;}
unsigned InventoryItemCount(const GameInventory& i,std::uint32_t vnum){unsigned total=0;for(const auto& row:i.items)if(row.first.window==1&&row.first.cell<270&&row.second.vnum==vnum)total+=row.second.count;return total;}
bool ApplyInventoryPacket(const void* data,std::size_t size,GameInventory& i,std::string& error){
    const auto fail=[&](){error="Objeto del servidor incompatible";return false;};if(!data||size<7)return fail();const auto* p=static_cast<const unsigned char*>(data);
    const auto h=U16(p);if(U16(p+2)!=size||!((h==0x0511&&size==66)||(h==0x0510&&size==7)||(h==0x0514&&size==53)))return fail();
    ItemPosition pos{p[4],U16(p+5)};if(!NormalizeItemPosition(pos))return fail();
    if(h==0x0510){i.items.erase(pos);++i.deletes;}
    else if(h==0x0511){InventoryItem item;item.vnum=U32(p+7);item.count=p[11];item.flags=U32(p+12);item.antiFlags=U32(p+16);
        if(!item.vnum||!item.count||p[20]>1)return fail();Details(p+21,item);i.items[pos]=item;++i.sets;}
    else{const auto it=i.items.find(pos);if(it==i.items.end()){++i.unknownUpdates;return true;}
        auto item=it->second;item.count=p[7];Details(p+8,item);if(item.count)it->second=item;else i.items.erase(it);++i.updates;}
    ++i.revision;error.clear();return true;
}
int ApplyInventoryCommand(const std::string& text,GameInventory& i,std::string& error){
    std::istringstream input(text);std::string name;input>>name;
    if(name!="InventoryState"&&name!="InventoryResult"&&name!="SellBatchPreview"&&name!="SellBatchResult")return 0;
    const auto fail=[&](){error="Estado de inventario incompatible";return -1;};
    if(text.size()>1536||text.find('\0')!=text.npos)return fail();std::vector<std::string> parts;std::string part;while(input>>part)parts.push_back(part);
    std::vector<std::uint32_t> values;
    const unsigned count=name=="InventoryState"?6:name=="SellBatchPreview"?5:1;
    if(parts.size()!=(count==1?2:count))return fail();
    for(unsigned n=0;n<count;++n){const auto& s=parts[n];if(s.empty()||s.size()>10||!std::all_of(s.begin(),s.end(),[](char c){return c>='0'&&c<='9';}))return fail();
        const auto v=std::stoull(s);if(v>0xffffffffu)return fail();values.push_back(static_cast<std::uint32_t>(v));}
    if(name=="InventoryState"){
        if(values[0]>9||values[1]!=90+20*values[0]||values[2]!=270||values[3]!=9||values[4]>=2000000000u||values[5]>1)return fail();
        i.rank=values[0];i.capacity=values[1];i.nextPrice=values[4];i.ready=values[5]!=0;i.capacityKnown=true;++i.statePackets;
    }else if(name=="SellBatchPreview"){
        if(!values[0]||!values[1]||values[1]>45||values[2]<values[1]||values[2]>45*255||values[3]>=2000000000u||values[4]>100000)return fail();
        i.sale={true,values[0],values[1],values[2],values[3],values[4]};++i.salePreviews;
    }else{
        if(values[0]>1||parts[1].empty()||parts[1].size()>2048||parts[1].size()%2)return fail();std::string message;
        for(std::size_t n=0;n<parts[1].size();n+=2){const int a=Hex(parts[1][n]),b=Hex(parts[1][n+1]);if(a<0||b<0)return fail();const auto c=char(a*16+b);if(static_cast<unsigned char>(c)<32&&c!='\n')return fail();message+=c;}
        i.lastResultOk=values[0]!=0;i.action.message=message;
        if(name=="InventoryResult")++i.resultPackets;else{++i.saleResults;i.sale.valid=false;}
    }
    ++i.revision;error.clear();return 1;
}
}
