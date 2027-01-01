#include "stdafx.h"
#include "WarSystems.h"
#include "BattleRoyale.h"
#include "char.h"
#include "CombatPetSystem.h"
#include "char_manager.h"
#include "questmanager.h"
#include "questpc.h"
#include "utils.h"
#include "battle.h"
#include "affect.h"
#include "PetSystem.h"
#include "dungeon.h"
#include "party.h"
#include "sectree_manager.h"
#include "sectree.h"
#include "packet_structs.h"
#include "gm.h"
#include <sstream>
#include <unordered_map>

using namespace combat_pet;
extern int passes_per_sec;
namespace {
constexpr int AURA = 45001, SLOW = 45002, EXPOSE = 45003;
struct Weakness { int percent; int until; };
std::unordered_map<DWORD, Weakness> weaknesses;
int Now() { return static_cast<int>(get_global_time()); }
std::string Key(int role, const std::string& field) { return "p" + std::to_string(role) + "_" + field; }
EVENTINFO(combat_pet_event_info) { DWORD ownerPID = 0; };
EVENTFUNC(combat_pet_event) {
    auto* info = dynamic_cast<combat_pet_event_info*>(event->info);
    if (!info) return 0;
    auto* owner = CHARACTER_MANAGER::instance().FindByPID(info->ownerPID);
    if (!owner || !owner->FindCombatPetSystem()) return 0;
    owner->FindCombatPetSystem()->Tick();
    return std::max(1, PASSES_PER_SEC(1) / 4);
}
bool Near(LPCHARACTER a, LPCHARACTER b, int range) {
    return a && b && a->GetMapIndex() == b->GetMapIndex() && DISTANCE_APPROX(a->GetX()-b->GetX(), a->GetY()-b->GetY()) <= range;
}
bool CombatPosition(long map,long x,long y,PIXEL_POSITION& out,int radius=2000){
    for(int r=0;r<=radius;r+=100)for(int dx=-r;dx<=r;dx+=100)for(int dy=-r;dy<=r;dy+=100){
        if(r && abs(dx)!=r && abs(dy)!=r)continue;
        auto*tree=SECTREE_MANAGER::instance().Get(map,x+dx,y+dy);
        if(tree && !(tree->GetAttribute(x+dx,y+dy)&(ATTR_BLOCK|ATTR_OBJECT|ATTR_BANPK))){out.x=x+dx;out.y=y+dy;out.z=0;return true;}
    }
    return false;
}
}

