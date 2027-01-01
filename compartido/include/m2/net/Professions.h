#pragma once
#include <m2/net/Inventory.h>

namespace m2::net {
inline bool IsRod(unsigned v){return v>=27400&&v<=27590&&v%10==0;}
inline bool IsPick(unsigned v){return v>=29101&&v<=29110;}
constexpr unsigned RawOre(unsigned race){
    if(race>=20047&&race<=20059)return 50601+(race-20047);
    if(race>=30301&&race<=30305)return 50614+(race-30301);
    return 0;
}
constexpr bool IsVein(unsigned v){return RawOre(v)!=0;}
struct ProfessionKit {
    static constexpr unsigned Missing=270;
    unsigned rod=Missing,pick=Missing,bait=Missing,held=0,practice=0,baitCount=0,baitTotal=0;
    bool baited=false;
    explicit ProfessionKit(const GameInventory& inv){
        for(const auto& [pos,item]:inv.items){
            if(pos.window!=1||!item.count)continue;
            if(pos.cell==274){
                held=item.vnum;
                baited=IsRod(held)&&item.sockets[2]>0;
                if((IsRod(held)||IsPick(held))&&item.sockets[0]>0)practice=item.sockets[0];
            }
            if(pos.cell>=Missing||pos.cell>=inv.capacity)continue;
            if(IsRod(item.vnum)&&rod==Missing)rod=pos.cell;
            if(IsPick(item.vnum)&&pick==Missing)pick=pos.cell;
            if(item.vnum>=27800&&item.vnum<=27802){
                baitTotal+=item.count;
                if(bait==Missing){bait=pos.cell;baitCount=item.count;}
            }
        }
    }
};
}
