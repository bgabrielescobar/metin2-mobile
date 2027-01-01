#include "stdafx.h"
#include "GuildLadder.h"
#include "PatrolConfig.h"
#include "char.h"
#include "db.h"
#include "guild.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace ladder {
namespace {
std::map<int,Guild> guilds;Rules rules;bool tried=false;
std::unique_ptr<SQLMsg> Query(const std::string& sql) {return DBManager::instance().DirectQuery("%s",sql.c_str());}
std::vector<std::vector<std::string>> Select(const std::string& sql) {
    auto msg=Query(sql);std::vector<std::vector<std::string>> out;if(!msg || msg->uiSQLErrno || !msg->Get()->pSQLResult)return out;
    auto* res=msg->Get()->pSQLResult;while(auto row=mysql_fetch_row(res)) {out.emplace_back();for(unsigned i=0;i<mysql_num_fields(res);++i)out.back().push_back(row[i]?row[i]:"0");}
    return out;
}
std::string N(long long n) {return std::to_string(n);}
std::string Spaced(std::string s,char from,char to) {std::replace(s.begin(),s.end(),from,to);return s;}
// Life, blow and defence of an ordinary fighter by level. The top end matches the hired fighters of a guild with everything trained.
double Curve(const double (&table)[10],int level) {
    constexpr int AT[10]={1,10,20,35,50,70,100,200,400,1000};level=std::clamp(level,1,1000);int i=1;while(AT[i]<level)++i;
    return table[i-1]+(table[i]-table[i-1])*(level-AT[i-1])/(AT[i]-AT[i-1]);
}
}
bool Load() {
    if(tried)return !guilds.empty();tried=true;
    std::ifstream file("conf/gremios-ia.txt");if(!file) {sys_err("GREMIOS IA: falta conf/gremios-ia.txt");return false;}
    std::map<std::string,int*> keys={{"ENTRADA",&rules.warmup},{"DURACION",&rules.battle},{"META",&rules.target},{"MINIMO",&rules.field},{"BLOQUEO",&rules.lock},{"VIDA",&rules.hp},{"DANO",&rules.damage},{"PREMIO",&rules.prize}};
    std::string line;Guild* last=nullptr;int bad=0;
    while(std::getline(file,line)) {
        std::istringstream in(line);std::string key;if(!(in>>key) || key[0]=='#')continue;
        if(key=="GREMIO") {
            Guild g;if(!(in>>g.id>>g.division>>g.points>>g.name) || g.id<1 || g.id>9999 || g.division<1 || g.division>6 || guilds.count(g.id)) {++bad;last=nullptr;continue;}
            g.name=Spaced(g.name.substr(0,40),'_',' ');last=&(guilds[g.id]=g);
        }else if(key=="MIEMBRO") {
            Member m;if(!last || !(in>>m.name>>m.job>>m.level>>m.tone>>m.skill>>m.power) || m.job<0 || m.job>3 || m.level<1 || m.level>1000 || m.tone<0 || m.tone>4) {++bad;continue;}
            m.name=m.name.substr(0,20);m.skill=std::clamp(m.skill,0,100);m.power=std::clamp(m.power,20,1000);last->members.push_back(m);
        }else {auto it=keys.find(key);int value=0;if(it==keys.end() || !(in>>value))++bad;else *it->second=value;}
    }
    for(auto it=guilds.begin();it!=guilds.end();)if(it->second.members.size()<3) {++bad;it=guilds.erase(it);}else ++it;
    rules.warmup=std::clamp(rules.warmup,15,600);rules.battle=std::clamp(rules.battle,60,3600);rules.target=std::clamp(rules.target,1,200);rules.field=std::clamp(rules.field,1,6);
    rules.hp=std::clamp(rules.hp,5,2000);rules.damage=std::clamp(rules.damage,5,2000);rules.prize=std::clamp(rules.prize,0,100000000);
    Query("CREATE TABLE IF NOT EXISTS player.war_ai_rank (side TINYINT NOT NULL,guild_id INT UNSIGNED NOT NULL,points INT NOT NULL,wins INT NOT NULL DEFAULT 0,losses INT NOT NULL DEFAULT 0,cleared TINYINT NOT NULL DEFAULT 0,PRIMARY KEY(side,guild_id)) ENGINE=InnoDB");
    Query("CREATE TABLE IF NOT EXISTS player.war_ai_challenge (guild_id INT UNSIGNED PRIMARY KEY,rival INT UNSIGNED NOT NULL,empire TINYINT NOT NULL,created INT UNSIGNED NOT NULL) ENGINE=InnoDB");
    sys_log(0,"GREMIOS IA: gremios=%d lineas_ignoradas=%d",static_cast<int>(guilds.size()),bad);return !guilds.empty();
}
const Rules& Rule() {return rules;}
const std::map<int,Guild>& Guilds() {return guilds;}
const Guild* Find(int id) {auto it=guilds.find(id);return it==guilds.end()?nullptr:&it->second;}
const char* Division(int division) {const char* names[]={"-","Bronce","Hierro","Plata","Oro","Diamante","Leyenda"};return names[std::clamp(division,0,6)];}
squads::Fighter Ordinary(int level,int job,int power) {
    constexpr double HP[10]={250,900,2200,4500,7500,12000,19000,32000,52000,101500},ATT[10]={20,66,120,235,360,525,820,1500,2900,6100},DEF[10]={5,20,40,80,130,220,400,650,1100,2030};
    squads::Fighter f;f.job=job;f.level=level;f.hpRef=std::max(1,static_cast<int>(Curve(HP,level)*rules.hp/100));f.attRef=std::max(1,static_cast<int>(Curve(ATT,level)*rules.damage/100));
    f.hp=std::max(50,static_cast<int>(static_cast<double>(f.hpRef)*patrols::JOB_HP_PERCENT[job]/100*power/100));
    f.att=std::max(1,static_cast<int>(static_cast<double>(f.attRef)*patrols::JOB_DAMAGE_PERCENT[job]/100*(100+(power-100)*.6)/100));f.def=static_cast<int>(Curve(DEF,level));f.rank=std::clamp(1+level/15,1,20);
    const patrols::Route* best=&patrols::ROUTES[0];for(auto& r:patrols::ROUTES)if(abs(r.level-level)<abs(best->level-level))best=&r;
    f.armor=best->armor[job];f.weapon=best->weapon[job];return f;
}
std::vector<squads::Fighter> Roster(const Guild& guild) {
    std::vector<squads::Fighter> out;
    for(auto& m:guild.members) {
        auto f=Ordinary(m.level,m.job,m.power);f.name=m.name;squads::Character(f,m.tone);
        // A skilled member thinks faster and doubts less about what its network prefers.
        f.temperature=130-m.skill*85/100;f.thinkMs=850-m.skill*45/10;out.push_back(f);
    }return out;
}
Standing Get(int side,DWORD id) {
    Standing s;if(side)if(auto* g=Find(id))s.points=g->points;
    auto rows=Select("SELECT points,wins,losses,cleared FROM player.war_ai_rank WHERE side="+N(side)+" AND guild_id="+N(id));
    if(!rows.empty()) {auto& r=rows[0];s={atoi(r[0].c_str()),atoi(r[1].c_str()),atoi(r[2].c_str()),atoi(r[3].c_str())};}
    return s;
}
bool Open(const Guild& guild,const Standing& mine) {return !rules.lock || guild.division<=mine.cleared+1;}
void Show(LPCHARACTER ch) {
    if(!Load())return;
    struct Row {int side,id,division,low,high;Standing s;bool locked;std::string name;};std::vector<Row> rows;
    std::map<int,Standing> known;for(auto& r:Select("SELECT guild_id,points,wins,losses FROM player.war_ai_rank WHERE side=1"))known[atoi(r[0].c_str())]={atoi(r[1].c_str()),atoi(r[2].c_str()),atoi(r[3].c_str()),0};
    const DWORD gid=ch->GetGuild()?ch->GetGuild()->GetID():0;const Standing mine=gid?Get(0,gid):Standing{};
    for(auto& [id,g]:guilds) {
        Row r{1,id,g.division,1000,1,{g.points},!Open(g,mine),g.name};if(known.count(id))r.s=known[id];
        for(auto& m:g.members) {r.low=std::min(r.low,m.level);r.high=std::max(r.high,m.level);}rows.push_back(r);
    }
    bool listed=false;
    for(auto& r:Select("SELECT r.guild_id,r.points,r.wins,r.losses,r.cleared,g.name,g.level FROM player.war_ai_rank r JOIN player.guild g ON g.id=r.guild_id WHERE r.side=0 ORDER BY r.points DESC LIMIT 20")) {
        const int id=atoi(r[0].c_str()),level=atoi(r[6].c_str());if(id==static_cast<int>(gid))listed=true;
        rows.push_back({0,id,std::clamp(atoi(r[4].c_str())+1,1,6),level,level,{atoi(r[1].c_str()),atoi(r[2].c_str()),atoi(r[3].c_str()),0},true,r[5]});
    }
    if(gid && !listed)rows.push_back({0,static_cast<int>(gid),std::clamp(mine.cleared+1,1,6),ch->GetGuild()->GetLevel(),ch->GetGuild()->GetLevel(),mine,true,ch->GetGuild()->GetName()});
    std::stable_sort(rows.begin(),rows.end(),[](const Row& a,const Row& b) {return a.s.points>b.s.points;});
    ch->ChatPacket(CHAT_TYPE_COMMAND,"WarRankClear %u %d %d %d",gid,mine.cleared,rules.target,static_cast<int>(rows.size()));int place=0;
    for(auto& r:rows)ch->ChatPacket(CHAT_TYPE_COMMAND,"WarRankRow %d %d %d %d %d %d %d %d %d %d %s",++place,r.side,r.id,r.division,r.s.points,r.s.wins,r.s.losses,r.low,r.high,r.locked?1:0,Spaced(r.name,' ','_').c_str());
}
void ShowRoster(LPCHARACTER ch,int id) {
    if(!Load())return;const Guild* g=Find(id);if(!g)return;
    ch->ChatPacket(CHAT_TYPE_COMMAND,"WarRosterClear %d",id);
    for(auto& m:g->members)ch->ChatPacket(CHAT_TYPE_COMMAND,"WarRosterRow %d %s %d %d %d %d %d",id,m.name.c_str(),m.job,m.level,m.tone,m.skill,m.power);
}
Result Settle(DWORD playerGuild,const Guild& rival,int winner) {
    Result out;if(winner<0)return out;const Standing mine=Get(0,playerGuild),theirs=Get(1,rival.id);
    const double chance=1/(1+std::pow(10.,(theirs.points-mine.points)/400.));const bool won=winner==0;
    out.delta=static_cast<int>(std::lround(40*((won?1:0)-chance)));out.delta=std::max(out.delta,-mine.points);out.rivalDelta=-out.delta/2;       // the ladder moves slower than who climbs it
    out.unlocked=won && rival.division>mine.cleared;out.prize=won?static_cast<int>(std::min<long long>(1000000000,static_cast<long long>(rules.prize)*rival.division)):0;
    auto save=[](int side,DWORD id,const Standing& s) {Query("REPLACE INTO player.war_ai_rank (side,guild_id,points,wins,losses,cleared) VALUES ("+N(side)+","+N(id)+","+N(s.points)+","+N(s.wins)+","+N(s.losses)+","+N(s.cleared)+")");};
    save(0,playerGuild,{mine.points+out.delta,mine.wins+won,mine.losses+!won,out.unlocked?rival.division:mine.cleared});
    save(1,rival.id,{std::max(100,theirs.points+out.rivalDelta),theirs.wins+!won,theirs.losses+won,0});
    if(out.prize) {
        Query("INSERT IGNORE INTO player.war_fund (guild_id) VALUES ("+N(playerGuild)+")");
        Query("UPDATE player.war_fund SET gold=LEAST(2000000000,gold+"+N(out.prize)+") WHERE guild_id="+N(playerGuild));
    }
    return out;
}
}