CCombatPetSystem::CCombatPetSystem(LPCHARACTER owner) : m_owner(owner), m_event(nullptr) {
    auto* info = AllocEventInfo<combat_pet_event_info>(); info->ownerPID = owner->GetPlayerID();
    m_event = event_create(combat_pet_event, info, std::max(1, PASSES_PER_SEC(1) / 4));
}
CCombatPetSystem::~CCombatPetSystem() { event_cancel(&m_event); Unsummon(); Save(); }
int CCombatPetSystem::Flag(const std::string& key) const {
    auto* pc = quest::CQuestManager::instance().GetPCForce(m_owner->GetPlayerID());
    return pc && pc->IsLoaded() ? pc->GetFlag("combat_pets." + key) : 0;
}
void CCombatPetSystem::SetFlag(const std::string& key, int value) {
    auto* pc = quest::CQuestManager::instance().GetPCForce(m_owner->GetPlayerID());
    if (pc && pc->IsLoaded()) pc->SetFlag("combat_pets." + key, value);
}
bool CCombatPetSystem::Load() {
    if (m_loaded) return true;
    auto* pc = quest::CQuestManager::instance().GetPCForce(m_owner->GetPlayerID());
    if (!pc || !pc->IsLoaded()) return false;
    for (int i = 0; i < 5; ++i) {
        auto& s = m_states[i];
        s.level = std::clamp(Flag(Key(i,"level")),1,MAX_LEVEL);
        s.exp = std::clamp(Flag(Key(i,"exp")),0,NextExp(s.level)-1);
        const bool initialized = Flag(Key(i,"init")) == 1;
        s.hp = initialized ? std::clamp(Flag(Key(i,"hp")),0,MaxHP(i,s.level)) : MaxHP(i,s.level);
        s.energy = initialized ? std::clamp(Flag(Key(i,"energy")),0,100) : 100;
        s.recoverAt = Flag(Key(i,"recover")); s.restAt = Flag(Key(i,"rest"));
        if (s.hp == 0 && !s.recoverAt) s.recoverAt = Now() + RECOVERY_SECONDS;
        for (int k=0;k<4;++k) s.ranks[k]=std::clamp(Flag(Key(i,"rank"+std::to_string(k))),0,5);
        Unlock(s);
        for (int k=0;k<3;++k) s.readyAt[k]=Flag(Key(i,"cd"+std::to_string(k)));
        s.automatic = initialized ? Flag(Key(i,"auto")) & 14 : 14;
        Rest(s,i,Now(),false);
    }
    m_lastSave=Now(); m_loaded=true;
    return true;
}
void CCombatPetSystem::Save() {
    if (!m_loaded) return;
    if (Flag("unlocked")) for (int i=0;i<5;++i) {
        const auto& s=m_states[i];
        SetFlag(Key(i,"init"),1); SetFlag(Key(i,"level"),s.level); SetFlag(Key(i,"exp"),s.exp);
        SetFlag(Key(i,"hp"),s.hp); SetFlag(Key(i,"energy"),s.energy);
        SetFlag(Key(i,"recover"),s.recoverAt); SetFlag(Key(i,"rest"),s.restAt);
        SetFlag(Key(i,"auto"),s.automatic);
        for(int k=0;k<4;++k)SetFlag(Key(i,"rank"+std::to_string(k)),s.ranks[k]);
        for(int k=0;k<3;++k)SetFlag(Key(i,"cd"+std::to_string(k)),s.readyAt[k]);
    }
    auto* pc=quest::CQuestManager::instance().GetPCForce(m_owner->GetPlayerID());
    if(pc && pc->IsLoaded())pc->Save();
    m_lastSave=Now();
}
bool CCombatPetSystem::Fighting() const {
    return get_dword_time()-m_owner->GetLastCombatTime()<10000 || (m_pet && get_dword_time()-m_pet->GetLastCombatTime()<10000);
}
bool CCombatPetSystem::PVEAllowed() const {
    return !wars::IsArena(m_owner) && !br::IsArena(m_owner) && !m_owner->IsDead() && Now()>=m_pvpUntil && !m_owner->GetArena() && !m_owner->GetWarMap();
}
bool CCombatPetSystem::ValidTarget(LPCHARACTER target) const {
    return target && !target->IsDead() && !target->IsStun() && target->GetHP()>0 && target->IsMonster() && !target->IsPet()
        && Near(m_owner,target,2200) && battle_is_attackable(m_owner,target);
}
void CCombatPetSystem::Engage(LPCHARACTER victim, bool playerAction) {
    if (!ValidTarget(victim) || !PVEAllowed()) return;
    m_target=victim->GetVID(); if(playerAction)m_lastInput=Now();
}
void CCombatPetSystem::EnterPVP() {
    m_pvpUntil=Now()+30; m_target=0; m_guardUntil=m_redirectUntil=m_frenzyUntil=m_shieldUntil=0; m_shield=0;
    m_bleedTicks=m_hotTicks=0; m_owner->RemoveAffect(AURA);
}
void CCombatPetSystem::Summon(int role) {
    if(role<0 || role>=5 || !Flag("unlocked"))return;
    if(!PVEAllowed() || Fighting() || m_owner->IsRiding() || m_owner->IsPolymorphed()) { m_owner->ChatPacket(CHAT_TYPE_INFO,"No puedes cambiar de compañero en combate, montado o transformado.");return; }
    if(Now()<Flag("swap_ready")){m_owner->ChatPacket(CHAT_TYPE_INFO,"Espera unos segundos para cambiar de compañero.");return;}
    auto& s=m_states[role]; Rest(s,role,Now(),false);
    if(s.recoverAt){m_owner->ChatPacket(CHAT_TYPE_INFO,"Este compañero sigue recuperándose.");return;}
    if(m_owner->GetPetSystem() && m_owner->GetPetSystem()->CountSummoned()){m_owner->ChatPacket(CHAT_TYPE_INFO,"Guarda primero tu mascota antigua.");return;}
    Unsummon();
    PIXEL_POSITION position{};
    if(!CombatPosition(m_owner->GetMapIndex(),m_owner->GetX()+100,m_owner->GetY()+100,position,500)){m_owner->ChatPacket(CHAT_TYPE_INFO,"Busca un espacio abierto para invocar.");return;}
    m_pet=CHARACTER_MANAGER::instance().SpawnMob(PROFILES[role].vnum,m_owner->GetMapIndex(),position.x,position.y,0,false,0,false);
    if(!m_pet){m_owner->ChatPacket(CHAT_TYPE_INFO,"No se pudo invocar aquí. Inténtalo en una zona abierta.");return;}
    m_active=role; m_pet->SetPet(); m_pet->SetCombatPetOwner(m_owner);m_pet->SetEmpire(m_owner->GetEmpire());
    m_pet->SetName((std::string(m_owner->GetName())+" - "+PROFILES[role].name).c_str());
    m_pet->SetLevel(s.level);m_pet->SetMaxHP(MaxHP(role,s.level));m_pet->SetHP(s.hp);
    m_pet->SetPoint(POINT_DEF_GRADE,PROFILES[role].defense+PROFILES[role].defenseGrowth*(s.level-1));
    if(!m_pet->Show(m_owner->GetMapIndex(),position.x,position.y,0)){Unsummon();return;}
    if(m_owner->GetDungeon())m_pet->SetDungeon(m_owner->GetDungeon());
    m_pet->UpdatePacket();
    SetFlag("swap_ready",Now()+15);SetFlag("mode",1);Save();SendSnapshot();
}
void CCombatPetSystem::Unsummon() {
    if(m_pet){
        m_pet->SetCombatPetOwner(nullptr); auto* doomed=m_pet;m_pet=nullptr;
        CHARACTER_MANAGER::instance().DestroyCharacter(doomed);
    }
    m_active=-1;m_target=0;m_bleedTicks=m_hotTicks=0;m_shield=0;
    m_guardUntil=m_redirectUntil=m_frenzyUntil=m_shieldUntil=m_corpseUntil=m_tauntUntil=0;
    if(m_owner && m_owner->GetDesc())m_owner->RemoveAffect(AURA);
}
void CCombatPetSystem::PetDestroyed(LPCHARACTER pet) {
    if(pet!=m_pet)return;
    // A map cleanup or administrator purge can remove the actor externally.
    m_pet=nullptr;Unsummon();Save();SendSnapshot();
}
void CCombatPetSystem::MoveToward(LPCHARACTER target,int distance) {
    if(!m_pet || !target || !Near(m_pet,target,4500))return;
    const int dx=target->GetX()-m_pet->GetX(),dy=target->GetY()-m_pet->GetY();
    const float len=std::max(1.0f,static_cast<float>(DISTANCE_APPROX(dx,dy)));
    if(len<=distance || m_pet->IsStateMove())return;
    const long x=target->GetX()-static_cast<long>(dx*distance/len),y=target->GetY()-static_cast<long>(dy*distance/len);
    if(!SECTREE_MANAGER::instance().IsMovablePosition(m_owner->GetMapIndex(),x,y))return;
    m_pet->SetNowWalking(false);m_pet->SetRotationToXY(x,y);
    if(m_pet->Goto(x,y))m_pet->SendMovePacket(FUNC_WAIT,0,0,0,0);
}
void CCombatPetSystem::Hit(LPCHARACTER target,int percent) {
    if(m_active<0 || !m_pet || !ValidTarget(target) || !Near(m_pet,target,300))return;
    // Segment checks prevent corner cutting attacks through terrain obstacles.
    for(int i=1;i<5;++i)if(!SECTREE_MANAGER::instance().IsMovablePosition(m_pet->GetMapIndex(),m_pet->GetX()+(target->GetX()-m_pet->GetX())*i/5,m_pet->GetY()+(target->GetY()-m_pet->GetY())*i/5))return;
    int damage=std::max(1,Attack(m_active,m_states[m_active].level)*percent/100-target->GetPoint(POINT_DEF_GRADE)/2);
    if(m_active==0 && number(1,100)<=Scale(5,15,m_states[0].ranks[0]))damage*=2;
    m_pet->SetRotationToXY(target->GetX(),target->GetY());
    m_pet->SendMovePacket(FUNC_ATTACK,0,m_pet->GetX(),m_pet->GetY(),0);
    m_participated=Now();m_owner->UpdateLastCombatTime();
    target->Damage(m_pet,damage,DAMAGE_TYPE_SPECIAL);
}
void CCombatPetSystem::Heal(LPCHARACTER target,int percent) {
    if(!target || target->IsDead() || !Near(m_owner,target,1200))return;
    int amount=std::max(1,target->GetMaxHP()*percent/100);
    if(m_active==3)amount=amount*(100+Scale(5,15,m_states[3].ranks[0]))/100;
    target->PointChange(POINT_HP,std::min(amount,target->GetMaxHP()-target->GetHP()));
    if(target==m_pet && m_active>=0)m_states[m_active].hp=m_pet->GetHP();
    target->EffectPacket(SE_HPUP_RED);m_participated=Now();
}
bool CCombatPetSystem::Skill(int slot,bool automatic) {
    if(m_active<0 || slot<1 || slot>3 || !m_pet || !PVEAllowed())return false;
    auto& s=m_states[m_active];const int rank=s.ranks[slot],k=slot-1,now=Now();
    if(!rank || s.recoverAt || now<s.readyAt[k] || s.energy<PROFILES[m_active].energy[k])return false;
    auto* target=CHARACTER_MANAGER::instance().Find(m_target);
    const bool enemy=ValidTarget(target) && Near(m_pet,target,slot==1 && m_active==0?300:1000);
    if((m_active==0 && !enemy) || (m_active==4 && !enemy) || (m_active==2 && !enemy && automatic))return false;
    if(m_active==1 && automatic && !Fighting())return false;
    LPCHARACTER healTarget=m_owner;
    if(m_active==3){
        if(m_pet->GetHP()*100/m_pet->GetMaxHP()<m_owner->GetHP()*100/m_owner->GetMaxHP() && m_owner->GetHP()*100/m_owner->GetMaxHP()>35)healTarget=m_pet;
        if(slot<3 && healTarget->GetHP()>=healTarget->GetMaxHP()*(automatic?70:100)/100)return false;
        if(slot==3 && !m_owner->IsAffectFlag(AFF_POISON) && !m_owner->FindAffect(SLOW) && !m_owner->FindAffect(AFFECT_SLOW))return false;
    }
    if(m_active==1 && slot==3 && m_owner->GetSP()>=m_owner->GetMaxSP()*(automatic?65:100)/100)return false;
    if(m_active==2 && slot==2 && automatic && m_pet->GetHP()>m_pet->GetMaxHP()*70/100)return false;
    s.energy-=PROFILES[m_active].energy[k];s.readyAt[k]=now+PROFILES[m_active].cooldown[k]-(m_active==3&&slot==3?2*(rank-1):0);m_participated=now;
    switch(m_active){
    case 0:
        if(slot==1)Hit(target,Scale(140,220,rank));
        if(slot==2){m_bleedTarget=target->GetVID();m_bleedTicks=3;m_bleedRank=rank;m_nextBleed=now+2;}
        if(slot==3){m_frenzyUntil=now+8;m_frenzyRank=rank;}
        break;
    case 1:
        if(slot==1)m_owner->AddAffect(AURA,POINT_ATT_SPEED,Scale(5,12,rank),0,8+Scale(1,3,s.ranks[0]),0,true);
        if(slot==2){m_shield=MaxHP(1,s.level)*Scale(15,25,rank)/100;m_shieldUntil=now+8+Scale(1,3,s.ranks[0]);}
        if(slot==3)m_owner->PointChange(POINT_SP,m_owner->GetMaxSP()*Scale(10,20,rank)/100);
        break;
    case 2:
        if(slot==1 && enemy){target->UpdateAggrPoint(m_pet,DAMAGE_TYPE_NORMAL,(20000+s.level*100)*rank);m_tauntTarget=target->GetVID();m_tauntUntil=now+Scale(3,5,rank);if(target->GetMobRank()<MOB_RANK_BOSS)target->SetVictim(m_pet);}
        if(slot==2){m_guardUntil=now+6;m_guardRank=rank;}
        if(slot==3){m_redirectUntil=now+6;m_redirectRank=rank;}
        break;
    case 3:
        if(slot==1)Heal(healTarget,Scale(8,15,rank));
        if(slot==2){m_hotTarget=healTarget->GetVID();m_hotTicks=3;m_hotRank=rank;m_nextHot=now+2;}
        if(slot==3){int count=rank>=3?2:1;if(m_owner->IsAffectFlag(AFF_POISON)){m_owner->RemovePoison();--count;}if(count>0){if(m_owner->FindAffect(SLOW))m_owner->RemoveAffect(SLOW);else m_owner->RemoveAffect(AFFECT_SLOW);}}
        break;
    case 4:{
        const bool boss=target->GetMobRank()>=MOB_RANK_BOSS;
        const int duration=(slot==1?Scale(3,5,rank):Scale(4,6,rank))+Scale(1,3,s.ranks[0]);
        if(slot==1 && !target->IsImmune(IMMUNE_SLOW))target->AddAffect(SLOW,POINT_MOV_SPEED,-std::max(1,Scale(20,35,rank)/(boss?4:1)),AFF_SLOW,std::max(1,duration/(boss?2:1)),0,true);
        if(slot==2){
            auto* old=target->FindAffect(EXPOSE);
            const int base=target->GetPoint(POINT_DEF_GRADE)-(old?old->lApplyValue:0);
            const int value=base*Scale(5,10,rank)/100;
            if(!old || -old->lApplyValue<=value)target->AddAffect(EXPOSE,POINT_DEF_GRADE,-value,0,duration,0,true);
        }
        if(slot==3){auto& effect=weaknesses[target->GetVID()];const int power=Scale(5,12,rank);if(now>=effect.until || power>=effect.percent)effect={power,now+duration};}
        break;}
    }
    Save();SendSnapshot();return true;
}
bool CCombatPetSystem::ReceiveDamage(LPCHARACTER attacker,int damage,bool transferred) {
    if(m_active<0 || !m_pet)return true;
    auto& s=m_states[m_active]; if(s.recoverAt)return true;
    if(attacker && attacker->IsPC())return false;
    if(!transferred && m_active==2){damage=damage*(100-Scale(5,15,s.ranks[0]))/100;if(Now()<m_guardUntil)damage=damage*(100-Scale(15,30,m_guardRank))/100;}
    damage=std::min(s.hp,std::max(0,damage));s.hp-=damage;s.restAt=Now()+10;
    m_pet->SetHP(s.hp);m_pet->UpdateLastCombatTime();m_owner->UpdateLastCombatTime();
    if(!s.hp){
        s.recoverAt=Now()+RECOVERY_SECONDS;m_corpseUntil=Now()+2;m_pet->SetPosition(POS_DEAD);
        if(attacker && attacker->GetVictim()==m_pet)attacker->SetVictim(nullptr);
        TPacketGCDead packet{};packet.header=GC::DEAD;packet.length=sizeof(packet);packet.vid=m_pet->GetVID();m_pet->PacketAround(&packet,sizeof(packet));
        m_owner->RemoveAffect(AURA);m_shield=0;m_redirectUntil=0;m_hotTicks=m_bleedTicks=0;
        m_owner->ChatPacket(CHAT_TYPE_INFO,"%s ha caído. Se recuperará en %d minutos.",PROFILES[m_active].name,RECOVERY_SECONDS/60);Save();
    }
    SendSnapshot();return s.hp==0;
}
int CCombatPetSystem::ProtectOwner(LPCHARACTER attacker,int damage) {
    if(attacker && attacker->IsPC()){EnterPVP();return damage;}
    if(!m_pet || m_active<0 || m_states[m_active].recoverAt || !PVEAllowed())return damage;
    if(Now()<m_shieldUntil && m_shield>0){const int absorbed=std::min(m_shield,damage);m_shield-=absorbed;damage-=absorbed;}
    if(m_active==2 && Now()<m_redirectUntil && Near(m_owner,m_pet,900)){
        const int transfer=damage*Scale(10,20,m_redirectRank)/100;damage-=transfer;ReceiveDamage(attacker,transfer,true);
    }
    return damage;
}
int CCombatPetSystem::FilterWeaken(LPCHARACTER attacker,int damage){
    if(!attacker)return damage;auto it=weaknesses.find(attacker->GetVID());
    if(it==weaknesses.end())return damage;
    if(Now()>=it->second.until){weaknesses.erase(it);return damage;}
    return damage*(100-it->second.percent)/100;
}
void CCombatPetSystem::AwardExp(int baseExp){
    if(!Load() || m_active<0 || !m_pet || m_states[m_active].recoverAt || Now()-m_participated>15 || Now()-m_lastInput>15 || baseExp<=0)return;
    const int old=m_states[m_active].level;
    if(AddExp(m_states[m_active],m_active,std::max(1,baseExp/4),m_owner->GetLevel())){
        m_pet->SetLevel(m_states[m_active].level);m_pet->SetMaxHP(MaxHP(m_active,m_states[m_active].level));m_pet->SetHP(m_states[m_active].hp);
        m_pet->SetPoint(POINT_DEF_GRADE,PROFILES[m_active].defense+PROFILES[m_active].defenseGrowth*(m_states[m_active].level-1));
        if(old!=m_states[m_active].level){m_pet->UpdatePacket();m_owner->ChatPacket(CHAT_TYPE_INFO,"%s ha subido al nivel %d.",PROFILES[m_active].name,m_states[m_active].level);}
        Save();SendSnapshot();
    }
}
void CCombatPetSystem::Upgrade(int role,int skill,int expected){
    if(role<0||role>=5||!Flag("unlocked")||Fighting())return;auto& s=m_states[role];
    if(!CanUpgrade(s,skill) || s.ranks[skill]!=expected){m_owner->ChatPacket(CHAT_TYPE_INFO,"Necesitas puntos, nivel suficiente y una habilidad sin completar.");return;}
    const int k=s.ranks[skill]-1,gold=UPGRADE_GOLD[k],essence=UPGRADE_ESSENCE[k];
    if(m_owner->GetGold()<gold||Flag("essence")<essence){m_owner->ChatPacket(CHAT_TYPE_INFO,"Faltan %d yang y %d esencias para esta mejora.",gold,essence);return;}
    m_owner->PointChange(POINT_GOLD,-gold);SetFlag("essence",Flag("essence")-essence);++s.ranks[skill];m_owner->Save();Save();SendSnapshot();
}
void CCombatPetSystem::Claim(){
    if(Flag("unlocked")){m_owner->ChatPacket(CHAT_TYPE_INFO,"Ya tienes los cinco compañeros.");return;}
    if(m_owner->GetLevel()<UNLOCK_LEVEL||Flag("boss_mask")!=31||!Flag("accepted")){m_owner->ChatPacket(CHAT_TYPE_INFO,"Completa las cinco pruebas a partir del nivel 40.");return;}
    SetFlag("unlocked",1);SetFlag("balms",10);SetFlag("essence",std::max(5,Flag("essence")));
    for(int i=0;i<5;++i){m_states[i]=State{};m_states[i].hp=MaxHP(i,1);m_states[i].restAt=Now();}
    Save();m_owner->ChatPacket(CHAT_TYPE_INFO,"Has conseguido a los cinco compañeros. Cada uno empieza en nivel 1.");SendSnapshot();
}
void CCombatPetSystem::SendSnapshot(bool open){
    if(!Load()||!m_owner->GetDesc())return;
    if(open)m_owner->ChatPacket(CHAT_TYPE_COMMAND,"CombatPetOpen");
    m_owner->ChatPacket(CHAT_TYPE_COMMAND,"CombatPetState %d %d %d %d %d %d %d %d %d",Flag("unlocked"),Flag("accepted"),Flag("boss_mask"),m_active,Flag("balms"),Flag("essence"),Now(),Flag("heal_ready"),Flag("swap_ready"));
    for(int i=0;i<5;++i){const auto&s=m_states[i];m_owner->ChatPacket(CHAT_TYPE_COMMAND,
        "CombatPetRow %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d",
        i,s.level,s.exp,NextExp(s.level),s.hp,MaxHP(i,s.level),s.energy,s.recoverAt,Points(s),s.ranks[0],s.ranks[1],s.ranks[2],s.ranks[3],s.readyAt[0],s.readyAt[1],s.readyAt[2],s.automatic);}
    if(m_owner->GetGMLevel()>=GM_IMPLEMENTOR && strncmp(m_owner->GetName(),"QAPet",5)==0){
        auto*target=CHARACTER_MANAGER::instance().Find(m_target);
        int weak=0;auto it=target?weaknesses.find(target->GetVID()):weaknesses.end();if(it!=weaknesses.end()&&Now()<it->second.until)weak=it->second.percent;
        m_owner->ChatPacket(CHAT_TYPE_COMMAND,"CombatPetQA %d %d %d %d %d %d %d %d %d %d %d %d %d %d",
            target?target->GetHP():0,m_owner->GetHP(),m_owner->GetGold(),m_owner->GetExp(),m_shield,
            std::max(0,m_guardUntil-Now()),std::max(0,m_redirectUntil-Now()),target?target->GetPoint(POINT_DEF_GRADE):0,
            target&&m_pet&&target->GetVictim()==m_pet?1:0,weak,m_pet?m_pet->GetHP():0,
            target?target->GetPoint(POINT_MOV_SPEED):0,m_owner->GetSP(),m_owner->GetPoint(POINT_ATT_SPEED));
    }
    m_lastSend=Now();
}
void CCombatPetSystem::Tick(){
    if(!Load())return;
    if(m_pet && (wars::IsArena(m_owner)||br::IsArena(m_owner)||m_owner->IsDead()||m_pet->GetMapIndex()!=m_owner->GetMapIndex()||m_owner->IsRiding())){Unsummon();Save();SendSnapshot();}
    if(m_corpseUntil && Now()>=m_corpseUntil){Unsummon();Save();SendSnapshot();}
    if(Flag("trial_pending") && !m_owner->IsDead())ResumeTrial();
    if(m_owner->GetMapIndex()==Flag("trial_map") && !m_owner->IsDead())NextTrial();
    if(m_pet && m_active>=0 && !m_states[m_active].recoverAt){
        auto* target=CHARACTER_MANAGER::instance().Find(m_target);
        const bool attacking=Flag("mode")==1 && Now()-m_lastInput<=15 && PVEAllowed() && ValidTarget(target);
        if(attacking){MoveToward(target,160);if(static_cast<std::int32_t>(get_dword_time()-m_nextAttack)>=0){Hit(target,100);const int speed=Now()<m_frenzyUntil?Scale(15,30,m_frenzyRank):0;m_nextAttack=get_dword_time()+100000/(100+speed);}}
        else{
            m_target=0;
            if(!Near(m_owner,m_pet,4500) && !Fighting())m_pet->Show(m_owner->GetMapIndex(),m_owner->GetX()+100,m_owner->GetY()+100,m_owner->GetZ());
            else MoveToward(m_owner,180);
        }
        if(PVEAllowed())for(int slot=1;slot<=3;++slot)if(m_states[m_active].automatic&(1<<slot))Skill(slot,true);
    }
    if(m_lastSecond==Now())return;m_lastSecond=Now();
    if(m_active>=0 && m_pet && !m_states[m_active].recoverAt){
        auto&s=m_states[m_active];s.energy=std::min(100,s.energy+(Fighting()?2:5));
        if(Now()<m_tauntUntil)if(auto*t=CHARACTER_MANAGER::instance().Find(m_tauntTarget))if(ValidTarget(t)&&Near(m_pet,t,1000)&&t->GetMobRank()<MOB_RANK_BOSS)t->SetVictim(m_pet);
        if(m_bleedTicks && Now()>=m_nextBleed){auto*t=CHARACTER_MANAGER::instance().Find(m_bleedTarget);if(ValidTarget(t)&&Near(m_pet,t,1200)){int dmg=std::max(1,Attack(m_active,s.level)*Scale(30,60,m_bleedRank)/100);t->Damage(m_pet,dmg,DAMAGE_TYPE_SPECIAL);m_participated=Now();}--m_bleedTicks;m_nextBleed=Now()+2;}
        if(m_hotTicks && Now()>=m_nextHot){auto*t=CHARACTER_MANAGER::instance().Find(m_hotTarget);Heal(t,Scale(3,5,m_hotRank));--m_hotTicks;m_nextHot=Now()+2;}
    }
    if(Flag("unlocked"))for(int i=0;i<5;++i)Rest(m_states[i],i,Now(),Fighting());
    if(m_pet && m_active>=0 && !m_states[m_active].recoverAt)m_pet->SetHP(m_states[m_active].hp);
    if(Now()-m_lastSave>=5)Save();
    if((m_uiOpen||m_active>=0)&&Now()!=m_lastSend)SendSnapshot();
    for(auto it=weaknesses.begin();it!=weaknesses.end();)if(Now()>=it->second.until)it=weaknesses.erase(it);else++it;
}

