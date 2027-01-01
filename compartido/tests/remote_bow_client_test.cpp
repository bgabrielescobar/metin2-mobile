#define M2_GAME_FIXTURE_HELPERS_ONLY
#include "game_client_test.cpp"
#include <m2/model/RemoteBowAttack.h>
int main(){try{
#ifdef _WIN32
    WSADATA startup;Check(WSAStartup(MAKEWORD(2,2),&startup)==0,"Winsock initialization");
#endif
    Check(sodium_init()>=0,"sodium initialization");actorPermit.store(0);
    Server server([](Socket socket){Protocol(socket,Scenario::RemoteBowPackets);});GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"remote bow starts");Wait(client);
    Check(client.SelectCharacter(0),"remote bow selects character");Wait(client);Check(client.EnterWorld(),"remote bow enters world");Wait(client);
    const auto stage=[&](unsigned n){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&client.PingsAnswered()<10+n&&std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        Check(client.GetState()==GameState::World&&client.PingsAnswered()==10+n,"remote bow packet stage");
    };
    stage(1);
    const auto targetGeneration=client.Actors().at(5002).generation;
    const auto casterGeneration=client.Actors().at(6001).generation;
    const auto& femaleAim=client.Actors().at(6001).flyTarget;
    Check(femaleAim.valid&&femaleAim.target==5002&&femaleAim.targetGeneration==targetGeneration&&
          femaleAim.x==471000&&femaleAim.y==964200,"aim received before motion preserves target identity and coordinates");
    Check(client.Actors().at(6002).flyTarget.targetGeneration==0&&!client.Actors().count(9999)&&
          !client.Actors().at(6001).basicSwing.step,"unknown target uses coordinates; unknown shooter creates no actor");
    actorPermit.store(1);stage(2);
    const auto female=client.Actors().at(6001),male=client.Actors().at(6002);
    Check(female.basicSwing.serial==1&&male.basicSwing.serial==1&&female.basicSwing.weapon==2000&&
          female.basicSwing.step==1&&male.attackSpeed==200,"original combo packet records bow motion and weapon");
    m2::model::RemoteBowAttack femaleCursor,maleCursor;
    Check(!femaleCursor.Update(female,female.basicSwing.startedMs+849,true)&&
          femaleCursor.Update(female,female.basicSwing.startedMs+850,true)&&
          !femaleCursor.Update(female,female.basicSwing.startedMs+851,true),"female event creates one presentation arrow");
    Check(!maleCursor.Update(male,male.basicSwing.startedMs+279,true),"male event scales by attack speed");
    actorPermit.store(2);stage(3);
    Check(client.Actors().at(5002).generation!=targetGeneration&&
          client.Actors().at(6001).flyTarget.targetGeneration==targetGeneration,"target replacement never retargets old aim");
    Check(client.Actors().count(7777)&&client.Actors().at(6002).flyTarget.targetGeneration==0,
          "unknown aim does not adopt a later spawn");
    actorPermit.store(3);stage(4);
    Check(!client.Actors().at(6001).basicSwing.step,"MOVE cancels remote bow windup");
    const auto& changed=client.Actors().at(6002);
    Check(changed.parts[1]==2001&&!changed.basicSwing.step&&
          !maleCursor.Update(changed,changed.basicSwing.startedMs+280,true),"weapon replacement cancels the old shot");
    actorPermit.store(4);stage(5);
    const auto& coordinate=client.Actors().at(6001);
    Check(coordinate.basicSwing.serial==2&&coordinate.flyTarget.valid&&coordinate.flyTarget.target==0&&
          coordinate.flyTarget.targetGeneration==0,"aim can arrive after motion and retain a coordinate destination");
    Check(client.Actors().at(6002).flyTarget.target==client.World().vid&&
          client.Actors().at(6002).flyTarget.valid,"remote archer can aim at the main player");
    actorPermit.store(5);stage(6);Check(!client.Actors().at(6001).flyTarget.valid,"invalid coordinates clear the cached aim");
    Check(client.Actors().at(6001).parts[1]==2001&&!client.Actors().at(6001).basicSwing.step,
          "character-update equipment packet also clears the old attack pose");
    actorPermit.store(6);stage(7);
    Check(client.Actors().at(6001).generation!=casterGeneration&&!client.Actors().at(6001).flyTarget.valid&&
          !client.Actors().at(6001).basicSwing.serial,"new caster spawn has no inherited aim or motion");
    Check(!client.Combat().attacksQueued&&!client.Combat().attacksSent&&!client.Combat().damagePacketsReceived,
          "remote presentation sends no local shot and invents no damage");
    actorPermit.store(7);client.Cancel();server.Join();
    std::cout<<"PASS remote bow packets: target before/after motion, spawn identity, coordinate fallback, movement/weapon cancel and no local shots\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
