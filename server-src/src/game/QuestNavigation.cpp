#include "stdafx.h"
#include "QuestNavigation.h"
#include "NavPathfinder.h"
#include "QuestNavigationData.h"
#include "char.h"
#include "char_manager.h"
#include "questmanager.h"
#include "questpc.h"
#include "sectree_manager.h"
#include "target.h"
#include "WarSystems.h"
#include "BattleRoyale.h"
#include "config.h"
#include "utils.h"
#include "gm.h"
#include <sstream>
#include <set>
#include <unordered_set>

namespace questnav {
namespace {
struct Destination {int vnum=0,map=0,x=0,y=0,kind=0;DWORD vid=0;std::string label;};
struct Session {DWORD quest=0,token=0;int state=0,map=0,retries=0;DWORD combat=0;Destination goal;std::vector<Point> blocked;bool portal=false;};
std::unordered_map<DWORD,std::vector<Destination>> choices;
std::unordered_map<DWORD,Session> sessions;
std::unordered_map<DWORD,DWORD> requests;
std::string Hex(const std::string& s) {const char* h="0123456789abcdef";std::string out;for(unsigned char c:s){out+=h[c>>4];out+=h[c&15];}return out.empty()?"00":out;}
void Status(LPCHARACTER ch,const std::string& s) {ch->ChatPacket(CHAT_TYPE_COMMAND,"QuestNavStatus %s",Hex(s).c_str());}
quest::PC* PC(LPCHARACTER ch) {auto* pc=quest::CQuestManager::instance().GetPCForce(ch->GetPlayerID());return pc && pc->IsLoaded()?pc:nullptr;}
quest::QuestState* State(LPCHARACTER ch,DWORD id) {auto* pc=PC(ch);if(!pc)return nullptr;auto it=pc->quest_find(id);return it==pc->quest_end()||!it->second.bStart?nullptr:&it->second;}
std::string Name(int v) {for(const auto& n:NAMES)if(n.vnum==v)return n.name;return "Objetivo";}
int Base(int map) {return map>=10000?map/10000:map;}
int MapEmpire(int map) {map=Base(map);if(map>=1&&map<=6)return 1;if(map>=21&&map<=26)return 2;if(map>=41&&map<=46)return 3;return 0;}
std::vector<const Portal*> Travel(int from,int to,int empire) {
    if(from==to)return {};
    std::unordered_map<int,const Portal*> previous;std::queue<int> queue;queue.push(from);previous[from]=nullptr;
    while(!queue.empty()) {int m=queue.front();queue.pop();for(const auto& p:PORTALS) {
        if(p.from!=m || previous.count(p.to) || (MapEmpire(p.to)&&MapEmpire(p.to)!=empire))continue;
        previous[p.to]=&p;
        if(p.to==to) {std::vector<const Portal*> route;for(int at=to;at!=from;at=previous[at]->from)route.push_back(previous[at]);std::reverse(route.begin(),route.end());return route;}
        queue.push(p.to);
    }}return {};
}
std::vector<Destination> Destinations(LPCHARACTER ch,DWORD id) {
    auto* st=State(ch,id);if(!st)return {};
    auto& qm=quest::CQuestManager::instance();const auto qn=qm.GetQuestNameByIndex(id);const char* sn=qm.GetQuestStateName(qn,st->st);
    std::set<std::pair<int,int>> wanted;
    for(const auto& b:BINDINGS)if(qn==b.quest && sn && std::string(sn)==b.state)wanted.emplace(b.vnum,b.kind);
    if(qn=="levelup")if(auto* pc=PC(ch)) {int lev=pc->GetFlag("levelup.current"),pick=std::max(1,pc->GetFlag("levelup.select"));if(pc->GetFlag("levelup.buttonstate")==-1)for(auto h:HUNTS)if(h.level==lev&&h.pick==pick)wanted.emplace(h.vnum,1);}
    std::vector<Destination> out;
    for(auto* t:CTargetManager::instance().GetQuestTargets(ch->GetPlayerID(),id)) {
        Destination d;d.map=t->iMapIndex;d.kind=0;d.label=t->szTargetDesc;
        if(t->iType==TARGET_TYPE_VID) {auto* c=CHARACTER_MANAGER::instance().Find(t->iArg1);if(!c||c->IsDead()||c->IsPC())continue;d.map=c->GetMapIndex();d.x=c->GetX();d.y=c->GetY();d.vnum=c->GetRaceNum();d.vid=c->GetVID();if(d.label.empty())d.label=Name(d.vnum);wanted.erase({d.vnum,0});}
        else if(t->iType==TARGET_TYPE_POS) {d.x=t->iArg1;d.y=t->iArg2;d.kind=2;if(d.label.empty())d.label="Lugar de la misión";}
        else continue;
        if(d.map>0 && d.x>0&&d.y>0)out.push_back(d);
    }
    for(auto [v,kind]:wanted) {
        Destination best;double score=1e30;
        auto consider=[&](int map,int x,int y,DWORD vid) {
            if(MapEmpire(map)&&MapEmpire(map)!=ch->GetEmpire())return;
            const int current=Base(ch->GetMapIndex());const int target=Base(map);auto travel=Travel(current,target,ch->GetEmpire());
            double cost=(current==target?0:(travel.empty()?1e11:10000000.0*travel.size()))+DISTANCE_APPROX(ch->GetX()-x,ch->GetY()-y);
            if(vid)cost-=500;
            if(cost<score) {score=cost;best={v,map,x,y,kind,vid,Name(v)};}
        };
        auto visitor=[&](LPENTITY e) {if(!e->IsType(ENTITY_CHARACTER))return;auto* c=static_cast<LPCHARACTER>(e);if(c->GetRaceNum()==v&&!c->IsDead()&&!c->IsPC())consider(c->GetMapIndex(),c->GetX(),c->GetY(),c->GetVID());};
        SECTREE_MANAGER::instance().for_each(ch->GetMapIndex(),visitor);
        if(!best.vid)for(const auto& s:SPAWNS)if(s.vnum==v)consider(Base(ch->GetMapIndex())==s.map?ch->GetMapIndex():s.map,s.x,s.y,0);
        if(score<1e29)out.push_back(best);
    }
    std::stable_sort(out.begin(),out.end(),[&](const Destination&a,const Destination&b){return (a.map==ch->GetMapIndex()?0:1)<(b.map==ch->GetMapIndex()?0:1);});
    return out;
}
class RouteCollision {
public:
    RouteCollision(SECTREE_MAP& map,const std::vector<Point>& blocked):map_(map),blocked_(blocked){}

