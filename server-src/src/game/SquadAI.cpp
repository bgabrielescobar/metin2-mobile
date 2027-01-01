#include "stdafx.h"
#include "SquadAI.h"
#include "SquadBrain.h"
#include "SquadVoice.h"
#include "WarSystems.h"
#include "PatrolConfig.h"
#include "char.h"
#include "char_manager.h"
#include "desc.h"
#include "guild.h"
#include "item_manager.h"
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
#include <climits>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace squads {
namespace {
struct Config {
    int active=1,minLevel=15,minSize=4,maxSize=6,maxPerMap=3,firstSeconds=60,minWait=180,maxWait=420,lifeSeconds=900,truceSeconds=120;
    int spawnMin=45,spawnMax=65,thinkMs=500,temperature=80,hp=500,damage=80,exp=500,gold=800,soul=5,warn=1,debug=0,chat=1,chatPause=3500,chatTemperature=90;
} cfg;
constexpr int CORPSE_MS=5000,CELL=200,HALF=46,SIDE=HALF*2+1,LOST_SECONDS=60;
constexpr float DIR[8][2]={{1,0},{.70710678f,.70710678f},{0,1},{-.70710678f,.70710678f},{-1,0},{-.70710678f,-.70710678f},{0,-1},{.70710678f,-.70710678f}};
constexpr WORD FAR_CELL=65535;
const char* EMPIRE[4]={"?","Shinsoo","Chunjo","Jinno"};
const char* NAMES[]={"Kaelan","Mirea","Toran","Selka","Doran","Ilka","Vesna","Rurik","Azura","Brann","Nara","Joren","Lysa","Oren","Tamsin","Corvo",
                     "Yara","Fenn","Isolda","Garrik","Liora","Desmo","Kenzo","Rhea","Zarek","Nimue","Hakon","Shiro","Talia","Vark"};
struct Bot {
    DWORD vid=0,target=0,thinkAt=0,hitAt=0,powerAt=0,specialAt=0,healAt=0,diedAt=0;bool dead=false,warned=false,contact=false;float hurt=0,mx=0,my=0;
    Fighter f;DWORD backAt=0,sayAt=0;
};
// Distance to an enemy for every 2 m cell around it, so that the direction a bot perceives goes around walls and water.
struct Field {DWORD at=0;long x=0,y=0;std::vector<WORD> cost;};
struct Squad {
    int id=0,empire=0,route=0,size=0,born=0,seenAt=0,kills=0;long map=0;bool friendly=false,met=false;std::vector<Bot> bots;
    int round=0,team=0,lead=0,cheered=0;size_t next=0;bool fighting=true;long x=0,y=0;std::string guild,rival;std::vector<Fighter> roster;DWORD sayAt=0,replyAt=0;
    std::unordered_map<DWORD,Field> fields;
    unsigned done[5]={};                                  // wait, move, strike, special, heal: what the network has been choosing
};
std::vector<std::unique_ptr<Squad>> list;
std::unordered_map<DWORD,std::pair<Squad*,int>> owner;
std::unordered_map<DWORD,int> truce;                      // player id -> until
std::unordered_map<long,int> nextAt;                      // map -> next raid
struct Line {DWORD vid=0,at=0;int depth=0;std::string text;};
std::vector<LPCHARACTER> allies;                          // players on the side of the squad that is deciding
std::vector<Line> lines;                                  // written, not yet said: nobody types instantly
Brain brain,warBrain;Voice voice;bool ready=false,testing=false;int tries=0,serial=0,testUntil=0,reportAt=0;DWORD lastTick=0;

int Now() {return static_cast<int>(get_global_time());}
bool Passed(DWORD now,DWORD at) {return static_cast<int32_t>(now-at)>=0;}
float Left(DWORD now,DWORD at) {return Passed(now,at)?0.f:(at-now)/1000.f;}
LPCHARACTER Find(DWORD vid) {return vid?CHARACTER_MANAGER::instance().Find(vid):nullptr;}
float Meters(LPCHARACTER a,LPCHARACTER b) {const float x=(a->GetX()-b->GetX())/100.f,y=(a->GetY()-b->GetY())/100.f;return std::sqrt(x*x+y*y);}
bool Safe(LPCHARACTER ch) {auto* tree=ch->GetSectree();return tree && tree->IsAttr(ch->GetX(),ch->GetY(),ATTR_BANPK);}
bool Passable(long map,long x,long y) {
    auto* tree=SECTREE_MANAGER::instance().Get(map,x,y);
    return tree && !tree->IsAttr(x,y,ATTR_BLOCK|ATTR_OBJECT|ATTR_BANPK);
}
bool Clear(long map,long ax,long ay,long bx,long by) {
    const int n=std::clamp(static_cast<int>(std::max(labs(bx-ax),labs(by-ay))/100),1,90);
    for(int i=1;i<=n;++i)if(!Passable(map,ax+(bx-ax)*i/n,ay+(by-ay)*i/n))return false;
    return true;
}
bool Truced(LPCHARACTER pc) {auto it=truce.find(pc->GetPlayerID());return it!=truce.end() && it->second>Now();}
bool Prey(LPCHARACTER pc,long map) {
    return pc && pc->IsPC() && pc->GetMapIndex()==map && !pc->IsDead() && !pc->IsObserverMode() && pc->GetLevel()>=cfg.minLevel && !Safe(pc) && !Truced(pc) &&
        !pc->IsAffectFlag(AFF_REVIVE_INVISIBLE) && !pc->IsAffectFlag(AFF_EUNHYUNG) && !pc->IsAffectFlag(AFF_INVISIBILITY);
}
const patrols::Route& Zone(const Squad& s) {return patrols::ROUTES[s.route];}
int Share(const Squad& s,long long value) {return static_cast<int>(std::min<long long>(1000000000,value*4/std::max(1,s.size)));}   // a squad of six is worth the same as one of four

void LoadConfig() {
    FILE* file=fopen("conf/escuadrones.txt","r");if(!file) {sys_log(0,"ESCUADRONES: sin conf/escuadrones.txt, valores por defecto");return;}
    struct Key {const char* name;int* value;int lo,hi;} keys[]={
        {"ACTIVO",&cfg.active,0,1},{"NIVEL_MINIMO",&cfg.minLevel,1,250},{"MIEMBROS_MIN",&cfg.minSize,4,6},{"MIEMBROS_MAX",&cfg.maxSize,4,6},
        {"MAX_POR_MAPA",&cfg.maxPerMap,1,6},{"PRIMER_ATAQUE",&cfg.firstSeconds,5,3600},{"ESPERA_MIN",&cfg.minWait,10,7200},{"ESPERA_MAX",&cfg.maxWait,10,7200},
        {"DURACION",&cfg.lifeSeconds,60,7200},{"TREGUA",&cfg.truceSeconds,0,3600},{"DISTANCIA_MIN",&cfg.spawnMin,25,80},{"DISTANCIA_MAX",&cfg.spawnMax,25,85},
        {"DECISION_MS",&cfg.thinkMs,250,1000},{"TEMPERATURA",&cfg.temperature,10,200},{"VIDA",&cfg.hp,10,10000},{"DANO",&cfg.damage,1,1000},
        {"EXP",&cfg.exp,0,10000},{"YANG",&cfg.gold,0,10000},{"ALMA",&cfg.soul,0,1000},{"AVISO",&cfg.warn,0,1},{"DEPURAR",&cfg.debug,0,1},
        {"CHARLA",&cfg.chat,0,1},{"CHARLA_PAUSA",&cfg.chatPause,500,60000},{"CHARLA_TEMPERATURA",&cfg.chatTemperature,30,150}};
    char line[256];while(fgets(line,sizeof(line),file)) {
        char key[64]={};long long value=0;if(line[0]=='#' || sscanf(line,"%63s %lld",key,&value)!=2)continue;
        bool known=false;for(auto& k:keys)if(!strcmp(k.name,key)) {*k.value=static_cast<int>(std::clamp<long long>(value,k.lo,k.hi));known=true;}
        if(!known)sys_err("ESCUADRONES: clave desconocida %s",key);
    }
    fclose(file);cfg.maxSize=std::max(cfg.maxSize,cfg.minSize);cfg.maxWait=std::max(cfg.maxWait,cfg.minWait);cfg.spawnMax=std::max(cfg.spawnMax,cfg.spawnMin);
}

// ------------------------------------------------------------------------------------------------ voice
float Dice() {return number(0,999999)/1000000.f;}
Bot* Self(LPCHARACTER ch,Squad** s=nullptr) {auto it=ch?owner.find(ch->GetVID()):owner.end();if(it==owner.end())return nullptr;if(s)*s=it->second.first;return &it->second.first->bots[it->second.second];}
// What happens is told to the language network, which writes the message or prefers silence. The pauses only keep the chat readable.
void Talk(Squad& s,Bot& b,int event,LPCHARACTER other=nullptr,const std::string& heard="",int depth=0) {
    if(!cfg.chat || !voice.Ready() || !b.vid)return;
    const DWORD now=get_dword_time();if(event!=REPLY && (!Passed(now,s.sayAt) || !Passed(now,b.sayAt)))return;
    Names n;n.self=b.f.name;n.mine=s.round?s.guild:EMPIRE[s.empire];n.guild=s.rival;
    if(other) {
        if(auto* o=Self(other))n.rival=o->f.name;
        else {n.rival=other->GetName();if(!s.round && other->IsPC())n.guild=other->GetGuild()?other->GetGuild()->GetName():EMPIRE[std::clamp<int>(other->GetEmpire(),0,3)];}
    }
    const std::string text=voice.Speak(event,b.f.tone,heard,n,cfg.chatTemperature/100.f,Dice);
    b.sayAt=now+(text.empty()?2500:8000);if(text.empty())return;
    s.sayAt=now+cfg.chatPause;if(lines.size()<64)lines.push_back({b.vid,now+500+static_cast<DWORD>(std::min<size_t>(70,text.size()))*35,depth,text});
}
void TalkAny(Squad& s,int event,LPCHARACTER other=nullptr,const Bot* except=nullptr) {
    std::vector<Bot*> who;for(auto& b:s.bots)if(!b.dead && b.vid && &b!=except)who.push_back(&b);
    if(!who.empty())Talk(s,*who[number(0,static_cast<int>(who.size())-1)],event,other);
}
// Whoever is named answers; otherwise, the closest one.
void Answer(LPCHARACTER speaker,const std::string& text,int depth) {
    const std::string plain=Voice::Plain(text);Squad* squad=nullptr;Bot* best=nullptr;float d=0;bool named=false;const DWORD now=get_dword_time();Squad* mine=nullptr;Self(speaker,&mine);
    for(auto& s:list) {
        if(s->map!=speaker->GetMapIndex() || !Passed(now,s->replyAt) || (mine && mine==s.get()))continue;
        if(speaker->IsPC() && (s->round?wars::TeamOf(speaker,s->round)==s->team:speaker->GetEmpire()==s->empire))continue;     // it has learnt to answer rivals
        for(auto& b:s->bots)if(!b.dead)if(auto* c=Find(b.vid)) {
            const float q=Meters(c,speaker);const bool call=plain.find(Voice::Plain(b.f.name))!=std::string::npos;if(q>(s->round?80:35) || (named && !call))continue;
            if(!best || (call && !named) || q<d) {best=&b;squad=s.get();d=q;named=call;}
        }
    }
    if(best) {squad->replyAt=now+1500;Talk(*squad,*best,REPLY,speaker,text,depth);}
}
void Utter() {
    const DWORD now=get_dword_time();
    for(size_t i=0;i<lines.size();) {
        if(!Passed(now,lines[i].at)) {++i;continue;}
        const Line line=lines[i];lines.erase(lines.begin()+i);auto* c=Find(line.vid);Squad* s=nullptr;if(!c || !Self(c,&s))continue;
        char text[CHAT_MAX_LEN+1];const int len=std::min<int>(CHAT_MAX_LEN,snprintf(text,sizeof(text),"%s : %s",c->GetName(),line.text.c_str()));if(len<=0)continue;
        TPacketGCChat p{};p.header=GC::CHAT;p.length=static_cast<uint16_t>(sizeof(p)+len);p.type=CHAT_TYPE_TALKING;p.id=c->GetVID();p.bEmpire=0;
        CHARACTER_MANAGER::instance().for_each_pc([&](LPCHARACTER pc) {
            if(!pc->GetDesc() || pc->GetMapIndex()!=s->map || (!s->round && Meters(pc,c)>60))return;
            pc->GetDesc()->BufferedPacket(&p,sizeof(p));pc->GetDesc()->Packet(text,len);
        });
        sys_log(0,"ESCUADRON-VOZ %s",text);
        if(line.depth<3 && number(1,100)<=25)Answer(c,line.text,line.depth+1);               // rivals also answer each other now and then
    }
}

// ------------------------------------------------------------------------------------------------ senses
void Flood(Field& f,long map,LPCHARACTER enemy,DWORD now) {
    f.at=now;f.x=enemy->GetX();f.y=enemy->GetY();f.cost.assign(SIDE*SIDE,FAR_CELL);
    static std::vector<int> queue;static std::vector<char> open;queue.clear();open.assign(SIDE*SIDE,2);
    auto pass=[&](int cx,int cy) {char& o=open[cy*SIDE+cx];if(o==2)o=Passable(map,f.x+(cx-HALF)*CELL,f.y+(cy-HALF)*CELL)?1:0;return o==1;};
    f.cost[HALF*SIDE+HALF]=0;queue.push_back(HALF*SIDE+HALF);
    for(size_t head=0;head<queue.size();++head) {
        const int c=queue[head],cx=c%SIDE,cy=c/SIDE;
        for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx) {
            const int nx=cx+dx,ny=cy+dy;if((!dx && !dy) || nx<0 || ny<0 || nx>=SIDE || ny>=SIDE || f.cost[ny*SIDE+nx]!=FAR_CELL || !pass(nx,ny))continue;
            if(dx && dy && (!pass(cx+dx,cy) || !pass(cx,cy+dy)))continue;
            f.cost[ny*SIDE+nx]=f.cost[c]+1;queue.push_back(ny*SIDE+nx);
        }
    }
}
WORD CostAt(const Field& f,long x,long y) {
    const int cx=HALF+static_cast<int>(std::lround((x-f.x)/static_cast<float>(CELL))),cy=HALF+static_cast<int>(std::lround((y-f.y)/static_cast<float>(CELL)));
    return cx<0 || cy<0 || cx>=SIDE || cy>=SIDE?FAR_CELL:f.cost[cy*SIDE+cx];
}
void Compass(Squad& s,LPCHARACTER me,LPCHARACTER enemy,DWORD now,float& ux,float& uy) {
    float dx=static_cast<float>(enemy->GetX()-me->GetX()),dy=static_cast<float>(enemy->GetY()-me->GetY());
    if(!Clear(s.map,me->GetX(),me->GetY(),enemy->GetX(),enemy->GetY())) {
        Field& f=s.fields[enemy->GetVID()];
        if(f.cost.empty() || now-f.at>2000 || labs(f.x-enemy->GetX())+labs(f.y-enemy->GetY())>600)Flood(f,s.map,enemy,now);
        int cx=HALF+static_cast<int>(std::lround((me->GetX()-f.x)/static_cast<float>(CELL))),cy=HALF+static_cast<int>(std::lround((me->GetY()-f.y)/static_cast<float>(CELL)));
        if(cx>=0 && cy>=0 && cx<SIDE && cy<SIDE) {
            for(int step=0;step<3;++step) {
                int bx=cx,by=cy;WORD best=f.cost[cy*SIDE+cx];
                for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i) {const int nx=cx+i,ny=cy+j;if(nx>=0 && ny>=0 && nx<SIDE && ny<SIDE && f.cost[ny*SIDE+nx]<best) {best=f.cost[ny*SIDE+nx];bx=nx;by=ny;}}
                if(bx==cx && by==cy)break;cx=bx;cy=by;
            }
            const float px=static_cast<float>(f.x+(cx-HALF)*CELL-me->GetX()),py=static_cast<float>(f.y+(cy-HALF)*CELL-me->GetY());
            if(px*px+py*py>2500) {dx=px;dy=py;}
        }
    }
    const float d=std::sqrt(dx*dx+dy*dy);ux=d>1?dx/d:0;uy=d>1?dy/d:0;
}
// Everyone this squad may fight: players of other empires and the squads of other empires.
void Enemies(const Squad& s,const std::vector<LPCHARACTER>& players,std::vector<LPCHARACTER>& out) {
    out.clear();
    if(s.round) {
        LPCHARACTER any=nullptr;for(auto& b:s.bots)if(!b.dead && (any=Find(b.vid)))break;
        if(any)for(auto* pc:players)if(wars::AttackRule(any,pc)==1)out.push_back(pc);
        for(auto& o:list)if(o->round==s.round && o->team!=s.team)for(auto& b:o->bots)if(!b.dead)if(auto* c=Find(b.vid))out.push_back(c);
        return;
    }
    for(auto* pc:players)if(pc->GetEmpire()!=s.empire && Prey(pc,s.map))out.push_back(pc);
    for(auto& o:list)if(!o->round && o->map==s.map && o->empire!=s.empire)for(auto& b:o->bots)if(!b.dead)if(auto* c=Find(b.vid))out.push_back(c);
}
bool Aims(LPCHARACTER enemy,LPCHARACTER me) {
    auto it=owner.find(enemy->GetVID());if(it!=owner.end())return it->second.first->bots[it->second.second].target==me->GetVID();
    return enemy->GetTarget()==me;
}
View Look(Squad& s,Bot& b,LPCHARACTER me,const std::vector<LPCHARACTER>& enemies,DWORD now,LPCHARACTER* near3) {
    View v;v.job=b.f.job;v.hp=std::clamp(me->GetHP()/static_cast<float>(std::max(1,me->GetMaxHP())),0.f,1.f);
    v.cdHit=Left(now,b.hitAt);v.cdPower=Left(now,b.powerAt);v.cdSpecial=Left(now,b.specialAt);v.cdHeal=Left(now,b.healAt);
    v.hurt=b.hurt;v.lastX=b.mx;v.lastY=b.my;v.brave=b.f.brave;v.loyal=b.f.loyal;v.lead=static_cast<float>(s.lead);
    std::vector<LPCHARACTER> mates;
    std::vector<LPCHARACTER> side;for(auto& o:s.bots)if(&o!=&b && !o.dead)if(auto* c=Find(o.vid))side.push_back(c);
    side.insert(side.end(),allies.begin(),allies.end());
    for(auto* c:side)if(v.mates<5) {
        v.mate[v.mates++]={(c->GetX()-me->GetX())/100.f,(c->GetY()-me->GetY())/100.f,c->GetHP()/static_cast<float>(std::max(1,c->GetMaxHP()))};mates.push_back(c);
    }
    for(int k=0;k<8;++k) {
        auto pass=[&](float cm){return Passable(s.map,me->GetX()+std::lround(DIR[k][0]*cm),me->GetY()+std::lround(DIR[k][1]*cm));};
        v.blocked[k]=!pass(50) || !pass(100) || !pass(170) || !pass(240);
    }
    std::vector<std::pair<float,LPCHARACTER>> seen;std::pair<float,LPCHARACTER> hint{RUMOR_M,nullptr};
    for(auto* e:enemies) {
        const float d=Meters(me,e);if(d<hint.first)hint={d,e};
        if(d<=VIEW_M) {seen.push_back({d,e});if(d<10)++v.close;}
    }
    std::sort(seen.begin(),seen.end());v.seen=std::min<int>(6,static_cast<int>(seen.size()));v.close=std::min(6,v.close);v.foes=std::min<int>(3,static_cast<int>(seen.size()));
    for(int k=0;k<v.foes;++k) {
        LPCHARACTER e=near3[k]=seen[k].second;Foe& f=v.foe[k];Compass(s,me,e,now,f.ux,f.uy);f.dist=seen[k].first;
        f.hp=std::clamp(e->GetHP()/static_cast<float>(std::max(1,e->GetMaxHP())),0.f,1.f);
        for(auto* m:mates)if(Meters(m,e)<4)++f.around;
        f.onMe=Aims(e,me);f.moving=e->IsStateMove();f.slowed=e->IsAffectFlag(AFF_SLOW);
        f.inside=f.dist<REACH[b.f.job] && Clear(s.map,me->GetX(),me->GetY(),e->GetX(),e->GetY());
    }
    if(!v.seen && hint.second) {v.rumor=true;v.rumorDist=hint.first;Compass(s,me,hint.second,now,v.rumorX,v.rumorY);}
    return v;
}

