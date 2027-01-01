// This executable is a local QA tool. Fixture mode shares the independent
// server peer used by the contract test; it is never part of the Android app.
#define M2_GAME_FIXTURE_HELPERS_ONLY
#include <cstdlib>
#include "game_client_test.cpp"
#include <m2/net/AuthClient.h>
#include <m2/input/LeaveCountdown.h>
#include <cmath>
#include <sstream>
#include <set>
#include <initializer_list>
#include <filesystem>

namespace {
struct ActorTargetProbe {
    const char* mode;
    std::int32_t x,y;
    std::initializer_list<std::pair<std::uint16_t,std::uint16_t>> races;
    std::uint8_t type=0;
    float radius=5500.f;
    bool Contains(std::uint16_t race)const{
        return std::any_of(races.begin(),races.end(),[race](const auto& span){
            return race>=span.first&&race<=span.second;
        });
    }
};
const ActorTargetProbe* FindActorTargetProbe(const std::string& mode){
    static const ActorTargetProbe cases[]={
        {"--black-wind-test",395700,856700,{{401,406},{431,436},{451,456}}},
        {"--savages-test",345700,833400,{{501,504},{531,534},{551,554},{591,591},{595,595},{36591,36591}}},
        {"--white-oath-test",395800,882500,{{301,304},{331,334},{351,354}}},
        {"--metins-test",367100,831400,{{8005,8007}},2,12000.f},
        {"--jayang-veins-test",340100,880600,{{20047,20047},{20049,20054}},1,12000.f},
        {"--bokjung-veins-test",137200,267100,{{20047,20047},{20049,20054}},1,12000.f},
        {"--bakra-veins-test",867600,221200,{{20047,20047},{20049,20054}},1,12000.f},
    };
    const auto found=std::find_if(std::begin(cases),std::end(cases),[&mode](const auto& probe){return mode==probe.mode;});
    return found==std::end(cases)?nullptr:found;
}
struct MobChaseObservation {
    unsigned race=0,duration=0;
    bool intermediatePosition=false,attackAfterApproach=false;
    unsigned damagePackets=0;
    int hpBefore=0,hpAfter=0;
};

MobChaseObservation ObserveMobChase(m2::net::GameClient& game){
    using namespace std::chrono;
    MobChaseObservation result;
    result.hpBefore=result.hpAfter=game.World().points[5];
    const auto damageBefore=game.Combat().ownDamagePackets;
    std::map<std::uint32_t,std::pair<std::uint32_t,unsigned>> chases;
    const auto until=steady_clock::now()+seconds(15);
    while(game.GetState()==m2::net::GameState::World&&steady_clock::now()<until){
        game.Poll();
        for(const auto& [vid,actor]:game.Actors()){
            if(actor.type!=0||actor.race!=115||actor.dead)continue;
            const auto pose=game.SampleActor(actor);
            if(actor.moveFunction==0&&pose.moving&&std::hypot(pose.x-actor.startX,pose.y-actor.startY)>5&&
               std::hypot(pose.x-actor.targetX,pose.y-actor.targetY)>5){
                chases.emplace(vid,std::make_pair(actor.generation,actor.attackSerial));
                result.race=actor.race;
                result.duration=actor.durationMs;
                result.intermediatePosition=true;
            }
            const auto chase=chases.find(vid);
            if(chase!=chases.end()&&actor.generation==chase->second.first&&actor.attackSerial>chase->second.second&&!pose.moving)
                result.attackAfterApproach=true;
        }
        result.damagePackets=game.Combat().ownDamagePackets-damageBefore;
        result.hpAfter=game.World().points[5];
        if(result.attackAfterApproach&&result.damagePackets&&result.hpAfter<result.hpBefore)break;
        if(game.Combat().dead)break;
        std::this_thread::sleep_for(milliseconds(4));
    }
    return result;
}

struct GreatswordSkillObservation {
    unsigned weapon=0,learned=0,auraConfirmed=0,spinHits=0,spinDamage=0;
    int auraManaDebit=0,attackGradeDelta=0,spinManaDebit=0;
    const char* stage="equipment";

    bool Passed(bool mental)const{
        const bool trained=mental?learned==1:learned==2&&auraConfirmed==1&&auraManaDebit>0&&attackGradeDelta>0;
        return weapon==3000&&trained&&
            spinManaDebit>0&&spinHits>0&&spinDamage>0;
    }
};

GreatswordSkillObservation ObserveGreatswordSkills(m2::net::GameClient& game,unsigned skill){
    using namespace std::chrono;
    GreatswordSkillObservation result;
    const auto& rule=*m2::net::OffensiveSkillRule(skill);
    const bool mental=rule.group==2;
    const bool mentalStrike=skill==m2::net::StrikeSkillId;
    const auto waitFor=[&](auto done,seconds timeout=seconds(5)){
        const auto deadline=steady_clock::now()+timeout;
        while(game.GetState()==m2::net::GameState::World&&!game.Combat().dead&&steady_clock::now()<deadline){
            game.Poll();
            if(done())return true;
            std::this_thread::sleep_for(milliseconds(4));
        }
        return false;
    };
    if(!waitFor([&]{
        const auto* item=FindInventoryItem(game.Inventory(),{1,274});
        return item&&item->vnum==3000&&game.Skills().ready&&game.Movement().clockReady;
    }))return result;
    result.weapon=3000;

    result.stage="train";
    for(const auto id:{mental?0u:4u,skill}){
        if(!id)continue;
        if(!waitFor([&]{return game.UpgradeSkill(id);})||!waitFor([&]{return game.Skills().levels[id].level==1&&!game.Skills().pending;}))return result;
        ++result.learned;
    }
    if(!mental){
        result.stage="aura";
        const auto spBeforeAura=game.World().points[7],attackBefore=game.World().points[18];
        if(!waitFor([&]{return game.UseSelfSkill(4,90);})||!waitFor([&]{
            return game.Skills().confirmed&&game.SkillActiveMs(4)&&game.World().points[7]<spBeforeAura&&game.World().points[18]>attackBefore;
        }))return result;
        result.auraConfirmed=game.Skills().confirmed;
        result.auraManaDebit=spBeforeAura-game.World().points[7];
        result.attackGradeDelta=game.World().points[18]-attackBefore;
        if(!waitFor([&]{return !game.SkillCastMs();}))return result;
    }

    result.stage="target";
    std::uint32_t victim=0;
    const auto nearby=[&]{
        std::vector<std::uint32_t> actors;
        for(const auto& [vid,actor]:game.Actors()){
            if(!m2::net::IsCombatTargetType(actor.type)||actor.dead)continue;
            const auto pose=game.SampleActor(actor);
            if(std::hypot(pose.x-game.World().x,pose.y-game.World().y)<=rule.castRange+(mental?50.f:0.f))actors.push_back(vid);
        }
        return actors;
    };
    if(!waitFor([&]{
        if(victim&&game.Target().vid==victim&&game.Target().hpKnown)return true;
        if(!victim){
            float distance=mentalStrike?230.f:mental?320.f:rule.castRange;
            std::uint32_t closest=0;
            for(const auto vid:nearby()){
                const auto pose=game.SampleActor(game.Actors().at(vid));
                const auto length=std::hypot(pose.x-game.World().x,pose.y-game.World().y);
                // Golpe has a long windup. Prefer an already stationary
                // target inside its first area for the damage acknowledgement.
                if(mentalStrike&&(pose.moving||length<110.f))continue;
                if(length<distance&&(!mental||mentalStrike||length>=160.f)){distance=length;closest=vid;}
            }
            if(closest&&game.SendTarget(closest))victim=closest;
        }
        return false;
    },seconds(18)))return result;

    result.stage=mentalStrike?"strike":mental?"pulse":"spin";
    const auto manaBeforeSpin=game.World().points[7];
    const auto target=game.Actors().find(victim);
    if(target==game.Actors().end())return result;
    const auto pose=game.SampleActor(target->second);
    const float heading=std::atan2(pose.x-game.World().x,pose.y-game.World().y)*180.f/3.141592654f;
    if(!game.BeginOffensiveSkill(skill,victim,heading))return result;
    auto lowestMana=manaBeforeSpin;
    waitFor([&]{
        lowestMana=std::min(lowestMana,game.World().points[7]);
        game.PulseOffensiveSkill(nearby());
        return game.OffensiveSkill().positiveDamageEvents>0;
    });
    result.spinHits=game.OffensiveSkill().hitsSent;
    result.spinDamage=game.OffensiveSkill().positiveDamageEvents;
    result.spinManaDebit=manaBeforeSpin-lowestMana;
    if(result.Passed(mental))result.stage="complete";
    return result;
}

struct LeaveMenuObservation {
    bool resumed=false;
    bool deadlineReached=false;
    std::int64_t elapsedMs=0;
    bool inventoryReply=false;
};

LeaveMenuObservation ObserveLeaveMenu(m2::net::GameClient& game){
    using namespace std::chrono;
    m2::input::LeaveCountdown countdown;
    const auto& world=game.World();
    const auto vid=world.vid;
    const auto x=world.x,y=world.y;
    const auto initiallyReceived=world.packetsReceived;
    const auto sameWorld=[&]{
        return game.GetState()==m2::net::GameState::World&&game.Secure()&&game.Connected()&&
            game.World().vid==vid&&game.World().x==x&&game.World().y==y&&game.World().packetsReceived>=initiallyReceived;
    };
    const auto tick=[&]{game.Poll();std::this_thread::sleep_for(milliseconds(8));};
    LeaveMenuObservation result;
    countdown.Open();
    while(sameWorld()&&countdown.SecondsRemaining()>57)tick();
    if(!sameWorld()||!countdown.SecondsRemaining())return result;
    countdown.Close();
    const auto afterResume=steady_clock::now()+milliseconds(250);
    while(sameWorld()&&steady_clock::now()<afterResume)tick();
    result.resumed=sameWorld()&&!countdown.IsOpen();
    if(!result.resumed)return result;

    const auto start=steady_clock::now();
    countdown.Open(start);
    const auto inventoryBefore=game.Inventory().action.completed;
    bool inventoryRequested=false;
    while(sameWorld()&&countdown.SecondsRemaining()){
        // This read-only QA request proves the server still responds late in
        // the grace period, independent of its ping schedule.
        if(!inventoryRequested&&countdown.SecondsRemaining()<=8)inventoryRequested=game.SyncInventory();
        tick();
    }
    result.elapsedMs=duration_cast<milliseconds>(steady_clock::now()-start).count();
    result.deadlineReached=sameWorld()&&countdown.IsOpen()&&countdown.SecondsRemaining()==0;
    result.inventoryReply=inventoryRequested&&!game.Inventory().action.pending&&game.Inventory().action.completed>inventoryBefore;
    return result;
}

struct PortalCase {
    const char* mode;
    std::int32_t portalX,portalY,destinationX,destinationY;
    std::uint16_t originPort=0,destinationPort=0;
};
const PortalCase* FindPortal(const std::string& mode){
    static constexpr PortalCase cases[]={
#define REGION_PORTAL(map,warp,x,y,u,v,port,dest) {"--route-" #map "-" #warp,x,y,u,v,port,dest},
#include "RegionPortals.inc"
#undef REGION_PORTAL
#define EXTRA_PORTAL(key,map,warp,x,y,u,v,port,dest) {"--extra-" #key,x,y,u,v,port,dest},
#include "ExtraPortals.inc"
#undef EXTRA_PORTAL
        {"--warp-10020",321700,901500,135600,4300,11011,11011},
        {"--warp-10019",135400,3800,321100,900900,11011,11011},
        {"--warp-10067",407400,875700,775200,447700,11011,11011},
        {"--warp-10068",775200,447100,406200,875600,11011,11011},
        {"--warp-10026",499700,298900,288700,5700,11012,11011},
        {"--warp-10025",287500,5700,499300,298400,11011,11012},
        {"--warp-10013",332700,744800,553600,144100,11013,11013},
        {"--warp-10014",553700,145500,332600,746800,11013,11013},
        {"--warp-10016",347300,634100,60000,496000,11012,11013},
        {"--warp-10015",60000,494600,346700,632900,11013,11012},
        {"--warp-10028",286100,44600,1119900,70800,11011,11011},
        {"--warp-10027",1120300,71000,286600,43700,11011,11011},
        {"--transfer-test",402000,899600,450300,905000},
        {"--transfer-city2-test",450100,903300,400200,899500},
        {"--transfer-b3-test",87600,215100,111800,216100,11012,11011},
        {"--transfer-b1-test",113000,213600,87600,213100,11011,11012},
        {"--transfer-c3-test",935300,217400,906400,221400,11013,11011},
        {"--transfer-c1-test",909300,219900,937200,218800,11011,11013},
    };
    for(const auto& portal:cases)if(mode==portal.mode)return &portal;
    return nullptr;
}

struct ResidentCase {
    const char* mode;
    std::int32_t x,y;
    std::uint16_t shopRace=0,targetRace=0;
};
const ResidentCase* FindResident(const std::string& mode){
    static constexpr ResidentCase cases[]={
        {"--city2-npc-test",352500,884100,36053},
        {"--bokjung-npc-test",142500,242400,36053,11003},
        {"--bakra-npc-test",867400,245000,36053,11004},
        {"--bakra-watch-test",862200,246200,0,11005},
        {"--fisher-npc-test",445050,928450,0,9009},
    };
    for(const auto& entry:cases)if(mode==entry.mode)return &entry;
    return nullptr;
}
struct QuestPortalObservation {
    unsigned moves=0,resumedPoints=0;
    std::int32_t arrivedX=0,arrivedY=0;
    unsigned visitedWaypoints=0,destinationMoves=0,destinationStops=0;
    std::int32_t finishX=0,finishY=0;
    unsigned npcDistance=0;
    bool npcTargetConfirmed=false;
    std::string stage="origin";
};

bool FollowResumedFishingRoute(m2::net::GameClient& game,QuestPortalObservation& observation){
    using m2::net::GameState;
    using m2::net::QuestRoutePhase;
    using m2::net::QuestWaypoint;
    using namespace std::chrono;
    const auto& route=game.QuestRoute();
    const auto& world=game.World();
    const auto token=route.token,npc=route.targetVid,initialPositionUpdates=world.positionUpdates;
    const auto walkableRoute=route.points;
    const auto distance=[](QuestWaypoint a,QuestWaypoint b){
        return std::hypot(double(b.x)-a.x,double(b.y)-a.y);
    };
    const auto inShinsoo=[](QuestWaypoint point){
        return point.x>=409600&&point.x<512000&&point.y>=896000&&point.y<1024000;
    };
    QuestWaypoint position{world.x,world.y},previous=position;
    double length=0.;
    observation.stage="destination_check";
    if(walkableRoute.empty()||walkableRoute.size()>120||!inShinsoo(position)||route.goalVnum!=9009)return false;
    for(const auto point:walkableRoute){
        const auto step=distance(previous,point);
        if(!inShinsoo(point)||step>600.)return false;
        length+=step;
        previous=point;
    }
    if(length<100.||length>45000.||distance(previous,route.goalPosition)>400.)return false;
    const int hp=world.points[5];
    const auto damagePackets=game.Combat().ownDamagePackets;
    const auto runPace=330.*std::clamp(world.points[19]/100.,.5,1.);
    const auto deadline=steady_clock::now()+minutes(5);
    const auto healthy=[&]{
        return game.GetState()==GameState::World&&game.Secure()&&!game.WorldTransfer().pending&&world.points[5]>=hp&&
            !game.Combat().dead&&!game.Combat().stunned&&game.Combat().ownDamagePackets==damagePackets&&
            world.positionUpdates==initialPositionUpdates;
    };
    const auto following=[&]{
        return healthy()&&route.phase==QuestRoutePhase::Ready&&route.token==token&&steady_clock::now()<deadline;
    };
    const auto poll=[&](auto live,milliseconds period){
        const auto until=steady_clock::now()+period;
        while(live()&&steady_clock::now()<until){
            game.Poll();std::this_thread::sleep_for(milliseconds(4));
        }
        return live();
    };
    observation.stage="destination_walk";
    if(hp<=0||world.points[19]<=0||!game.SetWalking(false)||!poll(following,milliseconds(150)))return false;
    float heading=0;
    for(const auto point:walkableRoute){
        while(position.x!=point.x||position.y!=point.y){
            if(!following())return false;
            const auto remaining=distance(position,point);
            const auto scale=std::min(1.,180./remaining);
            const QuestWaypoint next{position.x+int(std::lround((point.x-position.x)*scale)),
                                     position.y+int(std::lround((point.y-position.y)*scale))};
            heading=static_cast<float>(std::atan2(double(next.x)-position.x,double(next.y)-position.y)*180./3.14159265358979323846);
            if(!game.SendMove(next.x,next.y,heading))return false;
            // Ordinary MOVE packets through the shared client, paced below
            // the unmounted Warrior's original run motion at 100 move speed.
            const auto travel=milliseconds(std::max(120,int(std::ceil(1000.*distance(position,next)/runPace))+30));
            position=next;
            observation.finishX=position.x;observation.finishY=position.y;
            if(!poll(following,travel))return false;
        }
        ++observation.visitedWaypoints;
        observation.destinationMoves=game.Movement().movePacketsSent;
        if(observation.visitedWaypoints%25==0)
            std::cerr<<"Ruta tras el portal: "<<observation.visitedWaypoints<<'/'<<walkableRoute.size()<<" puntos\n";
    }
    if(!game.SendStop(position.x,position.y,heading)||!poll(following,milliseconds(550)))return false;
    observation.destinationStops=game.Movement().stopPacketsSent;
    observation.stage="destination_target";
    const auto actor=game.Actors().find(npc);
    if(actor==game.Actors().end()||actor->second.type!=1||actor->second.race!=9009||actor->second.dead)return false;
    const auto range=distance(position,{actor->second.x,actor->second.y});
    if(range>400.)return false;
    observation.npcDistance=static_cast<unsigned>(std::ceil(range));
    game.FinishQuestRoute();
    if(route.phase!=QuestRoutePhase::Idle||!game.SendTarget(npc))return false;
    const auto until=steady_clock::now()+seconds(4);
    while(healthy()&&game.Target().vid!=npc&&steady_clock::now()<until){
        game.Poll();std::this_thread::sleep_for(milliseconds(4));
    }
    observation.npcTargetConfirmed=healthy()&&game.Target().vid==npc;
    if(!observation.npcTargetConfirmed)return false;
    observation.stage="destination_arrived";
    return true;
}

bool ObserveQuestPortal(m2::net::GameClient& game,QuestPortalObservation& observation,int goalVnum,bool followToNpc){
    using m2::net::GameState;
    using m2::net::QuestRoutePhase;
    using namespace std::chrono;
    const auto& route=game.QuestRoute();
    const auto& transfer=game.WorldTransfer();
    const auto pollUntil=[&](auto predicate,milliseconds timeout){
        const auto end=steady_clock::now()+timeout;
        while(!predicate()&&game.Connected()&&steady_clock::now()<end){
            game.Poll();std::this_thread::sleep_for(milliseconds(2));
        }
        return predicate();
    };
    if(!route.portal||route.map!=3||route.goalMap!=1||route.goalVnum!=goalVnum||route.goalKind!=0||
       route.points.empty()||route.points.size()>16||std::hypot(double(route.points.back().x)-402000.,double(route.points.back().y)-899600.)>800.)return false;
    const auto token=route.token;
    auto x=game.World().x,y=game.World().y;
    const auto originPoints=route.points;
    observation.stage="walking";
    for(const auto& point:originPoints){
        while(!transfer.pending){
            const double dx=double(point.x)-x,dy=double(point.y)-y;
            const double distance=std::hypot(dx,dy);
            if(distance<=40.)break;
            if(distance>700.||observation.moves>=12||route.phase!=QuestRoutePhase::Ready)return false;
            const double step=std::min(220.,distance);
            x+=int(std::lround(dx*step/distance));y+=int(std::lround(dy*step/distance));
            const auto heading=static_cast<float>(std::atan2(dx,dy)*180./3.14159265358979323846);
            if(!game.SendMove(x,y,heading))return false;
            ++observation.moves;
            const auto reached=steady_clock::now()+milliseconds(int(150.+5.*step));
            if(!pollUntil([&]{return transfer.pending||steady_clock::now()>=reached;},seconds(2)))return false;
            if(transfer.pending)break;
            if(!game.SendStop(x,y,heading))return false;
            const auto settled=steady_clock::now()+milliseconds(150);
            if(!pollUntil([&]{return transfer.pending||steady_clock::now()>=settled;},milliseconds(300)))return false;
        }
        if(transfer.pending)break;
    }
    observation.stage="portal";
    if(!transfer.pending)game.FinishQuestRoute();
    if(!pollUntil([&]{return transfer.pending||route.phase==QuestRoutePhase::Failed;},seconds(13))||
       !transfer.pending||transfer.x!=450300||transfer.y!=905000||route.phase!=QuestRoutePhase::Resuming||!game.ContinueWorldTransfer())return false;
    observation.stage="loading";
    if(!pollUntil([&]{return game.GetState()==GameState::Loading&&game.World().mainCharacterReady&&game.World().pointsReady;},seconds(12))||
       !game.EnterWorld())return false;
    observation.stage="resume";
    if(!pollUntil([&]{return route.phase==QuestRoutePhase::Ready||route.phase==QuestRoutePhase::Failed;},seconds(13)))return false;
    observation.arrivedX=game.World().x;observation.arrivedY=game.World().y;
    observation.resumedPoints=static_cast<unsigned>(route.points.size());
    const bool resumed=transfer.completed==1&&game.Secure()&&route.phase==QuestRoutePhase::Ready&&route.token!=token&&
        route.map==1&&route.goalMap==1&&!route.portal&&route.goalVnum==goalVnum&&observation.resumedPoints>0;
    if(!resumed)return false;
    if(followToNpc)return FollowResumedFishingRoute(game,observation);
    observation.stage="ready";
    game.StopQuestRoute();
    game.Poll();
    return true;
}

bool Port(const std::string& text,std::uint16_t& output){
    try{std::size_t used=0;const auto number=std::stoul(text,&used);if(used!=text.size() || number==0 || number>65535)return false;output=static_cast<std::uint16_t>(number);return true;}catch(...){return false;}
}
void Wipe(std::string& text){if(!text.empty())sodium_memzero(text.data(),text.size());text.clear();}
bool QaName(const std::string& name){return name.size()==12 && name.rfind("Qw",0)==0 && std::all_of(name.begin()+2,name.end(),[](unsigned char c){return (c>='0'&&c<='9') || (c>='a'&&c<='f');});}
bool WalkDelta(const std::string& text,std::int32_t& result){
    try{std::size_t used=0;const auto number=std::stol(text,&used);if(used!=text.size() || number< -200 || number>200)return false;result=static_cast<std::int32_t>(number);return true;}catch(...){return false;}
}
int Fixture(const std::string& address,std::uint16_t port){
#ifdef _WIN32
    WSADATA startup;if(WSAStartup(MAKEWORD(2,2),&startup)!=0)return 1;
#endif
    if(sodium_init()<0)return 1;
    try{
        Server server([](Socket socket){Protocol(socket,Scenario::FourRoster,true);},address,port,60);
        // Explicit mock marker; no real account information or key is emitted.
        std::cout<<"{\"fixture\":true,\"listening\":true,\"port\":"<<server.port<<",\"slot_count\":4,\"occupied_slots\":4}"<<std::endl;
        server.Join();std::cout<<"{\"fixture\":true,\"success\":true}"<<std::endl;return 0;
    }catch(...){std::cerr<<"Fixture peer ended without a complete test session.\n";return 1;}
}
}

