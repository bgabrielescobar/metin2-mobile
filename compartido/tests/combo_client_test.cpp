#define M2_GAME_FIXTURE_HELPERS_ONLY
#include "game_client_test.cpp"
#include <m2/input/SwordCombo.h>
void ExerciseCombo(m2::input::SwordStyle style,unsigned race=4){
    using m2::input::SwordStyle;
    actorPermit.store(0);
    const auto scenario=style==SwordStyle::DualHand?(race==5?Scenario::NinjaDaggerComboMale:Scenario::NinjaDaggerCombo):race==1?Scenario::NinjaSwordCombo:race==5?Scenario::NinjaSwordComboMale:race==2?Scenario::SuraWeaponCombo:race==6?Scenario::SuraMagicCombo:
        style==SwordStyle::TwoHand?Scenario::TwoHandCombo:Scenario::Combo;
    Server server([=](Socket s){Protocol(s,scenario);});GameClient client;
    Check(!client.BeginMeleeCombo(5002,0,90),"no combo before world");
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"combo start");Wait(client);
    Check(client.SelectCharacter(0),"combo selects fixture");Wait(client);Check(client.EnterWorld(),"combo enters world");Wait(client);
    auto until=[&](const std::function<bool()>& done){auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);while(client.Connected()&&!done()&&std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}Check(done(),"combo fixture timed out");};
    until([&]{return client.PingsAnswered()>=11;});
    Check(client.World().race==race,"fixture uses the requested sword race");
    if(m2::input::IsSuraSwordRace(race)||m2::input::IsNinjaSwordRace(race))
        Check(!client.BeginMeleeCombo(0,0,90,style),"Ninja and Sura require an equipped sword");
    Check(client.SendTarget(5002),"combo requests target");actorPermit.store(1);
    until([&]{return client.PingsAnswered()>=12;});actorPermit.store(2);
    Check(!client.BeginMeleeCombo(5002,1,90)&&!client.BeginMeleeCombo(5002,4,90)&&!client.BeginMeleeCombo(5002,0,std::numeric_limits<float>::quiet_NaN()),"combo rejects skipped, unknown and invalid rotation");
    for(unsigned step=0;step<4;++step){
        const auto& t=m2::input::SwordComboForRace(race,style)[step];
        Check(client.BeginMeleeCombo(5002,step,90,style),"next original combo motion queues");const auto started=std::chrono::steady_clock::now();
        Check(!client.SendMeleeAttack(5002)&&!client.BeginMeleeCombo(5002,step,90,style),"motion cannot grant early or duplicate hits");
        if(style==SwordStyle::TwoHand&&step==0){
            const auto oneHandImpact=started+std::chrono::milliseconds(105);
            until([&]{return std::chrono::steady_clock::now()>=oneHandImpact;});
            Check(!client.SendMeleeAttack(5002),"greatsword rejects impact at one-hand timing");
        }
        const auto contacts=m2::input::StrikeContactCount(style,step);
        for(unsigned contact=0;contact<contacts;++contact){
            const auto window=m2::input::StrikeContact(race,style,step,contact);
            // At high speed a slow rendered frame can cross the short second-hand window.
            const auto scheduled=style==SwordStyle::DualHand&&step==1&&contact==1?window.end:window.begin;
            const auto impact=started+std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(scheduled/2+.006));
            until([&]{return std::chrono::steady_clock::now()>=impact;});
            Check(client.SendMeleeAttack(5002)&&!client.SendMeleeAttack(5002),"one hit per original contact; duplicate rejected");
            Check(client.Target().hpPercent==80,"queued attacks cannot invent damage");
            if(contact+1<contacts)Check(!client.BeginMeleeCombo(5002,step+1,90,style),"second hand contact must resolve before next motion");
        }
        if(step<3){
            // The deliberately late second dagger contact sits only ~10 ms
            // before direct input at speed 200. Scheduler delay can cross it;
            // the deterministic controller test covers that exact boundary.
            if(!(style==SwordStyle::DualHand&&step==1))
                Check(!client.BeginMeleeCombo(5002,step+1,90,style),"next motion waits for original direct input time");
            const auto next=started+std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(t.directInput/2+.008));until([&]{return std::chrono::steady_clock::now()>=next;});
            const auto otherStyle=style==SwordStyle::TwoHand?SwordStyle::OneHand:SwordStyle::TwoHand;
            Check(!client.BeginMeleeCombo(5002,step+1,90,otherStyle),"sword style cannot change mid-combo");
        }
    }
    client.CancelMeleeCombo();Check(!client.SendMeleeAttack(5002)&&!client.BeginMeleeCombo(5002,0,90),"cancel retains recovery and cannot fall through to basic hit");
    until([&]{return client.PingsAnswered()>=13;});
    Check(client.Combat().attacksSent==(style==SwordStyle::DualHand?6u:4u)&&client.Combat().comboMotionsSent==4&&client.Combat().targetDamagePackets==1&&client.Target().hpPercent==20,"four encrypted motions/attacks distinct from real received HP");
    actorPermit.store(3);client.Poll();client.Cancel();Check(!client.Combat().comboMotionsSent&&!client.Combat().comboMotionsQueued&&!client.BeginMeleeCombo(5002,0,90),"cancel clears combo transport state");server.Join();
}
void ExerciseFreeCombo(bool assisted,bool acquire=false){
    using Clock=std::chrono::steady_clock;
    actorPermit.store(0);
    Server server([assisted,acquire](Socket s){Protocol(s,assisted?Scenario::AssistedFreeCombo:acquire?Scenario::AcquireFreeCombo:Scenario::FreeCombo);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"free combo start");Wait(client);
    Check(client.SelectCharacter(0),"select free combo fixture");Wait(client);
    Check(client.EnterWorld(),"enter free combo fixture");Wait(client);
    Check(client.World().music=="enter_the_east.mp3"&&client.World().musicVolume==.25f,"map music and volume from main character packet");
    Check(!client.SyncMeleePosition(469324,964200,90),"position update requires an active free swing");
    const auto until=[&](auto done){
        const auto end=Clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&!done()&&Clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        Check(done(),"free combo fixture timed out");
    };
    until([&]{return client.PingsAnswered()>=11;});actorPermit.store(1);
    for(unsigned step=0;step<3;++step){
        const auto& timing=m2::input::WarriorSwordCombo[step];
        Check(client.BeginMeleeCombo(0,step,step==2?270.f:90.f),"free swing allowed without a selected victim");
        const auto started=Clock::now();
        const auto preferred=assisted&&step?5007u:acquire&&step==2?5006u:0u;
        Check(client.Target().requestedVid==preferred&&!client.ResolveFreeMeleeImpact(preferred),
              "free impact needs its original time, including assisted swings");
        auto wait=[&](double seconds){until([&]{return std::chrono::duration<double>(Clock::now()-started).count()>=seconds/2+.008;});};
        wait(timing.impact);
        const auto x=std::array{469324,469360,469332}[step];
        Check(client.SyncMeleePosition(x,964200,step==2?270.f:90.f)
            &&client.SyncMeleePosition(x,964200,step==2?270.f:90.f)
            &&!client.Movement().moving,"commit one position frame while keeping the combo live");
        Check(client.ResolveFreeMeleeImpact(preferred,acquire)&&!client.ResolveFreeMeleeImpact(preferred,acquire),
              "one resolved impact even when no one is in front");
        Check(client.Combat().attacksQueued==step,"miss sends no attack packet; each hit submits a single victim");
        const auto selected=assisted&&step>0?1u:0u;
        Check(client.Combat().selectedContacts==selected&&client.Combat().otherContacts==step-selected,
              "count the eligible assisted contact separately from misses and fallback contacts");
        if(assisted&&step==0){
            until([&]{return client.Actors().count(5007)>0;});
            Check(client.SendTarget(5007),"request the assisted target");
            until([&]{return client.PingsAnswered()>=12;});
            Check(client.Target().vid==5007&&client.Target().hpKnown,"assisted target confirmed");
            actorPermit.store(2);
        }
        wait(timing.directInput);
    }
    until([&]{return client.PingsAnswered()>=(assisted?13u:12u);});
    Check(client.Combat().comboMotionsSent==3&&client.Combat().attacksSent==2&&
          client.Target().requestedVid==(assisted?5007u:acquire?5006u:0u),"three swings and two contact packets");
    actorPermit.store(assisted?3:2);client.Cancel();server.Join();
    Check(!client.Combat().selectedContacts&&!client.Combat().otherContacts,"clear contact diagnostics on logout");
}
int main(){try{
#ifdef _WIN32
    WSADATA startup;Check(WSAStartup(MAKEWORD(2,2),&startup)==0,"Winsock initialization");
#endif
    Check(sodium_init()>=0,"sodium initialization");
    ExerciseCombo(m2::input::SwordStyle::OneHand);
    ExerciseCombo(m2::input::SwordStyle::TwoHand);
    ExerciseCombo(m2::input::SwordStyle::OneHand,2);
    ExerciseCombo(m2::input::SwordStyle::OneHand,6);
    ExerciseCombo(m2::input::SwordStyle::OneHand,1);
    ExerciseCombo(m2::input::SwordStyle::OneHand,5);
    ExerciseCombo(m2::input::SwordStyle::DualHand,1);
    ExerciseCombo(m2::input::SwordStyle::DualHand,5);
    ExerciseFreeCombo(false);
    ExerciseFreeCombo(false,true);
    ExerciseFreeCombo(true,true);
    ExerciseFreeCombo(true);
    std::cout<<"PASS Warrior, Ninja and Sura sword combos: four encrypted motions, timed hits and recovery\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL combo: "<<e.what()<<'\n';return 1;}}
