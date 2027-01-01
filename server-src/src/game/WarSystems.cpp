#include "stdafx.h"
#include "WarSystems.h"
#include "FieldPatrols.h"
#include "SquadAI.h"
#include "GuildLadder.h"
#include "char.h"
#include "char_manager.h"
#include "config.h"
#include "db.h"
#include "desc.h"
#include "guild.h"
#include "guild_manager.h"
#include "war_map.h"
#include "questmanager.h"
#include "questpc.h"
#include "sectree_manager.h"
#include "sectree.h"
#include "utils.h"
#include "motion.h"
#include "packet_structs.h"
#include "start_position.h"
#include "gm.h"
#include "cmd.h"
#include "affect.h"
#include <array>
#include <sstream>
#include <unordered_map>

namespace wars {
namespace {
using Row=std::vector<std::string>;
using Rows=std::vector<Row>;
std::unique_ptr<SQLMsg> Query(const std::string& sql) { return DBManager::instance().DirectQuery("%s",sql.c_str()); }
Rows Select(const std::string& sql) {
    auto msg=Query(sql); Rows out;
    if(!msg || msg->uiSQLErrno || !msg->Get()->pSQLResult) return out;
    auto* res=msg->Get()->pSQLResult;
    while(auto row=mysql_fetch_row(res)) { Row r; for(unsigned i=0;i<mysql_num_fields(res);++i)r.emplace_back(row[i]?row[i]:"0");out.push_back(std::move(r)); }
    return out;
}
bool Exec(const std::string& sql) { auto m=Query(sql);return m && !m->uiSQLErrno; }
bool Changed(const std::string& sql) { auto m=Query(sql);return m && !m->uiSQLErrno && m->Get()->uiAffectedRows==1; }
std::string N(long long n) {return std::to_string(n);}
int I(const Row& r,size_t i) {return i<r.size()?atoi(r[i].c_str()):0;}
int Now() {return static_cast<int>(get_global_time());}
bool Loaded(LPCHARACTER ch) {auto* pc=quest::CQuestManager::instance().GetPCForce(ch->GetPlayerID());return pc && pc->IsLoaded();}
struct Bot {
    DWORD guild=0,vid=0; long map=0; int slot=0,job=0,level=40,ht=50,iq=50,st=50,dx=50;
    int ranks[3]={1,1,1},version=1,team=0,round=0,deadUntil=0,skillReady[3]={},state=0;
    DWORD attackAt=0,target=0; long homeX=0,homeY=0; int idleAt=0,casts=0,hits=0;
};
struct Member {int pid=0,team=0,lives=3,kills=0,exitMap=0,exitX=0,exitY=0,recover=0,protect=0;};
struct Round {
    int id=0,kind=0,warmup=0,finish=0,target=0,score[3]={}; long map=0; DWORD guild[2]={};
    std::unordered_map<DWORD,Member> members; bool botsStarted=false,ended=false;int cleanup=0;
    int empire=1,over=0,won=-1,alone=0;long ax=0,ay=0,bx=0,by=0;      // kind 3: a guild against one of the ladder
};
std::unordered_map<int,Round> rounds;
std::vector<Bot> bots;
std::unordered_map<DWORD,bool> panels;
int winner=0,winnerUntil=0,lastPoll=0,lastSecond=0;
bool initialized=false;
bool Central() {return g_bChannel==99 && SECTREE_MANAGER::instance().GetMap(MAP_INDEX);}
Round* Match(long map) {for(auto& [id,r]:rounds)if(r.map==map && !r.ended)return &r;return nullptr;}
Bot* Brain(LPCHARACTER ch) {if(!ch || !ch->IsWarBot())return nullptr;for(auto& b:bots)if(b.vid==ch->GetVID())return &b;return nullptr;}
int HP(const Bot& b) {return 4000+b.level*80+b.ht*70;}
int Attack(const Bot& b) {return 100+b.level*3+b.st*9+b.dx*3;}
int Defense(const Bot& b) {return 30+b.level+b.ht*3+b.dx;}
std::vector<Bot> Roster(DWORD guild) {
    std::vector<Bot> out;
    for(auto& row:Select("SELECT slot,class,level,ht,iq,st,dx,r1,r2,r3,version FROM war_bot WHERE guild_id="+N(guild)+" ORDER BY slot")) {
        Bot b;b.guild=guild;b.slot=I(row,0);b.job=I(row,1);b.level=I(row,2);b.ht=I(row,3);b.iq=I(row,4);b.st=I(row,5);b.dx=I(row,6);
        for(int k=0;k<3;++k)b.ranks[k]=I(row,7+k);b.version=I(row,10);out.push_back(b);
    }return out;
}
bool Position(long map,long x,long y,PIXEL_POSITION& p,int radius=2200) {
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
void Spawn(Bot& b) {
    PIXEL_POSITION p{};if(!Position(b.map,b.homeX+(b.slot%3)*100,b.homeY+(b.slot/3)*100,p))return;
    auto* actor=CHARACTER_MANAGER::instance().SpawnMob(20084,b.map,p.x,p.y,0,false,0,false);if(!actor)return;
    actor->ConfigureWarBot(b.job);actor->SetGuild(CGuildManager::instance().TouchGuild(b.guild));actor->SetPKMode(PK_MODE_FREE);
    const char* names[4]={"Guerrero","Ninja","Sura","Chaman"};
    actor->SetName((std::string("[Bot] ")+names[b.job]+" "+N(b.slot+1)).c_str());
    actor->SetLevel(b.level);actor->SetMaxHP(HP(b));actor->SetHP(HP(b));actor->SetPoint(POINT_DEF_GRADE,Defense(b));
    actor->SetPoint(POINT_ATT_GRADE,Attack(b));actor->SetPoint(POINT_MOV_SPEED,150);actor->SetPoint(POINT_ATT_SPEED,110);
    actor->SetEmpire(1+b.team);actor->SetPart(PART_MAIN,11209+b.job*200);
    actor->SetPart(PART_WEAPON,b.job==1?1009:(b.job==3?5009:19));
    if(!actor->Show(b.map,p.x,p.y,0)) {M2_DESTROY_CHARACTER(actor);return;}
    b.vid=actor->GetVID();b.target=0;b.state=0;b.deadUntil=0;actor->StartStateMachine();
}
void RemoveBots(long map) {
    for(auto& b:bots)if(b.map==map && b.vid) {if(auto* c=CHARACTER_MANAGER::instance().Find(b.vid))M2_DESTROY_CHARACTER(c);b.vid=0;}
    bots.erase(std::remove_if(bots.begin(),bots.end(),[map](const Bot& b){return b.map==map;}),bots.end());
}
void AddBots(long map,DWORD guild,int team,int round,long x,long y) {
    for(auto b:Roster(guild)) {b.map=map;b.team=team;b.round=round;b.homeX=x;b.homeY=y;bots.push_back(b);Spawn(bots.back());}
}
void Save(Member& m,int round) {Exec("UPDATE war_member SET lives="+N(m.lives)+",kills="+N(m.kills)+" WHERE round_id="+N(round)+" AND pid="+N(m.pid));}
void RestorePK(LPCHARACTER ch,bool clear=true) {
    const int flag=ch->GetQuestFlag("war_campaign.pk");
    if(flag) {ch->SetPKMode(std::clamp(flag-1,0,4));if(clear)ch->SetQuestFlag("war_campaign.pk",0);}
}
void Home(LPCHARACTER ch,Member* m=nullptr) {
    ch->SetPosition(POS_STANDING);ch->PointChange(POINT_HP,ch->GetMaxHP()-ch->GetHP());ch->PointChange(POINT_SP,ch->GetMaxSP()-ch->GetSP());RestorePK(ch);
    ch->ChatPacket(CHAT_TYPE_COMMAND,"WarHUD 0 0 0 0 0 0 0 0 0 0");
    if(m && m->exitMap>0 && m->exitMap<10000)ch->WarpSet(m->exitX,m->exitY,m->exitMap);
    else {int map=ch->GetQuestFlag("war_campaign.exit_map"),x=ch->GetQuestFlag("war_campaign.exit_x"),y=ch->GetQuestFlag("war_campaign.exit_y");
        if(map>0 && map<10000)ch->WarpSet(x,y,map);else ch->WarpSet(EMPIRE_START_X(ch->GetEmpire()),EMPIRE_START_Y(ch->GetEmpire()));}
}
bool MemberAt(Round& r,LPCHARACTER ch) {
    if(!ch || !ch->IsPC() || !Loaded(ch))return false;
    auto it=r.members.find(ch->GetPlayerID());if(it!=r.members.end())return it->second.lives>0;
    auto rows=Select("SELECT team,lives,kills,exit_map,exit_x,exit_y FROM war_member WHERE round_id="+N(r.id)+" AND pid="+N(ch->GetPlayerID()));
    if(rows.empty())return false;
    auto& row=rows[0];Member m;m.pid=ch->GetPlayerID();m.team=I(row,0);m.lives=I(row,1);m.kills=I(row,2);m.exitMap=I(row,3);m.exitX=I(row,4);m.exitY=I(row,5);m.protect=Now()+5;
    r.members.emplace(m.pid,m);ch->SetPKMode(PK_MODE_FREE);return m.lives>0;
}
int Team(LPCHARACTER ch,Round& r) {
    if(auto* b=Brain(ch))return b->round==r.id?b->team:-1;
    const int squad=squads::WarTeam(ch,r.id);if(squad>=0)return squad;
    if(!MemberAt(r,ch))return -1;
    return r.members[ch->GetPlayerID()].team;
}
void Score(Round& r,int team) {
    if(team<0 || team>=(r.kind==2?3:2))return;
    ++r.score[team];Exec("UPDATE war_round SET score"+N(team)+"="+N(r.score[team])+" WHERE id="+N(r.id));
    if(r.kind==3)squads::Lead(r.id,r.score[0],r.score[1]);
}
void Respawn(LPCHARACTER ch,Round& r,Member& m) {
    PIXEL_POSITION p{};if(!Position(r.map,STARTS[m.team][0],STARTS[m.team][1],p))return;
    m.recover=0;m.protect=Now()+5;ch->SetPosition(POS_STANDING);ch->SetPKMode(PK_MODE_FREE);
    ch->PointChange(POINT_HP,ch->GetMaxHP()-ch->GetHP());ch->PointChange(POINT_SP,ch->GetMaxSP()-ch->GetSP());
    ch->Show(r.map,p.x,p.y,0);ch->UpdatePacket();ch->ReviveInvisible(5);
}
int NextEmpireTime() {
    const std::string hours="SELECT UNIX_TIMESTAMP(CONVERT_TZ(CASE WHEN TIME(t)< '"+N(EMPIRE_HOURS[0])+":00:00' THEN CONCAT(DATE(t),' "+N(EMPIRE_HOURS[0])+":00:00') WHEN TIME(t)< '"+N(EMPIRE_HOURS[1])+":00:00' THEN CONCAT(DATE(t),' "+N(EMPIRE_HOURS[1])+":00:00') ELSE CONCAT(DATE(t)+INTERVAL 1 DAY,' "+N(EMPIRE_HOURS[0])+":00:00') END,'America/Tijuana','UTC')) FROM (SELECT CONVERT_TZ(UTC_TIMESTAMP(),'UTC','America/Tijuana') t) z";
    auto rows=Select(hours);return rows.empty()?Now()+43200:I(rows[0],0);
}
void Finish(Round& r,bool cancel=false) {
    if(r.ended)return;r.ended=true;r.cleanup=Now()+30;int best=-1,high=0,count=0;bool tie=false;
    std::set<int> teams;for(auto& [pid,m]:r.members)teams.insert(m.team);
    for(int t=0;t<(r.kind==2?3:2);++t) {if(r.score[t]>high){high=r.score[t];best=t;tie=false;}else if(r.score[t]==high && high)tie=true;}
    if(cancel || tie || teams.size()<2 || high==0)best=-1;
    if(r.kind==3)best=cancel?-1:r.won;
    const DWORD win=best<0?0:(r.kind==2?best+1:r.guild[best]);
    Exec("UPDATE war_round SET status="+N(cancel?4:3)+",winner="+N(win)+" WHERE id="+N(r.id));
    if(r.kind==2 && win) {winner=win;winnerUntil=NextEmpireTime();Exec("UPDATE war_global SET winner="+N(win)+",winner_until="+N(winnerUntil)+" WHERE id=1");
        quest::CQuestManager::instance().RequestSetEventFlag("campaign_empire_winner",winner);
        BroadcastNotice("Guerra de imperios terminada. El imperio vencedor recibe +20% EXP, drop y Yang hasta la siguiente guerra.");}
    std::vector<LPCHARACTER> players;CHARACTER_MANAGER::instance().for_each_pc([&](LPCHARACTER ch){if(ch->GetMapIndex()==r.map)players.push_back(ch);});
    for(auto* ch:players) {if(r.kind!=3 || cancel)ch->ChatPacket(CHAT_TYPE_INFO,win?"Guerra terminada. Equipo ganador: %u.":"Guerra terminada sin ganador.",win);auto it=r.members.find(ch->GetPlayerID());Home(ch,it==r.members.end()?nullptr:&it->second);}
    RemoveBots(r.map);squads::Dismiss(r.id);
}
// Where the guild of the ladder waits: 40 to 55 m from the players, on open ground with an almost straight path.
bool Camp(long map,const PIXEL_POSITION& from,PIXEL_POSITION& out) {
    constexpr int HALF=42,SIDE=HALF*2+1,CELL=200;std::vector<int> cost(SIDE*SIDE,-1),queue{HALF*SIDE+HALF},good;cost[queue[0]]=0;
    auto pass=[&](int c){const long x=from.x+(c%SIDE-HALF)*CELL,y=from.y+(c/SIDE-HALF)*CELL;auto* tree=SECTREE_MANAGER::instance().Get(map,x,y);return tree && !(tree->GetAttribute(x,y)&(ATTR_BLOCK|ATTR_OBJECT|ATTR_BANPK));};
    for(size_t h=0;h<queue.size();++h) {
        const int c=queue[h],x=c%SIDE,y=c/SIDE;const double d=std::hypot(x-HALF,y-HALF)*CELL;
        if(d>=4000 && d<=5500 && cost[c]*CELL<=d*1.5) {
            bool open=x>1 && y>1 && x<SIDE-2 && y<SIDE-2;for(int j=-2;j<=2 && open;++j)for(int i=-2;i<=2 && open;++i)open=pass(c+j*SIDE+i);if(open)good.push_back(c);
        }
        const int step[4]={1,-1,SIDE,-SIDE};for(int k=0;k<4;++k) {const int n=c+step[k];if((k==0 && x==SIDE-1) || (k==1 && x==0) || n<0 || n>=SIDE*SIDE || cost[n]>=0 || !pass(n))continue;cost[n]=cost[c]+1;queue.push_back(n);}
    }
    if(good.empty())return false;const int c=good[number(0,static_cast<int>(good.size())-1)];return Position(map,from.x+(c%SIDE-HALF)*CELL,from.y+(c/SIDE-HALF)*CELL,out);
}
int Create(int kind,DWORD g0=0,DWORD g1=0) {
    const long map=SECTREE_MANAGER::instance().CreatePrivateMap(MAP_INDEX);if(!map)return 0;
    PIXEL_POSITION p[3]{};for(int i=0;i<(kind==2?3:2);++i)if(!Position(map,STARTS[i][0],STARTS[i][1],p[i])){SECTREE_MANAGER::instance().DestroyPrivateMap(map);return 0;}
    if(kind==3 && !Camp(map,p[0],p[1]))sys_err("GREMIOS IA: sin sitio cercano para el rival; se usa la salida lejana");
    const int warm=Now()+(kind==3?ladder::Rule().warmup:WARMUP_SECONDS),finish=warm+(kind==3?ladder::Rule().battle:BATTLE_SECONDS),target=kind==3?ladder::Rule().target:kind==2?EMPIRE_TARGET:GUILD_TARGET;
    auto msg=Query("INSERT INTO war_round (kind,guild0,guild1,map_index,warmup_end,finish,target,created,x0,y0,x1,y1,x2,y2) VALUES ("+N(kind)+","+N(g0)+","+N(g1)+","+N(map)+","+N(warm)+","+N(finish)+","+N(target)+","+N(Now())+","+N(p[0].x)+","+N(p[0].y)+","+N(p[1].x)+","+N(p[1].y)+","+N(p[2].x)+","+N(p[2].y)+")");
    if(!msg || msg->uiSQLErrno || !msg->Get()->uiInsertID) {SECTREE_MANAGER::instance().DestroyPrivateMap(map);return 0;}
    Round r;r.id=msg->Get()->uiInsertID;r.kind=kind;r.guild[0]=g0;r.guild[1]=g1;r.map=map;r.warmup=warm;r.finish=finish;r.target=target;r.ax=p[0].x;r.ay=p[0].y;r.bx=p[1].x;r.by=p[1].y;rounds.emplace(r.id,r);return r.id;
}
std::string GuildName(DWORD id) {auto row=Select("SELECT name FROM guild WHERE id="+N(id));return row.empty()?"Gremio":row[0][0];}
const ladder::Guild* Rival(const Round& r) {return r.kind==3 && ladder::Load()?ladder::Find(static_cast<int>(r.guild[1]-ladder::BASE)):nullptr;}
std::string Joined(std::string s) {std::replace(s.begin(),s.end(),' ','_');return s;}
// Challenges arrive from any core through the database; the matches live in the central one.
void Challenges() {
    if(!ladder::Load())return;
    for(auto& row:Select("SELECT guild_id,rival,empire,created FROM war_ai_challenge")) {
        const DWORD gid=I(row,0);const auto* rival=ladder::Find(I(row,1));Exec("DELETE FROM war_ai_challenge WHERE guild_id="+N(gid));
        if(!rival || I(row,3)<Now()-60)continue;
        if(!squads::WarReady()) {sys_err("GREMIOS IA: desafio de %u descartado, la red no esta cargada",gid);continue;}
        bool busy=false;for(auto& [id,r]:rounds)if(!r.ended && r.kind!=2 && (r.guild[0]==gid || r.guild[1]==gid))busy=true;if(busy)continue;
        const int id=Create(3,gid,ladder::BASE+rival->id);if(!id) {sys_err("GREMIOS IA: no se pudo abrir la partida de %u",gid);continue;}
        rounds[id].empire=std::clamp(I(row,2),1,3);sys_log(0,"GREMIOS IA: partida %d, gremio %u contra %s, rival en %ld,%ld",id,gid,rival->name.c_str(),rounds[id].bx,rounds[id].by);
        BroadcastNotice((GuildName(gid)+" desafia a "+rival->name+" ("+ladder::Division(rival->division)+"). Sus miembros pueden entrar desde Guerras.").c_str());
    }
}
// The hired fighters of a guild use the same network as their rivals in these matches.
std::vector<squads::Fighter> Hired(DWORD guild) {
    const char* names[4]={"Guerrero","Ninja","Sura","Chaman"};std::vector<squads::Fighter> out;
    for(auto& b:Roster(guild)) {
        auto f=ladder::Ordinary(b.level,b.job);f.name=std::string(names[b.job])+" "+N(b.slot+1);f.hp=HP(b);f.att=Attack(b)+(b.job==3?b.iq*3:0);f.def=Defense(b);f.rank=std::clamp(b.ranks[0],1,20);
        squads::Character(f,b.slot%5);out.push_back(f);
    }return out;
}
void Conclude(Round& r,bool abandoned) {
    const auto* rival=Rival(r);r.won=abandoned || r.score[1]>r.score[0]?1:r.score[0]>r.score[1]?0:-1;r.over=Now()+8;squads::Finale(r.id,r.won);
    sys_log(0,"GREMIOS IA: partida %d termina %d-%d ganador=%d abandono=%d",r.id,r.score[0],r.score[1],r.won,abandoned?1:0);if(!rival)return;
    const auto result=ladder::Settle(r.guild[0],*rival,r.won);
    CHARACTER_MANAGER::instance().for_each_pc([&](LPCHARACTER ch) {
        if(ch->GetMapIndex()!=r.map)return;
        if(r.won<0) {ch->ChatPacket(CHAT_TYPE_INFO,"Empate contra %s. La clasificación no cambia.",rival->name.c_str());return;}
        ch->ChatPacket(CHAT_TYPE_INFO,"%s contra %s: %d a %d. Clasificación: %+d puntos.",r.won?"Derrota":"Victoria",rival->name.c_str(),r.score[0],r.score[1],result.delta);
        if(result.prize)ch->ChatPacket(CHAT_TYPE_INFO,"El fondo de guerra recibe %d Yang.",result.prize);
        if(result.unlocked && rival->division<6)ch->ChatPacket(CHAT_TYPE_INFO,"División %s desbloqueada.",ladder::Division(rival->division+1));
    });
    if(r.won==0)BroadcastNotice((GuildName(r.guild[0])+" ha vencido a "+rival->name+" ("+ladder::Division(rival->division)+").").c_str());
}
// One second in a match against the ladder. Returns false when it is over.
bool LadderTick(Round& r) {
    const auto* rival=Rival(r);if(!rival) {Finish(r,true);return false;}
    if(r.over) {if(Now()>=r.over) {Finish(r);return false;}return true;}
    int here=0;CHARACTER_MANAGER::instance().for_each_pc([&](LPCHARACTER ch){if(ch->GetMapIndex()==r.map && MemberAt(r,ch))++here;});
    if(here)r.alone=0;else if(!r.alone)r.alone=Now();
    if(r.members.empty()) {if(Now()>=r.warmup+60) {Finish(r,true);return false;}return true;}        // nobody came: the ladder does not change
    if(Now()>=r.finish || r.score[0]>=r.target || r.score[1]>=r.target || (r.alone && Now()>=r.warmup && Now()-r.alone>=60)) {Conclude(r,r.alone && Now()-r.alone>=60);return true;}
    const std::string mine=GuildName(r.guild[0]);int hired=0;
    if(Now()>=r.warmup && !r.botsStarted) {const auto team=Hired(r.guild[0]);squads::Enlist(r.id,0,r.empire,r.map,r.ax,r.ay,mine,rival->name,team,static_cast<int>(team.size()));}
    if(Now()>=r.warmup) {static std::unordered_map<int,int> counted;if(!r.botsStarted)counted[r.id]=static_cast<int>(Roster(r.guild[0]).size());hired=counted[r.id];}
    squads::Enlist(r.id,1,r.empire%3+1,r.map,r.bx,r.by,rival->name,mine,ladder::Roster(*rival),std::max(ladder::Rule().field,here+hired));
    if(Now()>=r.warmup && !r.botsStarted) {r.botsStarted=true;squads::Fight(r.id,true);}
    return true;
}
void StartEmpires() {
    for(auto& [id,r]:rounds)if(!r.ended && r.kind==2)return;
    if(Create(2)) {winner=0;winnerUntil=0;Exec("UPDATE war_global SET winner=0,winner_until=0 WHERE id=1");quest::CQuestManager::instance().RequestSetEventFlag("campaign_empire_winner",0);BroadcastNotice("Guerra de imperios: entrada abierta durante 3 minutos. Abre Guerras con F8. Cada jugador tiene tres vidas.");}
}
void StartGuilds() {
    auto rows=Select("SELECT guild_id FROM war_signup ORDER BY joined,guild_id");
    for(size_t i=0;i+1<rows.size();i+=2) {
        const DWORD a=I(rows[i],0),b=I(rows[i+1],0);
        if(Create(1,a,b)){Exec("DELETE FROM war_signup WHERE guild_id IN ("+N(a)+","+N(b)+")");BroadcastNotice("Guerras de clanes: emparejamiento listo. Los gremios inscritos pueden entrar desde F8.");}
    }
}
void Poll() {
    auto row=Select("SELECT winner,winner_until FROM war_global WHERE id=1");if(!row.empty()){winner=I(row[0],0);winnerUntil=I(row[0],1);}
    if(!Central())return;
    if(!initialized) {if(ladder::Load())Exec("DELETE FROM war_ai_challenge");Exec("UPDATE war_round SET status=4 WHERE status IN (1,2)");initialized=true;}
    auto time=Select("SELECT DATE_FORMAT(t,'%Y%m%d%H'),HOUR(t),MINUTE(t) FROM (SELECT CONVERT_TZ(UTC_TIMESTAMP(),'UTC','America/Tijuana') t) z");
    if(time.empty() || time[0][0]=="0" || I(time[0],2)>1)return;
    const auto key=time[0][0];int h=I(time[0],1);
    if(h==GUILD_HOURS[0] || h==GUILD_HOURS[1]) {if(Changed("UPDATE war_global SET guild_slot="+key+" WHERE id=1 AND guild_slot<>"+key))StartGuilds();}
    if(h==EMPIRE_HOURS[0] || h==EMPIRE_HOURS[1]) {if(Changed("UPDATE war_global SET empire_slot="+key+" WHERE id=1 AND empire_slot<>"+key))StartEmpires();}
}
void Hud(LPCHARACTER ch,Round& r,Member& m) {
    ch->ChatPacket(CHAT_TYPE_COMMAND,"WarHUD %d %d %d %d %d %d %d %d %d %d",r.kind,m.team,m.lives,r.score[0],r.score[1],r.score[2],r.target,std::max(0,r.finish-Now()),std::max(0,r.warmup-Now()),std::max(0,m.recover-Now()));
    if(const auto* rival=Rival(r))ch->ChatPacket(CHAT_TYPE_COMMAND,"WarRival %d %s",rival->division,Joined(rival->name).c_str());
}
void Panel(LPCHARACTER ch) {
    if(!Loaded(ch))return;auto* guild=ch->GetGuild();DWORD gid=guild?guild->GetID():0;long long fund=0;
    if(gid){auto row=Select("SELECT gold FROM war_fund WHERE guild_id="+N(gid));if(!row.empty())fund=_atoi64(row[0][0].c_str());}
    const bool leader=guild && guild->GetMasterPID()==ch->GetPlayerID();
    auto queue=gid?Select("SELECT guild_id FROM war_signup WHERE guild_id="+N(gid)):Rows{};
    ch->ChatPacket(CHAT_TYPE_COMMAND,"WarState %u %d %lld %d %d %d %d",gid,leader?1:0,fund,queue.empty()?0:1,EmpireBonus(ch),ch->GetEmpire(),ch->GetGold());
    ch->ChatPacket(CHAT_TYPE_COMMAND,"WarBotsClear");
    for(auto& b:Roster(gid))ch->ChatPacket(CHAT_TYPE_COMMAND,"WarBotRow %d %d %d %d %d %d %d %d %d %d %d %d %d %d",b.slot,b.job,b.level,b.ht,b.iq,b.st,b.dx,b.ranks[0],b.ranks[1],b.ranks[2],b.version,HP(b),Attack(b),Defense(b));
    auto rows=Select("SELECT id,kind,guild0,guild1,map_index,warmup_end,finish,target,score0,score1,score2 FROM war_round WHERE status IN (1,2) AND (kind=2 OR guild0="+N(gid)+" OR guild1="+N(gid)+") ORDER BY id DESC LIMIT 6");
    ch->ChatPacket(CHAT_TYPE_COMMAND,"WarRoundsClear");
    if(ladder::Load())for(auto& r:rows)if(I(r,1)==3)if(const auto* rival=ladder::Find(I(r,3)-static_cast<int>(ladder::BASE)))
        ch->ChatPacket(CHAT_TYPE_COMMAND,"WarRoundName %d %d %s",I(r,0),rival->division,Joined(rival->name).c_str());
    for(auto& r:rows)ch->ChatPacket(CHAT_TYPE_COMMAND,"WarRoundRow %d %d %d %d %d %d %d %d %d",I(r,0),I(r,1),I(r,2),I(r,3),std::max(0,I(r,5)-Now()),std::max(0,I(r,6)-Now()),I(r,8),I(r,9),I(r,10));
}
bool GuildFighting(CGuild* guild) {
    if(!guild)return false;if(guild->UnderAnyWar())return true;
    return !Select("SELECT id FROM war_round WHERE status IN (1,2) AND kind IN (1,3) AND (guild0="+N(guild->GetID())+" OR guild1="+N(guild->GetID())+") LIMIT 1").empty();
}
int Cost(const Bot& b,int field) {
    long long cost=0;
    if(field==0)cost=2000000LL*(b.level/10+1)*(b.level/10+1);
    if(field>=1 && field<=4) {const int values[4]={b.ht,b.iq,b.st,b.dx};int n=values[field-1]/5+1;cost=1000000LL*n*n;}
    if(field>=5 && field<=7)cost=5000000LL*b.ranks[field-5]*b.ranks[field-5];
    return static_cast<int>(std::min<long long>(1500000000,cost));
}
void Economy(LPCHARACTER ch,const std::string& action,std::istringstream& input) {
    auto* guild=ch->GetGuild();if(!guild)return;const DWORD gid=guild->GetID();
    if(!ch->CanHandleItem() || ch->IsDead() || get_dword_time()-ch->GetLastCombatTime()<10000)return;
    if(action=="donate") {
        int gold=0;if(!(input>>gold)||gold<1000 || gold>1000000000 || ch->GetGold()<gold)return;
        Exec("INSERT IGNORE INTO war_fund (guild_id) VALUES ("+N(gid)+")");
        if(Changed("UPDATE war_fund SET gold=gold+"+N(gold)+" WHERE guild_id="+N(gid)+" AND gold+"+N(gold)+"<=2000000000")) {ch->PointChange(POINT_GOLD,-gold);ch->Save();}
        return;
    }
    if(guild->GetMasterPID()!=ch->GetPlayerID()) {ch->ChatPacket(CHAT_TYPE_INFO,"Solo el lider puede comprar, mejorar o inscribir al gremio.");return;}
    if(action=="queue") {if(GuildFighting(guild))return;Exec("INSERT IGNORE INTO war_signup (guild_id,joined) VALUES ("+N(gid)+","+N(Now())+")");return;}
    if(action=="unqueue") {Exec("DELETE FROM war_signup WHERE guild_id="+N(gid));return;}
    if(GuildFighting(guild)) {ch->ChatPacket(CHAT_TYPE_INFO,"La plantilla queda bloqueada mientras el gremio esta en guerra.");return;}
    int slot=-1,field=-1,version=-1;if(!(input>>slot>>field>>version)||slot<0||slot>=MAX_BOTS)return;
    auto roster=Roster(gid);int cost=0;std::string mutation;
    if(action=="buy") {
        if(field<0||field>3 || version!=0)return;
        for(auto& b:roster)if(b.slot==slot)return;
        cost=BOT_PURCHASE_BASE*(slot+1)*(slot+1);
        mutation="INSERT INTO war_bot (guild_id,slot,class) VALUES ("+N(gid)+","+N(slot)+","+N(field)+")";
    }else if(action=="upgrade") {
        auto it=std::find_if(roster.begin(),roster.end(),[slot](const Bot& b){return b.slot==slot;});if(it==roster.end() || it->version!=version || field<0 || field>7)return;
        const Bot& b=*it;cost=Cost(b,field);std::string column;int next=0;
        if(field==0) {if(b.level>=1000)return;column="level";next=std::min(1000,b.level+10);}
        else if(field<=4) {const char* names[]={"ht","iq","st","dx"};int v[]={b.ht,b.iq,b.st,b.dx};if(v[field-1]>=250)return;column=names[field-1];next=std::min(250,v[field-1]+5);}
        else {if(b.ranks[field-5]>=20)return;column="r"+N(field-4);next=b.ranks[field-5]+1;}
        mutation="UPDATE war_bot SET "+column+"="+N(next)+",version=version+1 WHERE guild_id="+N(gid)+" AND slot="+N(slot)+" AND version="+N(version);
    }else return;
    Exec("INSERT IGNORE INTO war_fund (guild_id) VALUES ("+N(gid)+")");
    if(!Exec("START TRANSACTION"))return;
    if(!Changed("UPDATE war_fund SET gold=gold-"+N(cost)+" WHERE guild_id="+N(gid)+" AND gold>="+N(cost))) {Exec("ROLLBACK");ch->ChatPacket(CHAT_TYPE_INFO,"El fondo de guerra necesita %d Yang.",cost);return;}
    if(!Changed(mutation)) {Exec("ROLLBACK");return;}
    if(!Exec("COMMIT")) {Exec("ROLLBACK");return;}
    ch->ChatPacket(CHAT_TYPE_INFO,"Plantilla del gremio actualizada. Coste: %d Yang del fondo de guerra.",cost);
}
void Join(LPCHARACTER ch,int id) {
    if(!Loaded(ch)||!ch->CanHandleItem()||ch->IsDead()||ch->IsObserverMode()||ch->IsRiding()||ch->IsPolymorphed()||ch->GetWarMap()||get_dword_time()-ch->GetLastCombatTime()<10000)return;
    if(ch->GetMapIndex()>=10000)return;
    auto rows=Select("SELECT kind,guild0,guild1,map_index,warmup_end,finish,x0,y0,x1,y1,x2,y2 FROM war_round WHERE id="+N(id)+" AND status IN (1,2)");if(rows.empty())return;
    auto& row=rows[0];const int kind=I(row,0),warmup=I(row,4),finish=I(row,5);int team=-1;
    if(finish<=Now())return;
    if(kind==2)team=ch->GetEmpire()-1;
    else if(auto* g=ch->GetGuild()){if(g->GetID()==I(row,1))team=0;else if(g->GetID()==I(row,2))team=1;}
    if(team<0||team>2)return;
    const long x=I(row,6+team*2),y=I(row,7+team*2);if(x<=0 || y<=0)return;
    auto member=Select("SELECT lives FROM war_member WHERE round_id="+N(id)+" AND pid="+N(ch->GetPlayerID()));
    if(member.empty() && kind!=3 && Now()>=warmup) {ch->ChatPacket(CHAT_TYPE_INFO,"La inscripcion de esta partida ya cerro.");return;}
    if(!member.empty() && I(member[0],0)==0) {ch->ChatPacket(CHAT_TYPE_INFO,"Agotaste tus tres vidas en esta partida.");return;}
    const int oldPK=ch->GetPKMode();
    if(member.empty()) {
        if(!Exec("INSERT INTO war_member (round_id,pid,team,lives,exit_map,exit_x,exit_y) VALUES ("+N(id)+","+N(ch->GetPlayerID())+","+N(team)+","+N(kind==2?EMPIRE_LIVES:255)+","+N(ch->GetMapIndex())+","+N(ch->GetX())+","+N(ch->GetY())+")"))return;
        ch->SetQuestFlag("war_campaign.exit_map",ch->GetMapIndex());ch->SetQuestFlag("war_campaign.exit_x",ch->GetX());ch->SetQuestFlag("war_campaign.exit_y",ch->GetY());
    }
    ch->SetQuestFlag("war_campaign.pk",oldPK+1);ch->Save();
    ch->WarpSet(x,y,I(row,3));
}
void Challenge(LPCHARACTER ch,int id) {
    auto* guild=ch->GetGuild();const auto* rival=ladder::Load()?ladder::Find(id):nullptr;if(!rival)return;
    if(!guild) {ch->ChatPacket(CHAT_TYPE_INFO,"Necesitas un gremio para desafiar.");return;}
    if(guild->GetMasterPID()!=ch->GetPlayerID()) {ch->ChatPacket(CHAT_TYPE_INFO,"Solo el lider del gremio puede desafiar.");return;}
    if(GuildFighting(guild)) {ch->ChatPacket(CHAT_TYPE_INFO,"Tu gremio ya tiene una guerra en curso.");return;}
    if(!ladder::Open(*rival,ladder::Get(0,guild->GetID()))) {ch->ChatPacket(CHAT_TYPE_INFO,"Antes debes vencer a un gremio de la división %s.",ladder::Division(rival->division-1));return;}
    if(Exec("REPLACE INTO war_ai_challenge (guild_id,rival,empire,created) VALUES ("+N(guild->GetID())+","+N(id)+","+N(ch->GetEmpire())+","+N(Now())+")"))
        ch->ChatPacket(CHAT_TYPE_INFO,"Desafío enviado a %s. Pulsa Entrar en la pestaña Guerras cuando aparezca la partida.",rival->name.c_str());
}
void BotsTick() {
    const int now=Now();
    for(auto& b:bots) {
        auto* actor=CHARACTER_MANAGER::instance().Find(b.vid);
        if(b.deadUntil) {if(actor && now>=b.deadUntil-BOT_RESPAWN_SECONDS+2){M2_DESTROY_CHARACTER(actor);b.vid=0;actor=nullptr;}if(now>=b.deadUntil)Spawn(b);continue;}
        if(!actor) {b.deadUntil=now+BOT_RESPAWN_SECONDS;continue;}
        Round* round=Match(b.map);
        if(b.round && (!round || now<round->warmup))continue;
        LPCHARACTER target=nullptr,ally=nullptr;int best=INT_MAX;long sumX=0,sumY=0;int allies=0;
        CHARACTER_MANAGER::instance().for_each_pc([&](LPCHARACTER pc) {
            if(pc->GetMapIndex()!=b.map || pc->IsDead() || pc->IsObserverMode())return;
            const bool friendSide=round ? Team(pc,*round)==b.team : pc->GetGuild() && pc->GetGuild()->GetID()==b.guild;
            if(friendSide) {sumX+=pc->GetX();sumY+=pc->GetY();++allies;if(!ally || static_cast<int64_t>(pc->GetHP())*ally->GetMaxHP()<static_cast<int64_t>(ally->GetHP())*pc->GetMaxHP())ally=pc;return;}
            if(AttackRule(actor,pc)!=1)return;
            int d=DISTANCE_APPROX(actor->GetX()-pc->GetX(),actor->GetY()-pc->GetY());if(d<best){best=d;target=pc;}
        });
        // Native guild wars must also allow bots to fight the opposing roster.
        for(auto& other:bots)if(other.map==b.map && other.guild!=b.guild && !other.deadUntil)if(auto* pc=CHARACTER_MANAGER::instance().Find(other.vid)) {
            int d=DISTANCE_APPROX(actor->GetX()-pc->GetX(),actor->GetY()-pc->GetY());if(d<best && AttackRule(actor,pc)==1){best=d;target=pc;}
        }
        if(!allies) {b.state=0;continue;}
        auto move=[&](long x,long y) {if(actor->IsStateMove())return;PIXEL_POSITION p{};if(!Position(b.map,x,y,p,400))return;actor->SetNowWalking(false);actor->SetRotationToXY(p.x,p.y);if(actor->Goto(p.x,p.y))actor->SendMovePacket(FUNC_WAIT,0,0,0,0);};
        if(b.job==3 && ally && ally->GetHP()*100LL<ally->GetMaxHP()*70LL && now>=b.skillReady[1] && DISTANCE_APPROX(actor->GetX()-ally->GetX(),actor->GetY()-ally->GetY())<1500) {
            b.state=3;ally->PointChange(POINT_HP,ally->GetMaxHP()*(8+b.ranks[1])/100);ally->EffectPacket(SE_HPUP_RED);actor->SendMovePacket(FUNC_SKILL+2,0,actor->GetX(),actor->GetY(),0);b.skillReady[1]=now+12;continue;
        }
        if(!target || best>5000) {b.state=1;move(sumX/allies+150,sumY/allies+150);continue;}
        b.target=target->GetVID();
        if(best>=(b.job==3?750:250)) {b.state=2;move(target->GetX()-150,target->GetY()-150);continue;}
        if(!ClearLine(actor,target)) {b.state=2;move(target->GetX(),target->GetY());continue;}
        b.state=4;actor->SetRotationToXY(target->GetX(),target->GetY());
        if(actor->GetHP()*100LL<actor->GetMaxHP()*25LL && now>=b.skillReady[2]) {b.state=5;actor->PointChange(POINT_HP,actor->GetMaxHP()*(5+b.ranks[2])/100);actor->EffectPacket(SE_HPUP_RED);b.skillReady[2]=now+25;}
        if(static_cast<int32_t>(get_dword_time()-b.attackAt)<0)continue;
        b.attackAt=get_dword_time()+1000;int percent=100;
        if(now>=b.skillReady[0]) {percent=140+b.ranks[0]*8;b.skillReady[0]=now+8;++b.casts;actor->SendMovePacket(FUNC_SKILL+1,0,actor->GetX(),actor->GetY(),0);}
        else actor->SendMovePacket(FUNC_ATTACK,0,actor->GetX(),actor->GetY(),0);
        if(b.job==2 && now>=b.skillReady[1]) {target->AddAffect(45101,POINT_MOV_SPEED,-std::min(35,10+b.ranks[1]),AFF_SLOW,3,0,true);b.skillReady[1]=now+15;}
        if(b.job==0 && now>=b.skillReady[1]) {actor->AddAffect(45102,POINT_DEF_GRADE,50+b.ranks[1]*10,0,5,0,true);b.skillReady[1]=now+20;}
        if(b.job==1 && now>=b.skillReady[1]) {percent+=30+b.ranks[1]*5;b.skillReady[1]=now+12;}
        int damage=std::max(1,Attack(b)*percent/100-target->GetPoint(POINT_DEF_GRADE)/2);
        if(b.job==3)damage+=b.iq*3;
        ++b.hits;target->Damage(actor,damage,DAMAGE_TYPE_SPECIAL);
    }
}
void NativeMapsTick() {
    CWarMapManager::instance().for_each([&](CWarMap* map) {
        if(map->IsEnded() || map->GetType()!=WAR_MAP_TYPE_NORMAL)return;
        bool present[2]={};
        CHARACTER_MANAGER::instance().for_each_pc([&](LPCHARACTER pc){if(pc->GetMapIndex()==map->GetMapIndex() && !pc->IsObserverMode())for(int i=0;i<2;++i)if(pc->GetGuild() && pc->GetGuild()->GetID()==map->GetGuildID(i))present[i]=true;});
        if(!present[0] || !present[1])return;
        for(int side=0;side<2;++side) {
            bool found=false;for(auto& b:bots)if(b.map==map->GetMapIndex() && b.guild==map->GetGuildID(side))found=true;
            if(found)continue;PIXEL_POSITION p{};
            if(CWarMapManager::instance().GetStartPosition(map->GetMapIndex(),side,p))AddBots(map->GetMapIndex(),map->GetGuildID(side),side,0,p.x,p.y);
        }
    });
}
}

bool IsArena(LPCHARACTER ch) {return ch && (Match(ch->GetMapIndex()) || (ch->GetMapIndex()>=MAP_INDEX*10000 && ch->GetMapIndex()<(MAP_INDEX+1)*10000));}
int EmpireBonus(LPCHARACTER ch) {return ch && ch->IsPC() && winner>0 && Now()<winnerUntil && ch->GetEmpire()==winner?EMPIRE_BONUS_PERCENT:0;}
int AttackRule(LPCHARACTER a,LPCHARACTER v) {
    if(!v)return 0;
    const int squad=squads::Rule(a,v);if(squad>=0)return squad;
    const int field=patrols::Rule(a,v);if(field>=0)return field;
    if(!a)return IsArena(v) || v->IsWarBot()?0:-1;
    auto* r=Match(a->GetMapIndex());auto* bv=Brain(v);auto* ba=Brain(a);
    if(!r && !ba && !bv)return -1;
    if(a==v || a->GetMapIndex()!=v->GetMapIndex() || a->IsDead() || v->IsDead() || v->IsObserverMode() || a->IsObserverMode())return 0;
    if(r) {
        if(r->ended || r->over || Now()<r->warmup || Now()>=r->finish)return 0;
        const int t0=Team(a,*r),t1=Team(v,*r);if(t0<0||t1<0||t0==t1)return 0;
        for(auto* pc:{a,v})if(pc->IsPC()) {auto& m=r->members[pc->GetPlayerID()];if(m.recover || m.protect>Now())return 0;}
        return 1;
    }
    auto* bot=ba?ba:bv;auto* map=CWarMapManager::instance().Find(bot->map);
    if(!map || map->IsEnded() || get_dword_time()-map->GetStartTime()<60000)return 0;
    if(!a->GetGuild() || !v->GetGuild() || a->GetGuild()->GetID()==v->GetGuild()->GetID())return 0;
    BYTE side0=0,side1=0;return map->GetTeamIndex(a->GetGuild()->GetID(),side0) && map->GetTeamIndex(v->GetGuild()->GetID(),side1)?1:0;
}
bool BotDamage(LPCHARACTER victim,LPCHARACTER attacker,int damage) {
    if(!victim->IsWarBot())return false;
    if(squads::Damage(victim,attacker,damage))return true;
    if(patrols::Damage(victim,attacker,damage))return true;
    auto* b=Brain(victim);if(!b || b->deadUntil || AttackRule(attacker,victim)!=1)return true;
    // The attacking skill/melee calculation already includes the actor's current defense.
    damage=std::max(1,damage);victim->UpdateLastCombatTime();if(attacker)attacker->UpdateLastCombatTime();
    if(damage>=victim->GetHP()) {Lethal(victim,attacker);return true;}
    victim->PointChange(POINT_HP,-damage);victim->BroadcastTargetPacket();return true;
}
bool Lethal(LPCHARACTER victim,LPCHARACTER attacker) {
    auto* r=Match(victim->GetMapIndex());auto* b=Brain(victim);
    if(!r && !b) {if(attacker && attacker->IsWarBot() && victim->GetWarMap()){victim->Dead(attacker,true);return true;}return false;}
    if(AttackRule(attacker,victim)!=1)return true;
    if(r) {
        int team=Team(attacker,*r);Score(*r,team);
        if(attacker->IsPC()) {auto& m=r->members[attacker->GetPlayerID()];++m.kills;Save(m,r->id);}
        if(attacker && !b && victim->IsPC())squads::WarKill(attacker,victim);
    }
    if(b) {
        if(b->deadUntil)return true;b->deadUntil=Now()+BOT_RESPAWN_SECONDS;b->state=6;
        victim->SetHP(0);victim->SetPosition(POS_DEAD);victim->Motion(MOTION_DEAD);victim->BroadcastTargetPacket();
        if(!r)if(auto* map=CWarMapManager::instance().Find(b->map))map->OnKill(attacker,victim);
        return true;
    }
    if(!victim->IsPC() || !r)return false;
    auto& m=r->members[victim->GetPlayerID()];if(m.recover || !m.lives)return true;
    if(r->kind==2)--m.lives;
    Save(m,r->id);victim->SetPosition(POS_DEAD);victim->SetHP(1);victim->Motion(MOTION_DEAD);m.recover=Now()+PLAYER_RESPAWN_SECONDS;
    victim->ChatPacket(CHAT_TYPE_INFO,"Has caido. Vidas restantes: %d.",r->kind==2?m.lives:3);
    return true;
}
int TeamOf(LPCHARACTER ch,int round) {
    auto it=rounds.find(round);if(it==rounds.end() || it->second.ended || !ch)return -1;const int team=Team(ch,it->second);
    if(team>=0 && ch->IsPC() && it->second.members[ch->GetPlayerID()].recover)return -1;return team;
}
void BotFallen(int round,LPCHARACTER killer) {
    auto it=rounds.find(round);if(it==rounds.end() || it->second.ended || it->second.over || !killer)return;
    Round& r=it->second;Score(r,Team(killer,r));if(killer->IsPC()) {auto& m=r.members[killer->GetPlayerID()];++m.kills;Save(m,r.id);}
}
void Disconnect(LPCHARACTER ch) {
    panels.erase(ch->GetPlayerID());auto* r=Match(ch->GetMapIndex());if(!r)return;
    if(MemberAt(*r,ch)) {auto& m=r->members[ch->GetPlayerID()];if(r->kind==2 && !m.recover && m.protect<=Now() && get_dword_time()-ch->GetLastCombatTime()<10000 && m.lives>0)--m.lives;Save(m,r->id);}
    ch->SetPosition(POS_STANDING);RestorePK(ch,false);
}
void NativeMapEnded(long map) {RemoveBots(map);}
void Tick() {
    static DWORD last=0;if(g_bAuthServer || !DBManager::instance().IsConnected() || static_cast<int32_t>(get_dword_time()-last)<250)return;last=get_dword_time();
    if(Now()-lastPoll>=5) {lastPoll=Now();Poll();}
    if(Central())BotsTick();
    static int challengeAt=0;if(Central() && initialized && Now()-challengeAt>=2) {challengeAt=Now();Challenges();}
    if(Now()==lastSecond)return;lastSecond=Now();
    if(Central()) {
        NativeMapsTick();
        for(auto& [id,r]:rounds) {
            if(r.ended) {
                if(r.map && r.cleanup && Now()>=r.cleanup) {bool occupied=false;CHARACTER_MANAGER::instance().for_each_pc([&](LPCHARACTER ch){if(ch->GetMapIndex()==r.map)occupied=true;});if(!occupied){SECTREE_MANAGER::instance().DestroyPrivateMap(r.map);r.map=0;}}
                continue;
            }
            if(r.kind==3) {if(!LadderTick(r))continue;}
            else if(Now()>=r.finish){Finish(r);continue;}
            if(r.kind!=3)for(int i=0;i<(r.kind==2?3:2);++i)if(r.score[i]>=r.target){Finish(r);break;}
            if(r.ended)continue;
            if(Now()>=r.warmup && r.kind==1 && !r.botsStarted) {
                r.botsStarted=true;for(int i=0;i<2;++i)AddBots(r.map,r.guild[i],i,r.id,STARTS[i][0],STARTS[i][1]);
            }
            CHARACTER_MANAGER::instance().for_each_pc([&](LPCHARACTER ch) {
                if(ch->GetMapIndex()!=r.map || !Loaded(ch))return;
                if(!MemberAt(r,ch)) {auto it=r.members.find(ch->GetPlayerID());Home(ch,it==r.members.end()?nullptr:&it->second);return;}
                auto& m=r.members[ch->GetPlayerID()];if(m.recover && Now()>=m.recover){if(!m.lives)Home(ch,&m);else Respawn(ch,r,m);}
                Hud(ch,r,m);
            });
        }
        for(auto it=rounds.begin();it!=rounds.end();)if(it->second.ended && !it->second.map)it=rounds.erase(it);else ++it;
    }
    CHARACTER_MANAGER::instance().for_each_pc([&](LPCHARACTER ch) {
        if(!Loaded(ch))return;
        if(IsArena(ch) && !Match(ch->GetMapIndex()))Home(ch);
        if(panels.count(ch->GetPlayerID()) && Now()%3==0)Panel(ch);
    });
}
void Shutdown() {for(auto& [id,r]:rounds)if(!r.ended)Finish(r,true);for(auto& b:bots)if(auto* c=CHARACTER_MANAGER::instance().Find(b.vid))M2_DESTROY_CHARACTER(c);bots.clear();}
void Command(LPCHARACTER ch,const char* argument) {
    if(!Loaded(ch))return;std::istringstream input(argument?argument:"");std::string action;input>>action;
    if(action=="qa" && ch->GetGMLevel()>=GM_IMPLEMENTOR && strncmp(ch->GetName(),"QAPetWar",8)==0) {
        std::string mode;int value=0,amount=0;input>>mode>>value>>amount;
        if(mode=="hub")ch->WarpSet(896500,24600,113);
        if(mode=="funds") {ch->PointChange(POINT_GOLD,std::clamp(value,0,1900000000)-ch->GetGold());ch->Save();}
        if(mode=="empire" && Central()) {
            for(auto& [id,r]:rounds)if(!r.ended)Finish(r,true);
            winner=0;winnerUntil=0;Exec("UPDATE war_global SET winner=0,winner_until=0 WHERE id=1");
            int id=Create(2);if(id){auto& r=rounds[id];r.target=4;r.warmup=Now()+25;r.finish=Now()+600;Exec("UPDATE war_round SET target=4,warmup_end="+N(r.warmup)+",finish="+N(r.finish)+" WHERE id="+N(id));}
        }
        if(mode=="guild" && Central()) {StartGuilds();for(auto& [id,r]:rounds)if(!r.ended && r.kind==1){r.warmup=Now()+25;r.finish=Now()+600;Exec("UPDATE war_round SET warmup_end="+N(r.warmup)+",finish="+N(r.finish)+" WHERE id="+N(id));}}
        if(mode=="rally")if(auto* r=Match(ch->GetMapIndex())) {
            PIXEL_POSITION p{};if(Position(r->map,STARTS[0][0],STARTS[0][1],p)){
                CHARACTER_MANAGER::instance().for_each_pc([&](LPCHARACTER c){if(c->GetMapIndex()==r->map && MemberAt(*r,c)) {auto& m=r->members[c->GetPlayerID()];c->Show(r->map,p.x+m.team*1000,p.y,0);c->PointChange(POINT_HP,c->GetMaxHP()-c->GetHP());}});
                for(auto& b:bots)if(b.map==r->map){b.homeX=p.x+b.team*1000;b.homeY=p.y+100;if(auto* c=CHARACTER_MANAGER::instance().Find(b.vid))c->Show(r->map,b.homeX,b.homeY,0);}
            }
        }
        if(mode=="strike")if(auto* victim=CHARACTER_MANAGER::instance().FindByPID(value))victim->Damage(ch,std::clamp(amount,1,1000000000),DAMAGE_TYPE_SPECIAL);
        if(mode=="friendly")for(auto& b:bots)if(b.guild==(ch->GetGuild()?ch->GetGuild()->GetID():0) && b.map==ch->GetMapIndex())if(auto* c=CHARACTER_MANAGER::instance().Find(b.vid)){c->Damage(ch,100000,DAMAGE_TYPE_SPECIAL);break;}
        if(mode=="fragile")for(auto& b:bots)if(b.map==ch->GetMapIndex())if(auto* c=CHARACTER_MANAGER::instance().Find(b.vid))c->SetHP(1);
        if(mode=="clock") {auto row=Select("SELECT HOUR(CONVERT_TZ(UTC_TIMESTAMP(),'UTC','America/Tijuana'))");if(!row.empty())ch->ChatPacket(CHAT_TYPE_INFO,"QA hora Tijuana: %d",I(row[0],0));}
        if(mode=="probe") {
            auto* r=Match(ch->GetMapIndex());Member* m=nullptr;
            if(r && MemberAt(*r,ch))m=&r->members[ch->GetPlayerID()];
            int count=0,hp=0,casts=0,hits=0,state=0;
            for(auto& b:bots)if(b.map==ch->GetMapIndex())if(auto* c=CHARACTER_MANAGER::instance().Find(b.vid)){++count;hp+=c->GetHP();casts+=b.casts;hits+=b.hits;state=std::max(state,b.state);}
            ch->ChatPacket(CHAT_TYPE_COMMAND,"WarQA %u %ld %d %d %d %d %d %d %d %d %d %d %d %d %d %d",ch->GetPlayerID(),ch->GetMapIndex(),r?r->id:0,m?m->lives:0,r?r->score[0]:0,r?r->score[1]:0,r?r->score[2]:0,count,hp,casts,hits,state,ch->GetHP(),m?std::max(0,m->protect-Now()):0,winner,EmpireBonus(ch));
        }
        Panel(ch);return;
    }
    if(action=="open" || action.empty()) {panels[ch->GetPlayerID()]=true;ch->ChatPacket(CHAT_TYPE_COMMAND,"WarOpen");Panel(ch);return;}
    if(action=="close"){panels.erase(ch->GetPlayerID());return;}
    if(action=="sync"){Panel(ch);return;}
    if(action=="rank") {ladder::Show(ch);return;}
    if(action=="roster") {int id=0;if(input>>id)ladder::ShowRoster(ch,id);return;}
    if(action=="challenge") {int id=0;if(input>>id)Challenge(ch,id);Panel(ch);return;}
    if(action=="join") {int id=0;if(input>>id)Join(ch,id);return;}
    if(action=="leave") {if(auto* r=Match(ch->GetMapIndex())){auto it=r->members.find(ch->GetPlayerID());if(it!=r->members.end())Home(ch,&it->second);}return;}
    if(action=="start" && ch->GetGMLevel()>=GM_IMPLEMENTOR && Central()) {int kind=0;input>>kind;if(kind==2)StartEmpires();else StartGuilds();Panel(ch);return;}
    if(action=="cancel" && ch->GetGMLevel()>=GM_IMPLEMENTOR && Central()) {for(auto& [id,r]:rounds)if(!r.ended)Finish(r,true);return;}
    Economy(ch,action,input);Panel(ch);
}
}