// ------------------------------------------------------------------------------------------------ body
void Halt(LPCHARACTER me) {if(me->IsStateMove()) {me->Stop();me->SendMovePacket(FUNC_WAIT,0,0,0,0);}}
void Walk(Squad& s,LPCHARACTER me,int k) {
    long x=me->GetX(),y=me->GetY();int clear=0;
    for(int cm=50;cm<=350;cm+=50) {if(!Passable(s.map,x+std::lround(DIR[k][0]*cm),y+std::lround(DIR[k][1]*cm)))break;clear=cm;}
    if(clear<50)return Halt(me);
    x+=std::lround(DIR[k][0]*clear);y+=std::lround(DIR[k][1]*clear);
    me->SetNowWalking(false);me->SetRotationToXY(x,y);if(me->Goto(x,y))me->SendMovePacket(FUNC_WAIT,0,0,0,0);
}
// Strength of a raider, taken from the monsters of its zone.
Fighter Raider(const Squad& s,int job,const std::string& name) {
    const auto& r=Zone(s);Fighter f;f.name=name;f.job=job;f.level=r.level+1;f.armor=r.armor[job];f.weapon=r.weapon[job];f.rank=std::clamp(1+(r.level+1)/6,1,20);
    const auto* weapon=ITEM_MANAGER::instance().GetTable(f.weapon);const auto* armor=ITEM_MANAGER::instance().GetTable(f.armor);
    f.att=std::max(1,Share(s,static_cast<long long>(std::max(r.att,weapon?(weapon->alValues[3]+weapon->alValues[4])/2+weapon->alValues[5]:0))*cfg.damage/100*patrols::JOB_DAMAGE_PERCENT[job]/100));
    f.hp=std::max(100,Share(s,static_cast<long long>(r.hp)*cfg.hp/100*patrols::JOB_HP_PERCENT[job]/100));f.def=r.def+(armor?armor->alValues[1]+2*armor->alValues[5]:0);
    f.hpRef=f.hp;f.attRef=f.att;f.temperature=cfg.temperature;f.thinkMs=cfg.thinkMs;Character(f,number(0,TONES-1));return f;
}
void Strike(Squad& s,Bot& b,LPCHARACTER me,LPCHARACTER enemy,int percent,int motion) {
    Halt(me);me->SetRotationToXY(enemy->GetX(),enemy->GetY());
    if(motion)me->SendMovePacket(FUNC_SKILL+motion,0,me->GetX(),me->GetY(),0);else me->SendMovePacket(FUNC_ATTACK,0,me->GetX(),me->GetY(),0);
    long long damage=static_cast<long long>(b.f.att)*percent/100*number(85,115)/100;
    // Against another bot the blow is relative to its life, so that a skirmish lasts about as long as one against players.
    if(auto* o=Self(enemy))damage=s.round?static_cast<long long>(.045*o->f.hpRef*std::clamp(b.f.att/static_cast<double>(std::max(1,o->f.attRef)),.15,8.)*percent/100*number(85,115)/100)
                                         :std::max<long long>(damage,static_cast<long long>(enemy->GetMaxHP())*percent/2500);
    else damage=std::max(std::max<long long>(1,damage/5),damage-enemy->GetPoint(POINT_DEF_GRADE)/2);
    b.target=enemy->GetVID();me->UpdateLastCombatTime();enemy->Damage(me,static_cast<int>(std::max<long long>(1,damage)),DAMAGE_TYPE_SPECIAL);
}
void Mend(LPCHARACTER me,LPCHARACTER who,int percent,int motion) {
    Halt(me);who->PointChange(POINT_HP,std::min(who->GetMaxHP()-who->GetHP(),who->GetMaxHP()*percent/100));who->EffectPacket(SE_HPUP_RED);
    if(motion)me->SendMovePacket(FUNC_SKILL+motion,0,me->GetX(),me->GetY(),0);
}
void Act(Squad& s,Bot& b,LPCHARACTER me,int action,LPCHARACTER* near3,DWORD now) {
    const float px=b.mx,py=b.my;b.mx=b.my=0;const int rank=b.f.rank;
    if(action==WAIT) {++s.done[0];if(px!=0 || py!=0)Halt(me);return;}
    if(action<HIT) {++s.done[1];b.mx=DIR[action-MOVE][0];b.my=DIR[action-MOVE][1];Walk(s,me,action-MOVE);return;}
    if(action<SPECIAL) {
        ++s.done[2];const bool power=action>=POWER;LPCHARACTER enemy=near3[(action-HIT)%3];b.hitAt=now+1000;if(power)b.powerAt=now+8000;
        Strike(s,b,me,enemy,power?140+rank*8:100,power?1:0);return;
    }
    if(action==HEAL) {++s.done[4];b.healAt=now+25000;Mend(me,me,5+rank,0);return;}
    ++s.done[3];b.hitAt=now+1000;b.specialAt=now+static_cast<DWORD>(SPECIAL_SECONDS[b.f.job]*1000);
    if(b.f.job==0) {Halt(me);me->AddAffect(45102,POINT_DEF_GRADE,b.f.def/2+rank*2,0,5,0,true);me->SendMovePacket(FUNC_SKILL+2,0,me->GetX(),me->GetY(),0);}
    else if(b.f.job==3) {
        LPCHARACTER low=me;std::vector<LPCHARACTER> side=allies;for(auto& o:s.bots)if(!o.dead)if(auto* c=Find(o.vid))side.push_back(c);
        for(auto* c:side)
            if(!c->IsDead() && Meters(me,c)<15 && static_cast<long long>(c->GetHP())*low->GetMaxHP()<static_cast<long long>(low->GetHP())*c->GetMaxHP())low=c;
        Mend(me,low,8+rank,2);
    }
    else {
        LPCHARACTER enemy=near3[0];
        if(b.f.job==2)enemy->AddAffect(45101,POINT_MOV_SPEED,-std::min(35,10+rank),AFF_SLOW,3,0,true);
        Strike(s,b,me,enemy,b.f.job==1?130+rank*5:100,2);
    }
}

