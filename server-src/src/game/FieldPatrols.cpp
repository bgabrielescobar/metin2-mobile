#include "stdafx.h"
#include "FieldPatrols.h"
#include "char.h"
#include "item_manager.h"
#include "char_manager.h"
#include "config.h"
#include "sectree_manager.h"
#include "sectree.h"
#include "utils.h"
#include "motion.h"
#include "packet_structs.h"
#include "affect.h"
#include "equipment_progression.h"
#include "ProgressionSystem.h"
#include "HeritageSystem.h"
#include <array>
#include <fstream>
#include <unordered_map>
#include <vector>

namespace patrols {
namespace {
constexpr int CORPSE_SECONDS=5,WAYPOINT_TIMEOUT=45,STRAY_CM=9000,STRAY_SECONDS=20,REGEN_AFTER_SECONDS=8;
struct Bot {DWORD vid=0;int job=0,respawnAt=0;DWORD attackAt=0,moveAt=0;int skillReady[3]={0,0,0};};
struct Patrol {
    int route=0,wp=0,dir=1,wpSince=0,farAt=0,idleSince=0,strayAt=0;long map=0;bool active=false;DWORD target=0;
    std::array<Bot,BOTS_PER_PATROL> bots;
};
std::vector<Patrol> list;
std::unordered_map<DWORD,std::pair<int,int>> owner;   // vid -> (patrol, bot)
bool ready=false;DWORD lastTick=0;
const std::vector<LPCHARACTER> nobody;
int Now() {return static_cast<int>(get_global_time());}
LPCHARACTER Find(DWORD vid) {return vid?CHARACTER_MANAGER::instance().Find(vid):nullptr;}
int Dist(LPCHARACTER ch,long x,long y) {return DISTANCE_APPROX(ch->GetX()-x,ch->GetY()-y);}
bool Safe(LPCHARACTER ch) {auto* tree=ch->GetSectree();return tree && tree->IsAttr(ch->GetX(),ch->GetY(),ATTR_BANPK);}
bool Eligible(LPCHARACTER ch,long map) {return ch && ch->IsPC() && !ch->IsWarBot() && ch->GetMapIndex()==map && !ch->IsDead() && !ch->IsObserverMode() && !Safe(ch);}
bool Position(long map,long x,long y,PIXEL_POSITION& p,int radius) {
    for(int r=0;r<=radius;r+=100) for(int dx=-r;dx<=r;dx+=100) for(int dy=-r;dy<=r;dy+=100) {
        if(r && abs(dx)!=r && abs(dy)!=r)continue;
        auto* tree=SECTREE_MANAGER::instance().Get(map,x+dx,y+dy);
        if(tree && !(tree->GetAttribute(x+dx,y+dy)&(ATTR_BLOCK|ATTR_OBJECT|ATTR_BANPK))) {p.x=x+dx;p.y=y+dy;p.z=0;return true;}
    }return false;
}
bool ClearLine(LPCHARACTER a,LPCHARACTER b) {
    for(int i=1;i<8;++i)if(!SECTREE_MANAGER::instance().IsMovablePosition(a->GetMapIndex(),a->GetX()+(b->GetX()-a->GetX())*i/8,a->GetY()+(b->GetY()-a->GetY())*i/8))return false;
    return true;
}
void MoveTo(LPCHARACTER actor,long map,long x,long y,bool walk,bool retarget=false) {
    if(actor->IsStateMove() && !retarget)return;PIXEL_POSITION p{};if(!Position(map,x,y,p,400))return;
    actor->SetNowWalking(walk);actor->SetRotationToXY(p.x,p.y);if(actor->Goto(p.x,p.y))actor->SendMovePacket(FUNC_WAIT,0,0,0,0);
}
int MaxHP(const Route& r,int job) {return std::max(100,static_cast<int>(static_cast<long long>(r.hp)*HP_PERCENT/100*JOB_HP_PERCENT[job]/100));}
int BaseDamage(const Route& r,int job) {
    const auto* weapon=ITEM_MANAGER::instance().GetTable(r.weapon[job]);
    const int attack=std::max(r.att,weapon?(weapon->alValues[3]+weapon->alValues[4])/2+weapon->alValues[5]:0);
    return std::max(5,static_cast<int>(static_cast<long long>(attack)*DAMAGE_PERCENT/100*JOB_DAMAGE_PERCENT[job]/100));
}
int ArmorDefense(const Route& r,int job) {
    const auto* armor=ITEM_MANAGER::instance().GetTable(r.armor[job]);
    return r.def+(armor?armor->alValues[1]+2*armor->alValues[5]:0);
}
BYTE EmpireOf(long map) {return (map==1||map==3)?2:(map==21||map==23)?3:1;}   // only cosmetic: the killer flag is what makes them attackable

void Remove(Bot& b) {
    if(auto* actor=Find(b.vid))M2_DESTROY_CHARACTER(actor);
    owner.erase(b.vid);b.vid=0;
}
bool Spawn(int pi,int slot) {
    Patrol& p=list[pi];Bot& b=p.bots[slot];const Route& r=ROUTES[p.route];PIXEL_POSITION pos{};
    if(!Position(p.map,r.x[p.wp]+(slot%2)*150,r.y[p.wp]+(slot/2)*150,pos,600))return false;
    auto* actor=CHARACTER_MANAGER::instance().SpawnMob(20084,p.map,pos.x,pos.y,0,false,0,false);if(!actor)return false;
    const int hp=MaxHP(r,b.job);static const char* jobs[4]={"Guerrero","Ninja","Sura","Chaman"};
    actor->ConfigureWarBot(b.job);actor->SetPKMode(PK_MODE_FREE);actor->SetEmpire(EmpireOf(p.map));
    actor->SetName((std::string(jobs[b.job])+" Renegado Nv"+std::to_string(r.level+LEVEL_BONUS)).c_str());
    actor->SetLevel(r.level+LEVEL_BONUS);actor->SetMaxHP(hp);actor->SetHP(hp);
    actor->SetPoint(POINT_DEF_GRADE,ArmorDefense(r,b.job));actor->SetPoint(POINT_MAGIC_DEF_GRADE,ArmorDefense(r,b.job)/2);actor->SetPoint(POINT_MOV_SPEED,115);actor->SetPoint(POINT_ATT_SPEED,100);
    actor->SetPart(PART_MAIN,r.armor[b.job]);actor->SetPart(PART_WEAPON,r.weapon[b.job]);
    if(!actor->Show(p.map,pos.x,pos.y,0)) {M2_DESTROY_CHARACTER(actor);return false;}
    b.vid=actor->GetVID();b.respawnAt=0;b.attackAt=b.moveAt=0;b.skillReady[0]=b.skillReady[1]=b.skillReady[2]=0;owner[b.vid]={pi,slot};
    actor->StartStateMachine();actor->SetKillerMode(true);return true;
}
void Activate(int pi) {
    sys_log(0,"PATRULLA aparece ruta=%d mapa=%ld nivel=%d",list[pi].route,list[pi].map,ROUTES[list[pi].route].level);
    Patrol& p=list[pi];p.active=true;p.wp=0;p.dir=1;p.target=0;p.idleSince=0;p.farAt=0;p.strayAt=0;p.wpSince=Now();
    for(int s=0;s<BOTS_PER_PATROL;++s) {p.bots[s].job=s%4;if(!Spawn(pi,s))p.bots[s].respawnAt=Now()+RESPAWN_SECONDS;}
}
void Deactivate(int pi) {
    sys_log(0,"PATRULLA desaparece ruta=%d mapa=%ld",list[pi].route,list[pi].map);
    Patrol& p=list[pi];for(auto& b:p.bots) {Remove(b);b.respawnAt=0;}
    p.active=false;p.target=0;
}
void Reward(const Route& r,LPCHARACTER killer) {
    if(!killer || !killer->IsPC() || killer->IsWarBot())return;
    int exp=static_cast<int>(std::min<long long>(1000000000,static_cast<long long>(r.exp)*EXP_PERCENT/100));
    exp=equipment_progression::IncreaseReward(exp,progression::Percent(killer,progression::EXP));
    exp=std::min(static_cast<int>(killer->GetNextExp()/10),exp);
    int gold=static_cast<int>(std::min<long long>(1000000000,static_cast<long long>(r.gold)*GOLD_PERCENT/100));
    gold=equipment_progression::IncreaseReward(gold,progression::Percent(killer,progression::YANG));
    if(exp>0)killer->PointChange(POINT_EXP,exp,true);
    if(gold>0)killer->PointChange(POINT_GOLD,gold);
    heritage::Gain(killer,SOUL_XP);
    killer->ChatPacket(CHAT_TYPE_INFO,"Has derrotado a un renegado: +%d EXP, +%d Yang.",exp,gold);
}
void Defeat(Patrol& p,Bot& b,LPCHARACTER killer) {
    b.respawnAt=Now()+RESPAWN_SECONDS;
    if(auto* actor=Find(b.vid)) {actor->SetHP(0);actor->SetPosition(POS_DEAD);actor->Motion(MOTION_DEAD);actor->BroadcastTargetPacket();}
    Reward(ROUTES[p.route],killer);
}

void Think(int pi,const std::vector<LPCHARACTER>& players,int now) {
    Patrol& p=list[pi];const Route& r=ROUTES[p.route];
    LPCHARACTER alive[BOTS_PER_PATROL]={};int count=0;
    for(int s=0;s<BOTS_PER_PATROL;++s) {
        Bot& b=p.bots[s];auto* actor=Find(b.vid);
        if(b.respawnAt) {
            if(actor && now>=b.respawnAt-RESPAWN_SECONDS+CORPSE_SECONDS) {Remove(b);actor=nullptr;}
            if(now<b.respawnAt)continue;
            b.respawnAt=0;if(!Spawn(pi,s)) {b.respawnAt=now+RESPAWN_SECONDS;continue;}
            sys_log(0,"PATRULLA reaparece ruta=%d bot=%d",p.route,s);
            actor=Find(b.vid);
        }
        else if(!actor) {owner.erase(b.vid);b.vid=0;b.respawnAt=now+RESPAWN_SECONDS;continue;}
        if(actor)alive[count++]=actor;
    }
    if(!count)return;
    auto nearest=[&](LPCHARACTER pc) {int d=INT_MAX;for(int i=0;i<count;++i)d=std::min(d,Dist(alive[i],pc->GetX(),pc->GetY()));return d;};
    LPCHARACTER target=Find(p.target);
    if(target && (!Eligible(target,p.map) || nearest(target)>CHASE_CM)) {target=nullptr;p.target=0;p.idleSince=now;}
    if(!target) {
        int best=AGGRO_CM+1;
        for(auto* pc:players)if(Eligible(pc,p.map) && pc->GetLevel()>=NEWBIE_SHIELD_LEVEL) {
            int d=nearest(pc);bool visible=false;
            if(d<best)for(int k=0;k<count;++k)if(Dist(alive[k],pc->GetX(),pc->GetY())<=AGGRO_CM && ClearLine(alive[k],pc)){visible=true;break;}
            if(visible){best=d;target=pc;}
        }
        if(target)p.target=target->GetVID();
    }
    const int rank=std::clamp(1+(r.level+LEVEL_BONUS)/6,1,20);
    const DWORD tick=get_dword_time();
    for(int i=0;i<count;++i) {
        LPCHARACTER actor=alive[i];Bot* b=nullptr;
        for(auto& candidate:p.bots)if(candidate.vid==actor->GetVID())b=&candidate;if(!b)continue;
        // The shaman patches up wounded patrol mates, whatever the situation.
        if(b->job==3 && now>=b->skillReady[1]) {
            for(int k=0;k<count;++k)if(alive[k]->GetHP()*100LL<alive[k]->GetMaxHP()*70LL && Dist(actor,alive[k]->GetX(),alive[k]->GetY())<1500) {
                alive[k]->PointChange(POINT_HP,alive[k]->GetMaxHP()*(8+rank)/100);alive[k]->EffectPacket(SE_HPUP_RED);
                actor->SendMovePacket(FUNC_SKILL+2,0,actor->GetX(),actor->GetY(),0);b->skillReady[1]=now+12;break;
            }
        }
        if(target) {
            const int d=Dist(actor,target->GetX(),target->GetY());
            if(d>=(b->job==3?750:250)) {
                if(static_cast<int32_t>(tick-b->moveAt)>=0) {
                    MoveTo(actor,p.map,target->GetX()-100,target->GetY()-100,false,true);b->moveAt=tick+750;
                }
                continue;
            }
            if(!ClearLine(actor,target)) {MoveTo(actor,p.map,target->GetX(),target->GetY(),false);continue;}
            actor->SetRotationToXY(target->GetX(),target->GetY());
            if(actor->GetHP()*100LL<actor->GetMaxHP()*25LL && now>=b->skillReady[2]) {actor->PointChange(POINT_HP,actor->GetMaxHP()*(5+rank)/100);actor->EffectPacket(SE_HPUP_RED);b->skillReady[2]=now+25;}
            if(static_cast<int32_t>(tick-b->attackAt)<0)continue;
            b->attackAt=tick+1000;int percent=100;
            if(now>=b->skillReady[0]) {percent=140+rank*8;b->skillReady[0]=now+8;actor->SendMovePacket(FUNC_SKILL+1,0,actor->GetX(),actor->GetY(),0);}
            else actor->SendMovePacket(FUNC_ATTACK,0,actor->GetX(),actor->GetY(),0);
            if(b->job==2 && now>=b->skillReady[1]) {target->AddAffect(45101,POINT_MOV_SPEED,-std::min(35,10+rank),AFF_SLOW,3,0,true);b->skillReady[1]=now+15;}
            if(b->job==0 && now>=b->skillReady[1]) {actor->AddAffect(45102,POINT_DEF_GRADE,r.def/2+rank*2,0,5,0,true);b->skillReady[1]=now+20;}
            if(b->job==1 && now>=b->skillReady[1]) {percent+=30+rank*5;b->skillReady[1]=now+12;}
            int damage=BaseDamage(r,b->job)*percent/100*number(85,115)/100;
            damage=std::max(std::max(1,damage/5),damage-target->GetPoint(POINT_DEF_GRADE)/2);
            target->Damage(actor,damage,DAMAGE_TYPE_SPECIAL);
            if(target->IsDead()) {p.target=0;p.idleSince=now;target=nullptr;}
            continue;
        }
        // Calm: the first patrol member walks the route and the rest follow it.
        LPCHARACTER leader=alive[0];
        if(actor==leader) MoveTo(actor,p.map,r.x[p.wp],r.y[p.wp],true);
        else if(Dist(actor,leader->GetX(),leader->GetY())>350) MoveTo(actor,p.map,leader->GetX()+(i%2?-150:150),leader->GetY()+(i/2?-150:150),true);
        if(p.idleSince && now-p.idleSince>=REGEN_AFTER_SECONDS && actor->GetHP()<actor->GetMaxHP())actor->PointChange(POINT_HP,actor->GetMaxHP()-actor->GetHP());
    }
    if(!target) {
        LPCHARACTER leader=alive[0];
        if(Dist(leader,r.x[p.wp],r.y[p.wp])<700 || now-p.wpSince>=WAYPOINT_TIMEOUT) {
            if(p.wp+p.dir<0 || p.wp+p.dir>=r.count)p.dir=-p.dir;
            p.wp+=p.dir;p.wpSince=now;
        }
        // A patrol that got lost after a long chase is brought back to its route.
        if(Dist(leader,r.x[p.wp],r.y[p.wp])>STRAY_CM) {
            if(!p.strayAt)p.strayAt=now;
            if(now-p.strayAt>=STRAY_SECONDS) {
                for(int i=0;i<count;++i) {PIXEL_POSITION pos{};if(Position(p.map,r.x[p.wp]+(i%2)*150,r.y[p.wp]+(i/2)*150,pos,600))alive[i]->Show(p.map,pos.x,pos.y,0);}
                p.strayAt=0;
            }
        }else p.strayAt=0;
    }
}
bool testing=false;int testStart=0,testLog=0,initTries=0;
// The maps of a core appear a few seconds after the process starts, so the routes are matched against them on every tick until some exist.
void Init() {
    if(!initTries++)testing=std::ifstream("patrol-selftest.txt").good();
    for(int i=0;i<ROUTE_COUNT;++i)if(SECTREE_MANAGER::instance().GetMap(ROUTES[i].map)) {Patrol p;p.route=i;p.map=ROUTES[i].map;list.push_back(p);}
    if(!list.empty() || initTries>=240) {
        ready=true;
        sys_log(0,"PATRULLAS: %d rutas en los mapas de este nucleo (canal %d), prueba=%d",static_cast<int>(list.size()),static_cast<int>(g_bChannel),testing?1:0);
    }
}
}

bool IsBot(LPCHARACTER ch) {return ch && ch->IsWarBot() && !owner.empty() && owner.count(ch->GetVID());}

int Rule(LPCHARACTER a,LPCHARACTER v) {
    const bool ba=IsBot(a),bv=IsBot(v);
    if(!ba && !bv)return -1;
    if(!a || !v || a==v || ba==bv)return 0;               // bots never hurt each other, and nothing unattributed hurts them
    if(a->GetMapIndex()!=v->GetMapIndex() || a->IsDead() || v->IsDead() || a->IsObserverMode() || v->IsObserverMode())return 0;
    LPCHARACTER human=ba?v:a;
    if(!human->IsPC() || Safe(a) || Safe(v))return 0;     // monsters and pets stay out of it; safe zones stay safe
    return 1;
}

bool Damage(LPCHARACTER victim,LPCHARACTER attacker,int damage) {
    auto it=owner.find(victim->GetVID());if(it==owner.end())return false;
    Patrol& p=list[it->second.first];Bot& b=p.bots[it->second.second];
    if(b.respawnAt || Rule(attacker,victim)!=1)return true;
    damage=std::max(1,damage);victim->UpdateLastCombatTime();attacker->UpdateLastCombatTime();
    p.target=attacker->GetVID();                            // the whole patrol turns on whoever hits one of them
    if(damage>=victim->GetHP()) {Defeat(p,b,attacker);return true;}
    victim->PointChange(POINT_HP,-damage);victim->BroadcastTargetPacket();return true;
}

void Tick() {
    if(g_bAuthServer || g_bChannel==99)return;
    const DWORD t=get_dword_time();if(static_cast<int32_t>(t-lastTick)<250)return;lastTick=t;
    if(!ready)Init();
    if(list.empty())return;
    std::unordered_map<long,std::vector<LPCHARACTER>> byMap;
    CHARACTER_MANAGER::instance().for_each_pc([&](LPCHARACTER ch){if(ch->GetDesc())byMap[ch->GetMapIndex()].push_back(ch);});
    const int now=Now();
    if(testing) {   // Smoke test without players (create patrol-selftest.txt in the core folder): spawn, walk, die, clean up.
        if(!testStart) {testStart=now;Activate(0);sys_log(0,"PATRULLA-PRUEBA inicio mapa=%ld ruta=%d nivel=%d",list[0].map,list[0].route,ROUTES[list[0].route].level);}
        if(now!=testLog) {
            testLog=now;
            for(int s=0;s<BOTS_PER_PATROL;++s)if(auto* c=Find(list[0].bots[s].vid))sys_log(0,"PATRULLA-PRUEBA t=%d slot=%d pos=%ld,%ld hp=%d/%d def=%d armor=%u weapon=%u wp=%d",now-testStart,s,c->GetX(),c->GetY(),c->GetHP(),c->GetMaxHP(),c->GetPoint(POINT_DEF_GRADE),c->GetPart(PART_MAIN),c->GetPart(PART_WEAPON),list[0].wp);
            if(now-testStart==8) {Defeat(list[0],list[0].bots[1],nullptr);sys_log(0,"PATRULLA-PRUEBA bot 1 derrotado");}
            if(now-testStart>=30) {Deactivate(0);testing=false;sys_log(0,"PATRULLA-PRUEBA fin");}
        }
    }
    for(size_t i=0;i<list.size();++i) {
        Patrol& p=list[i];const Route& r=ROUTES[p.route];auto found=byMap.find(p.map);
        const std::vector<LPCHARACTER>& players=found!=byMap.end()?found->second:nobody;
        bool inRange=p.target!=0;
        for(auto* pc:players)if(Dist(pc,r.x[0],r.y[0])<ACTIVATE_CM) {inRange=true;break;}
        if(inRange) {p.farAt=0;if(!p.active)Activate(static_cast<int>(i));}
        else if(p.active) {if(!p.farAt)p.farAt=now;if(now-p.farAt>=DEACTIVATE_SECONDS)Deactivate(static_cast<int>(i));}
        if(p.active)Think(static_cast<int>(i),players,now);
    }
}

void Shutdown() {
    for(auto& p:list)for(auto& b:p.bots)Remove(b);
    list.clear();owner.clear();ready=false;
}
}
