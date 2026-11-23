// This executable is a local QA tool. Fixture mode shares the independent
// server peer used by the contract test; it is never part of the Android app.
#define M2_GAME_FIXTURE_HELPERS_ONLY
#include "game_client_test.cpp"
#include <m2/net/AuthClient.h>
#include <m2/input/LeaveCountdown.h>
#include <cmath>
#include <set>
#include <initializer_list>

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
    if((argc==6 && (request=="--world" || request=="--walk-test" || request=="--position-read" || request=="--position-read-skills" || request=="--inventory-read" || request=="--skills-read" || request=="--attributes-read" || request=="--attributes-test" || questProbe || questPosition || crossCorePosition || transferProbe || residents || enemyProbe || leaveMenuProbe || mobChaseProbe || greatswordProbe)) || (argc==8 && request=="--walk-test")){
        mode=argv[1];address=argv[2];authPortText=argv[3];gamePortText=argv[4];
        if(std::strlen(argv[5])!=1 || argv[5][0]<'0' || argv[5][0]>'3')return 2;selected=unsigned(argv[5][0]-'0');
        if(mode=="--walk-test"){
            if(selected!=0 || (argc==8 && (!WalkDelta(argv[6],walkDx) || !WalkDelta(argv[7],walkDy))))return 2;
            const auto squared=walkDx*walkDx+walkDy*walkDy;if(squared<100*100 || squared>200*200)return 2;
        }
        if((mode=="--position-read" || mode=="--inventory-read") && selected!=0)return 2;
    }else if(argc==5 && (request=="--qa-create" || request=="--qa-delete" || request=="--qa-delete-skills" || request=="--qa-delete-quest")){
        mode=argv[1];address=argv[2];authPortText=argv[3];gamePortText=argv[4];
    }else if(argc==4){address=argv[1];authPortText=argv[2];gamePortText=argv[3];}
    else if(argc!=1 || !std::getline(std::cin,address) || !std::getline(std::cin,authPortText) || !std::getline(std::cin,gamePortText))return 2;
    if(mode=="--qa-delete-skills"||mode=="--position-read-skills"){fixtureLevel=5;mode=mode=="--qa-delete-skills"?"--qa-delete":"--position-read";}
    if(mode=="--skills-read"||greatswordProbe)fixtureLevel=5;
    if(questProbe || questPosition || mode=="--qa-delete-quest")fixtureLevel=40;
    if(questPosition||crossCorePosition)mode="--position-read";
    if(mode=="--qa-delete-quest")mode="--qa-delete";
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
    if(crossCorePosition)game.EnableWorldTransfers({gamePort,11011,11012,11013});
    else if(transferProbe&&portal->originPort)game.EnableWorldTransfers({gamePort,portal->originPort,portal->destinationPort});
    else if(transferProbe||portalRouteProbe)game.EnableWorldTransfers({gamePort});
    game.Start({address,gamePort},credentials.login,auth.TakeLoginKey());Wipe(credentials.login);
    auto wait=[&]{while(game.Busy()){game.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(2));}};
    auto count=[&]{unsigned result=0;for(const auto& c:game.Characters())if(c.id)++result;return result;};
    wait();bool success=game.GetState()==m2::net::GameState::Roster,created=false,deleted=false;std::uint32_t playerId=0;unsigned level=0;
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
        if(success){success=game.CreateCharacter(0,name,0,0);if(success){wait();const auto& c=game.Characters()[0];success=game.Code()=="CHARACTER_CREATED" && game.GetState()==m2::net::GameState::Roster && count()==1 && c.name==name && c.job==0 && c.level==1;if(success){created=true;playerId=c.id;level=c.level;}}}
    }else if(success && mode=="--qa-delete"){
        const auto& c=game.Characters()[0];success=count()==1 && c.id && c.name==name && c.job==0 && c.level==fixtureLevel && !c.changeName;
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