// ------------------------------------------------------------------------------------------------ appearing and leaving
int NearestRoute(long map,long x,long y) {
    int best=-1;double d=0;
    for(int i=0;i<patrols::ROUTE_COUNT;++i)if(patrols::ROUTES[i].map==map) {
        const double dx=patrols::ROUTES[i].x[0]-x,dy=patrols::ROUTES[i].y[0]-y,q=dx*dx+dy*dy;if(best<0 || q<d) {best=i;d=q;}
    }return best;
}
bool SpawnBot(Squad& s,int index,long x,long y) {
    Bot& b=s.bots[index];long px=0,py=0;bool found=false;
    for(int i=0;i<40 && !found;++i) {px=x+number(-300,300);py=y+number(-300,300);found=Passable(s.map,px,py) && Clear(s.map,x,y,px,py);}
    if(!found) {px=x;py=y;}
    auto* c=CHARACTER_MANAGER::instance().SpawnMob(20084,s.map,px,py,0,false,0,false);if(!c)return false;
    c->ConfigureWarBot(b.f.job);c->SetPKMode(PK_MODE_FREE);c->SetEmpire(static_cast<BYTE>(s.empire));c->SetName(s.round?b.f.name.c_str():(b.f.name+" "+EMPIRE[s.empire]).c_str());
    c->SetLevel(b.f.level);c->SetMaxHP(b.f.hp);c->SetHP(b.f.hp);
    c->SetPoint(POINT_DEF_GRADE,b.f.def);c->SetPoint(POINT_MAGIC_DEF_GRADE,b.f.def/2);c->SetPoint(POINT_MOV_SPEED,115);c->SetPoint(POINT_ATT_SPEED,100);
    c->SetPart(PART_MAIN,b.f.armor);c->SetPart(PART_WEAPON,b.f.weapon);
    if(!c->Show(s.map,px,py,0)) {M2_DESTROY_CHARACTER(c);return false;}
    const DWORD now=get_dword_time();b.vid=c->GetVID();b.thinkAt=now+number(300,300+b.f.thinkMs);b.powerAt=now+number(0,4000);b.specialAt=now+number(0,6000);b.dead=b.warned=b.contact=false;b.hurt=b.mx=b.my=0;
    owner[b.vid]={&s,index};c->StartStateMachine();return true;
}
void Drop(Bot& b) {if(auto* c=Find(b.vid))M2_DESTROY_CHARACTER(c);owner.erase(b.vid);b.vid=0;}
Squad* Muster(long map,int empire,long x,long y) {
    const int route=NearestRoute(map,x,y);if(route<0)return nullptr;
    auto s=std::make_unique<Squad>();s->id=++serial;s->map=map;s->empire=empire;s->route=route;s->size=number(cfg.minSize,cfg.maxSize);s->born=s->seenAt=Now();s->bots.resize(s->size);
    const int first=number(0,static_cast<int>(std::size(NAMES))-1);
    int spawned=0;
    for(int i=0;i<s->size;++i) {s->bots[i].f=Raider(*s,i<4?i:number(0,3),NAMES[(first+i*7)%std::size(NAMES)]);if(SpawnBot(*s,i,x,y))++spawned;else s->bots[i].dead=true;}
    if(!spawned)return nullptr;
    sys_log(0,"ESCUADRON %d aparece: %s, %d miembros, mapa=%ld pos=%ld,%ld nivel=%d",s->id,EMPIRE[empire],spawned,map,x,y,Zone(*s).level+1);
    list.push_back(std::move(s));return list.back().get();
}
void Report(const Squad& s,const char* why) {
    int alive=0;for(auto& b:s.bots)if(!b.dead)++alive;
    sys_log(0,"ESCUADRON %d %s: %s vivos=%d/%d jugadores_abatidos=%d segundos=%d decisiones: esperar=%u moverse=%u golpear=%u especial=%u curarse=%u",
        s.id,why,s.round?s.guild.c_str():EMPIRE[s.empire],alive,s.size,s.kills,Now()-s.born,s.done[0],s.done[1],s.done[2],s.done[3],s.done[4]);
}
void Disband(size_t i,const char* why) {
    Report(*list[i],why);const long map=list[i]->map;for(auto& b:list[i]->bots)Drop(b);
    nextAt[map]=std::max(nextAt[map],Now()+number(cfg.minWait,cfg.maxWait));list.erase(list.begin()+i);
}
// A place out of sight from which the prey can really be reached on foot.
bool Ambush(LPCHARACTER prey,const std::vector<LPCHARACTER>& players,long& x,long& y) {
    Field f;Flood(f,prey->GetMapIndex(),prey,get_dword_time());
    for(int i=0;i<60;++i) {
        const float a=number(0,6282)/1000.f;const int d=number(cfg.spawnMin,cfg.spawnMax)*100;
        x=prey->GetX()+std::lround(std::cos(a)*d);y=prey->GetY()+std::lround(std::sin(a)*d);
        if(!Passable(prey->GetMapIndex(),x,y))continue;const WORD cost=CostAt(f,x,y);if(cost==FAR_CELL || cost*CELL>d*2)continue;
        bool alone=true;for(auto* pc:players)if(std::hypot(static_cast<float>(pc->GetX()-x),static_cast<float>(pc->GetY()-y))<cfg.spawnMin*80.f)alone=false;
        if(alone)return true;
    }return false;
}
bool Raid(LPCHARACTER prey,int empire,const std::vector<LPCHARACTER>& players) {
    long x=0,y=0;if(!Ambush(prey,players,x,y) || !Muster(prey->GetMapIndex(),empire,x,y))return false;
    if(cfg.warn)for(auto* pc:players)if(pc->GetEmpire()!=empire && Meters(pc,prey)<100)pc->ChatPacket(CHAT_TYPE_INFO,"Se ha visto un escuadrón de %s cerca de aquí.",EMPIRE[empire]);
    return true;
}
void Recruit(const std::unordered_map<long,std::vector<LPCHARACTER>>& byMap,int now) {
    for(auto& entry:byMap) {
        const long map=entry.first;if(NearestRoute(map,0,0)<0)continue;
        std::vector<LPCHARACTER> prey;for(auto* pc:entry.second)if(Prey(pc,map))prey.push_back(pc);
        if(prey.empty())continue;
        auto it=nextAt.find(map);if(it==nextAt.end()) {nextAt[map]=now+cfg.firstSeconds;continue;}
        if(now<it->second)continue;
        int here=0;bool used[4]={};for(auto& s:list)if(s->map==map && !s->round) {++here;used[s->empire]=true;}
        if(here>=std::min<int>(cfg.maxPerMap,static_cast<int>(prey.size())))continue;
        LPCHARACTER victim=prey[number(0,static_cast<int>(prey.size())-1)];std::vector<int> sides;
        for(int e=1;e<=3;++e)if(e!=victim->GetEmpire() && !used[e])sides.push_back(e);
        it->second=now+(sides.empty() || !Raid(victim,sides[number(0,static_cast<int>(sides.size())-1)],entry.second)?15:number(cfg.minWait,cfg.maxWait));
    }
}
void Defeat(Squad& s,Bot& b,LPCHARACTER actor,LPCHARACTER killer) {
    b.dead=true;b.diedAt=get_dword_time();Talk(s,b,DIE,killer);TalkAny(s,MATE_DOWN,killer,&b);actor->Stop();actor->SetHP(0);actor->SetPosition(POS_DEAD);actor->Motion(MOTION_DEAD);actor->BroadcastTargetPacket();
    sys_log(0,"ESCUADRON %d pierde a %s (%s)",s.id,b.f.name.c_str(),killer?killer->GetName():"-");
    if(s.round) {b.backAt=b.diedAt+wars::BOT_RESPAWN_SECONDS*1000;wars::BotFallen(s.round,killer);return;}
    if(!killer || !killer->IsPC())return;
    const auto& r=Zone(s);int exp=Share(s,static_cast<long long>(r.exp)*cfg.exp/100),gold=Share(s,static_cast<long long>(r.gold)*cfg.gold/100);
    exp=std::min(static_cast<int>(killer->GetNextExp()/10),equipment_progression::IncreaseReward(exp,progression::Percent(killer,progression::EXP)));
    gold=equipment_progression::IncreaseReward(gold,progression::Percent(killer,progression::YANG));
    if(exp>0)killer->PointChange(POINT_EXP,exp,true);
    if(gold>0)killer->PointChange(POINT_GOLD,gold);
    if(cfg.soul>0)heritage::Gain(killer,cfg.soul);
    killer->ChatPacket(CHAT_TYPE_INFO,"Has derrotado a %s de %s: +%d EXP, +%d Yang.",b.f.name.c_str(),EMPIRE[s.empire],exp,gold);
}
// Returns why the squad is over, or nullptr while it lives.
const char* Live(Squad& s,const std::vector<LPCHARACTER>& players,int now,DWORD ms) {
    static std::vector<LPCHARACTER> enemies;int alive=0;Enemies(s,players,enemies);bool close=false;allies.clear();
    if(s.round)for(auto* pc:players)if(!pc->IsDead() && !pc->IsObserverMode() && wars::TeamOf(pc,s.round)==s.team)allies.push_back(pc);
    for(auto& b:s.bots) {
        auto* me=Find(b.vid);
        if(b.dead) {
            if(b.vid && ms-b.diedAt>=static_cast<DWORD>(CORPSE_MS))Drop(b);
            // In a war another member of the guild takes the place of the fallen one.
            if(s.round && !b.vid && s.fighting && Passed(ms,b.backAt)) {
                if(s.roster.size()>s.bots.size())for(size_t k=0;k<s.roster.size();++k) {
                    const Fighter& f=s.roster[s.next++%s.roster.size()];bool out=true;for(auto& o:s.bots)if(&o!=&b && o.f.name==f.name)out=false;if(out) {b.f=f;break;}
                }
                if(SpawnBot(s,static_cast<int>(&b-s.bots.data()),s.x,s.y))Talk(s,b,RETURN,enemies.empty()?nullptr:enemies[number(0,static_cast<int>(enemies.size())-1)]);else b.backAt=ms+3000;
            }
            continue;
        }
        if(!me) {owner.erase(b.vid);b.vid=0;b.dead=true;b.backAt=ms+5000;continue;}
        ++alive;if(!close)for(auto* e:enemies)if(Meters(me,e)<RUMOR_M) {close=true;break;}
        if(!s.fighting || !Passed(ms,b.thinkAt))continue;
        b.thinkAt=ms+b.f.thinkMs;LPCHARACTER near3[3]={};const View v=Look(s,b,me,enemies,ms,near3);float sure=0;
        const int action=(s.round?warBrain:brain).Decide(v,Dice(),b.f.temperature/100.f,&sure);
        if(v.foes && !s.met) {s.met=true;if(!s.round)Talk(s,b,MEET,near3[0]);}
        if(v.hp<.3f && !b.warned) {b.warned=true;Talk(s,b,WOUNDED,v.foes?near3[0]:nullptr);}else if(v.hp>.6f)b.warned=false;
        if(v.foes && v.foe[0].dist<4)b.contact=true;else if(b.contact && v.foes && v.foe[0].dist>14) {b.contact=false;if(near3[0]->IsPC())Talk(s,b,FLEES,near3[0]);}
        if(cfg.debug)sys_log(0,"ESCUADRON %d %s accion=%d p=%.2f vida=%.2f ve=%d dist=%.1f rumor=%.0f pos=%ld,%ld",s.id,b.f.name.c_str(),action,sure,v.hp,v.seen,v.foes?v.foe[0].dist:-1.f,v.rumor?v.rumorDist:-1.f,me->GetX(),me->GetY());
        Act(s,b,me,action,near3,ms);b.hurt*=.8f;
        // A blow may have finished the enemy: the rest of the squad must not see it any more.
        enemies.erase(std::remove_if(enemies.begin(),enemies.end(),[](LPCHARACTER e){return e->IsDead();}),enemies.end());
    }
    if(s.round) {
        if(!s.fighting && !s.cheered && number(1,120)==1)TalkAny(s,WAITING);
        if(s.fields.size()>32)s.fields.clear();
        return nullptr;
    }
    if(!alive) {for(auto& b:s.bots)if(b.vid)return nullptr;return "aniquilado";}
    if(close)s.seenAt=now;
    if(now-s.seenAt>=LOST_SECONDS)return "se retira sin rivales";
    if(now-s.born>=cfg.lifeSeconds && !close)return "termina la incursion";
    if(now-s.born>=cfg.lifeSeconds*2)return "termina la incursion";
    if(s.fields.size()>32)s.fields.clear();
    return nullptr;
}
void Init() {
    if(!tries++) {LoadConfig();testing=std::ifstream("squad-selftest.txt").good();if(!brain.Load("conf/escuadrones-ia.bin"))sys_err("ESCUADRONES: falta la red conf/escuadrones-ia.bin o no es valida; no apareceran");
        if(!voice.Load("conf/voces-ia.bin"))sys_err("ESCUADRONES: falta la red conf/voces-ia.bin o no es valida; no hablaran");
        if(g_bChannel==99 && !warBrain.Load("conf/gremios-ia.bin"))sys_err("GREMIOS IA: falta la red conf/gremios-ia.bin o no es valida; no habra peleas contra gremios de la IA");}
    if(g_bChannel==99) {ready=true;sys_log(0,"GREMIOS IA: red=%d voz=%d",warBrain.Ready()?1:0,voice.Ready()?1:0);return;}
    bool maps=false;for(int i=0;i<patrols::ROUTE_COUNT;++i)if(SECTREE_MANAGER::instance().GetMap(patrols::ROUTES[i].map))maps=true;
    if(maps || tries>=240) {ready=true;sys_log(0,"ESCUADRONES: red=%d activo=%d miembros=%d-%d prueba=%d",brain.Ready()?1:0,cfg.active,cfg.minSize,cfg.maxSize,testing?1:0);}
}
// squad-selftest.txt in the folder of a core: two rival squads meet without players and the outcome is written in the log.
void SelfTest(int now) {
    if(!testUntil) {
        testUntil=now+120;cfg.debug=1;
        for(int i=0;i<patrols::ROUTE_COUNT;++i)if(SECTREE_MANAGER::instance().GetMap(patrols::ROUTES[i].map)) {
            const auto& r=patrols::ROUTES[i];const int last=r.count-1;
            Muster(r.map,1,r.x[0],r.y[0]);Muster(r.map,3,r.x[last],r.y[last]);sys_log(0,"ESCUADRONES-PRUEBA inicio mapa=%d ruta=%d",r.map,i);return;
        }
    }
    if(list.size()<2 || now>=testUntil) {
        while(!list.empty())Disband(list.size()-1,"fin de la prueba");
        testing=false;cfg.debug=0;sys_log(0,"ESCUADRONES-PRUEBA fin");
    }
}
}

