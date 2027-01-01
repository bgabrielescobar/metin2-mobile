#include "stdafx.h"
#include "InventorySystem.h"
#include "InventoryLayout.h"
#include "char.h"
#include "InventoryConfig.h"
#include "item.h"
#include "item_manager.h"
#include "questmanager.h"
#include "questpc.h"
#include "utils.h"
#include "log.h"
#include <sstream>
#include <tuple>
#include <map>

namespace inventory {
namespace {
constexpr const char* RANK_KEY="inventory_growth.rank";
quest::PC* Loaded(LPCHARACTER ch) {
    if(!ch || !ch->IsPC())return nullptr;
    auto* pc=quest::CQuestManager::instance().GetPCForce(ch->GetPlayerID());
    return pc && pc->IsLoaded()?pc:nullptr;
}
void Result(LPCHARACTER ch,bool ok,const std::string& message) {
    static const char* hex="0123456789abcdef";std::string encoded;
    for(unsigned char c:message){encoded+=hex[c>>4];encoded+=hex[c&15];}
    ch->ChatPacket(CHAT_TYPE_COMMAND,"InventoryResult %d %s",ok?1:0,encoded.c_str());
}
void State(LPCHARACTER ch) {
    const int rank=Rank(ch);
    ch->ChatPacket(CHAT_TYPE_COMMAND,"InventoryState %d %d %d %d %d %d",rank,Capacity(ch),MAX_SLOTS,MAX_RANK,rank<MAX_RANK?PRICES[rank]:0,Ready(ch)?1:0);
}
// An NPC shop may stay open: a pending sale is validated by item id and count before anything is charged, so sorting cannot sell the wrong stack.
// There is no wait after a fight: sorting or buying slots moves nothing the fight could be using.
bool Context(LPCHARACTER ch) {
    if(!ch->CanHandleItem() || ch->IsDead() || ch->IsStun() || ch->IsObserverMode() || ch->GetExchange() || ch->GetMyShop() || ch->IsOpenSafebox() || ch->IsCubeOpen()) {
        Result(ch,false,"Cierra las ventanas de comercio y espera a poder usar el inventario.");return false;
    }
    return true;
}
void Sort(LPCHARACTER ch) {
    if(!Context(ch))return;
    auto* pc=Loaded(ch);const int now=get_global_time();
    if(pc->GetFlag("inventory_growth.sort_time")>now-3) {Result(ch,false,"Espera un momento antes de volver a ordenar.");return;}
    struct Entry {LPITEM item;int old;};std::vector<Entry> entries;
    for(int cell=0;cell<INVENTORY_MAX_NUM;++cell)if(auto* item=ch->GetInventoryItem(cell)) {
        // A locked item is an auto-recovery elixir that is switched on (char_affect.cpp locks it at login). Its effect finds it by item id, not by cell, so it may be moved.
        if(item->IsExchanging() || item->IsEquipped()) {Result(ch,false,"Termina de usar los objetos en intercambio antes de ordenar.");return;}
        entries.push_back({item,cell});
    }
    // The hotbar as it is now: removing a merged stack erases its shortcut, which is put back on the surviving stack below.
    TQuickslot before[QUICKSLOT_MAX_NUM];
    for(int i=0;i<QUICKSLOT_MAX_NUM;++i){TQuickslot* slot=nullptr;if(ch->GetQuickslot(i,&slot) && slot)before[i]=*slot;else before[i]={0,0};}
    // Identical stackable items (same vnum and sockets) are poured into full stacks first. Equipment and unstackable items are not touched.
    std::vector<std::pair<int,int>> redirected;int merged=0;
    {
        std::map<std::vector<long>,std::vector<size_t>> groups;
        for(size_t i=0;i<entries.size();++i) {
            LPITEM item=entries[i].item;
            if(!item->IsStackable() || IS_SET(item->GetAntiFlag(),ITEM_ANTIFLAG_STACK) || item->isLocked())continue;
            std::vector<long> key{static_cast<long>(item->GetVnum())};
            for(int s=0;s<ITEM_SOCKET_MAX_NUM;++s)key.push_back(static_cast<long>(item->GetSocket(s)));
            groups[key].push_back(i);
        }
        std::vector<bool> gone(entries.size(),false);
        for(const auto& group:groups) {
            const std::vector<size_t>& members=group.second;if(members.size()<2)continue;
            int remaining=0;for(size_t i:members)remaining+=static_cast<int>(entries[i].item->GetCount());
            for(size_t i:members) {
                LPITEM item=entries[i].item;
                if(remaining>0) {
                    const int keep=std::min(static_cast<int>(ITEM_MAX_COUNT),remaining);remaining-=keep;
                    if(static_cast<int>(item->GetCount())!=keep)item->SetCount(keep);
                } else {redirected.emplace_back(entries[i].old,entries[members[0]].old);gone[i]=true;}
            }
        }
        std::vector<Entry> kept;
        for(size_t i=0;i<entries.size();++i) {
            if(!gone[i]){kept.push_back(entries[i]);continue;}
            ++merged;ITEM_MANAGER::instance().RemoveItem(entries[i].item,"REMOVE (SORT MERGE)");
        }
        entries.swap(kept);
    }
    auto alphabet=[](const Entry& a,const Entry& b) {
        const auto ak=std::make_tuple(a.item->GetType(),a.item->GetSubType(),std::string(a.item->GetName()),a.item->GetVnum(),a.item->GetID());
        const auto bk=std::make_tuple(b.item->GetType(),b.item->GetSubType(),std::string(b.item->GetName()),b.item->GetVnum(),b.item->GetID());
        return ak<bk;
    };
    std::stable_sort(entries.begin(),entries.end(),alphabet);
    std::vector<int> sizes,positions;
    auto plan=[&](){sizes.clear();for(const auto& entry:entries)sizes.push_back(entry.item->GetSize());return Plan(sizes,Capacity(ch),positions);};
    if(!plan()) {
        std::stable_sort(entries.begin(),entries.end(),[&](const Entry& a,const Entry& b){return a.item->GetSize()!=b.item->GetSize()?a.item->GetSize()>b.item->GetSize():alphabet(a,b);});
        if(!plan()) {Result(ch,false,merged?"Las pilas se juntaron, pero no hay una distribución válida para ordenar. No se movió ningún objeto.":"No hay una distribución válida para ordenar. No se ha movido ningún objeto.");return;}
    }
    // The complete placement is validated before changing anything. SetItem leaves
    // sockets/timers intact, unlike removal hooks which deactivate auto-potions.
    for(auto& entry:entries){ch->SetItem(TItemPos(INVENTORY,entry.old),nullptr);entry.item->SetCell(nullptr,0);}
    for(size_t i=0;i<entries.size();++i)ch->SetItem(TItemPos(INVENTORY,positions[i]),entries[i].item);
    for(auto& entry:entries){entry.item->Save();ITEM_MANAGER::instance().FlushDelayedSave(entry.item);}
    // Remap the player's hotbar by item identity after moving its source cell.
    {
        for(int i=0;i<QUICKSLOT_MAX_NUM;++i)if(before[i].type==QUICKSLOT_TYPE_ITEM) {
            int source=before[i].pos;for(const auto& r:redirected)if(r.first==source){source=r.second;break;}
            for(size_t j=0;j<entries.size();++j)if(source==entries[j].old){TQuickslot updated=before[i];updated.pos=positions[j];ch->SetQuickslot(i,updated);break;}
        }
        pc->SetFlag("inventory_growth.sort_time",now);ch->Save();
        LogManager::instance().CharLog(ch,entries.size(),"INVENTORY_SORT","items preserved");
    }
    Result(ch,true,merged?"Inventario ordenado. Se juntaron "+std::to_string(merged)+" pilas repetidas; piedras y atributos se conservan.":"Inventario ordenado. Tus pilas, piedras y atributos se conservan.");
}
// The warehouse from anywhere: the keeper NPC only remembers where the player stands and asks for the password, which is all done here.
void OpenSafebox(LPCHARACTER ch) {
    if(!ch->CanHandleItem() || ch->IsDead() || ch->IsStun() || ch->IsObserverMode() || ch->GetExchange() || ch->GetMyShop() || ch->GetShopOwner() || ch->IsCubeOpen()) {
        Result(ch,false,"Cierra las ventanas de comercio para abrir el almacén.");return;
    }
    if(ch->IsOpenSafebox()) {Result(ch,false,"El almacén ya está abierto.");return;}
    if(ch->GetSafeboxSize()<=0) {Result(ch,false,"Todavía no tienes almacén. Compra uno al guardián de almacén (500 Yang).");return;}
    ch->SetSafeboxOpenPosition();
    ch->ChatPacket(CHAT_TYPE_COMMAND,"ShowMeSafeboxPassword");
}
}
bool Ready(LPCHARACTER ch){return Loaded(ch)!=nullptr;}
int Rank(LPCHARACTER ch){auto* pc=Loaded(ch);return pc?std::clamp(pc->GetFlag(RANK_KEY),0,MAX_RANK):0;}
int Capacity(LPCHARACTER ch){return BASE_SLOTS+Rank(ch)*SLOTS_PER_PURCHASE;}
bool FitsUnlocked(LPCHARACTER ch,int cell,int size){return Fits(cell,size,Capacity(ch));}
void Command(LPCHARACTER ch,const char* argument) {
    if(!ch || !ch->IsPC())return;
    std::istringstream input(argument?argument:"");std::string action;input>>action;
    if(action=="sync"){State(ch);return;}
    if(action=="almacen"){OpenSafebox(ch);return;}
    if(!Ready(ch)){Result(ch,false,"Tu personaje todavía está cargando. Inténtalo en un momento.");State(ch);return;}
    if(action=="sort"){Sort(ch);State(ch);return;}
    if(action!="buy")return;
    int expected=-1;input>>expected;const int rank=Rank(ch);
    if(!Context(ch))return;
    if(expected!=rank || rank>=MAX_RANK){Result(ch,false,"La ampliación cambió o ya tienes todo el espacio. Revisa el precio.");State(ch);return;}
    const int cost=PRICES[rank];
    if(ch->GetGold()<cost){Result(ch,false,"No tienes suficiente Yang para esta ampliación.");State(ch);return;}
    ch->PointChange(POINT_GOLD,-cost);auto* pc=Loaded(ch);pc->SetFlag(RANK_KEY,rank+1);pc->Save();ch->Save();
    LogManager::instance().CharLog(ch,cost,"INVENTORY_EXPAND",(std::to_string(SLOTS_PER_PURCHASE)+" slots").c_str());
    State(ch);Result(ch,true,"Has desbloqueado "+std::to_string(SLOTS_PER_PURCHASE)+" casillas permanentes de inventario.");
}
}
