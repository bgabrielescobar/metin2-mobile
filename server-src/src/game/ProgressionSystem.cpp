#include "stdafx.h"
#include "ProgressionSystem.h"
#include "WarSystems.h"
#include "HeritageSystem.h"
#include "char.h"
#include "char_manager.h"
#include "item.h"
#include "item_manager.h"
#include "questmanager.h"
#include "questpc.h"
#include "utils.h"
#include "log.h"
#include "gm.h"
#include "equipment_progression.h"
#include <sstream>
#include <vector>

namespace progression {
namespace {
constexpr int ITEM_BROKEN_METIN_VNUM = 28960;
const char* KEYS[3] = {"character_growth.exp_rank", "character_growth.drop_rank", "character_growth.yang_rank"};
const char* LABELS[3] = {"EXP", "drop", "Yang"};
quest::PC* Loaded(LPCHARACTER ch) {
    if (!ch || !ch->IsPC()) return nullptr;
    auto* pc = quest::CQuestManager::instance().GetPCForce(ch->GetPlayerID());
    return pc && pc->IsLoaded() ? pc : nullptr;
}
long long TotalPrice(int rank, int count) {
    long long total=0;
    for (int i=0;i<count;++i) total+=Price(rank+i);
    return total;
}
bool NearNPC(LPCHARACTER ch) {
    auto* npc = CHARACTER_MANAGER::instance().Find(ch->GetProgressionNPC());
    return npc && npc->GetRaceNum() == NPC_VNUM && npc->GetMapIndex() == ch->GetMapIndex()
        && DISTANCE_APPROX(ch->GetX()-npc->GetX(), ch->GetY()-npc->GetY()) <= 1000;
}
void Snapshot(LPCHARACTER ch) {
    ch->ChatPacket(CHAT_TYPE_COMMAND, "ProgressionState %d %d %d %d %d", Rank(ch,EXP), Rank(ch,DROP), Rank(ch,YANG), ch->GetGold(), NearNPC(ch)?1:0);
}
LPITEM Target(LPCHARACTER ch, int cell, DWORD id) {
    if (cell < 0 || cell >= INVENTORY_MAX_NUM) return nullptr;
    auto* item=ch->GetInventoryItem(cell);
    if (!item || item->GetID()!=id || item->IsEquipped() || item->IsExchanging() || item->isLocked()) return nullptr;
    return item;
}
void Inspect(LPCHARACTER ch, int cell) {
    if (cell < 0 || cell >= INVENTORY_MAX_NUM) return;
    auto* item=ch->GetInventoryItem(cell);
    if (!item || (!StoneEquipment(item) && item->GetType()!=ITEM_METIN)) return;
    if (StoneEquipment(item) && NearNPC(ch) && !item->IsEquipped() && !item->IsExchanging() && !item->isLocked()) EnsureSockets(item);
    ch->ChatPacket(CHAT_TYPE_COMMAND,"ProgressionItem %d %u %u %ld %ld %ld %ld %ld %ld",cell,item->GetID(),item->GetVnum(),
        item->GetSocket(0),item->GetSocket(1),item->GetSocket(2),item->GetSocket(3),item->GetSocket(4),item->GetSocket(5));
}
}
int Rank(LPCHARACTER ch,int kind) { auto* pc=Loaded(ch); return pc && kind>=0 && kind<3 ? std::clamp(pc->GetFlag(KEYS[kind]),0,MAX_RANK) : 0; }
int Percent(LPCHARACTER ch,int kind) { return Rank(ch,kind)*BONUS_STEP+wars::EmpireBonus(ch)+heritage::RewardPercent(ch,kind); }
bool StoneEquipment(LPITEM item) {
    if (!item) return false;
    for(int i=0;i<ITEM_LIMIT_MAX_NUM;++i) if(item->GetLimitType(i)==LIMIT_REAL_TIME || item->GetLimitType(i)==LIMIT_REAL_TIME_START_FIRST_USE || item->GetLimitType(i)==LIMIT_TIMER_BASED_ON_WEAR) return false;
    return item->GetType()==ITEM_ARMOR && item->GetSubType()==ARMOR_EAR;
}
void EnsureSockets(LPITEM item) {
    if (!StoneEquipment(item)) return;
    for(int i=0;i<stone::SOCKET_COUNT;++i) if(item->GetSocket(i)==0) item->SetSocket(i,1);
}
LPITEM RecoverStone(LPCHARACTER ch, LPITEM item, int slot) {
    if (!StoneEquipment(item) || slot<0 || slot>=stone::SOCKET_COUNT || item->GetOwner()!=ch
        || item->IsEquipped() || item->IsExchanging() || item->isLocked()) return nullptr;
    const int vnum=item->GetSocket(slot);
    auto* proto=ITEM_MANAGER::instance().GetTable(vnum);
    if(vnum<=2 || vnum==ITEM_BROKEN_METIN_VNUM || !proto || proto->bType!=ITEM_METIN) return nullptr;
    const int empty=ch->GetEmptyInventory(proto->bSize);
    if(empty<0) { ch->ChatPacket(CHAT_TYPE_INFO,"Deja espacio en el inventario para recuperar la piedra."); return nullptr; }
    auto* stone=ITEM_MANAGER::instance().CreateItem(vnum,1,0,false);
    if(!stone) return nullptr;
    if(!stone->AddToCharacter(ch,TItemPos(INVENTORY,empty))) { M2_DESTROY_ITEM(stone); return nullptr; }
    item->SetSocket(slot,1); ITEM_MANAGER::instance().FlushDelayedSave(item); ITEM_MANAGER::instance().FlushDelayedSave(stone);
    return stone;
}
void Open(LPCHARACTER ch,LPCHARACTER npc) {
    ch->SetProgressionNPC(npc->GetVID());
    if (!Loaded(ch) || !NearNPC(ch)) return;
    ch->ChatPacket(CHAT_TYPE_COMMAND,"ProgressionOpen"); Snapshot(ch);
}
void Command(LPCHARACTER ch,const char* argument) {
    if (!Loaded(ch)) return;
    std::istringstream input(argument ? argument : ""); std::string action; input>>action;
    if(action=="qa" && ch->GetGMLevel()>=GM_IMPLEMENTOR && strncmp(ch->GetName(),"QAPet",5)==0) {
        std::string mode; int value=0; input>>mode>>value;
        if(mode=="workshop") { auto* npc=CHARACTER_MANAGER::instance().SpawnMob(NPC_VNUM,ch->GetMapIndex(),ch->GetX()+150,ch->GetY(),0,false,180,true); if(npc) Open(ch,npc); }
        if(mode=="funds") ch->PointChange(POINT_GOLD,std::clamp(value,0,1900000000)-ch->GetGold());
        if(mode=="items") { ch->AutoGiveItem(19); for(int i=0;i<30;++i)ch->AutoGiveItem(28030); ch->AutoGiveItem(30006,60); ch->AutoGiveItem(27992,10); ch->AutoGiveItem(27994,20); }
        if(mode=="fill") { for(int i=0;i<INVENTORY_MAX_NUM;++i) { int cell=ch->GetEmptyInventory(1); if(cell<0)break; auto* filler=ITEM_MANAGER::instance().CreateItem(30004,1,0,false); if(!filler)break; filler->AddToCharacter(ch,TItemPos(INVENTORY,cell)); } }
        if(mode=="empty") ch->RemoveSpecifyItem(30004,100000);
        if(mode=="level") { ch->ResetPoint(std::clamp(value,1,1000)); ch->Save(); }
        if(mode=="exp") ch->PointChange(POINT_EXP,std::clamp(value,1,1500000000));
        if(mode=="stats") { for(int p : {POINT_ST,POINT_HT,POINT_DX,POINT_IQ}) ch->SetRealPoint(p,std::clamp(value,1,250)); ch->SetRealPoint(POINT_STAT,50); ch->SetPoint(POINT_STAT,50); ch->ComputePoints(); ch->PointsPacket(); ch->Save(); }
        if(mode=="rewards") ch->ChatPacket(CHAT_TYPE_COMMAND,"ProgressionQA %d %d %d",equipment_progression::IncreaseReward(10000,Percent(ch,EXP)),equipment_progression::IncreaseDropChance(1000000,Percent(ch,DROP)),equipment_progression::IncreaseReward(10000,Percent(ch,YANG)));
        Snapshot(ch); return;
    }
    if(action=="sync") { Snapshot(ch); return; }
    if(action=="bonus") { ch->ChatPacket(CHAT_TYPE_COMMAND,"RewardBonus %d %d %d",Percent(ch,EXP),Percent(ch,DROP),Percent(ch,YANG)); return; }
    if(action=="inspect") { int cell=-1; if(input>>cell) Inspect(ch,cell); return; }
    if(!NearNPC(ch)) { ch->ChatPacket(CHAT_TYPE_INFO,"Acercate al Maestro de progresion para mejorar."); Snapshot(ch); return; }
    if(!ch->CanHandleItem() || ch->IsDead() || ch->IsStun() || ch->GetExchange() || ch->GetMyShop()
        || ch->GetShopOwner() || ch->IsOpenSafebox() || ch->IsCubeOpen()) return;
    if(get_dword_time()-ch->GetLastCombatTime()<10000) { ch->ChatPacket(CHAT_TYPE_INFO,"Espera 10 segundos fuera de combate."); return; }
    if(action=="buy") {
        int kind=-1,expected=-1,count=1; if(!(input>>kind>>expected)||kind<0||kind>2) return;
        if(!(input>>count)) count=1;
        const int rank=Rank(ch,kind);
        if(rank!=expected || rank>=MAX_RANK || count<1 || count>MAX_RANK-rank) { Snapshot(ch); return; }
        const long long total=TotalPrice(rank,count);
        if(ch->GetGold()<total) { ch->ChatPacket(CHAT_TYPE_INFO,"Necesitas %lld Yang para esta mejora.",total); Snapshot(ch); return; }
        const int cost=static_cast<int>(total);
        ch->PointChange(POINT_GOLD,-cost);
        auto* pc=Loaded(ch); pc->SetFlag(KEYS[kind],rank+count); pc->Save(); ch->Save();
        LogManager::instance().CharLog(ch,cost,"PROGRESSION_BUY",LABELS[kind]);
        ch->ChatPacket(CHAT_TYPE_INFO,"%s mejorado: +%d%% permanente (rango %d, %d %s).",LABELS[kind],(rank+count)*BONUS_STEP,rank+count,count,count==1?"compra":"compras");
    } else if(action=="extract") {
        int cell=-1,slot=-1,vnum=0; DWORD id=0;
        if(!(input>>cell>>id>>slot>>vnum)||slot<0||slot>=stone::SOCKET_COUNT) return;
        auto* item=Target(ch,cell,id);
        if(!StoneEquipment(item) || item->GetSocket(slot)!=vnum || vnum<=2) return;
        if(vnum==ITEM_BROKEN_METIN_VNUM) { item->SetSocket(slot,1); Inspect(ch,cell); return; }
        if(!RecoverStone(ch,item,slot)) return;
        ch->ChatPacket(CHAT_TYPE_INFO,"Piedra recuperada intacta. La ranura queda libre."); Inspect(ch,cell);
    } else if(action=="stone") {
        int cell=-1,expected=0; DWORD id=0;
        if(!(input>>cell>>id>>expected)) return;
        auto* item=Target(ch,cell,id);
        if(!item || item->GetType()!=ITEM_METIN || item->GetVnum()!=expected) return;
        const int upgraded=stone::Next(expected);
        auto* proto=ITEM_MANAGER::instance().GetTable(upgraded);
        if(!upgraded || !proto || proto->bType!=ITEM_METIN) {
            ch->ChatPacket(CHAT_TYPE_INFO,"Esta piedra ya está al máximo de +6 o no es una piedra combinable.");return;
        }
        // Capture only unlocked inventory items; two identical grades make one next grade.
        std::vector<std::pair<LPITEM,int>> inputs;
        int need=2;
        const int primary=std::min(need,(int)item->GetCount());inputs.emplace_back(item,primary);need-=primary;
        for(int i=0;i<INVENTORY_MAX_NUM && need>0;++i) {
            auto* other=ch->GetInventoryItem(i);
            if(!other || other==item || other->GetVnum()!=expected || other->isLocked() || other->IsExchanging())continue;
            const int used=std::min(need,(int)other->GetCount());inputs.emplace_back(other,used);need-=used;
        }
        if(need) {ch->ChatPacket(CHAT_TYPE_INFO,"Necesitas dos piedras iguales del mismo grado.");return;}
        int destination=ch->GetEmptyInventory(proto->bSize);
        LPITEM displaced=nullptr;
        if(destination<0)for(const auto& entry:inputs)if(entry.first->GetCount()==entry.second) {
            displaced=entry.first;destination=displaced->GetCell();break;
        }
        if(destination<0) {ch->ChatPacket(CHAT_TYPE_INFO,"Deja una casilla libre para la piedra resultante.");return;}
        auto* result=ITEM_MANAGER::instance().CreateItem(upgraded,1,0,false);
        if(!result)return;
        // A consumed input can supply the result's cell even when the bag is full.
        // Keep that input alive until AddToCharacter succeeds, so rollback costs nothing.
        if(displaced)displaced->RemoveFromCharacter();
        if(!result->AddToCharacter(ch,TItemPos(INVENTORY,destination))) {
            if(displaced)displaced->AddToCharacter(ch,TItemPos(INVENTORY,destination));
            M2_DESTROY_ITEM(result);return;
        }
        for(const auto& entry:inputs) {
            if(entry.first==displaced) {M2_DESTROY_ITEM(displaced);continue;}
            if(entry.first->SetCount(entry.first->GetCount()-entry.second))ITEM_MANAGER::instance().FlushDelayedSave(entry.first);
        }
        ITEM_MANAGER::instance().FlushDelayedSave(result);ch->Save();
        LogManager::instance().ItemLog(ch,result,"STONE_FUSION","two identical stones; success=100%; no gold");
        ch->ChatPacket(CHAT_TYPE_INFO,"Fusión completada: dos piedras +%d forman una +%d.",stone::Grade(expected),stone::Grade(upgraded));Inspect(ch,destination);
    }
    Snapshot(ch);
}
}