bool IsBot(LPCHARACTER ch) {Squad* s=nullptr;return ch && !owner.empty() && ch->IsWarBot() && Self(ch,&s) && !s->round;}

int Rule(LPCHARACTER a,LPCHARACTER v) {
    const bool ba=IsBot(a),bv=IsBot(v);if(!ba && !bv)return -1;
    if(!a || !v || a==v || a->GetMapIndex()!=v->GetMapIndex() || a->IsDead() || v->IsDead() || a->IsObserverMode() || v->IsObserverMode())return 0;
    if((!ba && !a->IsPC()) || (!bv && !v->IsPC()) || Safe(a) || Safe(v))return 0;     // monsters and pets stay out; safe zones stay safe
    if(a->GetEmpire()==v->GetEmpire())return 0;                                      // same side
    return ba && !bv && !Prey(v,a->GetMapIndex())?0:1;
}

bool Damage(LPCHARACTER victim,LPCHARACTER attacker,int damage) {
    auto it=owner.find(victim->GetVID());if(it==owner.end())return false;
    Squad& s=*it->second.first;Bot& b=s.bots[it->second.second];if(b.dead || !attacker || (s.round?wars::AttackRule(attacker,victim):Rule(attacker,victim))!=1)return true;
    damage=std::max(1,damage);victim->UpdateLastCombatTime();attacker->UpdateLastCombatTime();
    if(attacker->IsPC())truce.erase(attacker->GetPlayerID());                         // whoever strikes gives up the truce
    b.hurt+=damage/static_cast<float>(std::max(1,victim->GetMaxHP()));
    if(damage>=victim->GetHP()) {
        auto other=owner.find(attacker->GetVID());if(other!=owner.end()) {++other->second.first->kills;Talk(*other->second.first,other->second.first->bots[other->second.second],KILL,victim);}
        Defeat(s,b,victim,attacker);return true;
    }
    victim->PointChange(POINT_HP,-damage);victim->BroadcastTargetPacket();return true;
}