    bool Free(Point p){
        for(const auto obstacle:blocked_)
            if(std::abs(obstacle.x-p.x)<170&&std::abs(obstacle.y-p.y)<170)return false;
        return Clear(p.x,p.y)&&Clear(p.x+32,p.y)&&Clear(p.x-32,p.y)&&Clear(p.x,p.y+32)&&Clear(p.x,p.y-32);
    }

    bool Line(Point a,Point b){
        const int dx=b.x-a.x,dy=b.y-a.y;
        const int steps=std::max(std::abs(dx),std::abs(dy))/25+1;
        for(int i=1;i<=steps;++i)
            if(!Free({a.x+dx*i/steps,a.y+dy*i/steps}))return false;
        return true;
    }

private:
    bool Clear(int x,int y){
        if(x<0||y<0)return false;
        const int sx=x/SECTREE_SIZE,sy=y/SECTREE_SIZE;
        if(sx!=sectorX_||sy!=sectorY_){
            sectorX_=sx;sectorY_=sy;sector_=map_.Find(x,y);
        }
        return sector_&&!(sector_->GetAttribute(x,y)&(ATTR_BLOCK|ATTR_OBJECT));
    }

    SECTREE_MAP& map_;
    const std::vector<Point>& blocked_;
    int sectorX_=-1,sectorY_=-1;
    LPSECTREE sector_=nullptr;
};
std::vector<Point> Path(LPCHARACTER ch,Point goal,const std::vector<Point>& blocked) {
    auto* map=SECTREE_MANAGER::instance().GetMap(ch->GetMapIndex());if(!map)return {};
    const auto& s=map->m_setting;Point start{ch->GetX(),ch->GetY()};
    RouteCollision collision(*map,blocked);
    const auto walk=[&](Point p){return collision.Free(p);};
    // Find an approach tile, rather than aiming inside an NPC's collision capsule.
    std::vector<Point> candidates;
    for(int r=0;r<=700;r+=100)for(int dx=-r;dx<=r;dx+=100)for(int dy=-r;dy<=r;dy+=100)if((!r||abs(dx)==r||abs(dy)==r)) {
        Point p{((goal.x+dx-s.iBaseX)/100)*100+s.iBaseX+50,((goal.y+dy-s.iBaseY)/100)*100+s.iBaseY+50};
        if(walk(p))candidates.push_back(p);
        if(candidates.size()>=16)break;
    }
    std::sort(candidates.begin(),candidates.end(),[&](Point a,Point b){return hypot(a.x-goal.x,a.y-goal.y)+hypot(a.x-start.x,a.y-start.y)*.01<hypot(b.x-goal.x,b.y-goal.y)+hypot(b.x-start.x,b.y-start.y)*.01;});
    const auto line=[&](Point from,Point to){return collision.Line(from,to);};
    return FindQuestPath(start,candidates,s.iBaseX,s.iBaseY,s.iWidth,s.iHeight,walk,line,blocked.empty());
}
bool Allowed(LPCHARACTER ch) {return ch->CanHandleItem()&&!ch->IsDead()&&!ch->IsObserverMode()&&!ch->IsPolymorphed()&&!ch->GetWarMap()&&!wars::IsArena(ch)&&!br::IsArena(ch);}
bool Begin(LPCHARACTER ch,Session& session) {
    if(!Allowed(ch)) {Status(ch,"No puedes iniciar una ruta en este momento.");return false;}
    Point end{session.goal.x,session.goal.y};session.portal=false;
    if(session.goal.map==ch->GetMapIndex() && session.goal.kind==0) {
        double dx=ch->GetX()-end.x,dy=ch->GetY()-end.y,d=std::hypot(dx,dy);
        if(d<350)end={ch->GetX(),ch->GetY()};
        else {end.x+=static_cast<int>(dx/d*230);end.y+=static_cast<int>(dy/d*230);}
    }
    if(session.goal.map!=ch->GetMapIndex()) {
        if(ch->GetMapIndex()>=10000) {Status(ch,"El objetivo está fuera de esta instancia. Sal por su acceso normal.");return false;}
        auto route=Travel(Base(ch->GetMapIndex()),Base(session.goal.map),ch->GetEmpire());
        if(route.empty()){Status(ch,"Viaja al mapa del objetivo mediante su acceso habitual y vuelve a pulsar Ir.");return false;}
        end={route.front()->x,route.front()->y};session.portal=true;
    }
    auto points=Path(ch,end,session.blocked);if(points.empty()){Status(ch,"No se encontró una ruta transitable. Acércate a un camino y vuelve a intentarlo.");return false;}
    session.map=ch->GetMapIndex();session.combat=ch->GetLastCombatTime();
    ch->ChatPacket(CHAT_TYPE_COMMAND,"QuestNavBegin %u %u %d %d %d %d %d %d %d %u %s",session.token,session.quest,session.map,session.goal.map,session.goal.vnum,session.goal.kind,session.goal.x,session.goal.y,session.portal?1:0,session.goal.vid,Hex(session.goal.label).c_str());
    for(size_t i=0;i<points.size();++i)ch->ChatPacket(CHAT_TYPE_COMMAND,"QuestNavPoint %u %d %d",session.token,points[i].x,points[i].y);
    ch->ChatPacket(CHAT_TYPE_COMMAND,"QuestNavReady %u %u",session.token,static_cast<unsigned>(points.size()));return true;
}
void List(LPCHARACTER ch,DWORD id) {
    auto* state=State(ch,id);if(!state){Status(ch,"Esa misión ya no está activa.");return;}
    auto data=Destinations(ch,id);choices[ch->GetPlayerID()]=data;
    ch->ChatPacket(CHAT_TYPE_COMMAND,"QuestNavChoices %u %s",id,Hex(state->_title).c_str());
    for(size_t i=0;i<data.size();++i) {auto& d=data[i];auto* map=SECTREE_MANAGER::instance().GetMapRegion(Base(d.map));ch->ChatPacket(CHAT_TYPE_COMMAND,"QuestNavChoice %u %u %d %d %s %s",id,static_cast<unsigned>(i),d.kind,d.map,Hex(d.label).c_str(),Hex(map?map->strMapName:"Mapa").c_str());}
    if(data.empty())Status(ch,"Esta etapa no tiene un destino localizable. Consulta el texto de la misión.");
}
}
void Disconnect(LPCHARACTER ch) {sessions.erase(ch->GetPlayerID());choices.erase(ch->GetPlayerID());requests.erase(ch->GetPlayerID());}
void Tick() {
    static DWORD last=0;DWORD now=get_dword_time();if(g_bAuthServer||now-last<500)return;last=now;
    for(auto it=sessions.begin();it!=sessions.end();) {
        auto* ch=CHARACTER_MANAGER::instance().FindByPID(it->first);if(!ch){it=sessions.erase(it);continue;}
        auto* st=State(ch,it->second.quest);
        if(!st||st->st!=it->second.state||!Allowed(ch)||ch->GetLastCombatTime()!=it->second.combat) {Status(ch,!st||st->st!=it->second.state?"La misión cambió de etapa. Elige su nuevo objetivo.":"Recorrido detenido por combate o interacción.");it=sessions.erase(it);}else ++it;
    }
}
void Command(LPCHARACTER ch,const char* argument) {
    std::istringstream input(argument?argument:"");std::string action;input>>action;DWORD id=0,token=0;int selected=-1;
    if(!PC(ch)) {
        if(action=="resume") {int v,map,kind;if(input>>id>>v>>map>>kind>>token)ch->ChatPacket(CHAT_TYPE_COMMAND,"QuestNavRetry %u",token);}
        else Status(ch,"Se están cargando las misiones. Inténtalo en un momento.");return;
    }
    if(action=="qa" && ch->GetGMLevel()>=GM_IMPLEMENTOR && strncmp(ch->GetName(),"QAPetNav",8)==0) {
        auto i=sessions.find(ch->GetPlayerID());ch->ChatPacket(CHAT_TYPE_COMMAND,"QuestNavQA %u %ld %ld %ld %d %d",ch->GetPlayerID(),ch->GetMapIndex(),ch->GetX(),ch->GetY(),i==sessions.end()?0:static_cast<int>(i->second.quest),i==sessions.end()?0:i->second.retries);return;
    }
    if(action=="stop") {sessions.erase(ch->GetPlayerID());return;}
    DWORD now=get_dword_time();auto& last=requests[ch->GetPlayerID()];if(now-last<100){Status(ch,"Espera un instante y vuelve a elegir el objetivo.");return;}last=now;
    if(action=="quests"||action=="open") {ch->ChatPacket(CHAT_TYPE_COMMAND,"QuestNavQuestsClear");auto* pc=PC(ch);for(auto i=pc->quest_begin();i!=pc->quest_end();++i)if(i->second.bStart)ch->ChatPacket(CHAT_TYPE_COMMAND,"QuestNavQuest %u %s",i->first,Hex(i->second._title).c_str());return;}
    if(action=="quest") {if(input>>id)List(ch,id);return;}
    if(action=="go") {
        if(!(input>>id>>selected>>token))return;
        if(!State(ch,id)){Status(ch,"Esa misión ya no está activa. Elige su etapa actual.");return;}
        // Rebuild every choice to reject stale quest stages and forged coordinates.
        auto data=Destinations(ch,id);auto old=choices.find(ch->GetPlayerID());if(old==choices.end()||selected<0||selected>=static_cast<int>(old->second.size()))return;
        auto chosen=old->second[selected];auto match=std::find_if(data.begin(),data.end(),[&](const Destination& d){return d.vnum==chosen.vnum&&d.kind==chosen.kind&&d.map==chosen.map;});
        if(match==data.end()){List(ch,id);Status(ch,"El objetivo cambió. Selecciónalo de nuevo.");return;}
        Session s;s.quest=id;s.token=token;s.state=State(ch,id)->st;s.goal=*match;if(Begin(ch,s))sessions[ch->GetPlayerID()]=s;return;
    }
    if(action=="resume") {
        int v=0,map=0,kind=0;if(!(input>>id>>v>>map>>kind>>token))return;
        if(!State(ch,id)){ch->ChatPacket(CHAT_TYPE_COMMAND,"QuestNavRetry %u",token);return;}
        auto data=Destinations(ch,id);auto match=std::find_if(data.begin(),data.end(),[&](const Destination& d){return d.vnum==v&&Base(d.map)==Base(map)&&d.kind==kind;});
        if(match==data.end()){List(ch,id);Status(ch,"La etapa cambió durante el viaje. Elige el objetivo actual.");return;}
        Session s;s.quest=id;s.token=token;s.state=State(ch,id)->st;s.goal=*match;if(Begin(ch,s))sessions[ch->GetPlayerID()]=s;return;
    }
    if(action=="blocked") {
        int x,y;if(!(input>>token>>x>>y))return;auto i=sessions.find(ch->GetPlayerID());if(i==sessions.end()||i->second.token!=token)return;
        auto& s=i->second;if(++s.retries>3){sessions.erase(i);Status(ch,"Recorrido detenido: hay un obstáculo. Muévete un poco y vuelve a pulsar Ir.");return;}
        if(hypot(x-ch->GetX(),y-ch->GetY())>600)return;s.blocked.push_back({x,y});
        if(!Begin(ch,s))sessions.erase(ch->GetPlayerID());return;
    }
    if(action=="arrived") {if(!(input>>token))return;auto i=sessions.find(ch->GetPlayerID());if(i==sessions.end()||i->second.token!=token)return;
        if(!i->second.portal)sessions.erase(i);return;
    }
}
}
