#include "stdafx.h"
#include "HeritageSystem.h"
#include "char.h"
#include "HeritageConfig.h"
#include "item.h"
#include "questmanager.h"
#include "questpc.h"
#include "desc.h"
#include "db.h"
#include "utils.h"
#include "log.h"
#include <array>
#include <sstream>
#include <unordered_map>

namespace heritage {
namespace {
struct Account {DWORD id=0;std::array<int,TRAIT_COUNT> ranks{};bool ready=false;};
std::unordered_map<DWORD,Account> accounts;
constexpr const char* SOUL_FOCUS_KEY="hunting_soul.focus";   // stat index + 1, so that "never chosen" (flag 0) falls back to the first stat
quest::PC* Loaded(LPCHARACTER ch){if(!ch || !ch->IsPC() || !ch->GetDesc())return nullptr;auto* pc=quest::CQuestManager::instance().GetPCForce(ch->GetPlayerID());return pc && pc->IsLoaded()?pc:nullptr;}
Account* Cached(LPCHARACTER ch){if(!ch)return nullptr;auto i=accounts.find(ch->GetPlayerID());return i!=accounts.end() && i->second.ready?&i->second:nullptr;}
bool Load(LPCHARACTER ch){
 if(!Loaded(ch))return false;
 Account value;value.id=ch->GetDesc()->GetAccountTable().id;
 auto message=DBManager::instance().DirectQuery("SELECT stat,rank FROM player.account_fairy WHERE account_id=%u",value.id);
 if(!message || message->uiSQLErrno || !message->Get()->pSQLResult)return false;
 while(auto row=mysql_fetch_row(message->Get()->pSQLResult)){int stat=atoi(row[0]);if(stat>=0 && stat<TRAIT_COUNT)value.ranks[stat]=std::clamp(atoi(row[1]),0,MAX_RANK);}
 value.ready=true;accounts[ch->GetPlayerID()]=value;return true;
}
std::string SoulLevelKey(int stat){return "hunting_soul.l"+std::to_string(stat);}
std::string SoulXpKey(int stat){return "hunting_soul.x"+std::to_string(stat);}
int SoulLevel(quest::PC* pc,int stat){return pc?std::clamp(pc->GetFlag(SoulLevelKey(stat)),0,SOUL_MAX_LEVEL):0;}
int SoulXp(quest::PC* pc,int stat){return pc?std::max(0,pc->GetFlag(SoulXpKey(stat))):0;}
int SoulFocus(quest::PC* pc){return pc?std::clamp(pc->GetFlag(SOUL_FOCUS_KEY)-1,0,SOUL_COUNT-1):0;}
int SoulValue(LPCHARACTER ch,int stat){return SoulLevel(Loaded(ch),stat)*SOUL_STATS[stat].step/SOUL_STATS[stat].divisor;}
int SoulReward(LPCHARACTER ch,int kind){int total=0;for(int i=0;i<SOUL_COUNT;++i)if(SOUL_STATS[i].reward==kind)total+=SoulValue(ch,i);return total;}
int Value(LPCHARACTER ch,int trait){auto* account=Cached(ch);return account?account->ranks[trait]*TRAITS[trait].step/TRAITS[trait].divisor:0;}
int Materials(LPCHARACTER ch,int vnum){int count=0;for(int i=0;i<INVENTORY_MAX_NUM;++i)if(auto* item=ch->GetInventoryItem(i))if(item->GetVnum()==vnum && !item->isLocked() && !item->IsExchanging())count+=item->GetCount();return count;}
void Consume(LPCHARACTER ch,int vnum,int count){for(int i=0;i<INVENTORY_MAX_NUM && count>0;++i)if(auto* item=ch->GetInventoryItem(i))if(item->GetVnum()==vnum && !item->isLocked() && !item->IsExchanging()){const int used=std::min(count,(int)item->GetCount());item->SetCount(item->GetCount()-used);count-=used;}}
void Notice(LPCHARACTER ch,const std::string& message){static const char* hex="0123456789abcdef";std::string encoded;for(unsigned char c:message){encoded+=hex[c>>4];encoded+=hex[c&15];}ch->ChatPacket(CHAT_TYPE_COMMAND,"HeritageNotice %s",encoded.c_str());}
bool Busy(LPCHARACTER ch){return !ch->CanHandleItem() || ch->IsDead() || ch->IsStun() || ch->IsObserverMode() || ch->GetExchange() || ch->GetShopOwner() || ch->GetMyShop() || ch->IsOpenSafebox() || ch->IsCubeOpen();}
void SoulSnapshot(LPCHARACTER ch){
 auto* pc=Loaded(ch);if(!pc)return;
 ch->ChatPacket(CHAT_TYPE_COMMAND,"SoulClear %d",SoulFocus(pc));
 for(int i=0;i<SOUL_COUNT;++i){const int level=SoulLevel(pc,i);ch->ChatPacket(CHAT_TYPE_COMMAND,"SoulRow %d %d %d %d",i,level,level<SOUL_MAX_LEVEL?SoulXp(pc,i):0,level<SOUL_MAX_LEVEL?SoulNeed(level):0);}
 ch->ChatPacket(CHAT_TYPE_COMMAND,"SoulReady");
}
void Snapshot(LPCHARACTER ch){
 SoulSnapshot(ch);auto* a=Cached(ch);if(!a)return;
 ch->ChatPacket(CHAT_TYPE_COMMAND,"FairyClear %u %d",a->id,(int)ch->GetEmpire());
 for(int i=0;i<TRAIT_COUNT;++i){int rank=a->ranks[i],cost=rank<MAX_RANK?Price(rank):0,need=rank<MAX_RANK?1+rank/10:0;ch->ChatPacket(CHAT_TYPE_COMMAND,"FairyRow %d %d %d %d %d %d",i,rank,cost,TRAITS[i].material,need,Materials(ch,TRAITS[i].material));}
 ch->ChatPacket(CHAT_TYPE_COMMAND,"HeritageReady");
}
// Same rule as the Fairy Bond window: the highest hunting spot at most SOURCE_REACH levels above the player, else the lowest one.
const Source* SourceOf(int material,int level){
 const Source* lowest=nullptr;const Source* fit=nullptr;
 for(const auto& source:SOURCES){
  if(source.material!=material)continue;
  if(!lowest || source.level<lowest->level)lowest=&source;
  if(source.level<=level+SOURCE_REACH && (!fit || source.level>fit->level))fit=&source;
 }
 return fit?fit:lowest;
}
void Travel(LPCHARACTER ch,int trait){
 const Source* source=SourceOf(TRAITS[trait].material,ch->GetLevel());if(!source)return;
 if(Busy(ch)){Notice(ch,"Cierra el comercio para poder viajar.");return;}
 if(ch->GetDungeon()){Notice(ch,"No puedes viajar desde una mazmorra.");return;}
 if(get_dword_time()-ch->GetLastCombatTime()<10000){Notice(ch,"Espera 10 segundos fuera de combate para viajar.");return;}
 const int empire=std::clamp((int)ch->GetEmpire(),1,3)-1;
 if(ch->WarpSet(source->x[empire],source->y[empire])){LogManager::instance().CharLog(ch,TRAITS[trait].material,"FAIRY_TRAVEL",std::to_string(source->map[empire]).c_str());Notice(ch,"Viajas a la zona donde aparece el monstruo que suelta ese material.");}
 else Notice(ch,"No se pudo viajar a esa zona ahora mismo.");
}
}
void ApplyPrimary(LPCHARACTER ch){if(!Loaded(ch))return;for(int i=0;i<4;++i)ch->PointChange(TRAITS[i].point,Value(ch,i));}
void ApplySecondary(LPCHARACTER ch){
 if(!Loaded(ch))return;
 for(int i=4;i<TRAIT_COUNT;++i)if(TRAITS[i].point)ch->PointChange(TRAITS[i].point,Value(ch,i));
 for(int i=0;i<SOUL_COUNT;++i)if(SOUL_STATS[i].point)ch->PointChange(SOUL_STATS[i].point,SoulValue(ch,i));
}
int RewardPercent(LPCHARACTER ch,int kind){if(kind<0 || kind>2)return 0;return Value(ch,kind==0?16:kind==1?18:17)+SoulReward(ch,kind);}
void Login(LPCHARACTER ch){Load(ch);ch->ComputePoints();ch->PointsPacket();Snapshot(ch);}
void Disconnect(LPCHARACTER ch){if(ch)accounts.erase(ch->GetPlayerID());}
void Gain(LPCHARACTER ch,int gained){
 auto* pc=Loaded(ch);if(!pc || gained<=0)return;
 const int stat=SoulFocus(pc);int level=SoulLevel(pc,stat);if(level>=SOUL_MAX_LEVEL)return;
 const int before=SoulXp(pc,stat);int xp=before+gained;bool leveled=false;
 while(level<SOUL_MAX_LEVEL && xp>=SoulNeed(level)){xp-=SoulNeed(level);++level;leveled=true;}
 if(level>=SOUL_MAX_LEVEL)xp=0;
 pc->SetFlag(SoulXpKey(stat),xp);
 if(leveled){pc->SetFlag(SoulLevelKey(stat),level);pc->Save();ch->ComputePoints();ch->PointsPacket();}
 else if(before/25!=xp/25)pc->Save();
 ch->ChatPacket(CHAT_TYPE_COMMAND,"SoulGain %d %d %d %d",stat,level,xp,level<SOUL_MAX_LEVEL?SoulNeed(level):0);
}
void Kill(LPCHARACTER ch,LPCHARACTER victim){
 if(!Loaded(ch) || !victim || !victim->IsMonster() || victim->IsPC() || ch->IsWarBot() || victim->GetCombatPetOwner())return;
 Gain(ch,SOUL_RANK_XP[std::clamp((int)victim->GetMobRank(),0,(int)(sizeof(SOUL_RANK_XP)/sizeof(SOUL_RANK_XP[0]))-1)]);
}
void Command(LPCHARACTER ch,const char* argument){
 if(!Loaded(ch))return;std::istringstream input(argument?argument:"");std::string action;input>>action;
 if(action=="focus"){
  int stat=-1;if(!(input>>stat) || stat<0 || stat>=SOUL_COUNT)return;auto* pc=Loaded(ch);
  if(SoulFocus(pc)==stat && pc->GetFlag(SOUL_FOCUS_KEY)!=0)return;
  pc->SetFlag(SOUL_FOCUS_KEY,stat+1);pc->Save();ch->ChatPacket(CHAT_TYPE_COMMAND,"SoulFocus %d",stat);return;
 }
 if(action=="go"){int trait=-1;if(!(input>>trait) || trait<0 || trait>=TRAIT_COUNT)return;Travel(ch,trait);return;}
 if(action=="sync"){auto before=accounts.find(ch->GetPlayerID());std::array<int,TRAIT_COUNT> old{};if(before!=accounts.end())old=before->second.ranks;if(Load(ch)){if(old!=Cached(ch)->ranks){ch->ComputePoints();ch->PointsPacket();}Snapshot(ch);}else{SoulSnapshot(ch);Notice(ch,"No se pudo consultar el vínculo. Inténtalo en un momento.");}return;}
 if(action!="buy")return;
 int trait=-1,expected=-1;if(!(input>>trait>>expected) || trait<0 || trait>=TRAIT_COUNT)return;
 if(Busy(ch)){Notice(ch,"Cierra el comercio para mejorar el vínculo.");return;}
 if(get_dword_time()-ch->GetLastCombatTime()<10000){Notice(ch,"Espera 10 segundos fuera de combate.");return;}
 if(!Load(ch)){Notice(ch,"No se pudo consultar el vínculo. No se ha cobrado nada.");return;}
 auto* a=Cached(ch);int rank=a->ranks[trait];
 if(rank!=expected || rank>=MAX_RANK){Notice(ch,"El nivel cambió o ya has alcanzado el máximo de 100.");Snapshot(ch);return;}
 int cost=Price(rank),need=1+rank/10,vnum=TRAITS[trait].material;
 if(ch->GetGold()<cost || Materials(ch,vnum)<need){Notice(ch,"Faltan Yang o materiales para esta mejora.");Snapshot(ch);return;}
 auto created=DBManager::instance().DirectQuery("INSERT IGNORE INTO player.account_fairy (account_id,stat,rank) VALUES (%u,%d,0)",a->id,trait);
 if(!created || created->uiSQLErrno){Notice(ch,"No se pudo guardar el vínculo. No se ha cobrado nada.");return;}
 auto result=DBManager::instance().DirectQuery("UPDATE player.account_fairy SET rank=rank+1 WHERE account_id=%u AND stat=%d AND rank=%d AND rank<100",a->id,trait,expected);
 if(!result || result->uiSQLErrno || result->Get()->uiAffectedRows!=1){Notice(ch,"La mejora cambió. Revisa el nivel antes de confirmar.");Load(ch);Snapshot(ch);return;}
 ch->PointChange(POINT_GOLD,-cost);Consume(ch,vnum,need);a->ranks[trait]=rank+1;ch->Save();ch->ComputePoints();ch->PointsPacket();
 LogManager::instance().CharLog(ch,cost,"FAIRY_BUY",std::to_string(trait).c_str());Snapshot(ch);Notice(ch,"Vínculo Feérico mejorado. El bono se aplica a todos los personajes de esta cuenta.");
}
}