int main(int argc,char** argv){
    // Endpoint and slot are public CLI arguments. All account information,
    // including the temporary QA character name/social, is stdin only.
    if(argc==4 && std::string(argv[1])=="--serve-fixture"){
        std::uint16_t port=0;if(!Port(argv[3],port))return 2;return Fixture(argv[2],port);
    }
    std::string mode,address,authPortText,gamePortText,social,name;unsigned selected=0,fixtureLevel=1;
    unsigned fixtureJob=0;
    if(const char* job=std::getenv("M2_QA_RIDER_JOB")){
        if(*job<'0'||*job>'7'||job[1])return 59;
        fixtureJob=unsigned(*job-'0');
    }
    const std::string request=argc>1?argv[1]:"";
    const bool fishingArrival=request=="--quest-fishing-arrival-test";
    const bool fishingPortal=request=="--quest-fishing-portal-test"||fishingArrival;
    const bool portalRouteProbe=request=="--quest-portal-route-test"||fishingPortal;
    const bool routeProbe=request=="--quest-route-test"||portalRouteProbe;
    const bool leaveMenuProbe=request=="--session-menu-test";
    const bool mobChaseProbe=request=="--mob-chase-test";
    const bool spiritPulseProbe=request=="--spirit-pulse-test";
    const bool mentalStrikeProbe=request=="--mental-strike-test";
    const bool greatswordProbe=request=="--greatsword-skills-test"||spiritPulseProbe||mentalStrikeProbe;
    const bool questPosition=request=="--position-read-quest";
    const bool questProbe=request=="--quest-test" || routeProbe;
    const auto* portal=FindPortal(request);
    const bool transferProbe=portal!=nullptr;
    const bool crossCorePosition=request=="--portal-position-read";
    const auto* residents=FindResident(request);
    const auto* enemyProbe=FindActorTargetProbe(request);
    std::int32_t walkDx=150,walkDy=0;
    if((argc==6 && (request=="--ladder-peer" || request=="--squad-peer" || request=="--duel-return-peer" || request=="--duel-peer" || request=="--arena-war-peer" || request=="--war-peer" || request=="--mounted-peer" || request=="--guild-member-peer" || request=="--partial-peer" || request=="--gear-peer" || request=="--market-vendor" || request=="--market-peer" || request=="--market-guest" || request=="--commerce-guest" || request=="--commerce-peer" || request=="--friend-peer" || request=="--whisper-peer" || request=="--party-lead" || request=="--party-peer" || request=="--world" || request=="--walk-test" || request=="--position-read" || request=="--position-read-skills" || request=="--inventory-read" || request=="--skills-read" || request=="--attributes-read" || request=="--attributes-test" || questProbe || questPosition || crossCorePosition || transferProbe || residents || enemyProbe || leaveMenuProbe || mobChaseProbe || greatswordProbe)) || (argc==8 && request=="--walk-test")){
        mode=argv[1];address=argv[2];authPortText=argv[3];gamePortText=argv[4];
        if(std::strlen(argv[5])!=1 || argv[5][0]<'0' || argv[5][0]>'3')return 2;selected=unsigned(argv[5][0]-'0');
        if(mode=="--walk-test"){
            if(selected!=0 || (argc==8 && (!WalkDelta(argv[6],walkDx) || !WalkDelta(argv[7],walkDy))))return 2;
            const auto squared=walkDx*walkDx+walkDy*walkDy;if(squared<100*100 || squared>200*200)return 2;
        }
        if((mode=="--position-read" || mode=="--inventory-read") && selected!=0)return 2;
    }else if(argc==5 && (request=="--qa-create" || request=="--qa-delete" || request=="--qa-delete-skills" || request=="--qa-delete-quest" || request=="--qa-delete-tower75")){
        mode=argv[1];address=argv[2];authPortText=argv[3];gamePortText=argv[4];
    }else if(argc==4){address=argv[1];authPortText=argv[2];gamePortText=argv[3];}
    else if(argc!=1 || !std::getline(std::cin,address) || !std::getline(std::cin,authPortText) || !std::getline(std::cin,gamePortText))return 2;
    if(mode=="--qa-delete-skills"||mode=="--position-read-skills"){fixtureLevel=5;mode=mode=="--qa-delete-skills"?"--qa-delete":"--position-read";}
    if(mode=="--skills-read"||greatswordProbe)fixtureLevel=5;
    if(questProbe || questPosition || mode=="--qa-delete-quest")fixtureLevel=40;
    if(questPosition||crossCorePosition)mode="--position-read";
    if(mode=="--qa-delete-quest")mode="--qa-delete";
    if(mode=="--qa-delete-tower75"){fixtureLevel=75;mode="--qa-delete";}
    const bool attributesTest=mode=="--attributes-test";
    const bool attributesProbe=attributesTest||mode=="--attributes-read";
    if((attributesProbe||questProbe||transferProbe||residents||enemyProbe||leaveMenuProbe||mobChaseProbe||greatswordProbe) && selected!=0)return 2;
    std::uint16_t authPort=0,gamePort=0;if(!Port(authPortText,authPort) || !Port(gamePortText,gamePort))return 2;
    m2::net::AuthCredentials credentials;
    if(!std::getline(std::cin,credentials.login) || !std::getline(std::cin,credentials.password)){Wipe(credentials.login);Wipe(credentials.password);return 2;}
    if(mode.rfind("--qa-",0)==0){
        if(!std::getline(std::cin,social) || !std::getline(std::cin,name)){Wipe(credentials.login);Wipe(credentials.password);Wipe(social);Wipe(name);return 2;}
        const bool safeName=QaName(name);
        if(!safeName || social.size()!=7 || !std::all_of(social.begin(),social.end(),[](unsigned char c){return c>='0'&&c<='9';})){Wipe(credentials.login);Wipe(credentials.password);Wipe(social);Wipe(name);return 2;}
    }
    m2::net::AuthClient auth;auth.Start({address,authPort},credentials);Wipe(credentials.password);
    while(auth.Busy()){auth.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(2));}
    const bool authSecure=auth.Secure();
    if(auth.GetState()!=m2::net::AuthState::Authenticated){Wipe(credentials.login);Wipe(social);Wipe(name);
        std::cout<<"{\"state\":\""<<m2::net::AuthClient::StateName(auth.GetState())<<"\",\"code\":\""<<auth.Code()<<"\",\"success\":false,\"secure\":false,\"auth_secure\":"<<(authSecure?"true":"false")<<",\"slot_count\":4,\"occupied_slots\":0,\"empire\":0,\"created\":false,\"deleted\":false,\"qa_player_id\":0,\"level\":0,\"main_character_ready\":false,\"points_ready\":false,\"world_entered\":false,\"packets_received\":0,\"pings_answered\":0}\n";return 1;
    }
    m2::net::GameClient game;
    if(mode=="--arena-war-peer"||mode=="--ladder-peer")game.EnableWorldTransfers({gamePort,11991});
    else if(crossCorePosition)game.EnableWorldTransfers({gamePort,11011,11012,11013});
    else if(transferProbe&&portal->originPort)game.EnableWorldTransfers({gamePort,portal->originPort,portal->destinationPort});
    else if(transferProbe||portalRouteProbe)game.EnableWorldTransfers({gamePort});
    game.Start({address,gamePort},credentials.login,auth.TakeLoginKey());Wipe(credentials.login);
    auto wait=[&]{while(game.Busy()){game.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(2));}};
    auto count=[&]{unsigned result=0;for(const auto& c:game.Characters())if(c.id)++result;return result;};
    wait();bool success=game.GetState()==m2::net::GameState::Roster,created=false,deleted=false;std::uint32_t playerId=0;unsigned level=0;
    if(mode=="--ladder-peer"||mode=="--squad-peer"||mode=="--duel-return-peer"||mode=="--duel-peer"||mode=="--arena-war-peer"||mode=="--war-peer"||mode=="--mounted-peer"||mode=="--guild-member-peer"||mode=="--partial-peer"||mode=="--gear-peer"||mode=="--market-vendor"||mode=="--market-peer"||mode=="--market-guest"||mode=="--party-peer"||mode=="--party-lead"||mode=="--commerce-guest"||mode=="--commerce-peer"||mode=="--friend-peer"||mode=="--whisper-peer"){
        std::string peer;
        if(!success||!authSecure||!game.Secure()||selected||!QaName(game.Characters()[0].name)||
           !std::getline(std::cin,peer)||!QaName(peer)||peer==game.Characters()[0].name)return 2;
        if(!game.SelectCharacter(0))return 3;
        wait();
        if(!game.World().mainCharacterReady||!game.World().pointsReady||!game.EnterWorld())return 4;
        wait();
        if(game.GetState()!=m2::net::GameState::World||!game.Secure()||!game.Party().members.empty())return 5;
        std::cout<<"READY"<<std::endl;
        const auto until=[&](auto predicate,int seconds){
            const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(seconds);
            while(game.Connected()&&std::chrono::steady_clock::now()<end){
                game.Poll();if(mode=="--ladder-peer"){game.ContinueWorldTransfer();if(game.GetState()==m2::net::GameState::Loading&&game.World().mainCharacterReady&&game.World().pointsReady)game.EnterWorld();}
                if(predicate())return true;
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            return false;
        };
        const auto peerVid=[&]()->std::uint32_t{
            for(const auto& a:game.Actors())if(a.second.name==peer&&m2::net::IsPlayerActor(a.second))return a.first;
            return 0;
        };
        const auto joined=[&]{return game.Party().members.size()==2&&game.Party().members.count(game.Party().self);};
        const auto empty=[&]{return game.Party().members.empty();};
        const bool crossChat=mode=="--whisper-peer"&&std::getenv("M2_QA_CROSS_CHAT");
        if(crossChat){
            const auto& w=game.World();
            if(std::abs(int(w.x)-348700)>1000||std::abs(int(w.y)-883200)>1000||w.points[1]!=40)return 155;
            std::cout<<"A3"<<std::endl;
        }else{
            if(mode!="--ladder-peer"&&mode!="--squad-peer"&&!until([&]{return peerVid()!=0;},150))return 14;
            std::cout<<"NEARBY"<<std::endl;
        }
        if(mode=="--party-peer"&&std::getenv("M2_QA_VOLLEY")){
            using namespace std::chrono;
            const auto launch=steady_clock::now()+seconds(16);
            const auto race=game.World().race;
            const unsigned lane=(game.World().x>455100?1u:0u)+(game.World().y>948400?2u:0u);
            const std::string ids=std::getenv("M2_QA_VOLLEY");
            if(ids.size()!=12||ids.find_first_not_of("0123456789")!=std::string::npos)return 141;
            const auto skill=unsigned(std::stoi(ids.substr(3*lane,3)));
            const auto* selectedRule=m2::net::OffensiveSkillRule(skill);
            if(!selectedRule||selectedRule->job!=race||selectedRule->delivery!=m2::net::OffensiveDelivery::Projectile)
                return 141;
            const auto& rule=*selectedRule;
            if(!until([&]{return game.Skills().ready&&game.Movement().clockReady&&game.UpgradeSkill(skill);},6)
                ||!until([&]{return game.Skills().levels[skill].level==1&&!game.Skills().pending;},5))return 142;
            const auto* repeat=std::getenv("M2_QA_VOLLEY_ROUNDS");
            if(repeat&&(!repeat[0]||repeat[1]||repeat[0]<'1'||repeat[0]>'6'))return 150;
            const unsigned rounds=repeat?unsigned(*repeat-'0'):1;
            const auto* reservations=std::getenv("M2_QA_VOLLEY_TARGETS");
            const auto claims=reservations?std::filesystem::path(reservations):std::filesystem::path{};
            const bool stones=std::getenv("M2_QA_VOLLEY_STONES")!=nullptr;
            const bool roaming=std::getenv("M2_QA_VOLLEY_ROAMING")!=nullptr;
            if(roaming&&stones)return 152;
            const bool sectors=stones||roaming||std::getenv("M2_QA_VOLLEY_SECTORS")!=nullptr;
            if((rounds>1||sectors)&&(!claims.is_absolute()||!std::filesystem::is_directory(claims)))return 151;
            for(unsigned wave=0;wave<rounds;++wave){
                const auto castAt=launch+seconds(35*wave)-duration<double>(m2::net::OffensiveFirstImpact(rule,0,race));
                if(!until([&]{return steady_clock::now()>=castAt-milliseconds(550);},39))return 143;
                std::uint32_t victim=0;
                std::set<std::uint32_t> unavailable;
                auto requested=steady_clock::now();
                if(!until([&]{
                    if(victim){
                        const auto actor=game.Actors().find(victim);
                        if(actor!=game.Actors().end()&&!actor->second.dead){
                            if(game.Target().vid==victim&&game.Target().hpKnown&&game.Target().hpPercent)return true;
                            if(steady_clock::now()-requested<milliseconds(350))return false;
                        }
                        unavailable.insert(victim);
                        victim=0;
                    }
                    // The four peers share a fresh local directory per session.
                    // Prefer the original partition but reserve alternatives atomically.
                    std::vector<std::pair<double,std::uint32_t>> choices;
                    std::vector<m2::net::GameActorPose> nearby;
                    if(roaming)for(const auto& [vid,other]:game.Actors()){
                        if(!other.dead&&m2::net::IsCombatTargetType(other.type))
                            nearby.push_back(game.SampleActor(other));
                    }
                    for(const auto& [vid,actor]:game.Actors()){
                        if(roaming&&actor.type!=0)continue;
                        if(!m2::net::IsCombatTargetType(actor.type)||actor.dead)continue;
                        const auto p=game.SampleActor(actor);
                        const double d=std::hypot(p.x-game.World().x,p.y-game.World().y);
                        const auto range=m2::net::OffensiveTargetRange(game.World(),rule,actor.race);
                        if(d<rule.minimumRange||d>=range-70.)continue;
                        if(unavailable.count(vid)||(!sectors&&!wave&&vid%4!=lane))continue;
                        if(stones){
                            const int sx=455100+(lane&1?800:-800),sy=948400+(lane&2?800:-800);
                            if(actor.type!=2||actor.race!=8001||std::hypot(double(p.x)-sx,double(p.y)-sy)>100.)continue;
                        }
                        // The claw travels straight. Prefer a stationary monster, without freezing
                        // actors, adjusting the contact radius or overriding the server.
                        const bool claw=skill==m2::net::LightningClawSkillId;
                        const double score=std::abs(d-(claw?280.:std::min(800.,range*.65)))+(p.moving?3000.:0.);
                        // Once monsters have converged, prefer separate directions
                        // for splash damage, with free choice if a quadrant empties.
                        const double dx=double(p.x)-game.World().x,dy=double(p.y)-game.World().y;
                        const double spread=std::hypot(dx-(lane&1?520.:-520.),dy-(lane&2?520.:-520.));
                        // Prefer opponents outside the melee cluster around the team.
                        const double close=d<350.?1800.:0.;
                        if(sectors){
                            // Keep splash attacks away from the observer and other groups.
                            // Prefer targets in the outward quadrant even if they are walking.
                            const double east=(double(p.x)-455100.)*(lane&1?1.:-1.);
                            const double south=(double(p.y)-948400.)*(lane&2?1.:-1.);
                            const double border=std::max(0.,310.-east)+std::max(0.,310.-south);
                            double priority=spread+close+5.*border+(p.moving?700.:0.);
                            if(roaming){
                                // Avoid competing for the finite splash hit budget in a dense pack.
                                // Keep the server's range, damage and actual monster movement intact.
                                unsigned crowd=0;
                                for(const auto& neighbor:nearby)
                                    if(std::hypot(double(neighbor.x)-p.x,double(neighbor.y)-p.y)<420.)++crowd;
                                priority=spread+close+4.*border+420.*(crowd?crowd-1:0);
                                if(p.moving&&d<range-320.)priority-=750.;
                            }
                            choices.emplace_back(priority,vid);
                        }else choices.emplace_back(score+(wave?spread+close+(vid%4==lane?0.:60.):0.),vid);
                    }
                    std::sort(choices.begin(),choices.end());
                    for(const auto& [score,vid]:choices){
                        if(wave||sectors){
                            const auto claim=claims/(std::to_string(wave+1)+"-"+std::to_string(vid));
                            if(!std::filesystem::create_directory(claim)){
                                unavailable.insert(vid);
                                continue;
                            }
                        }
                        // SendTarget intentionally rejects an already selected VID.
                        if(game.Target().requestedVid!=vid&&!game.SendTarget(vid)){
                            unavailable.insert(vid);
                            continue;
                        }
                        victim=vid;
                        requested=steady_clock::now();
                        break;
                    }
                    return false;
                },2))return 144;
                if(!until([&]{return steady_clock::now()>=castAt;},4))return 145;
                const auto target=game.Actors().find(victim);
                if(target==game.Actors().end()||target->second.dead)return 146;
                const auto p=game.SampleActor(target->second);
                const auto victimRace=target->second.race;
                const auto healthAtCast=unsigned(game.Target().hpPercent);
                const auto heading=std::atan2(p.x-game.World().x,p.y-game.World().y)*180.f/3.141592654f;
                const auto sent=game.OffensiveSkill().shotsSent,damage=game.OffensiveSkill().positiveDamageEvents;
                const auto before=game.DamagePopups().empty()?0:game.DamagePopups().back().sequence;
                if(!game.BeginOffensiveSkill(skill,victim,heading))return 147;
                if(!until([&]{
                    game.PulseOffensiveSkill({victim});
                    return game.OffensiveSkill().shotsSent==sent+1;
                },4))return 148;
                const auto end=game.Actors().find(victim);
                const auto delta=end==game.Actors().end()?-1.:std::hypot(
                    double(game.SampleActor(end->second).x)-p.x,double(game.SampleActor(end->second).y)-p.y);
                std::cout<<"SHOT "<<skill<<" "<<victim<<" "<<int(std::hypot(p.x-game.World().x,p.y-game.World().y))
                         <<" "<<int(delta)<<" "<<int(p.x)<<" "<<int(p.y)<<" "<<victimRace<<" "<<healthAtCast<<std::endl;
                const bool confirmed=until([&]{return game.OffensiveSkill().positiveDamageEvents>damage;},6);
                if(roaming){
                    unsigned amount=0,other=0,avoided=0;
                    for(const auto& popup:game.DamagePopups()){
                        if(popup.received||popup.sequence<=before)continue;
                        if(popup.damage.victimVid!=victim){if(popup.damage.amount>0)++other;continue;}
                        if(popup.damage.flags&m2::net::AvoidedDamageFlags)++avoided;
                        else if(popup.damage.amount>0)amount+=unsigned(popup.damage.amount);
                    }
                    std::cout<<"CONTACT "<<victim<<" "<<amount<<" "<<other<<" "<<avoided<<std::endl;
                }
                if(!confirmed)return 149;
                std::cout<<"DAMAGE"<<std::endl;
            }
            until([]{return false;},60);
            return 0;
        }
        if(mode=="--duel-peer"||mode=="--duel-return-peer"){
            using m2::net::DuelState;
            const auto vid=peerVid();
            const auto agreed=[&](DuelState state){
                return peerVid()==vid&&game.Actors().at(vid).duel==state;
            };
            const auto targeted=[&]{return peerVid()==vid&&game.Target().vid==vid;};
            if(game.Social().guildId||!game.SendTarget(vid)||!until(targeted,10))return 92;
            if(mode=="--duel-return-peer"){
                if(!until([&]{return agreed(DuelState::Challenge);},40)||!game.RequestDuel(vid))return 103;
                if(!until([&]{return agreed(DuelState::Fighting);},12))return 104;
                std::cout<<"ACCEPTED"<<std::endl;
                auto nextHit=std::chrono::steady_clock::now();
                if(!until([&]{
                    if(agreed(DuelState::Requested))return true;
                    const auto now=std::chrono::steady_clock::now();
                    if(agreed(DuelState::Fighting)&&now>=nextHit&&game.SendMeleeAttack(vid))
                        nextHit=now+std::chrono::milliseconds(900);
                    return false;
                },25))return 105;
                std::cout<<"VICTORY"<<std::endl;
                if(!until([&]{return agreed(DuelState::Fighting);},80))return 106;
                std::cout<<"REMATCH"<<std::endl;
            }else{
                if(!agreed(DuelState::None)||game.SendMeleeAttack(vid)||!game.RequestDuel(vid))return 93;
                if(!until([&]{return agreed(DuelState::Requested);},10)||game.SendMeleeAttack(vid))return 94;
                std::cout<<"CHALLENGE"<<std::endl;
                if(!until([&]{return agreed(DuelState::Fighting);},35)||!game.SendMeleeAttack(vid))return 95;
                std::cout<<"FIGHT"<<std::endl;
            }
            int hp=game.World().points[5];
            std::cout<<"HP "<<hp<<std::endl;
            if(!until([&]{
                const int current=game.World().points[5];
                if(hp!=current){hp=current;std::cout<<"HP "<<hp<<std::endl;}
                return hp==0&&agreed(DuelState::Revenge);
            },45))return 96;
            std::cout<<"REVENGE"<<std::endl;
            const auto reviveAt=std::chrono::steady_clock::now()+std::chrono::seconds(22);
            if(!until([&]{return std::chrono::steady_clock::now()>=reviveAt&&game.ReviveHere();},35)||
               !until([&]{return game.World().points[5]>0&&!game.Combat().dead;},10))return 97;
            if(!until([&]{return game.Revival().confirmed>0;},5))return 101;
            const auto readyAt=std::chrono::steady_clock::now()+std::chrono::seconds(1);
            if(!until([&]{return std::chrono::steady_clock::now()>=readyAt;},3))return 102;
            if(!targeted()&&(!game.SendTarget(vid)||!until(targeted,8)))return 98;
            if(!agreed(DuelState::Revenge)||game.Actors().at(vid).pvpFightWithLocal||
               game.SendMeleeAttack(vid))return 99;
            std::cout<<"BLOCKED"<<std::endl;
            const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(15);
            if(!until([&]{return std::chrono::steady_clock::now()>=end;},18)||!agreed(DuelState::Revenge)||
               game.World().points[5]<=0)return 100;
            std::cout<<"DONE"<<std::endl;
            return 0;
        }
        if(mode=="--arena-war-peer"){
            using m2::net::GuildWarPhase;
            const auto& s=game.Social();
            if(!until([&]{return s.guildName=="QaAzure"&&s.leader&&s.members.size()==8;},15))return 107;
            std::cout<<"GUILD"<<std::endl;
            if(!until([&]{return s.wars.size()==1&&s.wars.begin()->second.phase==GuildWarPhase::Received;},60))return 108;
            const auto rival=s.wars.begin()->first;
            const auto type=s.wars.begin()->second.type;
            if(type!=1&&type!=2)return 109;
            const auto command="/war QaAmber "+std::to_string(type);
            if(s.WarAction(command)!="Aceptar guerra con QaAmber"||!game.SendGuildWarCommand(command))return 110;
            std::cout<<"ACCEPT"<<std::endl;
            if(!until([&]{return s.wars.count(rival)&&s.wars.at(rival).phase==GuildWarPhase::Active;},360))return 111;
            std::cout<<"ACTIVE"<<std::endl;
            if(!until([&]{return game.GuildWarLetter(rival)!=0;},20))return 112;
            const auto id=game.GuildWarLetter(rival);
            if(!game.OpenQuest(id,false))return 113;
            const auto& dialog=game.NpcInteraction().dialogue;
            if(!until([&]{return dialog.visible;},10)||dialog.choices.size()!=2||
               dialog.choices.front().empty()||dialog.choices.front()[0]!='S'||!game.AnswerDialogue(0))return 114;
            std::cout<<"JOIN"<<std::endl;
            const auto& t=game.WorldTransfer();
            if(!until([&]{return t.pending;},12)||t.port!=11991)return 115;
            std::cout<<"WARP "<<t.x<<" "<<t.y<<std::endl;
            if(!game.ContinueWorldTransfer()||!until([&]{return game.GetState()==m2::net::GameState::Loading&&
               game.World().mainCharacterReady&&game.World().pointsReady;},25))return 116;
            if(!game.EnterWorld())return 116;
            if(!until([&]{return game.GetState()==m2::net::GameState::World&&game.Secure()&&
               s.guildName=="QaAzure"&&s.wars.count(rival)&&s.wars.at(rival).phase==GuildWarPhase::Active;},25))return 117;
            std::cout<<"INSIDE "<<game.World().x<<" "<<game.World().y<<std::endl;
            if(type==2&&std::getenv("M2_QA_DEFEND_FLAG")){
                const std::string scenario=std::getenv("M2_QA_DEFEND_FLAG");
                const bool single=scenario=="single",siege=scenario=="siege";
                using Steady=std::chrono::steady_clock;
                auto nextHit=Steady::now(),lastStrike=Steady::time_point{};
                int last=0,defended=0;
                const bool ended=until([&]{
                    const auto it=s.wars.find(rival);
                    if(it==s.wars.end()||t.pending)return true;
                    if(siege&&defended&&Steady::now()-lastStrike>std::chrono::seconds(50))return true;
                    if((scenario=="guarded"&&defended==last&&last<10)||
                       (siege&&defended<20&&Steady::now()>=nextHit)){
                        const auto vid=peerVid();
                        if(vid){
                            const auto& actor=game.Actors().at(vid);
                            // Guarded: one hit per pickup. Siege: stay in base and defend until flag loss.
                            if(!actor.dead&&actor.guildId==rival&&actor.guildWarWithLocal&&
                               (m2::net::ActorHasAffect(actor,36)||m2::net::ActorHasAffect(actor,37)||
                                m2::net::ActorHasAffect(actor,38))){
                                if(game.Target().vid!=vid){
                                    if(game.Target().requestedVid!=vid)game.SendTarget(vid);
                                }else if(game.SendMeleeAttack(vid)){
                                    ++defended;
                                    lastStrike=Steady::now();
                                    nextHit=lastStrike+std::chrono::milliseconds(1250);
                                    std::cout<<"STRIKE "<<defended<<std::endl;
                                }
                            }
                        }
                    }
                    if(it->second.theirs>last){
                        last=it->second.theirs;
                        std::cout<<"SCORE "<<last<<std::endl;
                        if(single)return true;
                    }
                    return false;
                },2200);
                std::cout<<"CLOSED "<<last<<std::endl;
                if(siege)return ended&&last==0&&defended>=3?0:124;
                return ended&&last>0?0:124;
            }
            const bool fight=type==1&&std::getenv("M2_QA_BATTLE_FIGHT");
            if(type==2||fight){
                using namespace std::chrono;
                auto pause=[&](int ms){
                    const auto deadline=steady_clock::now()+milliseconds(ms);
                    return until([&]{return steady_clock::now()>=deadline;},ms/1000+4);
                };
                int x=game.World().x,y=game.World().y;
                if((fight?(x!=36800||y!=5200):(x!=64400||y!=6900))||!pause(15000))return 119;
                float heading=0;
                auto walk=[&](int gx,int gy,int pace){
                    const int dx=gx-x,dy=gy-y,sx=x,sy=y;
                    heading=float(std::atan2(double(dx),double(-dy))*180./3.141592653589793);
                    const int steps=int(std::ceil(std::hypot(dx,dy)/190.));
                    for(int i=1;i<=steps;++i){
                        const int nx=sx+dx*i/steps,ny=sy+dy*i/steps;
                        const auto ms=int(std::ceil(1000.*std::hypot(nx-x,ny-y)/pace))+40;
                        if(!game.SendMove(nx,ny,heading)||!pause(ms))return false;
                        x=nx;y=ny;
                    }
                    return true;
                };
                if(fight){
                    // Walk the t3 corridor to the other spawn, respecting terrain and normal speed.
                    const int route[][2]={{40850,5850},{41450,6450},{41250,7450},{40350,8550},
                        {40150,10450},{47650,16350},{46550,19650},{47450,20250},{50250,20450},{50460,20600}};
                    for(const auto& p:route)if(!walk(p[0],p[1],320))return 125;
                    if(!game.SendStop(x,y,heading)||!pause(1500)||!peerVid())return 126;
                    std::cout<<"BASE"<<std::endl;
                    int last=-1;
                    const std::string scenario=std::getenv("M2_QA_BATTLE_FIGHT");
                    const bool counter=scenario=="counter",full=scenario=="full";
                    const int rounds=full?100:3;
                    for(int n=1;n<=rounds;++n){
                        if(counter){
                            const auto victim=peerVid();
                            if(!victim||!game.Actors().at(victim).guildWarWithLocal)return 131;
                            if(game.Target().vid!=victim&&(!game.SendTarget(victim)||
                               !until([&]{return game.Target().vid==victim;},8)))return 132;
                            if(!game.SendMeleeAttack(victim))return 133;
                            std::cout<<"STRIKE "<<n<<std::endl;
                        }
                        if(!until([&]{
                            const int hp=game.World().points[5];
                            if(hp!=last){last=hp;std::cout<<"HP "<<hp<<std::endl;}
                            if(hp!=0)return false;
                            if(s.wars.count(rival))return s.wars.at(rival).theirs==n;
                            const auto* closed=game.LastArenaResult();
                            return full&&n==rounds&&closed&&closed->rival==rival&&closed->type==1&&closed->theirs==n;
                        },65))return 127;
                        std::cout<<"SCORE "<<n<<std::endl;
                        if(full&&n==rounds){
                            // Stay online for the server's end packet. Never force a withdrawal.
                            if(!until([&]{return !s.wars.count(rival)||t.pending;},60))return 134;
                            std::cout<<"CLOSED "<<n<<std::endl;
                            return 0;
                        }
                        // In a battle arena the server accepts restart_here on death.
                        // A 1450 ms Android hold and its queued combo can outlive a kill.
                        // Stay down until the gesture drains, then allow normal revive protection.
                        if(!(full?(until([&]{return game.Combat().dead;},5)&&pause(2600)):pause(22000))||
                           !game.ReviveHere()||
                           !until([&]{return game.World().points[5]>0&&!game.Combat().dead;},15))return 128;
                        if(full){
                            last=game.World().points[5];
                            std::cout<<"HP "<<last<<std::endl;
                        }
                        if(!pause(5600)||game.Combat().dead||game.World().points[5]<=0)return 129;
                        std::cout<<"REVIVE "<<n<<std::endl;
                    }
                    if(full)return 135; // Only the short tests may finish by departure.
                    // Keep both participants connected beyond the early-draw window.
                    if(!pause(80000))return 130;
                    std::cout<<"LEAVE"<<std::endl;
                    return 0;
                }
                if(!walk(71100,13600,320)||!walk(71100,14250,320)||!walk(74600,18050,310)||
                   !game.SendStop(x,y,heading))return 120;
                std::cout<<"BASE"<<std::endl;
                if(!until([&]{return game.World().points[19]==50;},10))return 121;
                std::cout<<"CARRY"<<std::endl;
                if(!pause(1200)||!walk(71100,14250,150)||!walk(71100,13600,150)||!walk(64400,6900,150)||
                   !game.SendStop(x,y,heading))return 122;
                if(!until([&]{return s.wars.count(rival)&&s.wars.at(rival).ours>0;},15))return 123;
                std::cout<<"CAPTURE "<<s.wars.at(rival).ours<<std::endl;
            }
            const auto leave=std::chrono::steady_clock::now()+std::chrono::seconds(type==2?28:65);
            if(!until([&]{return std::chrono::steady_clock::now()>=leave;},80))return 118;
            std::cout<<"LEAVE"<<std::endl;
            return 0;
        }
        if(mode=="--ladder-peer"){
            // The leader challenges a guild of the ladder; everybody enters, talks, fights and comes back.
            using A=m2::net::LadderAction;using clock=std::chrono::steady_clock;
            const bool leads=std::getenv("M2_QA_LADDER_LEAD")!=nullptr,fight=std::getenv("M2_QA_SQUAD_FIGHT")!=nullptr;
            const char* wanted=std::getenv("M2_QA_LADDER_RIVAL");const unsigned rival=wanted?unsigned(std::atoi(wanted)):1;
            const char* limit=std::getenv("M2_QA_SQUAD_SECONDS");const int seconds=limit?std::atoi(limit):150;
            const auto& l=game.Ladder();const int homeX=int(game.World().x),homeY=int(game.World().y);
            if(!until([&]{return game.Movement().clockReady&&game.LadderRequest(A::Open);},10)||!until([&]{return l.guild!=0;},5)||l.leader!=leads)return 170;
            if(!until([&]{return game.LadderRequest(A::Rank);},5)||!until([&]{return l.expected&&l.rows.size()==l.expected;},5))return 171;
            unsigned closed=0;for(const auto& r:l.rows){closed+=r.bot&&r.locked;if(leads)std::cout<<"RANK "<<r.place<<" "<<r.name<<" d"<<r.division<<" p"<<r.points<<" "<<r.wins<<"-"<<r.losses<<" n"<<r.low<<"-"<<r.high<<(r.locked?" cerrado":"")<<std::endl;}
            if(!until([&]{return game.LadderRequest(A::Roster,rival);},5)||!until([&]{return l.rosters.count(rival)&&l.rosters.at(rival).size()>=3;},5))return 172;
            const auto locked=std::find_if(l.rows.begin(),l.rows.end(),[](const auto& r){return r.bot&&r.locked;});
            if(locked!=l.rows.end()&&game.LadderRequest(A::Challenge,locked->id))return 173;
            if(leads&&!until([&]{return game.LadderRequest(A::Challenge,rival);},5))return 174;
            const auto match=[&]{return std::find_if(l.matches.begin(),l.matches.end(),[](const auto& m){return m.kind==3;});};
            if(!until([&]{return match()!=l.matches.end();},25))return 175;
            std::cout<<"MATCH "<<match()->rival<<" entrada="<<match()->warmup<<std::endl;
            const auto id=match()->id;if(!until([&]{return game.LadderRequest(A::Join,id);},15))return 176;
            if(!until([&]{return game.GetState()==m2::net::GameState::World&&l.hud.kind==3;},40)){std::cout<<"FAIL "<<m2::net::GameClient::StateName(game.GetState())<<" "<<game.Code()<<" "<<game.Message()<<" map="<<game.World().x<<","<<game.World().y<<std::endl;return 177;}
            const int startX=int(game.World().x),startY=int(game.World().y);std::cout<<"ARENA "<<startX<<","<<startY<<" contra "<<l.hud.rival<<std::endl;
            const auto begin=clock::now();auto nextLine=begin,nextAct=begin,nextTalk=begin+std::chrono::seconds(6);unsigned said=0,strikes=0,most=0,hostile=0,talks=0;std::uint64_t seen=0;int best0=0,best1=0;bool fought=false;float closest=1e9f;
            const char* words[]={"hola bots","eres un bot?","vamos a ganar","sois muy malos","me rindo"};
            until([&]{
                const auto now=clock::now();if(l.hud.kind!=3||game.GetState()!=m2::net::GameState::World)return l.hud.kind==0&&now-begin>std::chrono::seconds(5);
                best0=std::max(best0,l.hud.score[0]);best1=std::max(best1,l.hud.score[1]);std::uint32_t victim=0;float best=1e9f;unsigned around=0;
                for(const auto& [vid,a]:game.Actors()){
                    if(!m2::net::IsPlayerActor(a)||a.dead||!a.empire||a.empire==game.World().empire)continue;
                    const auto pose=game.SampleActor(a);const float d=std::hypot(float(pose.x-game.World().x),float(pose.y-game.World().y));++around;if(m2::net::IsBasicAttackEnemy(a))hostile=std::max(hostile,around);
                    if(d<best){best=d;victim=vid;}
                }
                most=std::max(most,around);closest=std::min(closest,best);fought|=l.hud.warmup==0;
                for(const auto& c:game.ChatLines())if(c.sequence>seen){seen=c.sequence;std::cout<<"CHAT"<<unsigned(c.channel)<<" "<<c.text<<std::endl;if(c.channel==0&&c.text.rfind("Qw",0)!=0)++said;}
                if(now>=nextTalk&&talks<std::size(words)){if(game.SendLocalChat(words[talks]))++talks;nextTalk=now+std::chrono::seconds(9);}
                if(fight&&!l.hud.warmup&&!l.hud.recover&&victim&&best<280&&now>=nextAct){
                    if(game.Target().vid!=victim)game.SendTarget(victim);else if(game.SendMeleeAttack(victim))++strikes;
                    nextAct=now+std::chrono::milliseconds(120);
                }
                if(now>=nextLine){nextLine=now+std::chrono::seconds(2);std::cout<<"T "<<std::chrono::duration_cast<std::chrono::seconds>(now-begin).count()<<" HUD "<<l.hud.score[0]<<"-"<<l.hud.score[1]<<"/"<<l.hud.target<<" entrada="<<l.hud.warmup<<" queda="<<l.hud.remaining<<" caido="<<l.hud.recover<<" HP "<<game.World().points[5]<<" rivales="<<around<<" cerca="<<int(best/100)<<"m pos="<<int(game.World().x)-startX<<","<<int(game.World().y)-startY<<std::endl;}
                return false;
            },seconds);
            bool left=false;if(l.hud.kind==3)left=until([&]{return game.LadderRequest(A::Leave);},5);
            const bool back=until([&]{return game.GetState()==m2::net::GameState::World&&std::abs(int(game.World().x)-homeX)<1500&&std::abs(int(game.World().y)-homeY)<1500;},35);
            until([&]{return false;},2);for(const auto& c:game.ChatLines())if(c.sequence>seen)std::cout<<"CHAT"<<unsigned(c.channel)<<" "<<c.text<<std::endl;
            std::cout<<"RESULT connected="<<game.Connected()<<" cerrados="<<closed<<" rivales="<<most<<" hostiles="<<hostile<<" cerca_cm="<<int(closest)<<" frases="<<said<<" golpes="<<strikes<<" marcador="<<best0<<"-"<<best1<<" combate="<<fought<<" salida="<<left<<" vuelta="<<back<<std::endl;
            return game.Connected()&&back&&fought&&most&&hostile?0:178;
        }
        if(mode=="--squad-peer"){
            // Waits for a raiding squad, records how it moves and strikes back at whoever comes within reach.
            const char* limit=std::getenv("M2_QA_SQUAD_SECONDS");const bool fight=std::getenv("M2_QA_SQUAD_FIGHT")!=nullptr;
            const int seconds=limit?std::atoi(limit):120;
            const auto begin=std::chrono::steady_clock::now();auto nextLine=begin,nextAct=begin,reviveAt=begin;
            const auto raider=[&](const m2::net::GameActor& a){return m2::net::IsPlayerActor(a)&&!a.dead&&a.empire&&a.empire!=game.World().empire;};
            std::set<std::uint32_t> met,hostile;unsigned most=0,strikes=0,deaths=0;int hp=game.World().points[5];float closest=1e9f;bool wasDead=false;
            until([&]{
                const auto now=std::chrono::steady_clock::now();std::uint32_t victim=0;float best=1e9f;unsigned around=0;std::ostringstream line;
                for(const auto& [vid,a]:game.Actors()){
                    if(!raider(a))continue;
                    const auto pose=game.SampleActor(a);const float d=std::hypot(float(pose.x-game.World().x),float(pose.y-game.World().y));
                    met.insert(vid);++around;if(m2::net::IsBasicAttackEnemy(a))hostile.insert(vid);
                    closest=std::min(closest,d);if(d<best){best=d;victim=vid;}
                    line<<" "<<a.name<<"/e"<<unsigned(a.empire)<<"/n"<<a.level<<"/r"<<a.race<<"="<<int(d/100)<<"m";
                }
                most=std::max(most,around);hp=game.World().points[5];
                if(game.Combat().dead){
                    if(!wasDead){wasDead=true;++deaths;std::cout<<"DEAD"<<std::endl;reviveAt=now+std::chrono::seconds(22);}
                    if(now>=reviveAt&&game.ReviveHere()){std::cout<<"REVIVE"<<std::endl;reviveAt=now+std::chrono::seconds(12);}
                }else wasDead=false;
                if(fight&&!wasDead&&victim&&best<280&&now>=nextAct){
                    if(game.Target().vid!=victim)game.SendTarget(victim);
                    else if(game.SendMeleeAttack(victim))++strikes;
                    nextAct=now+std::chrono::milliseconds(120);
                }
                if(now>=nextLine){
                    nextLine=now+std::chrono::seconds(1);
                    std::cout<<"T "<<std::chrono::duration_cast<std::chrono::seconds>(now-begin).count()<<" HP "<<hp<<" DMG "<<game.Combat().ownDamagePackets<<" TARGET "<<unsigned(game.Target().hpPercent)<<" STRIKES "<<strikes<<" NEAR "<<around<<line.str()<<std::endl;
                }
                return false;
            },seconds);
            std::cout<<"RESULT connected="<<game.Connected()<<" met="<<met.size()<<" most="<<most<<" hostile="<<hostile.size()<<" closest_cm="<<int(closest)<<" damage_received="<<game.Combat().ownDamagePackets
                     <<" strikes="<<strikes<<" damage_dealt="<<game.Combat().targetDamagePackets<<" deaths="<<deaths<<std::endl;
            return game.Connected()&&!met.empty()&&hostile==met?0:92;
        }
        if(mode=="--war-peer"){
            const auto& social=game.Social();
            const auto vid=peerVid();
            if(!until([&]{return social.guildName=="QaAzure"&&social.leader&&social.members.size()==8;},12))return 90;
            std::cout<<"GUILD"<<std::endl;
            int hp=game.World().points[5],phase=-1,score=-1;
            bool accepted=false,active=false,started=false,duel=false;
            std::chrono::steady_clock::time_point reviveAt{};
            std::cout<<"HP "<<hp<<std::endl;
            const auto done=until([&]{
                if(peerVid()!=vid)return false;
                const auto& actor=game.Actors().at(vid);
                const auto rival=actor.guildId;
                const auto current=game.World().points[5];
                if(current!=hp){hp=current;std::cout<<"HP "<<hp<<std::endl;}
                if(current<=0){
                    const auto now=std::chrono::steady_clock::now();
                    if(reviveAt==std::chrono::steady_clock::time_point{})reviveAt=now+std::chrono::seconds(22);
                    if(now>=reviveAt&&game.ReviveHere()){
                        std::cout<<"REVIVE"<<std::endl;
                        reviveAt=now+std::chrono::seconds(12);
                    }
                }else reviveAt={};
                if(actor.duel==m2::net::DuelState::Challenge&&!duel){
                    if(game.Target().vid!=vid)game.SendTarget(vid);
                    else if(game.RequestDuel(vid)){duel=true;std::cout<<"DUEL_ACCEPT"<<std::endl;}
                }
                if(actor.duel==m2::net::DuelState::Fighting&&!started){started=true;std::cout<<"DUEL"<<std::endl;}
                auto w=social.wars.find(rival);
                if(w==social.wars.end())return active&&!actor.guildWarWithLocal;
                if(int(w->second.phase)!=phase){
                    phase=int(w->second.phase);std::cout<<"PHASE "<<phase<<std::endl;
                }
                if(!accepted&&w->second.phase==m2::net::GuildWarPhase::Received&&w->second.type==0&&
                   social.WarAction("/war QaAmber 0")=="Aceptar guerra con QaAmber"&&
                   game.SendGuildWarCommand("/war QaAmber 0")){
                    accepted=true;std::cout<<"ACCEPT"<<std::endl;
                }
                if(actor.guildWarWithLocal&&w->second.phase==m2::net::GuildWarPhase::Active){
                    if(!active){active=true;std::cout<<"ACTIVE"<<std::endl;}
                    if(score!=w->second.theirs){score=w->second.theirs;std::cout<<"SCORE "<<score<<std::endl;}
                }
                return false;
            },2700);
            if(done)std::cout<<"CLOSED"<<std::endl;
            return done&&score>0?0:91;
        }
        if(mode=="--mounted-peer"){
            if(game.World().mountVnum!=20104||game.World().race!=fixtureJob)return 60;
            using namespace std::chrono;
            const auto pause=[&](double seconds){
                const auto end=steady_clock::now()+duration<double>(seconds);
                while(game.Connected()&&steady_clock::now()<end){
                    game.Poll();std::this_thread::sleep_for(milliseconds(2));
                }
                return game.Connected();
            };
            using S=m2::input::SwordStyle;
            const auto style=fixtureJob%4==1?S::MountedDual:fixtureJob==3?S::MountedBell:
                fixtureJob==7?S::MountedFan:S::MountedOne;
            const auto role=std::getenv("M2_QA_MOUNTED_ROLE");
            const bool verifyExit=role&&std::string(role)=="watch-exit";
            if(verifyExit||(role&&std::string(role)=="watch")){
                unsigned seen=0;
                const auto id=peerVid();
                const bool complete=until([&]{
                    const auto it=game.Actors().find(id);
                    if(it==game.Actors().end())return false;
                    const auto& remote=it->second;
                    if(remote.mountVnum!=20104||remote.race!=fixtureJob||remote.parts[1]!=(fixtureJob%4==1?1005u:fixtureJob==3?5005u:fixtureJob==7?7005u:15u))return false;
                    if(verifyExit&&remote.parts[0]!=11205u+200u*(fixtureJob%4))return false;
                    if(remote.basicSwing.step==seen+1)++seen;
                    return seen==3;
                },12);
                std::cout<<"RECEIVED "<<seen<<std::endl;
                if(!complete)return 67;
                if(verifyExit){
                    // Only a removal of this peer while the observer stays in the world counts.
                    if(!until([&]{return !game.Actors().count(id);},12)||!pause(1)||
                       !game.Secure()||game.GetState()!=m2::net::GameState::World||
                       game.Actors().count(id)||peerVid()!=0||game.World().mountVnum!=20104)return 68;
                    std::cout<<"DEPARTED"<<std::endl;
                }
                return 0;
            }
            if(!pause(role?2:16))return 61;
            const double rate=std::clamp(game.World().points[17],50,200)/100.;
            for(unsigned i=0;i<3;++i){
                const auto& t=m2::input::SwordComboForRace(fixtureJob,style)[i];
                if(!game.BeginMeleeCombo(0,i,0,style)||!pause((t.impact+.01)/rate))return 62;
                if(!game.SyncMeleePosition(game.World().x,game.World().y,0)||!game.ResolveFreeMeleeImpact())return 63;
                if(!pause((t.directInput-t.impact)/rate))return 64;
            }
            if(!pause(2))return 65;
            std::cout<<"MOUNTED"<<std::endl;
            return role?0:(pause(50)?0:66);
        }
        if(mode=="--guild-member-peer"){
            const auto& social=game.Social();
            const auto observed=[&](unsigned grade){
                if(!social.guildId||social.leader||social.members.size()!=2)return false;
                bool owner=false,member=false;
                for(const auto& entry:social.members){
                    const auto& row=entry.second;
                    if(row.name==peer&&row.grade==1)owner=true;
                    if(row.name==game.World().name&&row.grade==grade)member=true;
                }
                return owner&&member;
            };
            if(!until([&]{return observed(15);},15))return 85;
            std::cout<<"MEMBER"<<std::endl;
            bool answeredGuild=false,observedShout=false;
            if(!until([&]{
                if(!answeredGuild){
                    for(const auto& line:game.ChatLines()){
                        if(line.text.find("GremioMovil")==std::string::npos)continue;
                        if(line.channel!=4){std::cout<<"WRONG_CHANNEL"<<std::endl;return false;}
                        if(game.SendGuildChat("RespuestaGremio")){
                            answeredGuild=true;
                            std::cout<<"GUILD_CHAT"<<std::endl;
                        }
                        break;
                    }
                }
                if(answeredGuild&&!observedShout){
                    for(const auto& line:game.ChatLines()){
                        if(line.text.find("GritoMovil")==std::string::npos)continue;
                        observedShout=true;
                        std::cout<<(line.channel==6?"SHOUT_CHAT":"WRONG_CHANNEL")<<std::endl;
                        break;
                    }
                }
                return observed(14);
            },80))return 86;
            std::cout<<"PROMOTED"<<std::endl;
            if(!until([&]{return observed(15);},50))return 87;
            std::cout<<"RESTORED"<<std::endl;
            return 0;
        }
        if(mode=="--partial-peer"){
            const auto vid=peerVid();
            const auto& t=game.Trade();
            const auto& bag=game.Inventory();
            std::string action;
            if(!std::getline(std::cin,action)||(action!="commit"&&action!="drop"&&action!="early"&&action!="mobile"))return 90;
            if(!game.SendTarget(vid)||!until([&]{return game.Target().vid==vid;},6)||
               !game.StartTrade(vid)||!until([&]{return t.peer==vid;},8))return 91;
            const m2::net::ItemPosition pos{1,65};
            const auto* gear=m2::net::FindInventoryItem(bag,pos);
            if(!gear||gear->vnum!=14000||gear->count!=1||gear->attributes[0].type!=5||
               gear->attributes[0].value!=4||!game.OfferItem(pos,*gear,1)||
               !until([&]{return !t.waiting&&t.items[0].size()==1;},8))return 92;
            std::cout<<"BRACELET"<<std::endl;
            const auto valid=[&]{return t.peer==vid&&!t.unsupported&&t.items[1].size()==1&&
                t.items[1].begin()->second.vnum==27001&&t.items[1].begin()->second.count==2&&t.gold[1]==125;};
            if(!until(valid,100))return 93;
            std::cout<<"STAGED"<<std::endl;
            if(action!="early"){
                if(!until([&]{return valid()&&t.accepted[1];},60))return 94;
                std::cout<<"ACCEPTED"<<std::endl;
            }
            if(action=="mobile"){
                if(!until([&]{return !t.peer;},25))return 97;
                std::cout<<"CLOSED"<<std::endl;return 0;
            }
            if(action!="commit"){until([&]{return !t.peer;},45);return 95;}
            if(!valid()||!game.AcceptTrade(t.revision)||!until([&]{return !t.peer&&
               m2::net::InventoryItemCount(bag,27001)==2&&!m2::net::InventoryItemCount(bag,14000)&&
               game.World().points[11]==5125;},10))return 96;
            std::cout<<"COMMITTED"<<std::endl;
            return 0;
        }
        if(mode=="--gear-peer"){
            const auto vid=peerVid();
            const auto& t=game.Trade();
            const auto& bag=game.Inventory();
            if(!game.SendTarget(vid)||!until([&]{return game.Target().vid==vid;},6)||
               !game.StartTrade(vid)||!until([&]{return t.peer==vid;},8))return 71;
            const m2::net::ItemPosition pos{1,65};
            const auto* gear=m2::net::FindInventoryItem(bag,pos);
            if(!gear||gear->vnum!=19||gear->count!=1||gear->sockets[0]!=28030||
               gear->attributes[0].type!=5||gear->attributes[0].value!=7||
               !game.OfferItem(pos,*gear,2)||!until([&]{return !t.waiting&&t.items[0].size()==1;},8))return 72;
            std::cout<<"GEAR"<<std::endl;
            if(!until([&]{return t.accepted[1];},65)||!t.items[1].empty()||t.gold[1]||t.gold[0]||
               !game.AcceptTrade(t.revision)||!until([&]{return !t.peer&&!m2::net::InventoryItemCount(bag,19);},12))return 73;
            std::cout<<"TRANSFERRED"<<std::endl;
            return 0;
        }
        if(mode=="--market-vendor"){
            const auto& bag=game.Inventory();
            const auto& signs=game.Market().signs;
            const auto own=game.World().vid;
            if(!game.SyncInventory()||!until([&]{return bag.ready&&!bag.action.pending;},8))return 80;
            const auto* stack=m2::net::FindInventoryItem(bag,{1,65});
            if(!stack||stack->vnum!=27001||stack->count!=3||game.World().points[11]!=5000||
               m2::net::InventoryItemCount(bag,50200)!=1)return 81;
            const auto item=*stack;
            if(!game.PublishShop("VendorQA",{{{1,65},item,100,1}})||
               !until([&]{return signs.count(own)&&signs.at(own)=="VendorQA";},10))return 82;
            std::cout<<"PUBLISHED"<<std::endl;
            if(!until([&]{return !m2::net::InventoryItemCount(bag,27001)&&game.World().points[11]>5000;},85))return 83;
            std::cout<<"SOLD"<<std::endl;
            if(signs.count(own)&&(!game.EndShop()||!until([&]{return !signs.count(own);},8)))return 84;
            return 0;
        }
        if(mode=="--market-peer"||mode=="--market-guest"){
            const auto vid=peerVid();
            const auto& t=game.Trade();
            const auto& m=game.Market();
            const auto& bag=game.Inventory();
            const auto gold=[&]{return game.World().points[11];};
            const auto count=[&](unsigned v){return m2::net::InventoryItemCount(bag,v);};
            if(mode=="--market-guest"){
                std::string key;
                if(!std::getline(std::cin,key)||key.size()!=6)return 60;
                if(!until([&]{return t.peer==vid&&t.items[1].size()==2;},15))return 61;
                if(!game.OfferYang(125)||!until([&]{return t.gold[0]==125;},5)||
                   !game.AcceptTrade(t.revision)||!until([&]{return !t.peer&&count(27001)==3&&count(27004)==2&&gold()==4875;},8))return 62;
                std::cout<<"PAID"<<std::endl;
                if(!game.RequestStorage()||!until([&]{return m.password;},5)||!game.UnlockStorage(key)||!until([&]{return m.capacity>=45;},5))return 63;
                std::cout<<"STORAGE"<<std::endl;
                auto pos=std::find_if(bag.items.begin(),bag.items.end(),[](const auto& row){return row.second.vnum==27001;});
                if(pos==bag.items.end())return 64;
                const auto item=pos->second;
                if(!game.MoveStorage(true,pos->first.cell,0,item)||!until([&]{return m.stored.count(0)&&!count(27001);},5))return 65;
                std::cout<<"DEPOSIT"<<std::endl;
                if(!game.CloseStorage())return 66;
                const auto delay=std::chrono::steady_clock::now()+std::chrono::milliseconds(1700);
                until([&]{return std::chrono::steady_clock::now()>delay;},3);
                if(!game.RequestStorage()||!until([&]{return m.password;},5)||!game.UnlockStorage(key)||
                   !until([&]{return m.stored.count(0)&&m.stored.at(0).count==3;},6))return 67;
                if(!game.MoveStorage(false,68,0,m.stored.at(0))||!until([&]{return m.stored.empty()&&count(27001)==3;},5))return 68;
                std::cout<<"WITHDRAW"<<std::endl;
                if(!game.CloseStorage())return 69;
                const auto shopItem=m2::net::FindInventoryItem(bag,{1,68});
                if(!shopItem||!until([&]{return game.PublishShop("MarketQA",{{{1,68},*shopItem,100,1}});},5)||
                   !until([&]{return m.signs.count(game.World().vid);},8))return 70;
                std::cout<<"PUBLISHED"<<std::endl;
                if(!until([&]{return count(27001)==0&&gold()>4875;},15))return 71;
                if(m.signs.count(game.World().vid)&&(!game.EndShop()||!until([&]{return !m.signs.count(game.World().vid);},5)))return 72;
                std::cout<<"SOLD"<<std::endl;return 0;
            }
            if(!game.SendTarget(vid)||!until([&]{return game.Target().vid==vid;},6)||
               !game.StartTrade(vid)||!until([&]{return t.peer==vid;},6))return 73;
            for(unsigned i=0;i<2;++i){
                const m2::net::ItemPosition pos{1,std::uint16_t(65+i)};
                const auto* item=m2::net::FindInventoryItem(bag,pos);
                if(!item||item->vnum!=(i?27004u:27001u)||item->count!=(i?2:3)||!game.OfferItem(pos,*item)||
                   !until([&]{return t.items[0].size()==i+1;},5))return 74;
            }
            std::cout<<"MULTIPLE"<<std::endl;
            if(!until([&]{return t.accepted[1];},100)||t.gold[1]!=125||t.gold[0]||!t.items[1].empty()||
                !game.AcceptTrade(t.revision)||!until([&]{return !t.peer&&!count(27001)&&!count(27004)&&gold()==5125;},10))return 75;
            std::cout<<"RECEIVED"<<std::endl;
            if(!game.SyncInventory()||!until([&]{return bag.ready&&!bag.action.pending;},7))return 80;
            if(!until([&]{return m.signs.count(vid)&&m.signs.at(vid)=="MarketQA";},180))return 76;
            std::cout<<"SIGN"<<std::endl;
            const auto& shop=game.NpcInteraction().shop;
            if(!until([&]{return game.VisitShop(vid);},4))return 81;
            if(!until([&]{return shop.open&&!shop.tabs.empty();},8))return 77;
            std::cout<<"VISITED"<<std::endl;
            const auto row=shop.tabs[0].items[0];
            if(row.vnum!=27001||row.count!=3||row.price!=100)return 78;
            if(!until([&]{return game.BuyShopItem(0,27001,100);},5))return 82;
            if(!until([&]{return count(27001)==3&&gold()==5025;},10))return 79;
            std::cout<<"BOUGHT"<<std::endl;
            if(shop.open)game.CloseShop();
            return 0;
        }
        if(mode=="--commerce-guest"){
            const auto& t=game.Trade();
            const auto& s=game.Social();
            const auto name="Qg"+peer.substr(2);
            if(!until([&]{return t.peer==peerVid()&&!t.items[1].empty();},18))return 51;
            const auto& stack=t.items[1].begin()->second;
            if(stack.vnum!=27001||stack.count!=3||!t.items[0].empty()||t.gold[0]||!game.AcceptTrade(t.revision))return 52;
            if(!until([&]{return !t.peer&&m2::net::InventoryItemCount(game.Inventory(),27001)>=3;},10))return 53;
            std::cout<<"RECEIVED"<<std::endl;
            if(!until([&]{return s.invitation&&s.invitedBy==name;},30)||!game.AnswerGuild(s.invitation,true))return 54;
            if(!until([&]{return s.guildName==name&&s.members.size()==2;},10))return 55;
            std::cout<<"MEMBERS"<<std::endl;
            if(!until([&]{return !s.guildId;},25))return 56;
            std::cout<<"LEFT"<<std::endl;return 0;
        }
        if(mode=="--commerce-peer"){
            const auto vid=peerVid();
            const auto& s=game.Social();
            const auto& t=game.Trade();
            const auto& dialog=game.NpcInteraction().dialogue;
            const auto guildName="Qg"+game.Characters()[0].name.substr(2);
            auto select=[&]{return game.Target().vid==vid||(game.SendTarget(vid)&&until([&]{return game.Target().vid==vid;},5));};
            auto guardian=[&](bool create){
                if(!create&&(!s.leader||s.guildName!=guildName))return false;
                if(dialog.visible&&!game.CloseDialogue())return false;
                std::uint32_t npc=0;
                for(const auto& a:game.Actors())if(a.second.race==11000&&a.second.type==1)npc=a.first;
                if(!npc||!until([&]{return game.ClickNpc(npc);},7)||!until([&]{return dialog.visible;},6))return false;
                auto choice=std::find_if(dialog.choices.begin(),dialog.choices.end(),[&](const std::string& label){
                    return label.find(create?"Fundar gremio":"Disolver gremio")!=std::string::npos;
                });
                if(choice==dialog.choices.end()||!game.AnswerDialogue(unsigned(choice-dialog.choices.begin())))return false;
                if(!until([&]{return dialog.visible;},5)||dialog.choices.size()!=2||dialog.choices.front().empty()||
                    dialog.choices.front()[0]!='S'||!game.AnswerDialogue(0))return false;
                return until([&]{return create?s.canFound:!s.guildId;},8);
            };
            if(!select()||!game.StartTrade(vid)||!until([&]{return t.peer==vid;},8))return 41;
            const m2::net::ItemPosition pos{1,65};
            const auto* item=m2::net::FindInventoryItem(game.Inventory(),pos);
            if(!item||item->vnum!=27001||item->count!=3||!game.OfferItem(pos,*item))return 42;
            if(!until([&]{return !t.items[0].empty();},8))return 43;
            std::cout<<"OFFER"<<std::endl;
            if(!until([&]{return t.accepted[1];},45)||!t.items[1].empty()||t.gold[1]||!game.AcceptTrade(t.revision))return 44;
            if(!until([&]{return !t.peer&&!m2::net::FindInventoryItem(game.Inventory(),pos);},10))return 45;
            std::cout<<"TRADED"<<std::endl;
            if(s.guildId||!guardian(true))return 46;
            std::cout<<"GUARDIAN"<<std::endl;
            if(!game.FoundGuild(guildName)||!until([&]{return s.guildName==guildName&&s.leader;},10))return 47;
            std::cout<<"FOUNDED"<<std::endl;
            bool ok=select()&&game.InviteGuild(vid);
            if(ok)std::cout<<"INVITED"<<std::endl;
            std::uint32_t pid=0;
            if(ok)ok=until([&]{
                for(const auto& m:s.members)if(m.second.name==peer){pid=m.first;return true;}
                return false;
            },12);
            if(ok){
                std::cout<<"JOINED"<<std::endl;
                ok=game.SetGuildGrade(pid,14)&&until([&]{return s.members.count(pid)&&s.members.at(pid).grade==14;},6);
                if(ok)std::cout<<"GRADED"<<std::endl;
            }
            const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(7);
            until([&]{return std::chrono::steady_clock::now()>=end;},8);
            if(!guardian(false))return 48;
            std::cout<<"DISBANDED"<<std::endl;
            return ok?0:49;
        }
        if(mode=="--friend-peer"){
            if(!until([&]{return !game.Social().requests.empty()&&game.Social().requests.front()==peer;},90))return 31;
            if(!game.AnswerFriend(peer,true))return 32;
            if(!until([&]{return game.Social().friends.count(peer)&&game.Social().friends.at(peer);},15))return 33;
            std::cout<<"FRIENDS"<<std::endl;
            if(!until([&]{return !game.Social().friends.count(peer);},60))return 34;
            std::cout<<"REMOVED"<<std::endl;
            if(!game.RequestFriend(peer))return 35;
            if(!until([&]{return game.Social().friends.count(peer);},60))return 36;
            std::cout<<"ACCEPTED"<<std::endl;
            if(!game.RemoveFriend(peer)||!until([&]{return !game.Social().friends.count(peer);},15))return 37;
            std::cout<<"CLEAN"<<std::endl;
            return 0;
        }
        if(mode=="--whisper-peer"){
            auto received=[&](const std::string& expected){
                for(const auto& line:game.Whispers())
                    if(!line.outgoing&&line.type==0&&line.peer==peer&&line.text==expected)return true;
                return false;
            };
            if(crossChat){
                const auto contains=[&](const std::string& text,int channel){
                    for(const auto& line:game.ChatLines())
                        if((channel<0||line.channel==channel)&&line.text.find(text)!=std::string::npos)return true;
                    return false;
                };
                if(!until([&]{return contains("GritoMovil",6);},120)||peerVid()||contains("SoloMapaMovil",-1))return 156;
                if(!game.SendLocalChat("SoloMapaPC")||!until([&]{return contains("SoloMapaPC",0);},8))return 157;
                if(!until([&]{return game.SendShoutChat("GritoRemoto");},6))return 158;
                if(!game.ShoutCooldownSeconds()||game.ShoutCooldownSeconds()>15||game.SendShoutChat("Duplicado"))return 159;
                if(!until([&]{return contains("GritoRemoto",6);},8)||contains("SoloMapaMovil",-1))return 160;
                std::cout<<"CROSS_SHOUT"<<std::endl;
            }else if(std::getenv("M2_QA_MAP_CHAT")){
                if(!until([&]{
                    for(const auto& line:game.ChatLines())
                        if(line.channel==0&&line.text.find("HolaMapaMovil")!=std::string::npos)return true;
                    return false;
                },90))return 68;
                if(!game.SendLocalChat("RespuestaMapa"))return 69;
                std::cout<<"MAP"<<std::endl;
            }
            if(!until([&]{return received("MensajeMovil");},90))return 24;
            std::cout<<"PRIVATE"<<std::endl;
            if(!game.SendWhisper(peer,"RespuestaPrivada"))return 25;
            if(!until([&]{return received("SegundoMensaje");},90))return 26;
            for(const auto& line:game.ChatLines())
                if(line.text.find("MensajeMovil")!=std::string::npos||line.text.find("SegundoMensaje")!=std::string::npos)return 27;
            if(crossChat){
                if(!game.SendWhisper(peer,"RespuestaSilenciosa")||
                   !until([&]{return received("FinPrivado");},60))return 163;
                if(peerVid())return 161;
                for(const auto& line:game.ChatLines())
                    if(line.text.find("SoloMapaMovil")!=std::string::npos)return 162;
            }
            std::cout<<"ISOLATED"<<std::endl;
            return 0;
        }
        if(mode=="--party-lead"){
            if(!game.InviteParty(peerVid())||!until(joined,12))return 15;
            if(!until([&]{
                for(const auto& line:game.ChatLines())if(line.channel==3&&line.text.find("SaludoGrupo")!=std::string::npos)return true;
                return false;
            },12))return 16;
            if(!game.Party().Leader()||!game.SendPartyChat("GrupoMovil"))return 17;
            if(!game.LeaveParty()||!until(empty,12))return 18;
            if(!until([&]{return peerVid()&&game.Party().inviter==peerVid();},14))return 19;
            if(!game.AnswerParty(peerVid(),true)||!until(joined,12))return 20;
            if(game.Party().Leader()||!game.LeaveParty()||!until(empty,12))return 21;
            std::cout<<"COMPLETE"<<std::endl;
            return 0;
        }
        if(!until([&]{return peerVid()&&game.Party().inviter==peerVid();},170))return 6;
        if(!game.AnswerParty(peerVid(),true))return 7;
        if(!until(joined,12))return 8;
        std::cout<<"JOINED"<<std::endl;
        if(!game.SendPartyChat("SaludoGrupo"))return 9;
        if(!until([&]{
            for(const auto& line:game.ChatLines())if(line.channel==3&&line.text.find("GrupoMovil")!=std::string::npos)return true;
            return false;
        },80))return 10;
        std::cout<<"CHAT"<<std::endl;
        if(!until(empty,60))return 11;
        std::cout<<"DISBANDED"<<std::endl;
        std::this_thread::sleep_for(std::chrono::seconds(1));game.Poll();
        if(!game.InviteParty(peerVid())||!until(joined,14))return 12;
        std::cout<<"REJOINED"<<std::endl;
        if(!until(empty,60))return 13;
        std::cout<<"LEFT"<<std::endl;
        return 0;
    }
    bool moveRequested=false,stopRequested=false,walkRequested=false,walkConfirmed=false;std::int32_t startX=0,startY=0,requestedX=0,requestedY=0;
    bool selectedOnAnotherCore=false;
    bool attributeCapVerified=false;
    unsigned attributeUpgrades=0;
    bool guardianListed=false,guardianRead=false,guardianClosed=false;
    MobChaseObservation mobChase;
    GreatswordSkillObservation greatswordSkills;
    unsigned routeChoices=0,routePoints=0,city2ShopTabs=0;
    bool city2ShopClosed=false,residentTargetConfirmed=false;
    LeaveMenuObservation leaveMenu;
    QuestPortalObservation questPortal;
    std::set<std::uint16_t> city2Races,enemyRaces;
    std::uint16_t enemyTargetRace=0;
    int enemyTargetHp=-1;
    bool enemyTargetConfirmed=false;
    std::int32_t enemyTargetX=0,enemyTargetY=0;
    if(success && mode=="--qa-create"){
        success=count()==0 && game.ChooseEmpire(1);if(success){wait();success=game.GetState()==m2::net::GameState::Roster && game.Code()=="EMPIRE_SELECTED" && game.Empire()==1;}
        if(success){success=game.CreateCharacter(0,name,fixtureJob,0);if(success){wait();const auto& c=game.Characters()[0];success=game.Code()=="CHARACTER_CREATED" && game.GetState()==m2::net::GameState::Roster && count()==1 && c.name==name && c.job==fixtureJob && c.level==1;if(success){created=true;playerId=c.id;level=c.level;}}}
    }else if(success && mode=="--qa-delete"){
        const auto& c=game.Characters()[0];
        if(fixtureJob==3&&c.level==10)fixtureLevel=10;
        success=count()==1 && c.id && c.name==name && c.job==fixtureJob && c.level==fixtureLevel && !c.changeName;
        if(success){playerId=c.id;level=c.level;success=game.DeleteCharacter(0,social);if(success){wait();success=game.GetState()==m2::net::GameState::Roster && game.Code()=="CHARACTER_DELETED" && count()==0;deleted=success;}}
    }else if(success && (mode=="--world" || mode=="--walk-test" || mode=="--position-read" || mode=="--inventory-read" || mode=="--skills-read" || attributesProbe || questProbe || transferProbe || residents || enemyProbe || leaveMenuProbe || mobChaseProbe || greatswordProbe)){
        if(mode=="--walk-test" || mode=="--position-read" || mode=="--inventory-read" || mode=="--skills-read" || attributesProbe || questProbe || transferProbe || residents || enemyProbe || leaveMenuProbe || mobChaseProbe || greatswordProbe){
            const auto& qa=game.Characters()[selected];
            // A real movement experiment is restricted to the disposable QA
            // Warrior. It must never move an ordinary account character.
            success=count()==1 && qa.id && QaName(qa.name) && qa.job==0 && qa.level==fixtureLevel && !qa.changeName;
        }
        if(success)success=game.SelectCharacter(static_cast<std::uint8_t>(selected));if(success){wait();success=game.GetState()==m2::net::GameState::Loading && game.World().mainCharacterReady && game.World().pointsReady;}
        if(success && transferProbe){
            startX=game.World().x;startY=game.World().y;
            selectedOnAnotherCore=game.WorldTransfer().pending&&game.WorldTransfer().fromSelection;
            if(selectedOnAnotherCore)success=game.WorldTransfer().port==portal->originPort;
        }
        if(success && mode!="--position-read"){
            success=game.EnterWorld();
            if(success && !transferProbe){wait();success=game.GetState()==m2::net::GameState::World;}
        }
        if(success && transferProbe){
            const auto pollUntil=[&](auto predicate){
                const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(12);
                while(game.Connected()&&!predicate()&&std::chrono::steady_clock::now()<end){
                    game.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }
                return predicate();
            };
            const auto& transfer=game.WorldTransfer();
            success=selectedOnAnotherCore==(portal->originPort!=0&&portal->originPort!=gamePort) &&
                std::hypot(double(startX)-portal->portalX,double(startY)-portal->portalY)<=300 &&
                pollUntil([&]{return game.GetState()==m2::net::GameState::Transferring&&!transfer.fromSelection;});
            if(success){
                requestedX=transfer.x;requestedY=transfer.y;
                const auto port=portal->destinationPort?portal->destinationPort:gamePort;
                success=requestedX==portal->destinationX&&requestedY==portal->destinationY&&transfer.port==port&&game.ContinueWorldTransfer();
            }
            if(success)success=pollUntil([&]{return game.GetState()==m2::net::GameState::Loading && game.World().pointsReady;}) &&
                game.World().name==game.Characters()[0].name && game.EnterWorld();
            if(success)success=pollUntil([&]{return transfer.completed==1;}) && game.Secure() && game.GetState()==m2::net::GameState::World;
        }
        if(success && mode!="--position-read" && !transferProbe && !mobChaseProbe && !greatswordProbe){const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(3);while(game.GetState()==m2::net::GameState::World && std::chrono::steady_clock::now()<until){game.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(2));}success=game.GetState()==m2::net::GameState::World;}
        if(success && greatswordProbe){
            const auto skill=mentalStrikeProbe?m2::net::StrikeSkillId:spiritPulseProbe?m2::net::PulseSkillId:m2::net::SpinSkillId;
            greatswordSkills=ObserveGreatswordSkills(game,skill);
            success=greatswordSkills.Passed(spiritPulseProbe||mentalStrikeProbe);
        }
        if(success && mobChaseProbe){
            mobChase=ObserveMobChase(game);
            success=mobChase.intermediatePosition&&mobChase.attackAfterApproach&&mobChase.damagePackets&&
                mobChase.hpBefore>mobChase.hpAfter;
        }
        if(success && leaveMenuProbe){
            leaveMenu=ObserveLeaveMenu(game);
            success=leaveMenu.resumed&&leaveMenu.deadlineReached&&leaveMenu.elapsedMs>=60000&&leaveMenu.inventoryReply;
        }
        if(success && enemyProbe){
            const auto& position=game.World();
            success=position.x==enemyProbe->x&&position.y==enemyProbe->y;
            float nearest=enemyProbe->radius;
            std::uint32_t selectedVid=0;
            for(const auto& [vid, actor]:game.Actors()){
                if(actor.type!=enemyProbe->type||actor.dead||!enemyProbe->Contains(actor.race))continue;
                const auto distance=std::hypot(float(actor.x-position.x),float(actor.y-position.y));
                if(distance>enemyProbe->radius)continue;
                enemyRaces.insert(actor.race);
                if(!selectedVid||distance<nearest){nearest=distance;selectedVid=vid;enemyTargetRace=actor.race;enemyTargetX=actor.x;enemyTargetY=actor.y;}
            }
            success=success&&selectedVid&&game.SendTarget(selectedVid);
            if(success){
                const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(5);
                const auto& target=game.Target();
                const bool showsHp=enemyProbe->type!=1;
                const auto matched=[&]{return target.vid==selectedVid&&target.hpKnown==showsHp;};
                while(game.GetState()==m2::net::GameState::World&&std::chrono::steady_clock::now()<end&&!matched()){
                    game.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }
                success=enemyTargetConfirmed=matched();
                if(success&&showsHp)enemyTargetHp=target.hpPercent;
            }
        }
        if(success && residents){
            const auto& npc=game.NpcInteraction();
            const auto& position=game.World();
            std::uint32_t seller=0,target=0;
            for(const auto& entry:game.Actors()){
                const auto& actor=entry.second;
                if(actor.type!=1 || actor.dead)continue;
                city2Races.insert(actor.race);
                if(actor.race==residents->shopRace)seller=actor.vid;
                if(actor.race==residents->targetRace)target=actor.vid;
            }
            const auto pollUntil=[&](auto done){
                const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(5);
                while(game.GetState()==m2::net::GameState::World && !done() && std::chrono::steady_clock::now()<end){
                    game.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }
                return done();
            };
            success=position.x==residents->x&&position.y==residents->y;
            if(success&&residents->targetRace){
                residentTargetConfirmed=target&&game.SendTarget(target)&&pollUntil([&]{return game.Target().vid==target;});
                success=residentTargetConfirmed;
            }
            if(success&&residents->shopRace){
                success=seller&&game.ClickNpc(seller)&&pollUntil([&]{return npc.shop.open;})&&
                    npc.shop.owner==seller&&!npc.shop.tabs.empty();
                if(success){
                    city2ShopTabs=static_cast<unsigned>(npc.shop.tabs.size());
                    success=game.CloseShop()&&pollUntil([&]{return npc.shopClosesSent>0;});
                    city2ShopClosed=success&&!npc.shop.open;
                }
            }
        }
        if(success && questProbe){
            const auto& journal=game.Quests().entries;
            const auto& npc=game.NpcInteraction();
            const auto until=[&](auto predicate){
                const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(5);
                while(game.GetState()==m2::net::GameState::World && !predicate() && std::chrono::steady_clock::now()<end){
                    game.Poll();
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }
                return game.GetState()==m2::net::GameState::World && predicate();
            };
            if(routeProbe){
                using m2::net::QuestRoutePhase;
                const auto mission=std::find_if(journal.begin(),journal.end(),[fishingPortal](const auto& row){
                    if(!row.second.hasInfo)return false;
                    const auto& title=row.second.letterTitle;
                    if(fishingPortal)return title.rfind("Competi",0)==0&&title.find("pesca")!=std::string::npos;
                    return title.rfind("La petici",0)==0&&title.find("logo")!=std::string::npos;
                });
                const auto& route=game.QuestRoute();
                success=mission!=journal.end() && game.ListQuestDestinations(mission->first) &&
                        until([&]{return !route.destinations.empty() || route.phase==QuestRoutePhase::Failed;});
                routeChoices=static_cast<unsigned>(route.destinations.size());
                if(success && routeChoices>0){
                    const auto npcChoice=std::find_if(route.destinations.begin(),route.destinations.end(),[](const auto& row){
                        return row.kind==0 && row.map==1;
                    });
                    std::this_thread::sleep_for(std::chrono::milliseconds(150));
                    success=npcChoice!=route.destinations.end() && game.StartQuestRoute(npcChoice->index) &&
                            until([&]{return route.phase==QuestRoutePhase::Ready || route.phase==QuestRoutePhase::Failed;}) &&
                            route.phase==QuestRoutePhase::Ready;
                }else success=false;
                routePoints=static_cast<unsigned>(route.points.size());
                if(success&&portalRouteProbe){
                    startX=game.World().x;startY=game.World().y;
                    success=ObserveQuestPortal(game,questPortal,fishingPortal?9009:20084,fishingArrival);
                }else if(success){
                    startX=game.World().x;startY=game.World().y;
                    const auto first=std::find_if(route.points.begin(),route.points.end(),[&](const auto& point){
                        return std::hypot(double(point.x)-startX,double(point.y)-startY)>50;
                    });
                    success=first!=route.points.end();
                    if(success){
                        const double dx=double(first->x)-startX,dy=double(first->y)-startY,distance=std::hypot(dx,dy);
                        const double fraction=std::min(1.,200./distance);
                        requestedX=startX+int(std::lround(dx*fraction));requestedY=startY+int(std::lround(dy*fraction));
                        float heading=static_cast<float>(std::atan2(dx,dy)*180./3.14159265358979323846);
                        success=distance>=100 && game.SendMove(requestedX,requestedY,heading) &&
                                until([&]{return game.Movement().movePacketsSent>=1;});
                        if(success){
                            std::this_thread::sleep_for(std::chrono::milliseconds(950));
                            success=game.SendStop(requestedX,requestedY,heading) && until([&]{return game.Movement().stopPacketsSent>=1;});
                        }
                    }
                    game.StopQuestRoute();
                    game.Poll();
                }
            }else{
                const auto guardian=std::find_if(journal.begin(),journal.end(),[](const auto& row){
                    return row.second.letterTitle.find("cinco guardianes")!=std::string::npos && row.second.hasInfo;
                });
                guardianListed=guardian!=journal.end();
                if(guardianListed && game.OpenQuest(guardian->first,true) && until([&]{return npc.dialogue.visible;})){
                    guardianRead=npc.dialogue.text.find("Cinco guardianes")!=std::string::npos;
                    const int close=m2::net::DialogueCancelChoice(npc.dialogue);
                    guardianClosed=guardianRead && close>=0 && game.AnswerDialogue(static_cast<unsigned>(close)) &&
                        until([&]{return !npc.answerPending && !npc.dialogue.visible;});
                }
                success=guardianClosed;
            }
        }
        if(success && attributesTest){
            using namespace m2::net;
            const auto& points=game.World().points;
            const auto waitUpgrade=[&]{
                const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(6);
                while(game.GetState()==GameState::World && game.AttributeUpgradeState()==AttributeUpgrade::Pending && std::chrono::steady_clock::now()<until){
                    game.Poll();
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }
            };
            success=points[13]==249 && points[UnspentAttributePoint]==5 && game.Characters()[0].vitality==249;
            for(unsigned i=0;i<CharacterAttributePoints.size() && success;++i){
                const auto index=CharacterAttributePoints[i];
                const auto initial=points[index],available=points[UnspentAttributePoint];
                success=game.UpgradeAttribute(static_cast<CharacterAttribute>(i));
                if(!success)break;
                waitUpgrade();
                success=game.AttributeUpgradeState()==AttributeUpgrade::Confirmed && points[index]==initial+1 && points[UnspentAttributePoint]==available-1;
                if(success)++attributeUpgrades;
            }
            if(success && game.UpgradeAttribute(CharacterAttribute::Vitality)){
                waitUpgrade();
                attributeCapVerified=game.GetState()==GameState::World && game.AttributeUpgradeState()==AttributeUpgrade::Unconfirmed &&
                                     points[13]==250 && points[UnspentAttributePoint]==1;
            }
            success=success&&attributeCapVerified;
        }
        if(success && mode=="--inventory-read"){
            success=game.SyncInventory();const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(6);
            while(success&&game.Connected()&&std::chrono::steady_clock::now()<end){game.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(2));}
            success=success&&game.GetState()==m2::net::GameState::World&&game.Inventory().ready&&!game.Inventory().action.pending;
        }
        if(success && mode=="--walk-test"){
            startX=game.World().x;startY=game.World().y;
            const auto targetX=std::int64_t(startX)+walkDx,targetY=std::int64_t(startY)+walkDy;
            success=targetX>=0 && targetY>=0 && targetX<=std::numeric_limits<std::int32_t>::max() && targetY<=std::numeric_limits<std::int32_t>::max();
            if(success){
                requestedX=static_cast<std::int32_t>(targetX);requestedY=static_cast<std::int32_t>(targetY);
                // PC global-coordinate heading: south=0, east=90.
                float heading=static_cast<float>(std::atan2(double(walkDx),double(walkDy))*180.0/3.14159265358979323846);if(heading<0)heading+=360;
                walkRequested=game.SetWalking(true);success=walkRequested;
                const auto modeWait=std::chrono::steady_clock::now()+std::chrono::milliseconds(150);
                while(success && game.GetState()==m2::net::GameState::World && std::chrono::steady_clock::now()<modeWait){game.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(2));}
                walkConfirmed=game.Movement().walkModeReady && game.Movement().walking;
                // Like the PC, send positions reached by conservative local
                // progression, never a future waypoint or a teleport.
                const double travelMs=std::sqrt(double(walkDx*walkDx+walkDy*walkDy))*1000.0/120.0;
                const auto started=std::chrono::steady_clock::now();auto nextSample=started+std::chrono::milliseconds(125);bool reached=false;
                while(success && !reached && game.GetState()==m2::net::GameState::World){
                    game.Poll();const auto now=std::chrono::steady_clock::now();
                    walkConfirmed=walkConfirmed || (game.Movement().walkModeReady && game.Movement().walking);
                    if(now>=nextSample){
                        const double elapsed=std::chrono::duration<double,std::milli>(now-started).count();const double progress=std::min(1.0,elapsed/travelMs);
                        const auto x=static_cast<std::int32_t>(startX+std::lround(walkDx*progress));const auto y=static_cast<std::int32_t>(startY+std::lround(walkDy*progress));
                        success=game.SendMove(x,y,heading);moveRequested=moveRequested || success;reached=progress>=1.0;nextSample=now+std::chrono::milliseconds(125);
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }
                success=success && reached && game.GetState()==m2::net::GameState::World;
                if(success){stopRequested=game.SendStop(requestedX,requestedY,heading);success=stopRequested;}
                if(success)success=game.SetWalking(false);
                const auto settle=std::chrono::steady_clock::now()+std::chrono::milliseconds(500);
                while(success && game.GetState()==m2::net::GameState::World && std::chrono::steady_clock::now()<settle){game.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(2));}
                success=success && game.GetState()==m2::net::GameState::World && game.Movement().movePacketsSent>=2 && game.Movement().stopPacketsSent==1 && game.Movement().walkModePacketsSent==2;
            }
        }
    }
    Wipe(social);Wipe(name);const auto& world=game.World();
    std::cout<<"{\"state\":\""<<m2::net::GameClient::StateName(game.GetState())<<"\",\"code\":\""<<game.Code()<<"\",\"success\":"<<(success?"true":"false")<<",\"secure\":"<<(game.Secure()?"true":"false")<<",\"auth_secure\":"<<(authSecure?"true":"false")<<",\"slot_count\":4,\"occupied_slots\":"<<count()<<",\"empire\":"<<unsigned(game.Empire())
        <<",\"created\":"<<(created?"true":"false")<<",\"deleted\":"<<(deleted?"true":"false")<<",\"qa_player_id\":"<<playerId<<",\"level\":"<<level
        <<",\"main_character_ready\":"<<(world.mainCharacterReady?"true":"false")<<",\"points_ready\":"<<(world.pointsReady?"true":"false")<<",\"world_entered\":"<<(game.GetState()==m2::net::GameState::World?"true":"false")<<",\"packets_received\":"<<world.packetsReceived<<",\"pings_answered\":"<<game.PingsAnswered()<<",\"last_header\":"<<game.LastPacketHeader()<<",\"last_length\":"<<game.LastPacketLength()<<",\"packet_trace\":\""<<game.PacketTrace()<<"\"";
    if(mode=="--walk-test"){
        const auto& movement=game.Movement();
        std::cout<<",\"walk_test\":true,\"movement_requested\":"<<(moveRequested?"true":"false")<<",\"movement_stop_requested\":"<<(stopRequested?"true":"false")
            <<",\"walking_requested\":"<<(walkRequested?"true":"false")<<",\"walking_confirmed\":"<<(walkConfirmed?"true":"false")
            <<",\"start_x\":"<<startX<<",\"start_y\":"<<startY<<",\"requested_x\":"<<requestedX<<",\"requested_y\":"<<requestedY
            <<",\"observed_x\":"<<world.x<<",\"observed_y\":"<<world.y<<",\"server_position_updates\":"<<world.positionUpdates
            <<",\"movement_packets_queued\":"<<movement.movePacketsQueued<<",\"movement_packets_sent\":"<<movement.movePacketsSent
            <<",\"stop_packets_queued\":"<<movement.stopPacketsQueued<<",\"stop_packets_sent\":"<<movement.stopPacketsSent
            <<",\"server_position_confirmed\":false";
    }
    if(mode=="--position-read"){
        // This is a fresh MAIN from a separate server login, not an echo or a
        // local movement prediction. The QA caller compares it with its saved
        // expected endpoint before deciding whether movement was accepted.
        std::cout<<",\"position_read\":true,\"observed_x\":"<<world.x<<",\"observed_y\":"<<world.y
            <<",\"server_position_updates\":"<<world.positionUpdates<<",\"server_position_confirmed\":false";
    }
    if(mode=="--inventory-read"){
        const auto& inv=game.Inventory();std::cout<<",\"inventory_ready\":"<<(inv.ready?"true":"false")<<",\"inventory_capacity\":"<<inv.capacity<<",\"inventory_rank\":"<<inv.rank<<",\"inventory_yang\":"<<world.points[11]<<",\"inventory_items\":[";
        bool first=true;for(const auto& row:inv.items){if(!first)std::cout<<',';first=false;std::cout<<"{\"window\":"<<unsigned(row.first.window)<<",\"cell\":"<<row.first.cell<<",\"vnum\":"<<row.second.vnum<<",\"count\":"<<unsigned(row.second.count)<<",\"sockets\":[";
            bool comma=false;for(auto v:row.second.sockets){if(comma)std::cout<<',';comma=true;std::cout<<v;}std::cout<<"],\"attributes\":[";comma=false;
            for(const auto& a:row.second.attributes){if(comma)std::cout<<',';comma=true;std::cout<<'['<<unsigned(a.type)<<','<<a.value<<']';}std::cout<<"]}";}
        std::cout<<']';
    }
    if(mode=="--skills-read"){
        const auto& s=game.Skills();std::cout<<",\"skills_ready\":"<<(s.ready?"true":"false")<<",\"skill_points\":"<<world.points[28]<<",\"observed_x\":"<<world.x<<",\"observed_y\":"<<world.y<<",\"offensive_level\":"<<unsigned(s.levels[2].level)<<",\"skills\":[";
        bool comma=false;for(const auto& rule:m2::net::SelfSkillRules){if(comma)std::cout<<',';comma=true;std::cout<<"{\"id\":"<<rule.id<<",\"level\":"<<unsigned(s.levels[rule.id].level)<<",\"active_ms\":"<<game.SkillActiveMs(rule.id)<<'}';}std::cout<<']';
    }
    if(attributesProbe){
        std::cout<<",\"attribute_upgrades\":"<<attributeUpgrades<<",\"attribute_cap_verified\":"<<(attributeCapVerified?"true":"false")
                 <<",\"attribute_points\":"<<world.points[m2::net::UnspentAttributePoint]<<",\"attributes\":[";
        for(unsigned i=0;i<m2::net::CharacterAttributePoints.size();++i){
            if(i)std::cout<<',';
            std::cout<<world.points[m2::net::CharacterAttributePoints[i]];
        }
        std::cout<<']';
    }
    if(transferProbe){
        std::cout<<",\"transfer_count\":"<<game.WorldTransfer().completed<<",\"transfer_announced\":"<<game.WorldTransfer().sequence
                 <<",\"destination_port\":"<<game.WorldTransfer().port
                 <<",\"selected_on_another_core\":"<<(selectedOnAnotherCore?"true":"false")
                 <<",\"start_x\":"<<startX<<",\"start_y\":"<<startY<<",\"dest_x\":"<<requestedX<<",\"dest_y\":"<<requestedY
                 <<",\"observed_x\":"<<world.x<<",\"observed_y\":"<<world.y;
    }else if(greatswordProbe){
        std::cout<<",\"greatsword_stage\":\""<<greatswordSkills.stage<<"\",\"greatsword_vnum\":"<<greatswordSkills.weapon
                 <<",\"learned\":"<<greatswordSkills.learned<<",\"aura_confirmed\":"<<greatswordSkills.auraConfirmed
                 <<",\"aura_mana_debit\":"<<greatswordSkills.auraManaDebit<<",\"attack_grade_delta\":"<<greatswordSkills.attackGradeDelta
                 <<",\"spin_mana_debit\":"<<greatswordSkills.spinManaDebit<<",\"spin_hits\":"<<greatswordSkills.spinHits
                 <<",\"spin_damage\":"<<greatswordSkills.spinDamage;
    }else if(mobChaseProbe){
        std::cout<<",\"chase_race\":"<<mobChase.race<<",\"chase_duration_ms\":"<<mobChase.duration
                 <<",\"chase_intermediate\":"<<(mobChase.intermediatePosition?"true":"false")
                 <<",\"chase_attack\":"<<(mobChase.attackAfterApproach?"true":"false")
                 <<",\"chase_damage_packets\":"<<mobChase.damagePackets
                 <<",\"chase_hp_before\":"<<mobChase.hpBefore<<",\"chase_hp_after\":"<<mobChase.hpAfter;
    }else if(enemyProbe){
        std::cout<<",\"target_race\":"<<enemyTargetRace<<",\"target_hp_percent\":"<<enemyTargetHp
                 <<",\"target_confirmed\":"<<(enemyTargetConfirmed?"true":"false")<<",\"target_x\":"<<enemyTargetX<<",\"target_y\":"<<enemyTargetY<<",\"enemy_races\":[";
        bool comma=false;for(auto race:enemyRaces){if(comma)std::cout<<',';comma=true;std::cout<<race;}
        std::cout<<']';
    }else if(residents){
        std::cout<<",\"shop_tabs\":"<<city2ShopTabs<<",\"shop_closed\":"<<(city2ShopClosed?"true":"false")
                 <<",\"npc_target_confirmed\":"<<(residentTargetConfirmed?"true":"false")<<",\"npc_races\":[";
        bool comma=false;for(auto race:city2Races){if(comma)std::cout<<',';comma=true;std::cout<<race;}
        std::cout<<']';
    }else if(portalRouteProbe){
        const auto& route=game.QuestRoute();
        std::cout<<",\"route_status_hex\":\"";
        constexpr char hex[]="0123456789abcdef";
        for(unsigned char c:route.message)std::cout<<hex[c>>4]<<hex[c&15];
        std::cout<<"\"" <<",\"quest_portal_phase\":"<<static_cast<unsigned>(route.phase)
                 <<",\"quest_in_journal\":"<<(game.Quests().entries.count(route.quest)?"true":"false")
                 <<",\"route_choices\":"<<routeChoices<<",\"route_points\":"<<routePoints
                 <<",\"portal_stage\":\""<<questPortal.stage<<"\",\"portal_moves\":"<<questPortal.moves
                 <<",\"resumed_route_points\":"<<questPortal.resumedPoints<<",\"transfer_count\":"<<game.WorldTransfer().completed
                 <<",\"start_x\":"<<startX<<",\"start_y\":"<<startY
                 <<",\"arrived_x\":"<<questPortal.arrivedX<<",\"arrived_y\":"<<questPortal.arrivedY;
        if(fishingArrival){
            std::cout<<",\"visited_waypoints\":"<<questPortal.visitedWaypoints
                     <<",\"destination_moves\":"<<questPortal.destinationMoves<<",\"destination_stops\":"<<questPortal.destinationStops
                     <<",\"finish_x\":"<<questPortal.finishX<<",\"finish_y\":"<<questPortal.finishY
                     <<",\"npc_distance_units\":"<<questPortal.npcDistance
                     <<",\"npc_target_confirmed\":"<<(questPortal.npcTargetConfirmed?"true":"false");
        }
    }else if(routeProbe){
        std::cout<<",\"route_choices\":"<<routeChoices<<",\"route_points\":"<<routePoints
                 <<",\"start_x\":"<<startX<<",\"start_y\":"<<startY
                 <<",\"requested_x\":"<<requestedX<<",\"requested_y\":"<<requestedY
                 <<",\"route_move_sent\":"<<game.Movement().movePacketsSent<<",\"route_stop_sent\":"<<game.Movement().stopPacketsSent;
    }else if(questProbe){
        std::cout<<",\"quest_count\":"<<game.Quests().entries.size()
                 <<",\"guardian_listed\":"<<(guardianListed?"true":"false")
                 <<",\"guardian_read\":"<<(guardianRead?"true":"false")
                 <<",\"guardian_closed\":"<<(guardianClosed?"true":"false");
    }
    if(leaveMenuProbe){
        game.Cancel();
        const bool closed=game.GetState()==m2::net::GameState::Cancelled&&!game.Connected();
        std::cout<<",\"resumed_same_session\":"<<(leaveMenu.resumed?"true":"false")
            <<",\"world_alive_at_deadline\":"<<(leaveMenu.deadlineReached?"true":"false")
            <<",\"elapsed_ms\":"<<leaveMenu.elapsedMs<<",\"inventory_reply_at_end\":"<<(leaveMenu.inventoryReply?"true":"false")
            <<",\"cancelled_at_deadline\":"<<(closed&&leaveMenu.deadlineReached?"true":"false");
        success=success&&closed;
    }
    std::cout<<"}\n";
    if(!leaveMenuProbe)game.Cancel();
    return success?0:1;
}