bool CCombatPetSystem::CanAttack(LPCHARACTER attacker,LPCHARACTER victim){
    if(victim->GetCombatPetOwner())return attacker->IsMonster()&&!attacker->IsPet()&&!victim->GetCombatPetOwner()->IsDead();
    if(attacker->GetCombatPetOwner())return victim->IsMonster()&&!victim->IsPet()&&battle_is_attackable(attacker->GetCombatPetOwner(),victim);
    const DWORD leader=victim->GetCombatTrialOwner();
    if(leader){auto* pc=attacker->GetCombatPetOwner()?attacker->GetCombatPetOwner():attacker;auto*owner=CHARACTER_MANAGER::instance().FindByPID(leader);
        return pc->IsPC()&&owner&&(pc==owner||(owner->GetParty()&&owner->GetParty()==pc->GetParty()));}
    return true;
}
void CCombatPetSystem::OnKill(LPCHARACTER victim){
    if(!Load())return;
    if(Flag("accepted")&&m_owner->GetLevel()>=40){for(int i=0;i<5;++i)if((i<4 || (Flag("boss_mask")&15)==15) && (victim->GetRaceNum()==TRIAL_VNUMS[i] || victim->GetRaceNum()==static_cast<DWORD>(TRIAL_VNUMS[i]-36000)))SetFlag("boss_mask",Flag("boss_mask")|(1<<i));}
    if(Flag("unlocked")&&(victim->GetMobRank()>=MOB_RANK_BOSS||victim->GetCombatTrialOwner()))SetFlag("essence",Flag("essence")+1);
    Save();SendSnapshot();
}
void CCombatPetSystem::MonsterDefeated(LPCHARACTER victim,LPCHARACTER creditedOwner){
    weaknesses.erase(victim->GetVID());
    if(!creditedOwner||!creditedOwner->IsPC())return;
    const auto award=[victim](LPCHARACTER pc){if(Near(pc,victim,2500)&&!pc->IsDead()&&get_dword_time()-pc->GetLastCombatTime()<=15000)if(auto*sys=pc->GetCombatPetSystem())sys->OnKill(victim);};
    if(creditedOwner->GetParty())creditedOwner->GetParty()->ForEachOnlineMember(award);else award(creditedOwner);
    if(victim->GetCombatTrialOwner())if(auto*leader=CHARACTER_MANAGER::instance().FindByPID(victim->GetCombatTrialOwner()))if(auto*sys=leader->GetCombatPetSystem())sys->TrialWon(victim);
}

