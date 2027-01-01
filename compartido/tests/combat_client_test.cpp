#define M2_GAME_FIXTURE_HELPERS_ONLY
#include "game_client_test.cpp"

namespace {
void CombatTest(Scenario scenario){
    actorPermit.store(0);Server server([scenario](Socket s){Protocol(s,scenario);});GameClient client;
    Check(!client.SendMeleeAttack(5002),"attack rejected while idle");
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"combat start");Wait(client);
    Check(!client.SendMeleeAttack(5002)&&client.SelectCharacter(0),"no attacks from roster");Wait(client);
    Check(!client.SendMeleeAttack(5002)&&client.EnterWorld(),"no attacks while loading");Wait(client);
    auto until=[&](const std::function<bool()>& ready){const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&!ready()&&std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        Check(ready(),"combat fixture timed out");};
    if(scenario==Scenario::CombatBadLength||scenario==Scenario::CombatTruncated){
        until([&]{return !client.Connected();});
        Check(client.GetState()==GameState::Failed&&client.Code()==(scenario==Scenario::CombatBadLength?"PROTOCOL_ERROR":"DISCONNECTED"),"malformed/truncated DAMAGE_INFO rejected");
        Check(!client.Combat().damagePacketsReceived&&!client.Combat().revision&&!client.Combat().attacksQueued,"protocol failure erases all combat state");server.Join();return;
    }
    auto stage=[&](unsigned n){until([&]{return client.PingsAnswered()>=10+n;});Check(client.GetState()==GameState::World,"combat retains encrypted world session");};
    stage(1);
    if(scenario==Scenario::StoneCombat){
        const auto& stone=client.Actors().at(5002);
        Check(stone.type==2&&stone.race==8005&&!client.ClickNpc(stone.vid),"original Metin type and race enter combat without opening NPC interaction");
    }
    for(unsigned vid:{0u,9001u,88888u,5001u,5002u,5003u,5004u})Check(!client.SendMeleeAttack(vid),"unacknowledged/self/NPC/player/dead targets rejected");
    Check(client.SendTarget(5002)&&!client.SendMeleeAttack(5002),"target request alone never authorizes an attack");actorPermit.store(1);stage(2);
    Check(client.Target().hpKnown&&client.Target().hpPercent==80,"real target HP prerequisite");
    Check(client.SendMove(469800,964200,0)&&!client.SendMeleeAttack(5002),"moving blocks attacks");
    Check(client.SendStop(469800,964200,0)&&!client.SendMeleeAttack(5002),"range guard uses requested position, not stale MAIN");actorPermit.store(2);stage(3);
    Check(client.World().x==469300&&!client.SendMeleeAttack(5002),"transport cannot confirm position or bypass range");
    std::this_thread::sleep_for(std::chrono::milliseconds(110));
    Check(client.SendMove(469300,964200,0)&&client.SendStop(469300,964200,0),"return to melee range");actorPermit.store(3);stage(4);
    if(scenario==Scenario::Combat){
        const auto& enemy=client.Actors().at(5002);
        Check(enemy.targetX==470200&&client.SampleActor(enemy).x<469550,
              "the moving enemy is still in reach although its destination is far away");
    }
    Check(client.SendMeleeAttack(5002),"basic melee attack queues at the enemy's sampled position");
    Check(client.Combat().attacksQueued==1&&!client.Combat().attacksSent&&!client.Combat().damagePacketsReceived,"queue does not imply socket send or hit");
    Check(!client.SendMeleeAttack(5002)&&client.Target().hpPercent==80&&client.World().points[5]==49000,"cadence rejects immediate repeat, no invented HP change");
    actorPermit.store(4);stage(5);
    Check(client.Combat().attacksSent==1&&!client.Combat().damagePacketsReceived&&client.Target().hpPercent==80,"socket sent attack still is not a landed hit");
    // POINT_ATT_SPEED=1000 is clamped to a conservative 500 ms minimum.
    std::this_thread::sleep_for(std::chrono::milliseconds(550));Check(client.SendMeleeAttack(5002),"cadence eventually permits another explicit attack");
    Check(!client.SendMeleeAttack(5002),"speed stat cannot flood repeated attacks");actorPermit.store(5);stage(6);
    Check(client.Combat().attacksQueued==2&&client.Combat().attacksSent==2&&client.Combat().damagePacketsReceived==3&&client.Combat().unknownDamagePackets==1,"received damage and transmitted attacks counted separately");
    Check(client.Combat().lastDamage.victimVid==9001&&client.Combat().lastDamage.flags==1&&client.Combat().lastDamage.amount==-7,"own damage retains signed amount and flags, unknown VID cannot replace it");
    Check(client.Combat().ownDamagePackets==1&&client.Combat().targetDamagePackets==1&&!client.Combat().selectedEnemyDeaths,"damage counters retain real victim category");
    Check(client.Actors().at(5002).hitSerial==(scenario==Scenario::StoneCombat?1u:0u),"positive Metin damage records a hit and dodge does not");
    Check(client.Target().hpPercent==80&&client.World().points[5]==49000,"DAMAGE_INFO never invents absolute or percentage HP");
    if(scenario==Scenario::Combat){
        const auto& popups=client.DamagePopups();
        Check(popups.size()==1&&!popups.front().received&&popups.front().damage.victimVid==5002&&
              (popups.front().damage.flags&DodgedDamageFlag)&&popups.front().damage.amount==0,
              "server dodge creates a popup while negative or unknown damage is excluded");
        Check(!client.SendLocalChat("   ")&&!client.SendLocalChat(" /quit")&&!client.SendLocalChat("Hola\n"),
              "empty messages, commands and control characters never go through the chat composer");
        Check(client.SendLocalChat(u8"  ¡Hola, campeón! ")&&!client.SendLocalChat("repeat"),"chat trims and throttles");
    }
    const auto firstChatReceipt=std::time(nullptr);
    actorPermit.store(6);stage(7);
    if(scenario==Scenario::Combat){
        const auto& popups=client.DamagePopups();
        Check(popups.size()==7&&!popups[1].received&&!popups[2].received&&
              popups[1].damage.amount==81&&!(popups[1].damage.flags&CriticalDamageFlag)&&
              popups[2].damage.amount==173&&(popups[2].damage.flags&CriticalDamageFlag),
              "two damage packets from the same poll preserve separate normal and critical presentations");
        Check(popups[3].received&&popups[3].damage.amount==32&&!(popups[3].damage.flags&CriticalDamageFlag)&&
              popups[4].received&&popups[4].damage.amount==86&&(popups[4].damage.flags&CriticalDamageFlag),
              "the local actor keeps normal and critical damage but ignores a blocked hit");
        Check(popups[0].sequence>0&&popups[1].sequence==popups[0].sequence+1,
              "both landed hits have distinct sequence numbers even within the same poll");
        Check(client.World().experienceGained==60&&client.PlayerHud().experience==310&&
              client.PlayerHud().experienceOrbs[0]==1.&&client.PlayerHud().experienceOrbs[1]==.24,
              "gained EXP and fractional second orb come from server points");
        Check(popups[5].received&&popups[5].damage.flags==BlockedDamageFlag&&popups[5].damage.amount==0&&
              !popups[6].received&&popups[6].damage.flags==BlockedDamageFlag&&popups[6].damage.amount==200,
              "incoming and outgoing blocked damage preserve the server flags and signed amount");
        Check(client.Actors().at(5002).hitSerial==2,"only the two landed strikes trigger an actor hit reaction");
        const auto& flights=client.ExperienceFlights();
        Check(flights.size()==1&&flights.front().x==469500&&flights.front().y==964200,
              "only EXP flies to the local player from the source actor position");
        const auto& spirit=client.FlameSpiritFlights();
        Check(spirit.size()==2&&spirit[0].source==9001&&spirit[0].target==5002&&
              spirit[0].targetGeneration==client.Actors().at(5002).generation&&
              spirit[1].source==5002&&spirit[1].target==9001&&spirit[1].origin.x==469500&&
              spirit[1].sequence==spirit[0].sequence+1,
              "authoritative auto-fire handles both actor directions and rejects a missing endpoint");
        Check(client.ChatLines().size()==1&&client.ChatLines().front().text==u8"GuerreroA : ¡Hola, campeón!",
              "chat is displayed from the server echo");
        const auto receivedAt=client.ChatLines().front().receivedAt;
        Check(receivedAt>=firstChatReceipt&&receivedAt<=std::time(nullptr),"chat echo captures local receipt time");
    }
    Check(client.Target().hpPercent==60&&client.World().points[5]==48000,"only actual TARGET/POINT_CHANGE alter HP");actorPermit.store(7);stage(8);
    if(scenario==Scenario::Combat){
        const auto& history=client.ChatLines();
        Check(history.size()==60&&history.front().sequence==4&&history.back().sequence==63&&
              history.front().text=="GuerreroA : historial 2"&&history.back().text=="GuerreroA : historial 61",
              "chat entries retain stable sequence numbers as the history buffer rolls over");
        const auto lastChatReceipt=std::time(nullptr);
        for(const auto& line:history)
            Check(line.receivedAt>=firstChatReceipt&&line.receivedAt<=lastChatReceipt,"chat history retains receipt times");
    }
    Check(client.Combat().stunned&&!client.Combat().dead&&!client.SendMeleeAttack(5002)&&!client.SendMove(469350,964200,0),"own server STUN blocks new combat and movement");actorPermit.store(8);stage(9);
    Check(!client.Combat().stunned&&!client.Combat().dead&&client.World().points[5]==0&&!client.SendMeleeAttack(5002),"own server ADD resets lifecycle but zero HP blocks attack");actorPermit.store(9);stage(10);
    Check(client.NpcInteraction().dialogue.visible&&!client.SendMeleeAttack(5002),"NPC dialogue blocks melee");actorPermit.store(10);stage(11);
    Check(client.NpcInteraction().shop.open&&!client.SendMeleeAttack(5002)&&client.CloseShop()&&!client.SendMeleeAttack(5002),"shop and pending closure block melee");actorPermit.store(11);stage(12);
    Check(client.SyncInventory()&&!client.SendMeleeAttack(5002),"pending inventory operation blocks melee");actorPermit.store(12);stage(13);
    Check(!client.Inventory().action.pending&&client.Inventory().action.completed==1,"normal inventory sync still completes");actorPermit.store(13);stage(14);
    Check(client.Target().hpKnown&&client.Target().hpPercent==0&&client.Actors().at(5002).stunned&&!client.Actors().at(5002).dead,"zero percent and server STUN are not death");
    std::this_thread::sleep_for(std::chrono::milliseconds(550));
    Check(client.SendMeleeAttack(5002)&&!client.Combat().selectedEnemyDeaths,"normal finishing hit allowed without inventing a death");actorPermit.store(14);stage(15);
    Check(client.Combat().attacksSent==3&&client.Combat().selectedEnemyDeaths==1&&client.Actors().at(5002).dead&&!client.Target().requestedVid&&!client.SendMeleeAttack(5002),"server clear-before-death, DEAD update, duplicate and reused VID count the engaged spawn once and block further hits");actorPermit.store(15);stage(16);
    Check(client.Combat().dead&&!client.Target().requestedVid&&!client.SendMeleeAttack(5002)&&!client.SendMove(469350,964200,0),"own DEAD clears selection and blocks movement/combat");
    actorPermit.store(16);client.Poll();client.Cancel();
    Check(!client.Combat().dead&&!client.Combat().stunned&&!client.Combat().attacksQueued&&!client.Combat().attacksSent&&
          !client.Combat().damagePacketsReceived&&!client.Combat().unknownDamagePackets&&!client.Combat().lastDamage.victimVid&&!client.Combat().revision&&!client.SendMeleeAttack(5002),"cancel erases combat identities, counters and pending frames");server.Join();
    Check(client.DamagePopups().empty()&&client.ExperienceFlights().empty()&&client.FlameSpiritFlights().empty()&&client.ChatLines().empty()&&!client.World().experienceGained,
          "disconnect clears chat, numbers and gained experience");
    Check(!client.Start({"bad",0},"fixture",1)&&!client.Combat().revision,"invalid restart retains no combat state");
}
}
int main(){
    try{
        GameActor actor;actor.vid=5002;actor.type=0;GameTarget target;target.requestedVid=target.vid=5002;target.hpKnown=true;
        Check(IsAttackableMeleeTarget(actor,target),"rounded zero percent alive target remains attackable");
        actor.stunned=true;Check(IsAttackableMeleeTarget(actor,target),"stunned zero percent target remains attackable");
        actor.dead=true;Check(!IsAttackableMeleeTarget(actor,target),"server dead target is never attackable");
        actor.dead=false;target.hpKnown=false;Check(!IsAttackableMeleeTarget(actor,target),"unknown HP does not authorize an attack");
#ifdef _WIN32
        WSADATA startup;Check(WSAStartup(MAKEWORD(2,2),&startup)==0,"Winsock initialization");
#endif
        Check(sodium_init()>=0,"sodium initialization");
        CombatTest(Scenario::Combat);CombatTest(Scenario::StoneCombat);CombatTest(Scenario::CombatBadLength);CombatTest(Scenario::CombatTruncated);
        std::cout<<"PASS shared combat: encrypted basic attack, range/cadence/modal guards, real damage/HP, own lifecycle, malformed frames and reset\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL shared combat: "<<e.what()<<'\n';return 1;}
}