void PlayerKilled(LPCHARACTER player,LPCHARACTER killer) {
    if(!player || !player->IsPC() || !IsBot(killer))return;
    Squad& s=*owner[killer->GetVID()].first;++s.kills;truce[player->GetPlayerID()]=Now()+cfg.truceSeconds;
    Talk(s,s.bots[owner[killer->GetVID()].second],KILL,player);
    sys_log(0,"ESCUADRON %d abate a %s; tregua de %d s",s.id,player->GetName(),cfg.truceSeconds);
}

void Command(LPCHARACTER ch,const char* argument) {
    if(!ch)return;std::istringstream input(argument?argument:"");std::string word;input>>word;
    if(!ready || !brain.Ready()) {ch->ChatPacket(CHAT_TYPE_INFO,"Los escuadrones no están disponibles en este mapa.");return;}
    if(word=="fin") {int n=0;for(size_t i=list.size();i-->0;)if(list[i]->map==ch->GetMapIndex() && !list[i]->round) {Disband(i,"retirado por un administrador");++n;}ch->ChatPacket(CHAT_TYPE_INFO,"Escuadrones retirados: %d.",n);return;}
    if(word=="estado") {
        for(auto& s:list)if(s->map==ch->GetMapIndex()) {
            int alive=0;float d=1e9f;for(auto& b:s->bots)if(!b.dead)if(auto* c=Find(b.vid)) {++alive;d=std::min(d,Meters(c,ch));}
            ch->ChatPacket(CHAT_TYPE_INFO,"%s: %d de %d vivos, a %d m.",EMPIRE[s->empire],alive,s->size,alive?static_cast<int>(d):-1);
        }
        ch->ChatPacket(CHAT_TYPE_INFO,"Escuadrones en este núcleo: %d.",static_cast<int>(list.size()));return;
    }
    int empire=word.empty()?1+(ch->GetEmpire()+number(0,1))%3:atoi(word.c_str());
    if(empire<1 || empire>3) {ch->ChatPacket(CHAT_TYPE_INFO,"Uso: /escuadron [1 Shinsoo, 2 Chunjo, 3 Jinno, estado, fin]");return;}
    if(list.size()>=12) {ch->ChatPacket(CHAT_TYPE_INFO,"Ya hay demasiados escuadrones.");return;}
    std::vector<LPCHARACTER> here;CHARACTER_MANAGER::instance().for_each_pc([&](LPCHARACTER pc){if(pc->GetDesc() && pc->GetMapIndex()==ch->GetMapIndex())here.push_back(pc);});
    if(!Raid(ch,empire,here))ch->ChatPacket(CHAT_TYPE_INFO,"No hay un lugar adecuado para el escuadrón en esta zona.");
}