void CCombatPetSystem::StartTrial(){
    if(Flag("trial_pending"))return;
    if(m_owner->GetLevel()<40||!Flag("accepted")){m_owner->ChatPacket(CHAT_TYPE_INFO,"Acepta primero la misión al nivel 40.");return;}
    if(Fighting()||m_owner->IsDead()||m_owner->GetMapIndex()>=10000){m_owner->ChatPacket(CHAT_TYPE_INFO,"Sal del combate o instancia antes de entrar.");return;}
    if(m_owner->GetParty()&&m_owner->GetParty()->GetLeaderPID()!=m_owner->GetPlayerID()){m_owner->ChatPacket(CHAT_TYPE_INFO,"El líder del grupo inicia las pruebas.");return;}
    if(Flag("unlocked")&&Now()<Flag("trial_ready")){m_owner->ChatPacket(CHAT_TYPE_INFO,"Las pruebas de entrenamiento tienen 15 minutos de espera entre recorridos.");return;}
    const DWORD leader=m_owner->GetPlayerID();
    const auto enter=[leader,this](LPCHARACTER pc){
        if(!Near(pc,m_owner,2500)||pc->GetLevel()<40||pc->IsDead())return;
        auto*sys=pc->GetCombatPetSystem();if(!sys||!sys->Load()||!sys->Flag("accepted")||sys->Fighting())return;
        sys->SetFlag("exit_map",pc->GetMapIndex());sys->SetFlag("exit_x",pc->GetX());sys->SetFlag("exit_y",pc->GetY());
        sys->SetFlag("trial_leader",leader);sys->SetFlag("trial_pending",1);sys->SetFlag("trial_map",0);
        sys->SetFlag("run_mask",sys->Flag("qa_room")?31:(sys->Flag("unlocked")?0:sys->Flag("boss_mask")));
        sys->SetFlag("qa_room",0);
        sys->Unsummon();sys->Save();pc->WarpSet(858300,13500,TRIAL_MAP);
    };
    if(m_owner->GetParty())m_owner->GetParty()->ForEachOnlineMember(enter);else enter(m_owner);
}
void CCombatPetSystem::ResumeTrial(){
    if(m_owner->GetMapIndex()!=TRIAL_MAP)return;
    const DWORD leaderPID=Flag("trial_leader");long map=0;
    if(leaderPID==m_owner->GetPlayerID()){
        auto*d=CDungeonManager::instance().Create(TRIAL_MAP);if(!d){SetFlag("trial_pending",0);m_owner->ChatPacket(CHAT_TYPE_INFO,"No se pudo abrir la instancia de prueba.");Save();return;}
        d->SetFlag("combat_pet_owner",m_owner->GetPlayerID());map=d->GetMapIndex();
    }else{
        auto*leader=CHARACTER_MANAGER::instance().FindByPID(leaderPID);if(!leader)return;
        auto*sys=leader->GetCombatPetSystem();if(!sys||!sys->Load()||sys->Flag("trial_pending"))return;map=sys->Flag("trial_map");
        auto*d=CDungeonManager::instance().FindByMapIndex(map);if(map<10000||!d||d->GetFlag("combat_pet_owner")!=static_cast<int>(leaderPID))return;
    }
    PIXEL_POSITION spawn{};
    if(!CombatPosition(TRIAL_MAP,857600,12800,spawn)){m_owner->ChatPacket(CHAT_TYPE_INFO,"No se encontró una zona válida para la prueba.");return;}
    SetFlag("trial_map",map);SetFlag("trial_pending",0);Save();m_owner->WarpSet(spawn.x,spawn.y,map);
}
void CCombatPetSystem::NextTrial(){
    if(Flag("trial_leader")!=static_cast<int>(m_owner->GetPlayerID())||m_owner->GetMapIndex()<10000)return;
    auto*d=CDungeonManager::instance().FindByMapIndex(m_owner->GetMapIndex());
    if(!d||d->GetFlag("combat_pet_owner")!=static_cast<int>(m_owner->GetPlayerID())){ReturnFromTrial();return;}
    if(m_trialBoss && CHARACTER_MANAGER::instance().Find(m_trialBoss))return;
    if(Now()<m_trialSpawnAt)return;
    int index=0;while(index<5&&(Flag("run_mask")&(1<<index)))++index;
    if(index==5)return;
    PIXEL_POSITION position{};
    if(!CombatPosition(m_owner->GetMapIndex(),m_owner->GetX()+350,m_owner->GetY(),position,1500)){m_trialSpawnAt=Now()+5;return;}
    auto*boss=CHARACTER_MANAGER::instance().SpawnMob(TRIAL_VNUMS[index],m_owner->GetMapIndex(),position.x,position.y,0,false,180,true);
    if(!boss){m_trialSpawnAt=Now()+5;return;}
    boss->SetCombatTrialOwner(m_owner->GetPlayerID());boss->SetDungeon(d);m_trialBoss=boss->GetVID();
    m_owner->ChatPacket(CHAT_TYPE_INFO,"Prueba %d/5: derrota a %s.",index+1,boss->GetName());
}
void CCombatPetSystem::TrialWon(LPCHARACTER victim){
    if(victim->GetVID()!=m_trialBoss)return;
    int index=-1;for(int i=0;i<5;++i)if(victim->GetRaceNum()==TRIAL_VNUMS[i])index=i;
    if(index<0)return;SetFlag("run_mask",Flag("run_mask")|(1<<index));m_trialBoss=0;m_trialSpawnAt=Now()+5;
    if(Flag("run_mask")==31){SetFlag("trial_ready",Now()+900);m_owner->ChatPacket(CHAT_TYPE_INFO,"Pruebas completadas. Regresa y reclama tus cinco compañeros en el panel.");}
    Save();SendSnapshot();
}
void CCombatPetSystem::ReturnFromTrial(){
	if(m_owner->GetMapIndex()!=Flag("trial_map") && m_owner->GetMapIndex()!=TRIAL_MAP)return;
    if(Fighting()){m_owner->ChatPacket(CHAT_TYPE_INFO,"Espera 10 segundos fuera de combate para regresar.");return;}
    if(!Flag("exit_map"))return;
    const int map=Flag("exit_map"),x=Flag("exit_x"),y=Flag("exit_y");SetFlag("trial_pending",0);SetFlag("trial_map",0);Save();m_owner->WarpSet(x,y,map);
}
void CCombatPetSystem::QA(const std::string& action,int value){
    if(m_owner->GetGMLevel()<GM_IMPLEMENTOR||strncmp(m_owner->GetName(),"QAPet",5)!=0)return;
    if(action=="room"){SetFlag("trial_ready",0);SetFlag("qa_room",1);StartTrial();return;}
    if(action=="unlock"){SetFlag("accepted",1);SetFlag("boss_mask",31);Claim();}
    if(action=="level"&&m_active>=0){auto&s=m_states[m_active];s.level=std::clamp(value,1,80);s.exp=0;Unlock(s);s.hp=MaxHP(m_active,s.level);m_pet->SetLevel(s.level);m_pet->SetMaxHP(s.hp);m_pet->SetHP(s.hp);}
    if(action=="hurt"&&m_active>=0)ReceiveDamage(nullptr,std::max(1,value),true);
    if(action=="ready"){SetFlag("swap_ready",0);SetFlag("heal_ready",0);for(auto&s:m_states){s.readyAt.fill(0);if(s.recoverAt){s.recoverAt=Now()-1;Rest(s,static_cast<int>(&s-m_states.data()),Now(),false);}}}
    if(action=="strike")if(auto*b=CHARACTER_MANAGER::instance().Find(m_trialBoss?m_trialBoss:m_target))b->Damage(m_owner,std::max(1,value),DAMAGE_TYPE_SPECIAL);
    if(action=="enemy" && m_owner->GetMapIndex()>=10000){
        if(auto*old=CHARACTER_MANAGER::instance().Find(m_target))if(old->GetCombatTrialOwner()==m_owner->GetPlayerID() && old->GetVID()!=m_trialBoss)CHARACTER_MANAGER::instance().DestroyCharacter(old);
        PIXEL_POSITION p{};if(!CombatPosition(m_owner->GetMapIndex(),m_owner->GetX()+180,m_owner->GetY(),p,500))return;
        auto*enemy=CHARACTER_MANAGER::instance().SpawnMob(591,m_owner->GetMapIndex(),p.x,p.y,0,false,180,true);
        if(enemy){enemy->SetCombatTrialOwner(m_owner->GetPlayerID());enemy->SetLevel(m_owner->GetLevel());enemy->SetAttMul(0.01f);enemy->SetPoint(POINT_DEF_GRADE,0);enemy->SetMaxHP(std::max(100,value));enemy->SetHP(enemy->GetMaxHP());enemy->SetExp(1000);m_owner->SetTarget(enemy);Engage(enemy);}
    }
    if(action=="clear"){
        if(auto*old=CHARACTER_MANAGER::instance().Find(m_target))if(old->GetCombatTrialOwner()==m_owner->GetPlayerID() && old->GetVID()!=m_trialBoss){weaknesses.erase(old->GetVID());CHARACTER_MANAGER::instance().DestroyCharacter(old);}
        m_target=0;m_owner->SetTarget(nullptr);
    }
    if(action=="ownerhurt"){
        auto*enemy=CHARACTER_MANAGER::instance().Find(m_target);
        if(enemy)m_owner->Damage(enemy,std::max(1,value),DAMAGE_TYPE_SPECIAL);
    }
    if(action=="hit"&&m_active>=0)ReceiveDamage(nullptr,std::max(1,value),false);
    if(action=="drainsp")m_owner->PointChange(POINT_SP,-m_owner->GetMaxSP()/2);
    if(action=="poison")m_owner->AddAffect(AFFECT_POISON,POINT_NONE,0,AFF_POISON,15,0,true);
    if(action=="def")if(auto*enemy=CHARACTER_MANAGER::instance().Find(m_target))enemy->SetPoint(POINT_DEF_GRADE,std::clamp(value,0,5000));
    if(action=="resources"){SetFlag("essence",1000);SetFlag("balms",100);m_owner->PointChange(POINT_GOLD,std::max(0,value));}
    Save();SendSnapshot();
}
void CCombatPetSystem::Command(const char* argument){
    if(!Load()){m_owner->ChatPacket(CHAT_TYPE_INFO,"Cargando tus compañeros. Inténtalo en un momento.");return;}
    std::istringstream input(argument?argument:"");std::string command;input>>command;
    int a=-1,b=-1,c=-1;std::string qa;
    if(command=="qa"){input>>qa>>a;QA(qa,a);return;}
    input>>a>>b>>c;
    if(command.empty()||command=="open"){m_uiOpen=true;SendSnapshot(true);return;}
    if(command=="sync"){m_uiOpen=true;SendSnapshot();return;}
    if(command=="close"){m_uiOpen=false;return;}
	if(!m_owner->CanHandleItem()) { m_owner->ChatPacket(CHAT_TYPE_INFO,"Cierra el comercio o ventana de objetos antes de continuar.");return; }
    if(command=="accept"){if(m_owner->GetLevel()>=40)SetFlag("accepted",1);else m_owner->ChatPacket(CHAT_TYPE_INFO,"Los compañeros se desbloquean al nivel 40.");}
    else if(command=="trial"){StartTrial();return;}
    else if(command=="return"){ReturnFromTrial();return;}
    else if(command=="claim")Claim();
    else if(command=="summon"){Summon(a);return;}
    else if(command=="hide"){if(!Fighting()){Unsummon();SetFlag("swap_ready",Now()+15);}else m_owner->ChatPacket(CHAT_TYPE_INFO,"No puedes guardar al compañero durante el combate.");}
    else if(command=="mode"){SetFlag("mode",a==1?1:0);m_target=0;}
    else if(command=="attack"){Engage(m_owner->GetTarget());SetFlag("mode",1);}
    else if(command=="skill"){m_lastInput=Now();if(!Skill(a,false))m_owner->ChatPacket(CHAT_TYPE_INFO,"Habilidad no disponible: revisa nivel, energía, objetivo y reutilización.");}
    else if(command=="auto" && a>=1&&a<=3&&m_active>=0)m_states[m_active].automatic^=1<<a;
    else if(command=="upgrade"){Upgrade(a,b,c);return;}
    else if(command=="heal"){
        if(m_active>=0 && m_pet && !m_states[m_active].recoverAt && Now()>=Flag("heal_ready") && Flag("balms")>0 && m_pet->GetHP()<m_pet->GetMaxHP()){
            m_states[m_active].hp=std::min(MaxHP(m_active,m_states[m_active].level),m_states[m_active].hp+MaxHP(m_active,m_states[m_active].level)*30/100);
            m_pet->SetHP(m_states[m_active].hp);SetFlag("balms",Flag("balms")-1);SetFlag("heal_ready",Now()+30);m_pet->EffectPacket(SE_HPUP_RED);
        }else m_owner->ChatPacket(CHAT_TYPE_INFO,"El bálsamo requiere un compañero activo herido, una carga y 30 segundos de espera.");
    }else if(command=="buy"&&!Fighting()&&m_owner->GetGold()>=1000&&Flag("unlocked")){m_owner->PointChange(POINT_GOLD,-1000);SetFlag("balms",Flag("balms")+1);m_owner->Save();}
    Save();SendSnapshot();
}
