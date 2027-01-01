#define M2_GAME_FIXTURE_HELPERS_ONLY
#include "game_client_test.cpp"
#include <m2/input/LeaveCountdown.h>
void MenuCountdownTest(){
    using namespace std::chrono;
    m2::input::LeaveCountdown menu;
    const auto start=m2::input::LeaveCountdown::Clock::time_point{};
    Check(!menu.IsOpen()&&menu.SecondsRemaining(start)==0,"world leave menu initially closed");
    menu.Open(start);
    Check(menu.IsOpen()&&menu.SecondsRemaining(start)==60,"world leave menu grants sixty seconds");
    Check(menu.SecondsRemaining(start+milliseconds(59999))==1,"last partial second stays available");
    menu.Open(start+seconds(45));
    Check(menu.SecondsRemaining(start+seconds(60))==0,"repeated leave cannot extend deadline");
    menu.Close();
    Check(!menu.IsOpen()&&menu.SecondsRemaining(start+seconds(60))==0,"resume clears the deadline");
    menu.Open(start+seconds(90));
    Check(menu.IsOpen()&&menu.SecondsRemaining(start+seconds(90))==60,"next leave starts a new countdown");
}
void ActionsTest(Scenario scenario){
    actorPermit.store(0);Server server([scenario](Socket s){Protocol(s,scenario);});GameClient c;
    Check(!c.PickUpItem(1)&&!c.ReviveHere()&&!c.ReviveAtTown(),"world actions denied before connection");Check(c.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678,4000),"actions start");Wait(c);
    Check(c.SelectCharacter(0),"actions select");Wait(c);Check(c.EnterWorld(),"actions enter");Wait(c);
    auto until=[&](const std::function<bool()>& done){const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);while(c.Connected()&&!done()&&std::chrono::steady_clock::now()<end){c.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}Check(done(),"world actions fixture timed out");};
    auto stage=[&](unsigned n){until([&]{return c.PingsAnswered()>=10+n;});Check(c.GetState()==GameState::World,"world actions session remains active");};
    if(scenario!=Scenario::WorldActions&&scenario!=Scenario::WorldActionsTown&&scenario!=Scenario::GroundCapacity){until([&]{return !c.Connected();});Check(c.Code()==(scenario==Scenario::GroundTruncated?"DISCONNECTED":"PROTOCOL_ERROR")&&c.GroundItems().items.empty()&&!c.Revival().revision,"invalid ground frame clears session");server.Join();return;}
    stage(1);
    if(scenario==Scenario::GroundCapacity){Check(c.GroundItems().items.size()==2048&&c.GroundItems().dropped==1,"ground roster bounded");actorPermit.store(1);c.Poll();c.Cancel();server.Join();return;}
    Check(!c.ReviveHere()&&!c.ReviveAtTown()&&!c.PickUpItem(7001)&&c.SyncInventory(),"alive cannot revive, unannounced/unready pickup denied");actorPermit.store(1);stage(2);
    Check(c.GroundItems().items.at(7001).ownership==GroundOwnership::Mine&&c.GroundItems().items.at(7002).ownership==GroundOwnership::Other&&c.GroundItems().items.at(7004).ownership==GroundOwnership::Free,"received ownership classified against own name");
    Check(!c.PickUpItem(7002)&&!c.PickUpItem(7003)&&!c.PickUpItem(99999)&&c.PickUpItem(7001),"foreign, distant, unknown pickups denied");
    Check(c.GroundItems().pending&&c.GroundItems().requestsQueued==1&&!c.GroundItems().requestsSent&&!c.SyncInventory()&&!c.PickUpItem(7001),"one pending request, no duplicate or inventory overlap");actorPermit.store(2);stage(3);
    Check(c.GroundItems().pending&&!c.GroundItems().rewardsObserved&&c.GroundItems().recentRewards.empty()&&
          InventoryItemCount(c.Inventory(),27001)==2,"inventory receipt alone cannot confirm ground pickup");actorPermit.store(3);stage(4);
    Check(!c.GroundItems().pending&&c.GroundItems().rewardsObserved==1&&!c.GroundItems().items.count(7001),"paired DEL and received item observed");
    Check(c.GroundItems().lastReward.vid==7001&&c.GroundItems().lastReward.vnum==27001&&
        c.GroundItems().lastReward.amount==5,"item notification records total received across stacks, not the last stack size");
    std::this_thread::sleep_for(std::chrono::milliseconds(510));Check(c.PickUpItem(7004),"Yang pickup queued");actorPermit.store(4);stage(5);
    Check(c.GroundItems().pending&&c.GroundItems().rewardsObserved==1&&c.World().points[11]==12,"Yang change alone cannot invent pickup");actorPermit.store(5);stage(6);
    Check(!c.GroundItems().pending&&c.GroundItems().rewardsObserved==2&&c.GroundItems().lastReward.vnum==1&&
        c.GroundItems().lastReward.amount==12,"paired gold and removal identify the amount received");std::this_thread::sleep_for(std::chrono::milliseconds(510));
    const auto& history=c.GroundItems().recentRewards;
    Check(history.size()==2&&history.front().vid==7001&&history.front().amount==5&&
          history.back().vid==7004&&history.back().amount==12,"history retains separate item and Yang receipts in order");
    Check(c.PickUpItem(7005),"unresolved pickup queued");actorPermit.store(6);stage(7);Check(c.GroundItems().pending&&c.GroundItems().rewardsObserved==2,"DEL alone never confirms reward");actorPermit.store(7);stage(8);
    Check(!c.GroundItems().pending&&c.GroundItems().invalidated==1&&c.GroundItems().rewardsObserved==2&&
        c.GroundItems().lastReward.vid==7004&&history.size()==2,"VID reuse leaves confirmed history intact");
    Check(c.SendTarget(5002),"select before dying");actorPermit.store(8);stage(9);
    const bool town=scenario==Scenario::WorldActionsTown;
    Check(c.Combat().dead&&c.Combat().deathPhases==1&&c.Combat().ownDeathPackets==1&&c.World().points[5]==0&&!c.PickUpItem(7001)&&
          (town?c.ReviveAtTown():c.ReviveHere())&&!c.ReviveHere()&&!c.ReviveAtTown()&&c.Revival().atTown==town,"original dead phase stays in world and death permits one restart request");
    Check(c.Revival().pending&&!c.Revival().requestsSent&&!c.Revival().confirmed,"queued restart cannot invent resurrection");actorPermit.store(9);stage(10);
    Check(c.Revival().pending&&c.Combat().dead&&c.Revival().closeCommands==1&&!c.Revival().confirmed,"server close command and repeated phase do not resurrect locally");actorPermit.store(10);stage(11);
    Check(c.Revival().pending&&!c.Combat().dead&&c.World().points[5]==0&&!c.Revival().confirmed,"own ADD without positive HP is insufficient");actorPermit.store(11);stage(12);
    Check(!c.Revival().pending&&c.Revival().confirmed==1&&c.Revival().requestsSent==1&&c.World().points[5]==50,"positive HP plus own ADD and command confirm revival");
    if(town)Check(c.World().x==462600&&c.World().y==953800,"base position comes from the server");
    Check(c.Target().clearRequestsQueued==1&&!c.Target().vid,"release old selection once after revival");
    std::this_thread::sleep_for(std::chrono::milliseconds(110));
    Check(c.SendTarget(5002),"reselect previous target after revival");
    actorPermit.store(12);until([&]{return c.Target().vid==5002;});
    Check(c.Target().hpPercent==75,"fresh server target after revival");c.Cancel();
    Check(c.GroundItems().items.empty()&&c.GroundItems().recentRewards.empty()&&!c.GroundItems().requestsSent&&
          !c.Revival().confirmed&&!c.Revival().atTown&&!c.Revival().revision,"session clears loot, history and revival state");server.Join();
}
int main(){try{
#ifdef _WIN32
    WSADATA startup;Check(WSAStartup(MAKEWORD(2,2),&startup)==0,"Winsock initialization");
#endif
    Check(sodium_init()>=0,"sodium init");
    MenuCountdownTest();
    for(auto s:{Scenario::WorldActions,Scenario::WorldActionsTown,Scenario::GroundBadLength,Scenario::GroundBadOwner,Scenario::GroundBadVid,Scenario::GroundTruncated,Scenario::GroundCapacity})ActionsTest(s);
    std::cout<<"PASS world actions: bounded ground items, ownership, pickup receipt pairs, real revive lifecycle, malformed frames and reset\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL world actions: "<<e.what()<<'\n';return 1;}}
