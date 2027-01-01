#include "stdafx.h"
#include "AutoPickup.h"
#include "char.h"
#include "char_manager.h"
#include "desc.h"
#include "item.h"
#include "item_manager.h"
#include "sectree.h"
#include "questmanager.h"
#include "questpc.h"
#include "utils.h"
#include <algorithm>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace autopickup {
namespace {
constexpr const char* FLAG="autopickup.enabled";
constexpr int RADIUS=500;                    // cm; a normal manual pickup reaches 300
constexpr DWORD SCAN_MS=250;                 // how often every player is looked at
constexpr int PER_SCAN=4;                    // items collected per player and scan
constexpr DWORD FULL_NOTICE_MS=20000;        // "inventory full" is said at most this often
constexpr DWORD HOUSEKEEPING_MS=60000;
constexpr int MAX_STACK=200;

struct Player {bool enabled=false;DWORD notice=0;};
std::unordered_map<DWORD,Player> players;     // by player id; filled lazily from the saved flag
std::unordered_set<DWORD> dropped;            // VIDs of ground items that a player dropped on purpose
DWORD nextScan=0,nextHousekeeping=0;

quest::PC* Loaded(LPCHARACTER ch) {
    if(!ch || !ch->IsPC())return nullptr;
    auto* pc=quest::CQuestManager::instance().GetPCForce(ch->GetPlayerID());
    return pc && pc->IsLoaded()?pc:nullptr;
}

void State(LPCHARACTER ch,bool enabled) {ch->ChatPacket(CHAT_TYPE_COMMAND,"AutoPickup %d",enabled?1:0);}

// Same test CHARACTER::PickupItem makes, done first so a full bag never produces a stream of error messages.
bool Fits(LPCHARACTER ch,LPITEM item) {
    if(item->GetType()==ITEM_ELK)return true;
    if(item->IsDragonSoul())return ch->GetEmptyDragonSoulInventory(item)!=-1;
    if(item->IsStackable() && !IS_SET(item->GetAntiFlag(),ITEM_ANTIFLAG_STACK)) {
        int missing=item->GetCount();
        for(int cell=0;cell<INVENTORY_MAX_NUM && missing>0;++cell) {
            LPITEM other=ch->GetInventoryItem(cell);
            if(!other || other->GetVnum()!=item->GetVnum())continue;
            int s=0;for(;s<ITEM_SOCKET_MAX_NUM;++s)if(other->GetSocket(s)!=item->GetSocket(s))break;
            if(s!=ITEM_SOCKET_MAX_NUM)continue;
            missing-=std::min(MAX_STACK-static_cast<int>(other->GetCount()),missing);
        }
        if(missing<=0)return true;
    }
    return ch->GetEmptyInventory(item->GetSize())!=-1;
}

struct Near {
    LPCHARACTER ch;
    std::vector<std::pair<int,DWORD>> found;      // distance, VID (items are looked up again before use)
    void operator()(LPENTITY entity) {
        if(!entity || !entity->IsType(ENTITY_ITEM))return;
        LPITEM item=static_cast<LPITEM>(entity);
        if(!item->GetSectree() || item->isLocked() || dropped.count(item->GetVID()) || !item->IsOwnership(ch))return;
        const int distance=DISTANCE_APPROX(item->GetX()-ch->GetX(),item->GetY()-ch->GetY());
        if(distance<=RADIUS)found.emplace_back(distance,item->GetVID());
    }
};

bool Busy(LPCHARACTER ch) {
    return !ch->GetDesc() || !ch->GetDesc()->IsPhase(PHASE_GAME) || !ch->GetSectree() || ch->IsDead() || ch->IsObserverMode() || ch->IsWarping()
        || ch->GetExchange() || ch->GetMyShop() || ch->IsOpenSafebox() || ch->IsCubeOpen();
}

bool Enabled(LPCHARACTER ch) {
    auto found=players.find(ch->GetPlayerID());
    if(found!=players.end())return found->second.enabled;
    auto* pc=Loaded(ch);if(!pc)return false;                      // flags are not loaded yet: ask again next scan
    players[ch->GetPlayerID()].enabled=pc->GetFlag(FLAG)!=0;
    return players[ch->GetPlayerID()].enabled;
}

void Collect(LPCHARACTER ch,DWORD now) {
    if(Busy(ch) || !Enabled(ch))return;
    Near near_{ch,{}};ch->GetSectree()->ForEachAround(near_);
    if(near_.found.empty())return;
    std::sort(near_.found.begin(),near_.found.end());
    const DWORD pid=ch->GetPlayerID();int taken=0;
    for(const auto& entry:near_.found) {
        if(taken>=PER_SCAN)break;
        LPITEM item=ITEM_MANAGER::instance().FindByVID(entry.second);
        if(!item || !item->GetSectree())continue;
        if(!Fits(ch,item)) {
            Player& player=players[pid];
            if(now>=player.notice){player.notice=now+FULL_NOTICE_MS;ch->ChatPacket(CHAT_TYPE_INFO,"Recogida automática: tu inventario está lleno.");}
            break;                                                // the rest would not fit either
        }
        const bool picked=ch->PickupItem(entry.second,RADIUS);
        if(picked){++taken;sys_log(0,"AUTOPICKUP pid=%u item=%u",pid,entry.second);}
        ch=CHARACTER_MANAGER::instance().FindByPID(pid);          // picking up can run quest code; never keep using a stale pointer
        if(!ch)return;
    }
}

void Housekeeping(const std::vector<DWORD>& online) {
    std::unordered_set<DWORD> present(online.begin(),online.end());
    for(auto it=players.begin();it!=players.end();)it=present.count(it->first)?std::next(it):players.erase(it);
    for(auto it=dropped.begin();it!=dropped.end();)it=ITEM_MANAGER::instance().FindByVID(*it)?std::next(it):dropped.erase(it);
}
}