void Tick() {
    if(g_bAuthServer)return;
    const DWORD ms=get_dword_time();if(ms-lastTick<100)return;lastTick=ms;
    if(!ready) {static DWORD last=0;if(ms-last<250)return;last=ms;Init();return;}
    if(!(g_bChannel==99?warBrain:brain).Ready())return;
    const int now=Now();if(testing)SelfTest(now);
    static int recruitAt=0;const bool recruit=cfg.active && g_bChannel!=99 && now>=recruitAt;if(!lines.empty())Utter();if(list.empty() && !recruit)return;
    std::unordered_map<long,std::vector<LPCHARACTER>> byMap;
    CHARACTER_MANAGER::instance().for_each_pc([&](LPCHARACTER ch){if(ch->GetDesc() && !ch->IsWarBot())byMap[ch->GetMapIndex()].push_back(ch);});
    for(size_t i=list.size();i-->0;) {if(const char* why=Live(*list[i],byMap[list[i]->map],now,ms))Disband(i,why);}
    if(now>=reportAt) {reportAt=now+30;for(auto& s:list)Report(*s,"sigue activo");for(auto it=truce.begin();it!=truce.end();)it=it->second<=now?truce.erase(it):std::next(it);}
    if(recruit) {recruitAt=now+3;Recruit(byMap,now);}
}

