#include "stdafx.h"
#include "BattleRoyale.h"
#include "char.h"
#include "char_manager.h"
#include "config.h"
#include "db.h"
#include "desc.h"
#include "questmanager.h"
#include "questpc.h"
#include "sectree_manager.h"
#include "sectree.h"
#include "utils.h"
#include "motion.h"
#include "packet_structs.h"
#include "start_position.h"
#include "cmd.h"
#include "p2p.h"
#include <algorithm>
#include <climits>
#include <cstdio>
#include <memory>
#include <queue>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

// How it works (one core owns the matches: the one that hosts the base map, channel 99):
//  * any core: "/battleroyale join" writes the player in br_queue (database, shared by every core). Every second each core shows the queue to its own
//    players and warps the ones the match maker assigned (status 1) after saving where they were (quest flags battle_royale.exit_*).
//  * central core: when the queue is full or its oldest entry waited QUEUE_SECONDS, it opens a private copy of the map, gives every player a spread spawn
//    point, fills the empty places with bots and barrels, and runs the zone, the bots and the end of the match.
//  * nothing of the inventory moves: the real equipment stays worn, OverridePoints replaces life/speed/look and Damage replaces every blow, so an item
//    cannot be lost or duplicated. Leaving is always a warp, so the next login of the character computes its normal points again.
namespace br {
namespace {
using Row=std::vector<std::string>;
using Rows=std::vector<Row>;

// ------------------------------------------------------------------------------------------------ settings
struct Config {
    int minLevel=35,players=12,queueSeconds=60,prize=5000000,barrels=30,baseHp=1200,baseAttack=45,map=181,startDelay=20,barrelVnum=36110,barrelRespawn=45;
} cfg;

constexpr int WEAPON_BONUS[4]={0,40,70,110};
constexpr int HELMET_DEF[3]={0,15,25};
constexpr int ARMOR_PCT[3]={0,30,60};
constexpr int BOOTS_SPEED=20,SPRINT_SPEED=60,BASE_SPEED=100,POTION_PCT=40;
constexpr int ABILITY_COOLDOWN[5]={0,12,20,15,20};       // 1 Torbellino, 2 Curacion, 3 Carrera, 4 Escudo
constexpr int WHIRL_RANGE=400,WHIRL_PCT=180,HEAL_PCT=35,BUFF_SECONDS=5;
// what the hand and the body show (by job: warrior, ninja, sura, shaman)
constexpr DWORD WEAPON_LOOK[4][4]={{0,20,140,299},{0,1000,1040,1139},{0,10,160,169},{0,7000,7040,7149}};
constexpr DWORD ARMOR_LOOK[4][3]={{0,11240,11299},{0,11440,11499},{0,11640,11699},{0,11840,11899}};
constexpr int CELL=200;                                    // navigation grid of the map, 2 m
constexpr BYTE FLAG_NORMAL=1,FLAG_POISON=2,FLAG_CRITICAL=32;
const char* BOT_NAMES[]={"Kael","Mira","Toran","Sela","Doran","Ilka","Vesna","Rurik","Azura","Bram","Nara","Jorah","Lysa","Oren","Tamsin","Corvin",
                         "Yara","Fenn","Isolde","Garrik","Liora","Desmo","Kenji","Rhea"};

struct Phase {int wait,shrink,radius,damage;};             // seconds at the current circle, seconds to shrink, new radius (cm), % of max life per second outside
constexpr Phase PHASES[]={{60,40,25000,2},{40,40,15000,3},{40,40,8000,4},{30,40,3500,6},{25,45,0,8}};
constexpr int PHASE_COUNT=sizeof(PHASES)/sizeof(PHASES[0]);

void LoadConfig() {
    FILE* file=fopen("conf/battle_royale.txt","r");
    if(!file) {sys_log(0,"BattleRoyale: conf/battle_royale.txt not found, default settings");return;}
    char line[256];
    while(fgets(line,sizeof(line),file)) {
        char key[64]={};long long value=0;
        if(line[0]=='#' || sscanf(line,"%63s %lld",key,&value)!=2)continue;
        const std::string k=key;const int v=static_cast<int>(std::clamp<long long>(value,0,2000000000));
        if(k=="MIN_LEVEL")cfg.minLevel=std::clamp(v,1,250);
        else if(k=="PLAYERS")cfg.players=std::clamp(v,2,30);
        else if(k=="QUEUE_SECONDS")cfg.queueSeconds=std::clamp(v,10,900);
        else if(k=="PRIZE")cfg.prize=v;
        else if(k=="BARRELS")cfg.barrels=std::clamp(v,0,120);
        else if(k=="BASE_HP")cfg.baseHp=std::clamp(v,100,100000);
        else if(k=="BASE_ATTACK")cfg.baseAttack=std::clamp(v,1,10000);
        else if(k=="MAP")cfg.map=v;
        else if(k=="START_DELAY")cfg.startDelay=std::clamp(v,5,120);
        else if(k=="BARREL_VNUM")cfg.barrelVnum=v;
        else if(k=="BARREL_RESPAWN")cfg.barrelRespawn=std::clamp(v,5,600);
    }
    fclose(file);
    sys_log(0,"BattleRoyale: nivel %d, plazas %d, cola %d s, premio %d, barriles %d, vida %d, ataque %d, mapa %d",cfg.minLevel,cfg.players,cfg.queueSeconds,cfg.prize,cfg.barrels,cfg.baseHp,cfg.baseAttack,cfg.map);
}

// ------------------------------------------------------------------------------------------------ database helpers
std::unique_ptr<SQLMsg> Query(const std::string& sql) {return DBManager::instance().DirectQuery("%s",sql.c_str());}
Rows Select(const std::string& sql) {
    auto msg=Query(sql);Rows out;
    if(!msg || msg->uiSQLErrno || !msg->Get()->pSQLResult)return out;
    auto* res=msg->Get()->pSQLResult;
    while(auto row=mysql_fetch_row(res)) {Row r;for(unsigned i=0;i<mysql_num_fields(res);++i)r.emplace_back(row[i]?row[i]:"0");out.push_back(std::move(r));}
    return out;
}
bool Exec(const std::string& sql) {auto m=Query(sql);return m && !m->uiSQLErrno;}
std::string N(long long n) {return std::to_string(n);}
int I(const Row& r,size_t i) {return i<r.size()?atoi(r[i].c_str()):0;}
int Now() {return static_cast<int>(get_global_time());}
// fully in the game: quest data loaded and the client past its loading screen (a warp or a server command before ENTERGAME is lost or drops the client)
bool Loaded(LPCHARACTER ch) {if(!ch->GetDesc() || !(ch->GetDesc()->IsPhase(PHASE_GAME) || ch->GetDesc()->IsPhase(PHASE_DEAD)))return false;auto* pc=quest::CQuestManager::instance().GetPCForce(ch->GetPlayerID());return pc && pc->IsLoaded();}
std::string Clean(const char* name) {std::string s;for(const char* p=name;p && *p && s.size()<24;++p)s+=(isalnum(static_cast<unsigned char>(*p))||*p=='-'||*p=='_')?*p:'_';return s.empty()?"?":s;}
void EnsureTables() {
    Exec("CREATE TABLE IF NOT EXISTS br_queue (pid INT UNSIGNED NOT NULL PRIMARY KEY, name VARCHAR(24) NOT NULL DEFAULT '', joined INT NOT NULL DEFAULT 0, "
         "status TINYINT NOT NULL DEFAULT 0, match_id INT NOT NULL DEFAULT 0, map_index INT NOT NULL DEFAULT 0, x INT NOT NULL DEFAULT 0, y INT NOT NULL DEFAULT 0) ENGINE=InnoDB");
    Exec("CREATE TABLE IF NOT EXISTS br_match (id INT UNSIGNED NOT NULL AUTO_INCREMENT PRIMARY KEY, created INT NOT NULL DEFAULT 0, finished INT NOT NULL DEFAULT 0, "
         "players TINYINT NOT NULL DEFAULT 0, bots TINYINT NOT NULL DEFAULT 0, winner_pid INT UNSIGNED NOT NULL DEFAULT 0, winner_name VARCHAR(32) NOT NULL DEFAULT '', "
         "winner_bot TINYINT NOT NULL DEFAULT 0, prize INT NOT NULL DEFAULT 0, status TINYINT NOT NULL DEFAULT 0) ENGINE=InnoDB");
    Exec("CREATE TABLE IF NOT EXISTS br_result (match_id INT UNSIGNED NOT NULL, slot TINYINT NOT NULL, pid INT UNSIGNED NOT NULL DEFAULT 0, name VARCHAR(32) NOT NULL DEFAULT '', "
         "bot TINYINT NOT NULL DEFAULT 0, place TINYINT NOT NULL DEFAULT 0, kills TINYINT NOT NULL DEFAULT 0, cause VARCHAR(32) NOT NULL DEFAULT '', PRIMARY KEY (match_id,slot)) ENGINE=InnoDB");
}

// ------------------------------------------------------------------------------------------------ navigation grid of the base map
enum : uint8_t {WALK=1,BANPK=2,MAIN=4};
struct Grid {
    long sx=0,sy=0;int w=0,h=0;std::vector<uint8_t> f;std::vector<int> open;bool built=false;
    int Id(long x,long y) const {if(x<sx||y<sy)return -1;const long cx=(x-sx)/CELL,cy=(y-sy)/CELL;return cx<w && cy<h?static_cast<int>(cy*w+cx):-1;}
    bool Walk(int id) const {return id>=0 && id<static_cast<int>(f.size()) && (f[id]&MAIN);}
    long X(int id) const {return sx+(id%w)*CELL+CELL/2;}
    long Y(int id) const {return sy+(id/w)*CELL+CELL/2;}
} grid;

bool BuildGrid() {
    if(grid.built)return !grid.open.empty();
    grid.built=true;
    const auto* region=SECTREE_MANAGER::instance().GetMapRegion(cfg.map);
    if(!region) {sys_err("BattleRoyale: map %d is not on this core",cfg.map);return false;}
    grid.sx=region->sx;grid.sy=region->sy;grid.w=(region->ex-region->sx)/CELL;grid.h=(region->ey-region->sy)/CELL;
    grid.f.assign(static_cast<size_t>(grid.w)*grid.h,0);
    for(int id=0;id<grid.w*grid.h;++id) {
        const long x=grid.X(id),y=grid.Y(id);
        auto* tree=SECTREE_MANAGER::instance().Get(cfg.map,x,y);
        const DWORD attr=tree?tree->GetAttribute(x,y):ATTR_BLOCK;
        if(!(attr&(ATTR_BLOCK|ATTR_OBJECT)))grid.f[id]|=WALK;
        if(attr&ATTR_BANPK)grid.f[id]|=BANPK;
    }
    // the biggest connected walkable area: spawn points, barrels and bot paths stay inside it (no spawning in a closed pocket)
    std::vector<int> component(grid.f.size(),-1);int best=-1,bestSize=0,count=0;
    for(int start=0;start<static_cast<int>(grid.f.size());++start) {
        if(!(grid.f[start]&WALK) || component[start]>=0)continue;
        int size=0;std::vector<int> stack{start};component[start]=count;
        while(!stack.empty()) {
            const int id=stack.back();stack.pop_back();++size;
            const int x=id%grid.w,y=id/grid.w;
            const int around[4][2]={{1,0},{-1,0},{0,1},{0,-1}};
            for(auto& d:around) {
                const int nx=x+d[0],ny=y+d[1];if(nx<0||ny<0||nx>=grid.w||ny>=grid.h)continue;
                const int nid=ny*grid.w+nx;if((grid.f[nid]&WALK) && component[nid]<0){component[nid]=count;stack.push_back(nid);}
            }
        }
        if(size>bestSize){bestSize=size;best=count;}
        ++count;
    }
    for(int id=0;id<static_cast<int>(grid.f.size());++id)if(component[id]==best && best>=0) {grid.f[id]|=MAIN;if(!(grid.f[id]&BANPK))grid.open.push_back(id);}
    sys_log(0,"BattleRoyale: grid %dx%d, %d walkable cells in the main area (%d areas), %d spawnable",grid.w,grid.h,bestSize,count,static_cast<int>(grid.open.size()));
    return !grid.open.empty();
}

bool Sight(long ax,long ay,long bx,long by) {        // every grid cell on the segment is walkable
    const int steps=std::max(1,static_cast<int>(DISTANCE_APPROX(bx-ax,by-ay)/(CELL/2)));
    for(int i=1;i<=steps;++i)if(!grid.Walk(grid.Id(ax+(bx-ax)*i/steps,ay+(by-ay)*i/steps)))return false;
    return true;
}

std::vector<int> FindPath(int from,int to) {
    static std::vector<int> g,parent;static std::vector<uint32_t> seen,closed;static uint32_t stamp=0;
    const size_t n=grid.f.size();if(g.size()!=n){g.assign(n,0);parent.assign(n,-1);seen.assign(n,0);closed.assign(n,0);}
    if(!grid.Walk(from) || !grid.Walk(to))return {};
    ++stamp;
    auto h=[&](int id){const int dx=abs(id%grid.w-to%grid.w),dy=abs(id/grid.w-to/grid.w);return 10*std::max(dx,dy)+4*std::min(dx,dy);};
    using Entry=std::pair<int,int>;std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> open;
    seen[from]=stamp;g[from]=0;parent[from]=-1;open.push({h(from),from});int expanded=0;
    while(!open.empty()) {
        const int id=open.top().second;open.pop();
        if(closed[id]==stamp)continue;closed[id]=stamp;
        if(id==to)break;
        if(++expanded>40000)return {};
        const int x=id%grid.w,y=id/grid.w;
        for(int dx=-1;dx<=1;++dx)for(int dy=-1;dy<=1;++dy) {
            if(!dx && !dy)continue;const int nx=x+dx,ny=y+dy;if(nx<0||ny<0||nx>=grid.w||ny>=grid.h)continue;
            const int nid=ny*grid.w+nx;if(!grid.Walk(nid) || closed[nid]==stamp)continue;
            if(dx && dy && (!grid.Walk(y*grid.w+nx) || !grid.Walk(ny*grid.w+x)))continue;
            const int cost=g[id]+(dx && dy?14:10);
            if(seen[nid]!=stamp || cost<g[nid]) {seen[nid]=stamp;g[nid]=cost;parent[nid]=id;open.push({cost+h(nid),nid});}
        }
    }
    if(closed[to]!=stamp)return {};
    std::vector<int> cells;for(int id=to;id!=-1;id=parent[id])cells.push_back(id);
    std::reverse(cells.begin(),cells.end());
    // straight stretches only: keep the farthest cell still in sight (at most 24 m apart)
    std::vector<int> points;size_t i=0;
    while(i+1<cells.size()) {
        size_t j=i+1;
        while(j+1<cells.size() && j-i<120 && Sight(grid.X(cells[i]),grid.Y(cells[i]),grid.X(cells[j+1]),grid.Y(cells[j+1])))++j;
        points.push_back(cells[j]);i=j;
    }
    return points;
}

int RandomOpenCell() {return grid.open.empty()?-1:grid.open[number(0,static_cast<int>(grid.open.size())-1)];}
int RandomCellInCircle(long cx,long cy,long radius,int tries=60) {
    for(int k=0;k<tries;++k) {
        const long x=cx+number(-radius,radius),y=cy+number(-radius,radius);
        if(DISTANCE_APPROX(x-cx,y-cy)>radius)continue;
        const int id=grid.Id(x,y);if(grid.Walk(id) && !(grid.f[id]&BANPK))return id;
    }
    return -1;
}

// ------------------------------------------------------------------------------------------------ matches
struct Fighter {
    DWORD pid=0,vid=0;bool bot=false;std::string name;int job=0,slot=0;
    int weapon=0,helmet=0,armor=0,boots=0,ability=0,abilityReady=0,sprintUntil=0,shieldUntil=0;
    bool alive=true,arrived=false,left=false,god=false;int place=0,kills=0,leaveAt=0;long spawnX=0,spawnY=0;
    // bot brain
    int aggression=80,vision=2000,fleeUntil=0,roamUntil=0,goalCell=-1;DWORD nextThink=0,attackAt=0,moveAt=0,target=0;std::vector<int> path;size_t step=0;
};
struct Barrel {DWORD vid=0;int hits=0,respawnAt=0;bool broken=false;};      // broken: removed on the next match tick, never inside its own Damage()
struct Zone {long fx=0,fy=0,fr=0,tx=0,ty=0,tr=0,cx=0,cy=0,cr=0;int phase=0,phaseStart=0,state=0,secs=0;};
struct Match {
    int id=0,created=0,start=0,endAt=0,players=0,bots=0;long map=0;bool started=false,finished=false,closed=false;
    std::vector<Fighter> fighters;std::vector<Barrel> barrels;Zone zone;
};
std::vector<std::unique_ptr<Match>> matches;
std::unordered_map<DWORD,int> panels;                       // pid -> panel open on this core
int lastSecond=0;bool ready=false;

bool BRMap(long map) {return map>=cfg.map*10000L && map<(cfg.map+1)*10000L;}
bool Central() {return g_bChannel==99 && SECTREE_MANAGER::instance().GetMap(cfg.map);}
Match* MatchOf(long map) {for(auto& m:matches)if(m->map==map && !m->closed)return m.get();return nullptr;}
Fighter* FighterOf(Match& m,LPCHARACTER ch) {
    if(!ch)return nullptr;
    if(ch->IsWarBot()) {for(auto& f:m.fighters)if(f.bot && f.vid==ch->GetVID())return &f;return nullptr;}
    if(!ch->IsPC())return nullptr;
    for(auto& f:m.fighters)if(!f.bot && f.pid==ch->GetPlayerID())return &f;
    return nullptr;
}
Barrel* BarrelOf(Match& m,LPCHARACTER ch) {if(!ch)return nullptr;for(auto& b:m.barrels)if(b.vid && b.vid==ch->GetVID())return &b;return nullptr;}
LPCHARACTER Actor(const Fighter& f) {return f.bot?(f.vid?CHARACTER_MANAGER::instance().Find(f.vid):nullptr):CHARACTER_MANAGER::instance().FindByPID(f.pid);}
int Alive(const Match& m) {int n=0;for(auto& f:m.fighters)if(f.alive)++n;return n;}
int MaxHP(const Fighter& f) {return cfg.baseHp*(100+ARMOR_PCT[f.armor])/100;}
int Speed(const Fighter& f) {return BASE_SPEED+(f.boots?BOOTS_SPEED:0)+(f.sprintUntil>Now()?SPRINT_SPEED:0);}
int Attack(const Fighter& f) {return cfg.baseAttack+WEAPON_BONUS[f.weapon];}
DWORD WeaponLook(const Fighter& f) {return WEAPON_LOOK[f.job&3][f.weapon];}
DWORD ArmorLook(const Fighter& f) {return ARMOR_LOOK[f.job&3][f.armor];}
bool InGame(const Match& m,LPCHARACTER ch) {return ch && ch->GetMapIndex()==m.map;}
template<class F> void ForPlayers(const Match& m,F f) {
    std::vector<LPCHARACTER> list;
    CHARACTER_MANAGER::instance().for_each_pc([&](LPCHARACTER ch){if(ch->GetMapIndex()==m.map && ch->GetDesc())list.push_back(ch);});
    for(auto* ch:list)f(ch);
}

void SaveResult(const Match& m,const Fighter& f,const char* cause) {
    Exec("REPLACE INTO br_result (match_id,slot,pid,name,bot,place,kills,cause) VALUES ("+N(m.id)+","+N(f.slot)+","+N(f.pid)+",'"+Clean(f.name.c_str())+"',"+N(f.bot?1:0)+","+N(f.place)+","+N(f.kills)+",'"+Clean(cause)+"')");
}
void Feed(const Match& m,const std::string& killer,const std::string& victim) {
    const int alive=Alive(m);
    ForPlayers(m,[&](LPCHARACTER ch){ch->ChatPacket(CHAT_TYPE_COMMAND,"BRKill %s %s %d",Clean(killer.c_str()).c_str(),Clean(victim.c_str()).c_str(),alive);});
}

// Yang that does not fit (2,000 million limit) waits in a quest flag and is paid when there is room: never lost.
void GiveGold(LPCHARACTER ch,long long amount) {
    if(amount<=0)return;
    const long long room=std::max<long long>(0,GOLD_MAX-1-static_cast<long long>(ch->GetGold()));
    const long long now=std::min(room,amount),rest=amount-now;
    if(now>0)ch->PointChange(POINT_GOLD,static_cast<int>(now),true);
    if(rest>0) {
        ch->SetQuestFlag("battle_royale.pending",static_cast<int>(std::min<long long>(2000000000,ch->GetQuestFlag("battle_royale.pending")+rest)));
        ch->ChatPacket(CHAT_TYPE_INFO,"Tu Yang esta al limite: %lld Yang del premio te esperan y se pagaran cuando tengas espacio.",rest);
    }
    ch->Save();
}

void Home(LPCHARACTER ch) {
    if(!ch || !ch->GetDesc() || ch->IsWarping())return;
    ch->SetPosition(POS_STANDING);
    ch->ChatPacket(CHAT_TYPE_COMMAND,"BRClose");
    ch->SetQuestFlag("battle_royale.restore",1);
    const int map=ch->GetQuestFlag("battle_royale.exit_map"),x=ch->GetQuestFlag("battle_royale.exit_x"),y=ch->GetQuestFlag("battle_royale.exit_y");
    ch->Save();
    if(map>0 && map<10000 && x>0 && y>0)ch->WarpSet(x,y,map);
    else ch->WarpSet(EMPIRE_START_X(ch->GetEmpire()),EMPIRE_START_Y(ch->GetEmpire()));
}

void Finish(Match& m);
void Eliminate(Match& m,Fighter& f,LPCHARACTER ch,Fighter* killer,const char* cause) {
    if(!f.alive)return;
    f.place=Alive(m);f.alive=false;
    if(killer && killer!=&f)++killer->kills;
    Feed(m,killer?killer->name:cause,f.name);
    SaveResult(m,f,killer?killer->name.c_str():cause);
    if(ch && ch->GetMapIndex()==m.map) {
        if(f.bot) {ch->SetHP(0);ch->SetPosition(POS_DEAD);ch->Motion(MOTION_DEAD);ch->BroadcastTargetPacket();f.leaveAt=Now()+4;}
        else if(ch->GetDesc()) {
            ch->SetPosition(POS_DEAD);ch->SetHP(1);ch->Motion(MOTION_DEAD);
            ch->ChatPacket(CHAT_TYPE_COMMAND,"BREnd %d %d 0 - %d",f.place,static_cast<int>(m.fighters.size()),f.kills);
            ch->ChatPacket(CHAT_TYPE_INFO,"Has sido eliminado. Puesto %d de %d. Vuelves a tu lugar en unos segundos con todo tu equipo.",f.place,static_cast<int>(m.fighters.size()));
            f.leaveAt=Now()+6;
        }
    }
    sys_log(0,"BattleRoyale: partida %d, %s eliminado por %s, puesto %d",m.id,f.name.c_str(),killer?killer->name.c_str():cause,f.place);
    if(m.started && Alive(m)<=1)Finish(m);
}

void Hurt(Match& m,Fighter& fv,LPCHARACTER victim,int amount,LPCHARACTER attacker,Fighter* fa,BYTE flag,const char* cause) {
    if(!fv.alive || !victim || amount<=0 || fv.god)return;             // god: GM test switch (/battleroyale qa_god)
    if(fv.shieldUntil>Now())amount=std::max(1,amount/2);
    victim->UpdateLastCombatTime();if(attacker)attacker->UpdateLastCombatTime();
    if(fv.bot && fa && fa!=&fv && fv.fleeUntil<=Now())fv.target=attacker->GetVID();     // a bot turns on whoever hits it, unless it is running away
    if(amount>=victim->GetHP()) {
        victim->BrDamagePacket(attacker,victim->GetHP(),flag);
        Eliminate(m,fv,victim,fa,cause);return;
    }
    victim->PointChange(POINT_HP,-amount);
    victim->BrDamagePacket(attacker,amount,flag);
    victim->BroadcastTargetPacket();
}

int Roll(const Fighter& fa,const Fighter& fv,int pct,bool& crit) {
    int d=Attack(fa)*number(90,110)/100*pct/100;
    crit=number(1,100)<=6;if(crit)d=d*3/2;
    return std::max(1,d*100/(100+HELMET_DEF[fv.helmet]*2));
}

void Strike(Match& m,Fighter& fa,LPCHARACTER attacker,Fighter& fv,LPCHARACTER victim,int pct) {
    bool crit=false;const int amount=Roll(fa,fv,pct,crit);
    Hurt(m,fv,victim,amount,attacker,&fa,crit?FLAG_CRITICAL:FLAG_NORMAL,"");
}

// ------------------------------------------------------------------------------------------------ loot
void ApplyStats(Match& m,Fighter& f,LPCHARACTER ch,int oldMax) {
    if(!ch)return;
    if(f.bot) {
        const int maxhp=MaxHP(f);ch->SetMaxHP(maxhp);ch->SetHP(std::min(maxhp,ch->GetHP()+std::max(0,maxhp-oldMax)));
        ch->SetPoint(POINT_MOV_SPEED,Speed(f));ch->SetPart(PART_WEAPON,WeaponLook(f));if(ArmorLook(f))ch->SetPart(PART_MAIN,ArmorLook(f));
        ch->UpdatePacket();ch->BroadcastTargetPacket();
    }else {
        ch->ComputePoints();
        if(MaxHP(f)>oldMax)ch->PointChange(POINT_HP,MaxHP(f)-oldMax);
    }
}
void SendLoot(const Fighter& f,LPCHARACTER ch) {
    if(!ch || !ch->GetDesc())return;const int now=Now();
    ch->ChatPacket(CHAT_TYPE_COMMAND,"BRLoot %d %d %d %d %d %d %d %d",f.weapon,f.helmet,f.armor,f.boots,f.ability,std::max(0,f.abilityReady-now),std::max(0,f.sprintUntil-now),std::max(0,f.shieldUntil-now));
}
void Loot(Match& m,Fighter& f,LPCHARACTER ch) {
    const int oldMax=MaxHP(f);int kind=0,tier=0;bool better=true;const int r=number(1,100);
    if(r<=35) {kind=1;const int t=number(1,100);tier=t<=60?1:(t<=90?2:3);better=tier>f.weapon;if(better)f.weapon=tier;}
    else if(r<=50) {kind=2;tier=number(1,100)<=70?1:2;better=tier>f.helmet;if(better)f.helmet=tier;}
    else if(r<=65) {kind=3;tier=number(1,100)<=70?1:2;better=tier>f.armor;if(better)f.armor=tier;}
    else if(r<=75) {kind=4;tier=1;better=!f.boots;f.boots=1;}
    else if(r<=90) {kind=5;tier=1;}
    else {kind=6;tier=number(1,4);better=tier!=f.ability;f.ability=tier;f.abilityReady=std::min(f.abilityReady,Now()+2);}
    if(ch) {
        if(kind==5) {const int heal=MaxHP(f)*POTION_PCT/100;ch->PointChange(POINT_HP,std::min(heal,ch->GetMaxHP()-ch->GetHP()));ch->EffectPacket(SE_HPUP_RED);}
        else if(better) {ApplyStats(m,f,ch,oldMax);ch->EffectPacket(SE_SUCCESS);}
        if(!f.bot && ch->GetDesc()) {ch->ChatPacket(CHAT_TYPE_COMMAND,"BRPick %d %d %d",kind,tier,better?1:0);SendLoot(f,ch);}
    }
}

void SpawnBarrel(Match& m,Barrel& b) {
    b.vid=0;b.hits=0;b.respawnAt=0;b.broken=false;
    for(int tries=0;tries<40;++tries) {
        int cell=m.started?RandomCellInCircle(m.zone.tx,m.zone.ty,std::max<long>(1500,m.zone.tr)):RandomOpenCell();
        if(cell<0)cell=RandomOpenCell();if(cell<0)return;
        const long x=grid.X(cell),y=grid.Y(cell);bool clear=true;
        for(auto& f:m.fighters)if(f.alive)if(auto* a=Actor(f))if(InGame(m,a) && DISTANCE_APPROX(a->GetX()-x,a->GetY()-y)<600)clear=false;
        for(auto& o:m.barrels)if(o.vid)if(auto* c=CHARACTER_MANAGER::instance().Find(o.vid))if(DISTANCE_APPROX(c->GetX()-x,c->GetY()-y)<1500)clear=false;
        if(!clear && tries<30)continue;
        auto* barrel=CHARACTER_MANAGER::instance().SpawnMob(cfg.barrelVnum,m.map,x,y,0,false,number(0,359),true);
        if(!barrel) {sys_err("BattleRoyale: barrel mob %d could not be spawned",cfg.barrelVnum);b.respawnAt=Now()+cfg.barrelRespawn;return;}
        barrel->SetMaxHP(300);barrel->SetHP(300);b.vid=barrel->GetVID();return;
    }
}
void HitBarrel(Match& m,Barrel& b,LPCHARACTER barrel,Fighter* f,LPCHARACTER attacker) {
    if(!f || !f->alive || !barrel || !b.vid || b.broken)return;
    ++b.hits;
    if(b.hits<3) {barrel->SetHP(300-100*b.hits);barrel->BrDamagePacket(attacker,100,FLAG_NORMAL);barrel->BroadcastTargetPacket();return;}
    barrel->EffectPacket(SE_PERCENT_DAMAGE3);
    barrel->SetHP(0);barrel->BrDamagePacket(attacker,100,FLAG_NORMAL);
    b.broken=true;b.respawnAt=Now()+cfg.barrelRespawn;   // destroying it here would free the victim while CHARACTER::Damage and the attack code still use it
    Loot(m,*f,attacker);
}

// ------------------------------------------------------------------------------------------------ abilities (one at a time, from barrels)
void UseAbility(Match& m,Fighter& f,LPCHARACTER ch) {
    const int now=Now();
    if(!f.alive || !f.ability || !ch || !m.started || m.finished)return;
    if(now<f.abilityReady) {if(!f.bot)ch->ChatPacket(CHAT_TYPE_INFO,"La habilidad estara lista en %d s.",f.abilityReady-now);return;}
    f.abilityReady=now+ABILITY_COOLDOWN[f.ability];
    switch(f.ability) {
        case 1: {   // Torbellino: every rival and barrel within 4 m
            ch->EffectPacket(SE_SPIN_TOP);if(f.bot)ch->SendMovePacket(FUNC_SKILL+1,0,ch->GetX(),ch->GetY(),0);
            for(auto& o:m.fighters) {
                if(&o==&f || !o.alive)continue;auto* v=Actor(o);
                if(v && InGame(m,v) && DISTANCE_APPROX(v->GetX()-ch->GetX(),v->GetY()-ch->GetY())<=WHIRL_RANGE) {v->EffectPacket(SE_PERCENT_DAMAGE2);Strike(m,f,ch,o,v,WHIRL_PCT);}
                if(!f.alive)return;
            }
            for(auto& b:m.barrels)if(b.vid)if(auto* c=CHARACTER_MANAGER::instance().Find(b.vid))if(DISTANCE_APPROX(c->GetX()-ch->GetX(),c->GetY()-ch->GetY())<=WHIRL_RANGE)HitBarrel(m,b,c,&f,ch);
            break;
        }
        case 2: ch->PointChange(POINT_HP,std::min(MaxHP(f)*HEAL_PCT/100,ch->GetMaxHP()-ch->GetHP()));ch->EffectPacket(SE_HPUP_RED);break;
        case 3: f.sprintUntil=now+BUFF_SECONDS;ch->EffectPacket(SE_SPEEDUP_GREEN);ApplyStats(m,f,ch,MaxHP(f));break;
        case 4: f.shieldUntil=now+BUFF_SECONDS;ch->EffectPacket(SE_BLOCK);break;
    }
    if(!f.bot)SendLoot(f,ch);
}

// ------------------------------------------------------------------------------------------------ zone
void NextTarget(Match& m) {
    Zone& z=m.zone;z.fx=z.cx;z.fy=z.cy;z.fr=z.cr;
    if(z.phase>=PHASE_COUNT) {z.tx=z.cx;z.ty=z.cy;z.tr=0;return;}
    const long radius=PHASES[z.phase].radius,room=std::max<long>(0,z.cr-radius);
    z.tx=z.cx;z.ty=z.cy;z.tr=radius;
    for(int k=0;k<60 && room>0;++k) {      // the next circle is inside the current one, centred on walkable ground
        const long x=z.cx+number(-room,room),y=z.cy+number(-room,room);
        if(DISTANCE_APPROX(x-z.cx,y-z.cy)>room)continue;
        if(grid.Walk(grid.Id(x,y))){z.tx=x;z.ty=y;break;}
    }
}
void UpdateZone(Match& m,int now) {
    Zone& z=m.zone;
    while(true) {
        if(z.phase>=PHASE_COUNT) {z.cx=z.tx;z.cy=z.ty;z.cr=0;z.state=2;z.secs=0;return;}
        const Phase& p=PHASES[z.phase];const int t=now-z.phaseStart;
        if(t<p.wait) {z.cx=z.fx;z.cy=z.fy;z.cr=z.fr;z.state=0;z.secs=p.wait-t;return;}
        if(t<p.wait+p.shrink) {
            const long k=t-p.wait;z.cx=z.fx+(z.tx-z.fx)*k/p.shrink;z.cy=z.fy+(z.ty-z.fy)*k/p.shrink;z.cr=z.fr+(z.tr-z.fr)*k/p.shrink;
            z.state=1;z.secs=p.wait+p.shrink-t;return;
        }
        z.cx=z.tx;z.cy=z.ty;z.cr=z.tr;z.phaseStart+=p.wait+p.shrink;++z.phase;NextTarget(m);
    }
}
int ZoneDamagePct(const Match& m) {return PHASES[std::min(m.zone.phase,PHASE_COUNT-1)].damage+(m.zone.phase>=PHASE_COUNT?4:0);}
bool Outside(const Match& m,LPCHARACTER ch) {return DISTANCE_APPROX(ch->GetX()-m.zone.cx,ch->GetY()-m.zone.cy)>m.zone.cr;}
void ZoneDamage(Match& m) {
    std::vector<std::pair<int,Fighter*>> out;
    for(auto& f:m.fighters)if(f.alive)if(auto* a=Actor(f))if(InGame(m,a) && Outside(m,a))out.push_back({a->GetHP(),&f});
    std::sort(out.begin(),out.end(),[](auto& a,auto& b){return a.first<b.first;});      // the weakest falls first: the one with most life outlasts the rest
    for(auto& [hp,f]:out) {
        if(m.finished)return;
        auto* a=Actor(*f);if(!a)continue;
        if(Alive(m)<=1)break;
        Hurt(m,*f,a,std::max(1,MaxHP(*f)*ZoneDamagePct(m)/100),nullptr,nullptr,FLAG_POISON,"Zona");
    }
}

// ------------------------------------------------------------------------------------------------ bots
void MoveTo(LPCHARACTER actor,long x,long y,bool force) {
    if(actor->IsStateMove() && !force)return;
    if(DISTANCE_APPROX(actor->GetX()-x,actor->GetY()-y)<60)return;
    actor->SetNowWalking(false);actor->SetRotationToXY(x,y);
    if(actor->Goto(x,y))actor->SendMovePacket(FUNC_WAIT,0,0,0,0);
}
void Travel(Fighter& f,LPCHARACTER actor,long x,long y) {           // follows a grid path; recomputed when the goal changes cell
    const int goal=grid.Id(x,y);const DWORD tick=get_dword_time();
    if(Sight(actor->GetX(),actor->GetY(),x,y) && DISTANCE_APPROX(actor->GetX()-x,actor->GetY()-y)<1500) {
        f.path.clear();f.goalCell=-1;
        if(static_cast<int32_t>(tick-f.moveAt)>=0) {MoveTo(actor,x,y,true);f.moveAt=tick+500;}
        return;
    }
    if(goal!=f.goalCell || f.path.empty()) {
        f.goalCell=goal;f.step=0;f.path=FindPath(grid.Id(actor->GetX(),actor->GetY()),goal);
        if(f.path.empty()) {f.goalCell=-1;MoveTo(actor,x,y,false);return;}
    }
    while(f.step<f.path.size() && DISTANCE_APPROX(actor->GetX()-grid.X(f.path[f.step]),actor->GetY()-grid.Y(f.path[f.step]))<180)++f.step;
    if(f.step>=f.path.size()) {f.path.clear();f.goalCell=-1;return;}
    if(!actor->IsStateMove() || static_cast<int32_t>(tick-f.moveAt)>=0) {MoveTo(actor,grid.X(f.path[f.step]),grid.Y(f.path[f.step]),true);f.moveAt=tick+1500;}
}

void Think(Match& m,Fighter& f,LPCHARACTER actor,int now) {
    const DWORD tick=get_dword_time();
    if(static_cast<int32_t>(tick-f.nextThink)<0)return;f.nextThink=tick+250;
    if(actor->GetPoint(POINT_MOV_SPEED)!=Speed(f))actor->SetPoint(POINT_MOV_SPEED,Speed(f));     // the sprint ends
    const int hpPct=static_cast<int>(actor->GetHP()*100LL/std::max(1,actor->GetMaxHP()));
    // nearest rival in sight
    Fighter* enemy=nullptr;LPCHARACTER enemyCh=nullptr;int best=INT_MAX;
    for(auto& o:m.fighters) {
        if(&o==&f || !o.alive)continue;auto* c=Actor(o);if(!c || !InGame(m,c) || c->IsDead())continue;
        const int d=DISTANCE_APPROX(c->GetX()-actor->GetX(),c->GetY()-actor->GetY());
        const bool remembered=f.target==c->GetVID() && d<f.vision*2;
        if((d<=f.vision || remembered) && d<best && (d<400 || Sight(actor->GetX(),actor->GetY(),c->GetX(),c->GetY()))) {best=d;enemy=&o;enemyCh=c;}
    }
    const bool hurtByZone=Outside(m,actor);
    const long zx=m.zone.tx,zy=m.zone.ty,zr=m.zone.tr;
    const bool outsideNext=DISTANCE_APPROX(actor->GetX()-zx,actor->GetY()-zy)>std::max<long>(200,zr-400);
    // abilities
    if(f.ability && now>=f.abilityReady) {
        bool use=false;
        if(f.ability==1)for(auto& o:m.fighters)if(&o!=&f && o.alive)if(auto* c=Actor(o))if(InGame(m,c) && DISTANCE_APPROX(c->GetX()-actor->GetX(),c->GetY()-actor->GetY())<WHIRL_RANGE-60)use=true;
        if(f.ability==2 && hpPct<50)use=true;
        if(f.ability==3 && ((enemy && best>900 && best<2500) || f.fleeUntil>now || (hurtByZone && zr>0)))use=true;
        if(f.ability==4 && enemy && best<400 && hpPct<65)use=true;
        if(use)UseAbility(m,f,actor);
        if(!f.alive)return;
    }
    // flee when much weaker than a close rival
    if(enemy && f.fleeUntil<=now && hpPct<28 && best<900) {
        const int enemyPct=static_cast<int>(enemyCh->GetHP()*100LL/std::max(1,enemyCh->GetMaxHP()));
        if(enemyPct>hpPct+15 && number(1,100)>f.aggression-40)f.fleeUntil=now+number(3,5);
    }
    if(f.fleeUntil>now && enemyCh) {
        const long ax=actor->GetX(),ay=actor->GetY();
        long dx=ax-enemyCh->GetX(),dy=ay-enemyCh->GetY();const long len=std::max<long>(1,DISTANCE_APPROX(dx,dy));
        long x=ax+dx*1200/len,y=ay+dy*1200/len;x=(x+zx)/2;y=(y+zy)/2;     // away from the rival, bending toward the safe zone
        Travel(f,actor,x,y);return;
    }
    if(hurtByZone && !(enemy && best<300)) {f.target=0;Travel(f,actor,m.zone.cx,m.zone.cy);return;}
    if(enemy && (best<1400 || f.weapon>=enemy->weapon || f.aggression>=85 || f.target==enemyCh->GetVID())) {
        f.target=enemyCh->GetVID();
        if(best>220) {Travel(f,actor,enemyCh->GetX(),enemyCh->GetY());return;}
        actor->SetRotationToXY(enemyCh->GetX(),enemyCh->GetY());
        if(static_cast<int32_t>(tick-f.attackAt)<0)return;
        f.attackAt=tick+number(850,1150);
        actor->SendMovePacket(FUNC_ATTACK,0,actor->GetX(),actor->GetY(),0);
        Strike(m,f,actor,*enemy,enemyCh,100);
        if(!enemy->alive)f.target=0;
        return;
    }
    // nearest barrel worth the walk
    LPCHARACTER barrel=nullptr;Barrel* bb=nullptr;int closest=f.vision*3/2;
    for(auto& b:m.barrels)if(b.vid)if(auto* c=CHARACTER_MANAGER::instance().Find(b.vid)) {
        const int d=DISTANCE_APPROX(c->GetX()-actor->GetX(),c->GetY()-actor->GetY());
        if(d<closest && (zr<=0 || DISTANCE_APPROX(c->GetX()-zx,c->GetY()-zy)<zr+500)){closest=d;barrel=c;bb=&b;}
    }
    if(barrel) {
        if(closest>200) {Travel(f,actor,barrel->GetX(),barrel->GetY());return;}
        actor->SetRotationToXY(barrel->GetX(),barrel->GetY());
        if(static_cast<int32_t>(tick-f.attackAt)<0)return;
        f.attackAt=tick+number(800,1000);actor->SendMovePacket(FUNC_ATTACK,0,actor->GetX(),actor->GetY(),0);
        HitBarrel(m,*bb,barrel,&f,actor);return;
    }
    if(outsideNext && m.zone.state>=1) {Travel(f,actor,zx,zy);return;}
    // wander inside the next circle
    if(f.roamUntil<=now || f.goalCell<0) {
        int cell=RandomCellInCircle(zr>0?zx:actor->GetX(),zr>0?zy:actor->GetY(),std::max<long>(800,std::min<long>(zr>0?zr:4000,5000)));
        if(cell<0)cell=RandomOpenCell();
        f.roamUntil=now+number(8,15);if(cell>=0){f.goalCell=-1;f.path.clear();f.spawnX=grid.X(cell);f.spawnY=grid.Y(cell);}
    }
    Travel(f,actor,f.spawnX,f.spawnY);
}

bool SpawnBot(Match& m,Fighter& f) {
    auto* actor=CHARACTER_MANAGER::instance().SpawnMob(20084,m.map,f.spawnX,f.spawnY,0,false,0,false);if(!actor)return false;
    actor->ConfigureWarBot(f.job);actor->SetPKMode(PK_MODE_FREE);actor->SetName(f.name.c_str());
    actor->SetLevel(number(cfg.minLevel,cfg.minLevel+40));actor->SetEmpire(static_cast<BYTE>(number(1,3)));
    actor->SetMaxHP(MaxHP(f));actor->SetHP(MaxHP(f));actor->SetPoint(POINT_MOV_SPEED,Speed(f));actor->SetPoint(POINT_ATT_SPEED,100);
    actor->SetPart(PART_MAIN,0);actor->SetPart(PART_WEAPON,0);
    if(!actor->Show(m.map,f.spawnX,f.spawnY,0)) {M2_DESTROY_CHARACTER(actor);return false;}
    f.vid=actor->GetVID();actor->StartStateMachine();return true;
}

void BotsTick(Match& m) {
    if(m.finished || !m.started)return;const int now=Now();
    for(auto& f:m.fighters) {
        if(!f.bot || !f.alive)continue;
        auto* actor=Actor(f);if(!actor) {Eliminate(m,f,nullptr,nullptr,"Desaparecido");if(m.finished)return;continue;}
        Think(m,f,actor,now);
        if(m.finished)return;
    }
}

// ------------------------------------------------------------------------------------------------ match life
std::vector<int> SpreadCells(int count) {
    std::vector<int> chosen;
    for(int k=0;k<count;++k) {
        int best=-1;long bestD=-1;
        for(int s=0;s<300;++s) {
            const int c=RandomOpenCell();if(c<0)break;
            long d=LONG_MAX;for(int o:chosen)d=std::min<long>(d,DISTANCE_APPROX(grid.X(c)-grid.X(o),grid.Y(c)-grid.Y(o)));
            if(d>bestD){bestD=d;best=c;}
        }
        if(best<0)break;chosen.push_back(best);
    }
    return chosen;
}

void CreateMatch(const Rows& rows) {
    if(!BuildGrid())return;
    const long map=SECTREE_MANAGER::instance().CreatePrivateMap(cfg.map);
    if(!map) {sys_err("BattleRoyale: CreatePrivateMap(%d) failed",cfg.map);return;}
    const int players=std::min<int>(static_cast<int>(rows.size()),cfg.players),bots=cfg.players-players,now=Now();
    auto msg=Query("INSERT INTO br_match (created,players,bots) VALUES ("+N(now)+","+N(players)+","+N(bots)+")");
    if(!msg || msg->uiSQLErrno || !msg->Get()->uiInsertID) {SECTREE_MANAGER::instance().DestroyPrivateMap(map);return;}
    auto match=std::make_unique<Match>();Match& m=*match;
    m.id=static_cast<int>(msg->Get()->uiInsertID);m.map=map;m.created=now;m.start=now+cfg.startDelay;m.players=players;m.bots=bots;
    std::vector<int> spots=SpreadCells(cfg.players);
    for(size_t i=spots.size();i<static_cast<size_t>(cfg.players);++i)spots.push_back(RandomOpenCell());
    std::vector<int> order(cfg.players);for(int i=0;i<cfg.players;++i)order[i]=i;
    for(int i=cfg.players-1;i>0;--i)std::swap(order[i],order[number(0,i)]);
    std::vector<std::string> names(std::begin(BOT_NAMES),std::end(BOT_NAMES));
    for(int i=static_cast<int>(names.size())-1;i>0;--i)std::swap(names[i],names[number(0,i)]);
    for(int i=0;i<cfg.players;++i) {
        Fighter f;f.slot=i;const int cell=spots[order[i]];f.spawnX=grid.X(cell);f.spawnY=grid.Y(cell);
        if(i<players) {f.pid=I(rows[i],0);f.name=rows[i].size()>1?rows[i][1]:"?";}
        else {f.bot=true;f.job=number(0,3);f.name="IA-"+names[(i-players)%names.size()];f.aggression=number(60,100);f.vision=number(1400,2400);f.arrived=true;}
        m.fighters.push_back(f);
    }
    // zone: the first circle covers the whole map around a point near the middle
    const long midX=grid.sx+grid.w*CELL/2,midY=grid.sy+grid.h*CELL/2;
    int centre=RandomCellInCircle(midX,midY,6000);if(centre<0)centre=RandomOpenCell();
    m.zone.cx=m.zone.fx=grid.X(centre);m.zone.cy=m.zone.fy=grid.Y(centre);
    m.zone.cr=m.zone.fr=static_cast<long>(std::max(grid.w,grid.h))*CELL*3/4;m.zone.phase=0;m.zone.phaseStart=m.start;NextTarget(m);
    for(auto& f:m.fighters) {
        if(f.bot) {if(!SpawnBot(m,f))f.alive=false;continue;}
        Exec("UPDATE br_queue SET status=1,match_id="+N(m.id)+",map_index="+N(map)+",x="+N(f.spawnX)+",y="+N(f.spawnY)+",joined="+N(now)+" WHERE pid="+N(f.pid)+" AND status=0");
    }
    m.barrels.resize(cfg.barrels);
    for(auto& b:m.barrels)SpawnBarrel(m,b);
    sys_log(0,"BattleRoyale: partida %d en mapa %ld: %d jugadores, %d bots, %d barriles, zona %ld,%ld r=%ld",m.id,map,players,bots,cfg.barrels,m.zone.cx,m.zone.cy,m.zone.cr);
    matches.push_back(std::move(match));
}

void Finish(Match& m) {
    if(m.finished)return;
    m.finished=true;m.endAt=Now();
    Fighter* winner=nullptr;for(auto& f:m.fighters)if(f.alive)winner=&f;
    int prize=0;
    if(winner) {
        winner->place=1;SaveResult(m,*winner,"Ganador");winner->leaveAt=Now()+10;
        if(!winner->bot)if(auto* ch=Actor(*winner))if(ch->GetDesc()) {
            prize=cfg.prize;GiveGold(ch,prize);
            ch->ChatPacket(CHAT_TYPE_COMMAND,"BREnd 1 %d %d %s %d",static_cast<int>(m.fighters.size()),prize,Clean(winner->name.c_str()).c_str(),winner->kills);
            ch->ChatPacket(CHAT_TYPE_INFO,"Has ganado el Battle Royale: +%d Yang.",prize);
        }
    }
    const std::string name=winner?winner->name:"-";
    Exec("UPDATE br_match SET finished="+N(m.endAt)+",winner_pid="+N(winner?winner->pid:0)+",winner_name='"+Clean(name.c_str())+"',winner_bot="+N(winner && winner->bot?1:0)+",prize="+N(prize)+",status=1 WHERE id="+N(m.id));
    ForPlayers(m,[&](LPCHARACTER ch){ch->ChatPacket(CHAT_TYPE_COMMAND,"BRWinner %s %d",Clean(name.c_str()).c_str(),winner && winner->bot?1:0);});
    if(winner && !winner->bot && prize>0) {
        char text[192];snprintf(text,sizeof(text),"Battle Royale: %s es el ultimo en pie y gana %d Yang.",winner->name.c_str(),prize);BroadcastNotice(text);
    }
    for(auto& f:m.fighters)if(f.bot && f.alive && !f.leaveAt)f.leaveAt=Now()+10;
    sys_log(0,"BattleRoyale: partida %d terminada, ganador %s (%s), premio %d",m.id,name.c_str(),winner && winner->bot?"bot":"jugador",prize);
}

void Close(Match& m) {
    for(auto& f:m.fighters)if(f.bot && f.vid)if(auto* c=CHARACTER_MANAGER::instance().Find(f.vid)){M2_DESTROY_CHARACTER(c);f.vid=0;}
    for(auto& b:m.barrels)if(b.vid)if(auto* c=CHARACTER_MANAGER::instance().Find(b.vid)){M2_DESTROY_CHARACTER(c);b.vid=0;}
    if(m.map)SECTREE_MANAGER::instance().DestroyPrivateMap(m.map);
    m.closed=true;
}

void Enter(Match& m,Fighter& f,LPCHARACTER ch) {
    f.arrived=true;f.name=ch->GetName();f.job=ch->GetJob()&3;
    if(ch->IsRiding())ch->StopRiding();
    if(ch->IsPolymorphed())ch->SetPolymorph(0);
    if(!ch->GetQuestFlag("battle_royale.pk"))ch->SetQuestFlag("battle_royale.pk",ch->GetPKMode()+1);
    ch->SetPKMode(PK_MODE_FREE);
    ch->ComputePoints();ch->SetPoint(POINT_HP_RECOVERY,0);ch->PointChange(POINT_HP,ch->GetMaxHP()-ch->GetHP());
    ch->ChatPacket(CHAT_TYPE_COMMAND,"BRStart %d %d",static_cast<int>(m.fighters.size()),std::max(0,m.start-Now()));
    ch->ChatPacket(CHAT_TYPE_INFO,"Battle Royale: rompe barriles para conseguir armas y equipo. El ultimo en pie gana %d Yang.",cfg.prize);
    SendLoot(f,ch);
    sys_log(0,"BattleRoyale: partida %d, %s llega (%ld,%ld)",m.id,ch->GetName(),ch->GetX(),ch->GetY());
}

void Hud(const Match& m,LPCHARACTER ch) {
    const Zone& z=m.zone;
    ch->ChatPacket(CHAT_TYPE_COMMAND,"BRHud %d %d %d %d %d %ld %ld %ld %ld %ld %ld %d",Alive(m),static_cast<int>(m.fighters.size()),m.started?0:std::max(0,m.start-Now()),
                   z.state,z.secs,z.cx-grid.sx,z.cy-grid.sy,z.cr,z.tx-grid.sx,z.ty-grid.sy,z.tr,ZoneDamagePct(m));   // the client works in map-local coordinates
}

void MatchTick(Match& m,int now) {
    if(m.closed)return;
    // players on the map
    int waiting=0;
    ForPlayers(m,[&](LPCHARACTER ch) {
        if(!Loaded(ch))return;
        Fighter* f=FighterOf(m,ch);
        if(!f || f->left) {Home(ch);return;}
        if(!f->arrived) {if(f->alive)Enter(m,*f,ch);else {Home(ch);return;}}
        if(f->leaveAt && now>=f->leaveAt) {f->left=true;Home(ch);return;}
        if(f->alive) {
            if(ch->GetMaxHP()!=MaxHP(*f) || ch->GetPoint(POINT_MOV_SPEED)!=Speed(*f) || ch->GetPart(PART_WEAPON)!=WeaponLook(*f))ch->ComputePoints();
            if(ch->IsRiding())ch->StopRiding();
            SendLoot(*f,ch);
        }
        Hud(m,ch);
    });
    for(auto& f:m.fighters)if(!f.bot && f.alive && !f.arrived)++waiting;
    if(!m.started && !m.finished) {
        if(!waiting && m.start>now+5)m.start=now+5;              // everybody is here: begin a little earlier
        if(now>=m.start) {
            for(auto& f:m.fighters)if(!f.bot && f.alive && !f.arrived){Eliminate(m,f,nullptr,nullptr,"Ausente");}
            m.started=true;m.start=now;m.zone.phaseStart=now;
            ForPlayers(m,[&](LPCHARACTER ch){ch->ChatPacket(CHAT_TYPE_INFO,"El Battle Royale ha comenzado. La zona segura empieza a cerrarse en %d segundos.",PHASES[0].wait);});
            sys_log(0,"BattleRoyale: partida %d empieza con %d luchadores",m.id,Alive(m));
            if(Alive(m)<=1)Finish(m);
        }
    }
    if(m.started && !m.finished) {
        UpdateZone(m,now);ZoneDamage(m);
        for(auto& b:m.barrels)if(!b.vid && b.respawnAt && now>=b.respawnAt)SpawnBarrel(m,b);
    }
    // broken barrels, bodies of fallen bots, then the end of the match
    for(auto& b:m.barrels)if(b.vid && b.broken){if(auto* c=CHARACTER_MANAGER::instance().Find(b.vid))M2_DESTROY_CHARACTER(c);b.vid=0;b.broken=false;}
    for(auto& f:m.fighters)if(f.bot && f.vid && f.leaveAt && now>=f.leaveAt)if(auto* c=CHARACTER_MANAGER::instance().Find(f.vid)){M2_DESTROY_CHARACTER(c);f.vid=0;}
    if(m.finished) {
        bool occupied=false;ForPlayers(m,[&](LPCHARACTER ch){occupied=true;if(now>=m.endAt+60)Home(ch);});
        if(!occupied && now>=m.endAt+12)Close(m);          // never destroy the instance with someone inside
    }
}

void Matchmaker(int now) {
    auto rows=Select("SELECT pid,name,joined FROM br_queue WHERE status=0 ORDER BY joined,pid");
    Exec("DELETE FROM br_queue WHERE status=1 AND joined<"+N(now-120));
    if(rows.empty())return;
    // only players that are online somewhere
    Rows online;
    for(auto& r:rows) {
        const DWORD pid=I(r,0);
        if(CHARACTER_MANAGER::instance().FindByPID(pid) || P2P_MANAGER::instance().FindByPID(pid))online.push_back(r);
        else if(I(r,2)<now-5)Exec("DELETE FROM br_queue WHERE pid="+N(pid)+" AND status=0");
    }
    if(online.empty())return;
    if(static_cast<int>(online.size())>=cfg.players || now-I(online[0],2)>=cfg.queueSeconds) {
        online.resize(std::min<size_t>(online.size(),cfg.players));
        CreateMatch(online);
    }
}

// ------------------------------------------------------------------------------------------------ every core
void State(LPCHARACTER ch,const Rows& queue,int now) {
    int count=0,oldest=0;bool mine=false;
    for(auto& r:queue)if(I(r,1)==0) {++count;if(!oldest || I(r,5)<oldest)oldest=I(r,5);if(static_cast<DWORD>(I(r,0))==ch->GetPlayerID())mine=true;}
    const int left=oldest?std::max(0,cfg.queueSeconds-(now-oldest)):cfg.queueSeconds;
    ch->ChatPacket(CHAT_TYPE_COMMAND,"BRState %d %d %d %d %d %d %d",mine?1:0,count,cfg.players,left,cfg.minLevel,cfg.prize,ch->GetLevel());
}

void Send(LPCHARACTER ch,const Row& r) {
    const DWORD pid=ch->GetPlayerID();
    Exec("DELETE FROM br_queue WHERE pid="+N(pid));
    if(!Loaded(ch) || ch->IsDead() || ch->IsObserverMode() || ch->GetMapIndex()>=10000 || ch->IsWarping() || ch->GetWarMap()) {
        ch->ChatPacket(CHAT_TYPE_INFO,"No pudiste entrar al Battle Royale: debes estar vivo y fuera de mazmorras y guerras.");return;
    }
    panels.erase(pid);
    ch->SetQuestFlag("battle_royale.exit_map",ch->GetMapIndex());ch->SetQuestFlag("battle_royale.exit_x",ch->GetX());ch->SetQuestFlag("battle_royale.exit_y",ch->GetY());
    ch->SetQuestFlag("battle_royale.restore",0);
    ch->ChatPacket(CHAT_TYPE_COMMAND,"BRQueueDone");
    ch->Save();
    sys_log(0,"BattleRoyale: %s entra a la partida %d (mapa %d)",ch->GetName(),I(r,2),I(r,3));
    ch->WarpSet(I(r,4),I(r,5),I(r,3));
}

void QueueTick(int now) {
    auto queue=Select("SELECT pid,status,match_id,map_index,x,y FROM br_queue");
    // column 5 of a waiting row is x=0, so the oldest time comes from a second query only when someone here needs the state
    Rows withTime;bool needState=!panels.empty();
    for(auto& r:queue)if(I(r,1)==0 && CHARACTER_MANAGER::instance().FindByPID(I(r,0)))needState=true;
    if(needState) {
        withTime=Select("SELECT pid,status,0,0,0,joined FROM br_queue WHERE status=0");
    }
    for(auto& r:queue) {
        auto* ch=CHARACTER_MANAGER::instance().FindByPID(I(r,0));
        if(!ch || !ch->GetDesc())continue;
        if(I(r,1)==1)Send(ch,r);
        else State(ch,withTime,now);
    }
    for(auto it=panels.begin();it!=panels.end();) {
        auto* ch=CHARACTER_MANAGER::instance().FindByPID(it->first);
        if(!ch || !ch->GetDesc()) {it=panels.erase(it);continue;}
        bool queued=false;for(auto& r:queue)if(static_cast<DWORD>(I(r,0))==it->first)queued=true;
        if(!queued)State(ch,withTime,now);
        ++it;
    }
}

void LocalPlayersTick() {
    std::vector<LPCHARACTER> list;
    CHARACTER_MANAGER::instance().for_each_pc([&](LPCHARACTER ch){if(ch->GetDesc())list.push_back(ch);});
    for(auto* ch:list) {
        if(!Loaded(ch) || ch->IsWarping())continue;
        const long map=ch->GetMapIndex();
        if(BRMap(map)) {if(!MatchOf(map))Home(ch);continue;}                     // instance without a match (server restarted): back home
        if(map==cfg.map && ch->GetQuestFlag("battle_royale.exit_map")>0 && !ch->GetQuestFlag("battle_royale.restore")) {Home(ch);continue;}   // logged out inside a match
        if(ch->GetQuestFlag("battle_royale.restore")) {
            const int pk=ch->GetQuestFlag("battle_royale.pk");
            if(pk>0)ch->SetPKMode(static_cast<BYTE>(std::clamp(pk-1,0,4)));
            ch->ComputePoints();
            ch->PointChange(POINT_HP,ch->GetMaxHP()-ch->GetHP());ch->PointChange(POINT_SP,ch->GetMaxSP()-ch->GetSP());
            for(const char* flag:{"battle_royale.restore","battle_royale.pk","battle_royale.exit_map","battle_royale.exit_x","battle_royale.exit_y"})ch->SetQuestFlag(flag,0);
            ch->ChatPacket(CHAT_TYPE_COMMAND,"BRClose");
            ch->ChatPacket(CHAT_TYPE_INFO,"Has vuelto del Battle Royale con tu equipo y tus habilidades.");
            ch->Save();
        }
        if(const int pending=ch->GetQuestFlag("battle_royale.pending")) {
            const long long room=std::max<long long>(0,GOLD_MAX-1-static_cast<long long>(ch->GetGold()));
            const int pay=static_cast<int>(std::min<long long>(room,pending));
            if(pay>0) {ch->PointChange(POINT_GOLD,pay,true);ch->SetQuestFlag("battle_royale.pending",pending-pay);ch->Save();ch->ChatPacket(CHAT_TYPE_INFO,"Premio del Battle Royale pendiente: +%d Yang.",pay);}
        }
    }
}

void Join(LPCHARACTER ch) {
    if(ch->GetLevel()<cfg.minLevel) {ch->ChatPacket(CHAT_TYPE_INFO,"Necesitas nivel %d para entrar al Battle Royale.",cfg.minLevel);return;}
    if(ch->IsDead() || ch->IsObserverMode() || ch->GetMapIndex()>=10000 || ch->GetWarMap()) {
        ch->ChatPacket(CHAT_TYPE_INFO,"Solo puedes entrar a la cola vivo y fuera de mazmorras, guerras o partidas.");return;
    }
    Exec("INSERT IGNORE INTO br_queue (pid,name,joined,status) VALUES ("+N(ch->GetPlayerID())+",'"+Clean(ch->GetName())+"',"+N(Now())+",0)");
    ch->ChatPacket(CHAT_TYPE_INFO,"Estas en la cola del Battle Royale. Si en %d segundos no hay %d jugadores, las plazas libres se llenan con bots.",cfg.queueSeconds,cfg.players);
    sys_log(0,"BattleRoyale: %s (nivel %d) entra en la cola",ch->GetName(),ch->GetLevel());
}
}   // namespace

// ------------------------------------------------------------------------------------------------ public
bool IsArena(LPCHARACTER ch) {return ch && ch->IsPC() && BRMap(ch->GetMapIndex());}

int Rule(LPCHARACTER a,LPCHARACTER v) {
    if(!v)return -1;
    const long map=v->GetMapIndex();
    if(!BRMap(map) && !(a && BRMap(a->GetMapIndex())))return -1;
    if(!a || a==v || a->GetMapIndex()!=map || a->IsDead() || v->IsDead())return 0;
    Match* m=MatchOf(map);if(!m || !m->started || m->finished)return 0;
    Fighter* fa=FighterOf(*m,a);if(!fa || !fa->alive)return 0;
    if(Barrel* b=BarrelOf(*m,v))return b->broken?0:1;
    Fighter* fv=FighterOf(*m,v);
    return fv && fv!=fa && fv->alive?1:0;
}

bool Damage(LPCHARACTER victim,LPCHARACTER attacker,int type,bool& dead) {
    dead=false;
    if(!victim || !BRMap(victim->GetMapIndex()))return false;
    Match* m=MatchOf(victim->GetMapIndex());
    if(!m || Rule(attacker,victim)!=1)return true;
    Fighter* fa=FighterOf(*m,attacker);
    if(Barrel* b=BarrelOf(*m,victim)) {
        if(type==DAMAGE_TYPE_NORMAL || type==DAMAGE_TYPE_NORMAL_RANGE || type==DAMAGE_TYPE_MELEE)HitBarrel(*m,*b,victim,fa,attacker);
        return true;
    }
    Fighter* fv=FighterOf(*m,victim);if(!fv || !fa)return true;
    if(type!=DAMAGE_TYPE_NORMAL && type!=DAMAGE_TYPE_NORMAL_RANGE && type!=DAMAGE_TYPE_MELEE)return true;     // only the basic blow exists here
    Strike(*m,*fa,attacker,*fv,victim,100);
    dead=!fv->alive;return true;
}

void OverridePoints(LPCHARACTER ch) {
    if(!ch || !ch->IsPC() || !BRMap(ch->GetMapIndex()))return;
    Match* m=MatchOf(ch->GetMapIndex());if(!m)return;
    Fighter* f=FighterOf(*m,ch);if(!f || !f->arrived)return;
    const int maxhp=MaxHP(*f);
    ch->SetRealPoint(POINT_MAX_HP,maxhp);ch->SetPoint(POINT_MAX_HP,0);ch->SetPoint(POINT_MAX_HP_PCT,0);ch->SetPoint(POINT_PARTY_TANKER_BONUS,0);
    ch->PointChange(POINT_MAX_HP,0);
    if(ch->GetHP()>maxhp)ch->SetPoint(POINT_HP,maxhp);
    ch->SetPoint(POINT_MOV_SPEED,Speed(*f));ch->PointChange(POINT_MOV_SPEED,0);
    ch->SetPoint(POINT_ATT_SPEED,100);ch->PointChange(POINT_ATT_SPEED,0);
    ch->SetPoint(POINT_HP_REGEN,0);ch->SetPoint(POINT_HP_RECOVER_CONTINUE,0);ch->SetPoint(POINT_STEAL_HP,0);
    ch->SetPart(PART_WEAPON,WeaponLook(*f));
    ch->SetPart(PART_MAIN,ArmorLook(*f)?ArmorLook(*f):ch->GetOriginalPart(PART_MAIN));
}

void Disconnect(LPCHARACTER ch) {
    if(!ch)return;
    panels.erase(ch->GetPlayerID());
    if(!ch->IsWarping())Exec("DELETE FROM br_queue WHERE pid="+N(ch->GetPlayerID())+" AND status=0");
    if(!BRMap(ch->GetMapIndex()))return;
    Match* m=MatchOf(ch->GetMapIndex());if(!m)return;
    Fighter* f=FighterOf(*m,ch);if(!f || !f->alive || !f->arrived)return;
    f->left=true;
    if(m->finished)return;                                   // the winner leaving after the end keeps the win
    Eliminate(*m,*f,nullptr,nullptr,"Desconectado");
}

void Command(LPCHARACTER ch,const char* argument) {
    if(!ch || !Loaded(ch))return;
    std::istringstream input(argument?argument:"");std::string action;input>>action;
    if(action.empty() || action=="open") {panels[ch->GetPlayerID()]=1;ch->ChatPacket(CHAT_TYPE_COMMAND,"BROpen");auto q=Select("SELECT pid,status,0,0,0,joined FROM br_queue WHERE status=0");State(ch,q,Now());return;}
    if(action=="close") {panels.erase(ch->GetPlayerID());return;}
    if(action=="join") {Join(ch);auto q=Select("SELECT pid,status,0,0,0,joined FROM br_queue WHERE status=0");State(ch,q,Now());return;}
    if(action=="unqueue") {Exec("DELETE FROM br_queue WHERE pid="+N(ch->GetPlayerID())+" AND status=0");ch->ChatPacket(CHAT_TYPE_INFO,"Has salido de la cola del Battle Royale.");
        auto q=Select("SELECT pid,status,0,0,0,joined FROM br_queue WHERE status=0");State(ch,q,Now());return;}
    if(Match* m=MatchOf(ch->GetMapIndex())) {
        Fighter* f=FighterOf(*m,ch);
        if(action=="skill" && f) {UseAbility(*m,*f,ch);return;}
        if(action=="leave" && f) {
            if(f->alive) {Eliminate(*m,*f,ch,nullptr,"Abandono");}
            f->left=true;Home(ch);return;
        }
    }
    // GM tools for testing: /battleroyale start (opens the queue match now), /battleroyale probe, /battleroyale zone (zone to its next phase)
    if(ch->GetGMLevel()>=GM_IMPLEMENTOR) {
        if(action=="start") {Exec("UPDATE br_queue SET joined=joined-"+N(cfg.queueSeconds)+" WHERE status=0");ch->ChatPacket(CHAT_TYPE_INFO,"BR: la cola se cierra en el siguiente segundo.");return;}
        if(Match* m=MatchOf(ch->GetMapIndex())) {
            if(action=="probe") {
                int bots=0,barrels=0;for(auto& f:m->fighters)if(f.bot && f.alive)++bots;for(auto& b:m->barrels)if(b.vid)++barrels;
                Fighter* f=FighterOf(*m,ch);
                ch->ChatPacket(CHAT_TYPE_INFO,"BR %d: vivos %d (bots %d) barriles %d zona fase %d r=%ld hp %d/%d arma %d casco %d armadura %d botas %d habilidad %d",m->id,Alive(*m),bots,barrels,m->zone.phase,m->zone.cr,
                               ch->GetHP(),ch->GetMaxHP(),f?f->weapon:-1,f?f->helmet:-1,f?f->armor:-1,f?f->boots:-1,f?f->ability:-1);
                return;
            }
            if(action=="zone" && m->started) {m->zone.phaseStart-=PHASES[std::min(m->zone.phase,PHASE_COUNT-1)].wait+PHASES[std::min(m->zone.phase,PHASE_COUNT-1)].shrink;return;}
            if(action=="loot") {if(Fighter* f=FighterOf(*m,ch))Loot(*m,*f,ch);return;}
            if(action=="qa_god") {if(Fighter* f=FighterOf(*m,ch)){f->god=!f->god;ch->ChatPacket(CHAT_TYPE_INFO,"BR: invulnerable %s (solo pruebas).",f->god?"SI":"NO");sys_log(0,"BattleRoyale: QA invulnerable %s = %d",ch->GetName(),f->god?1:0);}return;}
        }
    }
}

void Tick() {
    if(g_bAuthServer || !DBManager::instance().IsConnected())return;
    static DWORD last=0;const DWORD t=get_dword_time();if(static_cast<int32_t>(t-last)<250)return;last=t;
    if(!ready) {LoadConfig();EnsureTables();ready=true;if(Central()){Exec("DELETE FROM br_queue WHERE status=1");BuildGrid();}}
    const bool central=Central();
    if(central)for(auto& m:matches)if(!m->closed)BotsTick(*m);
    const int now=Now();if(now==lastSecond)return;lastSecond=now;
    QueueTick(now);
    if(central) {
        Matchmaker(now);
        for(auto& m:matches)MatchTick(*m,now);
        matches.erase(std::remove_if(matches.begin(),matches.end(),[](const std::unique_ptr<Match>& m){return m->closed;}),matches.end());
    }
    LocalPlayersTick();
}

void Shutdown() {
    for(auto& m:matches)if(!m->closed) {
        // the server stops: nobody wins, everybody goes home on the next login (LocalPlayersTick sees the instance without a match)
        Exec("UPDATE br_match SET status=2,finished="+N(Now())+" WHERE id="+N(m->id));
        for(auto& f:m->fighters)if(f.bot && f.vid)if(auto* c=CHARACTER_MANAGER::instance().Find(f.vid)){M2_DESTROY_CHARACTER(c);f.vid=0;}
        for(auto& b:m->barrels)if(b.vid)if(auto* c=CHARACTER_MANAGER::instance().Find(b.vid)){M2_DESTROY_CHARACTER(c);b.vid=0;}
        m->closed=true;
    }
    matches.clear();
}
}
