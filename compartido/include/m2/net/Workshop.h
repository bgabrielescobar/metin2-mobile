#pragma once
#include <m2/net/Inventory.h>
#include <algorithm>
#include <iterator>
#include <vector>

namespace m2::net {
struct WorkshopMaterial {unsigned vnum=0,count=0;};
struct Recipe {
    unsigned npc=0,reward=0,quantity=0,chance=0,fee=0,size=0;
    WorkshopMaterial materials[8]{};
};
struct SmithRule {unsigned item,target,set,specialist,grade,level;};
struct ScrollRule {
    unsigned item,kind,grade;
    unsigned Type()const{return kind==1?3:kind==3?5:2;}
    bool Accepts(const SmithRule& gear)const{
        if(kind==3)return gear.grade<4;
        if(kind==1)return true;
        return gear.set!=501&&(kind!=5||grade==gear.grade);
    }
    unsigned Chance(unsigned base,unsigned level)const{
        constexpr unsigned dragon[]={100,75,65,55,45,40,35,25,20};
        constexpr unsigned handbook[]={100,100,90,80,70,60,50,30,20};
        if(kind==2)return dragon[std::min(level,8u)];
        if(kind==4)return handbook[std::min(level,8u)];
        return kind==3||kind==5?100:base;
    }
};
#include "WorkshopData.inc"
template<class T,std::size_t N>
const T* WorkshopRule(const T (&rules)[N],unsigned id){
    auto it=std::lower_bound(rules,rules+N,id,[](const T& r,unsigned v){return r.item<v;});
    return it!=rules+N&&it->item==id?it:nullptr;
}
inline bool TowerSmith(unsigned race){return race>=20074&&race<=20076;}
inline bool SmithItem(unsigned id,unsigned npc=20016){
    const auto* r=WorkshopRule(SmithItems,id);
    if(TowerSmith(npc))return r&&r->set>0&&r->set<500&&npc==r->specialist+30;
    return r&&(npc==r->specialist||npc==(r->set<500?20016u:20091u));
}
// Local server sends the base chance. DoRefine subtracts 10 from the roll
// for a tower reward. A quest waiver applies to DoRefine, never to scrolls.
inline bool SmithTerms(Recipe& r,const SmithRule& gear,bool scroll){
    if(r.reward!=gear.target||r.chance>100||r.size>5)return false;
    if(TowerSmith(r.npc)){
        if(scroll||r.size||!SmithItem(gear.item,r.npc))return false;
        r.chance=std::min(100u,r.chance+10);
    }
    if(!r.fee&&gear.set!=703){
        if(scroll||gear.specialist!=20044||gear.level>20)return false;
        r.size=0;
    }
    return true;
}
struct WorkshopState {
    enum Phase {Idle,Open,Adding,Quote,Ready,Crafting,Improving,Success,Failed,Unconfirmed,UnsafePrice};
    Phase phase=Idle;
    unsigned revision=0,artisan=0,vid=0,slot=0,inventoryRevision=0;
    Recipe offer{};
    InventoryItem original{},scroll{};
    unsigned scrollSlot=270,smithRace=0,refineType=0;
    bool WithScroll()const{return scrollSlot<270;}
    bool Tower()const{return !AtCube()&&refineType==4;}
    bool FreeQuest()const{
        const auto* gear=WorkshopRule(SmithItems,original.vnum);
        return gear&&!AtCube()&&!WithScroll()&&!offer.fee&&gear->set!=703;
    }
    bool Pending()const{return phase==Adding||phase==Quote||phase==Crafting||phase==Improving;}
    bool AtCube()const{return artisan!=0;}
    bool Active()const{return Pending()||AtCube()||phase==Ready;}
};
template<class Inventory>
unsigned WorkshopCount(const Inventory& inv,unsigned vnum){
    unsigned count=0;
    for(const auto& [pos,item]:inv.items)if(pos.window==1&&pos.cell<270&&item.vnum==vnum)count+=item.count;
    return count;
}
// Resource budget only. The server still validates each individual attempt.
struct CraftBudget {
    unsigned attempts=0,missingItem=0,missingUnits=0;
    std::uint64_t missingGold=0;
};
template<class Inventory>
CraftBudget WorkshopBudget(const Inventory& inv,const Recipe& recipe,std::int64_t gold){
    if(!recipe.size||recipe.size>8||gold<0)return {};
    CraftBudget budget;
    // No more than 270 normal cells with an 8-bit stack count.
    std::uint64_t limit=270u*255u;
    if(recipe.fee){
        if(gold<recipe.fee)budget.missingGold=recipe.fee-gold;
        limit=std::min<std::uint64_t>(limit,gold/recipe.fee);
    }
    for(unsigned i=0;i<recipe.size;++i){
        const auto& m=recipe.materials[i];
        if(!m.count||!m.vnum)return {};
        std::uint64_t needed=m.count;
        for(unsigned j=0;j<i;++j)if(recipe.materials[j].vnum==m.vnum)needed+=recipe.materials[j].count;
        const unsigned have=WorkshopCount(inv,m.vnum);
        if(needed>0xffffffffu)return {};
        if(have<needed&&!budget.missingItem){
            budget.missingItem=m.vnum;budget.missingUnits=unsigned(needed-have);
        }
        limit=std::min<std::uint64_t>(limit,have/needed);
    }
    budget.attempts=unsigned(limit);
    return budget;
}
template<class Inventory>
bool WorkshopAffordable(const Inventory& inv,const Recipe& recipe,std::int64_t gold){
    if(gold<recipe.fee||recipe.size>8)return false;
    for(unsigned i=0;i<recipe.size;i++){
        const auto& m=recipe.materials[i];
        unsigned required=m.count;
        for(unsigned j=0;j<i;j++)if(recipe.materials[j].vnum==m.vnum)required+=recipe.materials[j].count;
        if(WorkshopCount(inv,m.vnum)<required)return false;
    }
    return true;
}
template<class Inventory>
bool WorkshopPlan(const Inventory& inv,const Recipe& recipe,std::vector<unsigned>& slots){
    slots.clear();
    if(!recipe.size||recipe.size>8)return false;
    for(unsigned i=0;i<recipe.size;i++){
        const auto& material=recipe.materials[i];
        unsigned left=material.count;
        for(const auto& [pos,item]:inv.items){
            if(pos.window!=1||pos.cell>=270||item.vnum!=material.vnum||!item.count)continue;
            if(slots.size()>=24)return false;
            slots.push_back(pos.cell);
            if(item.count>=left){left=0;break;}
            left-=item.count;
        }
        if(left)return false;
    }
    // The server chooses the first matching recipe, using entire stacks.
    for(const auto& candidate:Recipes){
        if(&candidate==&recipe)return true;
        if(candidate.npc!=recipe.npc)continue;
        bool matches=true;
        for(unsigned i=0;i<candidate.size;i++){
            unsigned n=0;
            for(auto slot:slots){
                const auto& item=inv.items.at({1,std::uint16_t(slot)});
                if(item.vnum==candidate.materials[i].vnum)n+=item.count;
            }
            if(n<candidate.materials[i].count){matches=false;break;}
        }
        if(matches)return false;
    }
    return false;
}
}