void Shutdown() {
    for(auto& s:list)for(auto& b:s->bots)Drop(b);
    list.clear();owner.clear();lines.clear();ready=false;tries=0;
}

void Heard(LPCHARACTER speaker,const char* text) {if(speaker && text && *text && cfg.chat && !list.empty())Answer(speaker,text,0);}

// ------------------------------------------------------------------------------------------------ guild wars
bool WarReady() {return ready && warBrain.Ready();}
void Character(Fighter& f,int tone) {
    constexpr float BRAVE[TONES]={.9f,.7f,.6f,.45f,.15f},LOYAL[TONES]={.25f,.4f,.7f,.95f,.6f};
    f.tone=std::clamp(tone,0,TONES-1);f.brave=std::clamp(BRAVE[f.tone]+number(-12,12)/100.f,0.f,1.f);f.loyal=std::clamp(LOYAL[f.tone]+number(-12,12)/100.f,0.f,1.f);
}
void Enlist(int round,int team,int empire,long map,long x,long y,const std::string& guild,const std::string& rival,const std::vector<Fighter>& roster,int field) {
    if(roster.empty() || field<=0)return;Squad* s=nullptr;for(auto& o:list)if(o->round==round && o->team==team)s=o.get();
    if(!s) {
        auto n=std::make_unique<Squad>();n->id=++serial;n->round=round;n->team=team;n->empire=empire;n->map=map;n->x=x;n->y=y;n->guild=guild;n->rival=rival;n->roster=roster;n->born=n->seenAt=Now();n->fighting=false;
        list.push_back(std::move(n));s=list.back().get();
    }
    const size_t want=std::min<size_t>(std::min(field,6),roster.size());
    while(s->bots.size()<want) {Bot b;b.f=s->roster[s->next++%s->roster.size()];s->bots.push_back(b);if(!SpawnBot(*s,static_cast<int>(s->bots.size())-1,x,y))s->bots.back().dead=true;}
    s->size=static_cast<int>(s->bots.size());
}
void Fight(int round,bool on) {
    for(auto& s:list)if(s->round==round && s->fighting!=on) {
        s->fighting=on;if(on) {s->sayAt=0;TalkAny(*s,START);}else for(auto& b:s->bots)if(!b.dead)if(auto* c=Find(b.vid))Halt(c);
    }
}
void Lead(int round,int score0,int score1) {
    for(auto& s:list)if(s->round==round) {
        s->lead=s->team?score1-score0:score0-score1;const int step=s->lead/4;
        if(step!=s->cheered) {const bool up=step>s->cheered;s->cheered=step;if(s->lead>=4 && up)TalkAny(*s,WINNING);if(s->lead<=-4 && !up)TalkAny(*s,LOSING);}
    }
}
void Finale(int round,int winner) {
    Fight(round,false);for(auto& s:list)if(s->round==round) {s->cheered=1;if(winner>=0)for(int i=0;i<2;++i) {s->sayAt=0;TalkAny(*s,winner==s->team?VICTORY:DEFEAT);}}
}
void Dismiss(int round) {
    for(size_t i=list.size();i-->0;)if(list[i]->round==round) {Report(*list[i],"acaba la guerra");for(auto& b:list[i]->bots)Drop(b);list.erase(list.begin()+i);}
}
int WarTeam(LPCHARACTER ch,int round) {Squad* s=nullptr;return ch && ch->IsWarBot() && Self(ch,&s) && s->round==round && round?s->team:-1;}
void WarKill(LPCHARACTER killer,LPCHARACTER player) {Squad* s=nullptr;if(auto* b=Self(killer,&s)) {++s->kills;Talk(*s,*b,KILL,player);}}
}