void Tick() {
    const DWORD now=get_dword_time();
    if(now<nextScan)return;
    static bool announced=false;if(!announced){announced=true;sys_log(0,"AUTOPICKUP ready: radius %d cm, scan every %u ms",RADIUS,SCAN_MS);}
    nextScan=now+SCAN_MS;
    // Picking up can start quests or save the character, so nothing is touched while the character table is being walked.
    std::vector<DWORD> online;
    CHARACTER_MANAGER::instance().for_each_pc([&](LPCHARACTER ch){if(ch->GetDesc() && !ch->IsWarBot())online.push_back(ch->GetPlayerID());});
    for(const DWORD pid:online)if(LPCHARACTER ch=CHARACTER_MANAGER::instance().FindByPID(pid))Collect(ch,now);
    if(now>=nextHousekeeping){nextHousekeeping=now+HOUSEKEEPING_MS;Housekeeping(online);}
}

void NoteDrop(LPITEM item) {if(item)dropped.insert(item->GetVID());}

void Command(LPCHARACTER ch,const char* argument) {
    if(!ch || !ch->IsPC())return;
    std::istringstream input(argument?argument:"");std::string action;input>>action;
    auto* pc=Loaded(ch);
    if(!pc){State(ch,false);return;}
    bool enabled=pc->GetFlag(FLAG)!=0;
    if(action=="sync"){State(ch,enabled);return;}
    if(action=="on")enabled=true;
    else if(action=="off")enabled=false;
    else if(action=="toggle")enabled=!enabled;
    else {ch->ChatPacket(CHAT_TYPE_INFO,"Uso: /recoger on, off o toggle.");return;}
    pc->SetFlag(FLAG,enabled?1:0);pc->Save();players[ch->GetPlayerID()].enabled=enabled;
    State(ch,enabled);
    ch->ChatPacket(CHAT_TYPE_INFO,enabled?"Recogida automática activada: recoges lo que es tuyo a menos de 5 m.":"Recogida automática desactivada.");
}
}
