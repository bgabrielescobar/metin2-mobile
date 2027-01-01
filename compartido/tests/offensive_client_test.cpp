#define M2_GAME_FIXTURE_HELPERS_ONLY
#include "game_client_test.cpp"
void ExerciseSpin(bool twoHand){
    actorPermit.store(0);
    Server server([=](Socket s){Protocol(s,twoHand?Scenario::TwoHandOffensive:Scenario::Offensive);});GameClient client;
    Check(!client.BeginOffensiveSkill(2,5002,90)&&!client.PulseOffensiveSkill({5002}),"cannot cast before world");
    Check(SpinMana(1)==56&&SpinCooldown(100)==15000&&SpinCooldown(200)==7500,"current public costs and casting speed");
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"start");Wait(client);Check(client.SelectCharacter(0),"select");Wait(client);Check(client.EnterWorld(),"enter");Wait(client);
    auto until=[&](const std::function<bool()>& done){auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);while(client.Connected()&&!done()&&std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}Check(done(),"offensive fixture timed out");};
    auto stage=[&](unsigned n){
        try{until([&]{return client.PingsAnswered()>=10+n;});}
        catch(const std::exception&){
            throw std::runtime_error(std::string(twoHand?"two-hand":"one-hand")+" offensive stage "+std::to_string(n)+
                ": "+client.Code()+" hits="+std::to_string(client.OffensiveSkill().hitsSent));
        }
    };stage(1);
    Check(!client.UseSelfSkill(2,90)&&!client.UpgradeSelfSkill(2)&&!client.BeginOffensiveSkill(2,5002,90),"offensive is not a self buff and must be learned");
    Check(client.UpgradeSkill(2),"ordinary point training");actorPermit.store(1);stage(2);
    Check(client.Skills().levels[2].level==1&&client.Skills().trainingConfirmed==1&&client.World().points[28]==3,"server confirms learned skill and point");
    Check(!client.BeginOffensiveSkill(2,5002,90)&&client.SendTarget(5002),"requires real target acknowledgement");actorPermit.store(2);stage(3);
    Check(!client.BeginOffensiveSkill(1,5002,90)&&!client.BeginOffensiveSkill(2,5002,std::numeric_limits<float>::quiet_NaN()),"wrong skill and rotation rejected");
    const auto* weapon=FindInventoryItem(client.Inventory(),{1,274});
    Check(weapon&&weapon->vnum==(twoHand?3000u:15u),"observed the expected equipped weapon from the server");
    if(twoHand){
        const auto& fleeing=client.Actors().at(5002);
        const auto& incoming=client.Actors().at(7001);
        Check(fleeing.x>469500&&client.SampleActor(fleeing).x<469500&&
              incoming.x<469500&&client.SampleActor(incoming).x>469500,"wire destinations differ from sampled hit positions");
    }
    Check(client.BeginOffensiveSkill(2,5002,90),"original circular skill queues");auto started=std::chrono::steady_clock::now();
    Check(!client.SendMove(469400,964200,90)&&!client.SendMeleeAttack(5002)&&!client.UpgradeSkill(2)&&!client.BeginOffensiveSkill(2,5002,90),"casting locks incompatible actions");actorPermit.store(3);stage(4);
    Check(client.World().points[7]==1000&&!client.OffensiveSkill().manaObserved&&!client.PulseOffensiveSkill({5002})&&client.Target().hpPercent==80,"send cannot invent mana, hits or damage");actorPermit.store(4);stage(5);
    Check(client.OffensiveSkill().manaObserved&&client.World().points[7]==944&&!client.PulseOffensiveSkill({5002}),"SP debit is separate and impact cannot be early");
    until([&]{return std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count()>=SpinImpact+.008;});
    Check(!client.PulseOffensiveSkill({9001,5001,7001,7002,99999}),"own character, NPC, outside radius, dead and unknown rejected");
    std::vector<std::uint32_t> targets{5002,5002};for(unsigned i=0;i<13;++i)targets.push_back(5002+i);
    Check(client.PulseOffensiveSkill(targets)&&client.OffensiveSkill().hitsQueued==12&&!client.PulseOffensiveSkill(targets),"twelve unique enemies, no repeats across frames");
    Check(client.Target().hpPercent==80&&!client.OffensiveSkill().damageEvents,"queued impacts are not HP acknowledgements");actorPermit.store(5);stage(6);
    Check(client.OffensiveSkill().castsSent==1&&client.OffensiveSkill().motionsSent==1&&client.OffensiveSkill().hitsSent==12&&client.OffensiveSkill().positiveDamageEvents==1&&client.OffensiveSkill().lastDamageFlags==1&&client.Target().hpPercent==20&&!client.Combat().attacksSent,"typed skill hits distinct from real damage and basic attacks");
    client.CancelOffensiveSkill();Check(!client.OffensiveSkill().active&&client.SkillCastMs()>0&&client.SkillCooldownMs(2)>13000&&!client.PulseOffensiveSkill(targets)&&!client.BeginOffensiveSkill(2,5002,90),"cancel retains recovery/cooldown and suppresses future hits");
    until([&]{return !client.SkillCastMs();});actorPermit.store(6);stage(7);
    Check(!client.SkillCooldownMs(2)&&client.BeginOffensiveSkill(2,5002,90),"original GC skill-vnum cooldown completion allows next cast");actorPermit.store(7);stage(8);
    const auto late=std::chrono::steady_clock::now()+std::chrono::milliseconds(1250);until([&]{return std::chrono::steady_clock::now()>=late;});
    Check(!client.PulseOffensiveSkill(targets)&&client.OffensiveSkill().windowClosed&&client.OffensiveSkill().hitsQueued==12,"a missed event window cannot send late hits");actorPermit.store(8);stage(9);
    Check(client.Combat().dead&&!client.OffensiveSkill().active&&!client.PulseOffensiveSkill(targets)&&client.OffensiveSkill().hitsQueued==12,"death during windup cannot hit");
    actorPermit.store(9);client.Poll();client.Cancel();Check(!client.OffensiveSkill().castsQueued&&!client.SkillCooldownMs(2)&&!client.SkillCastMs(),"session reset clears all state");server.Join();
}
void ExerciseSpiritPulse(){
    actorPermit.store(0);
    Server server([](Socket s){Protocol(s,Scenario::SpiritPulse);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"start Pulso fixture");
    Wait(client);Check(client.SelectCharacter(0),"select Pulso fixture");
    Wait(client);Check(client.EnterWorld(),"enter Pulso fixture");Wait(client);
    const auto until=[&](auto predicate){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&!predicate()&&std::chrono::steady_clock::now()<end){
            client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(predicate(),"Pulso fixture timed out");
    };
    auto stage=[&](unsigned n){
        try{until([&]{return client.PingsAnswered()>=10+n;});}
        catch(const std::exception&){throw std::runtime_error("Pulso stage "+std::to_string(n)+": "+client.Code());}
    };
    stage(1);
    const auto* rule=OffensiveSkillRule(PulseSkillId);
    Check(rule&&OffensiveMana(*rule,1)==66&&client.World().skillGroup==2,"mental doctrine and actual mana formula");
    Check(!client.UpgradeSkill(2)&&client.UpgradeSkill(PulseSkillId),"use correct doctrine");
    actorPermit.store(1);stage(2);
    Check(client.Skills().levels[PulseSkillId].level==1&&client.SendTarget(5002),"train and select Pulso target");
    actorPermit.store(2);stage(3);
    Check(client.BeginOffensiveSkill(PulseSkillId,5002,90),"cast Pulso beyond the basic melee range");
    const auto started=std::chrono::steady_clock::now();
    actorPermit.store(3);stage(4);
    Check(!client.PulseOffensiveSkill({5002})&&client.OffensiveSkill().manaObserved,"mana is received and early impact is rejected");
    until([&]{return std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count()>=rule->FirstImpact()+.008;});
    Check(!client.PulseOffensiveSkill({5010,5011,5012}),"targets behind, off-axis and too close never get hit");
    const std::vector<std::uint32_t> targets{5002,5003,5004,5005,5006,5007,5010,5011,5012};
    Check(client.PulseOffensiveSkill(targets)&&!client.PulseOffensiveSkill(targets),"Pulso hits once per target within cap");
    actorPermit.store(4);stage(5);
    Check(client.OffensiveSkill().id==PulseSkillId&&client.OffensiveSkill().hitsSent==4&&
          client.OffensiveSkill().positiveDamageEvents==1&&client.Target().hpPercent==50&&
          client.SkillCooldownMs(PulseSkillId)>12000&&!client.SkillCooldownMs(SpinSkillId),"real hit result and independent cooldown");
    actorPermit.store(5);stage(6);
    Check(!client.SkillCooldownMs(PulseSkillId),"Pulso skill vnum resets its own cooldown");
    actorPermit.store(6);client.Cancel();server.Join();
}
void ExerciseMentalStrike(){
    using namespace m2::net;
    actorPermit.store(0);
    Server server([](Socket s){Protocol(s,Scenario::MentalStrike);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"start Golpe fixture");
    Wait(client);Check(client.SelectCharacter(0),"select Golpe fixture");
    Wait(client);Check(client.EnterWorld(),"enter Golpe fixture");Wait(client);
    const auto until=[&](auto predicate){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&!predicate()&&std::chrono::steady_clock::now()<end){
            client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(predicate(),"Golpe fixture timed out");
    };
    auto stage=[&](unsigned n){until([&]{return client.PingsAnswered()>=10+n;});};
    stage(1);
    const auto* rule=OffensiveSkillRule(StrikeSkillId);
    Check(rule&&rule->maxVictims==8&&OffensiveMana(*rule,1)==67,"Golpe public cast rules");
    Check(client.UpgradeSkill(StrikeSkillId),"train Golpe in mental doctrine");
    actorPermit.store(1);stage(2);
    Check(client.Skills().levels[StrikeSkillId].level==1&&client.SendTarget(5002),"train and select Golpe target");
    actorPermit.store(2);stage(3);
    Check(client.BeginOffensiveSkill(StrikeSkillId,5002,90),"cast Golpe at its third forward area");
    const auto started=std::chrono::steady_clock::now();
    actorPermit.store(3);stage(4);
    const std::vector<std::uint32_t> targets{5002,5003,5004,5005,5005,5006,5007};
    Check(!client.PulseOffensiveSkill(targets)&&client.OffensiveSkill().manaObserved,"Golpe rejects early hits after SP debit");
    const auto waitImpact=[&](double seconds){
        until([&]{return std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count()>=seconds+.004;});
    };
    unsigned hits=0;
    for(const auto& area:rule->areas){
        waitImpact(area.impact);
        hits+=hits?1:2;
        Check(client.PulseOffensiveSkill(targets)&&client.OffensiveSkill().hitsQueued==hits,"Golpe opens each area in sequence");
    }
    Check(!client.PulseOffensiveSkill(targets),"Golpe deduplicates overlapping areas and ignores enemies behind or off-axis");
    actorPermit.store(4);stage(5);
    Check(client.OffensiveSkill().hitsSent==4&&client.OffensiveSkill().positiveDamageEvents==1&&
          client.Target().hpPercent==40&&client.SkillCooldownMs(StrikeSkillId)>12000&&
          !client.SkillCooldownMs(PulseSkillId),"Golpe observes damage and its separate cooldown");
    waitImpact(rule->LastImpactEnd());
    Check(!client.PulseOffensiveSkill(targets)&&client.OffensiveSkill().windowClosed,"Golpe closes after the third area expires");
    actorPermit.store(5);client.Cancel();server.Join();
}
void ExerciseMentalStomp(){
    actorPermit.store(0);
    Server server([](Socket s){Protocol(s,Scenario::MentalStomp);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"start Tocón fixture");
    Wait(client);Check(client.SelectCharacter(0),"select Tocón fixture");
    Wait(client);Check(client.EnterWorld(),"enter Tocón fixture");Wait(client);
    const auto until=[&](auto predicate,const char* detail){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&!predicate()&&std::chrono::steady_clock::now()<end){
            client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(predicate(),detail);
    };
    const auto stage=[&](unsigned n){
        const auto detail="Tocón stage "+std::to_string(n);
        until([&]{return client.PingsAnswered()>=10+n;},detail.c_str());
    };
    stage(1);
    const auto* rule=OffensiveSkillRule(StompSkillId);
    Check(rule&&rule->delivery==OffensiveDelivery::SelfArea&&OffensiveMana(*rule,1)==57,"Tocón cost and server damage");
    Check(!client.BeginOffensiveSkill(StompSkillId,0,90)&&client.UpgradeSkill(StompSkillId),"learn before casting");
    actorPermit.store(1);stage(2);
    Check(!FindInventoryItem(client.Inventory(),{1,274})&&
          !client.BeginOffensiveSkill(StompSkillId,5002,90)&&client.BeginOffensiveSkill(StompSkillId,0,90),
          "Tocón uses no target or weapon");
    actorPermit.store(2);stage(3);
    client.CancelOffensiveSkill();actorPermit.store(3);
    until([&]{return !client.SkillCastMs();},"Tocón cancellation recovery");
    Check(!client.OffensiveSkill().castsSent&&!client.SkillCooldownMs(StompSkillId),"cancelling wind-up spends no mana or cooldown");

    Check(client.BeginOffensiveSkill(StompSkillId,0,90),"start a second wind-up");
    const auto started=std::chrono::steady_clock::now();
    until([&]{return std::chrono::steady_clock::now()-started>=std::chrono::milliseconds(300);},"Tocón wind-up");
    Check(client.OffensiveSkill().motionsSent==2&&!client.OffensiveSkill().castsQueued&&
          !client.PulseOffensiveSkill({5002})&&client.World().points[7]==1000,"wind-up sends movement only");
    until([&]{return client.OffensiveSkill().castsSent==1;},"Tocón did not release");
    const auto seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count();
    Check(seconds+0.004>=StompImpact&&seconds<=rule->LastImpactEnd()+.02,"use released inside the footstrike window");
    stage(4);
    Check(client.World().points[7]==943&&client.OffensiveSkill().manaObserved&&
          !client.PulseOffensiveSkill({5002})&&!client.OffensiveSkill().hitsQueued&&
          client.SkillCooldownMs(StompSkillId)>24000&&!client.SkillCooldownMs(StrikeSkillId),
          "server SP, independent cooldown and no typed hits");
    actorPermit.store(4);client.Cancel();server.Join();
}
void ExerciseClassArea(unsigned id){
    actorPermit.store(0);
    const bool swirl=id==DragonSwirlSkillId;
    Server server([id,swirl](Socket s){Protocol(s,id==DragonRoarSkillId?Scenario::ShamanDragonRoar:swirl?Scenario::SuraDragonSwirl:Scenario::SuraFlameStrike);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"Class area starts");
    Wait(client);Check(client.SelectCharacter(0),"Class area selects");Wait(client);
    Check(client.EnterWorld(),"Class area enters");Wait(client);
    const auto stage=[&](unsigned n){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&client.PingsAnswered()<10+n&&std::chrono::steady_clock::now()<end){
            client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(client.GetState()==GameState::World&&client.PingsAnswered()==10+n,"Class area server stage");
    };
    stage(1);
    Check(!client.BeginOffensiveSkill(id,101,90)&&!client.OffensiveSkill().castsQueued,"Self area rejects targeted cast");
    Check(!FindInventoryItem(client.Inventory(),{1,274})&&client.BeginOffensiveSkill(id,0,90)&&
          client.OffensiveSkill().castsQueued==1,"Class area sends its untargeted cast immediately without a weapon");
    actorPermit.store(1);stage(2);
    Check(client.World().points[7]==(id==DragonRoarSkillId?142:swirl?143:133)&&client.OffensiveSkill().manaObserved&&
          !client.OffensiveSkill().shotsQueued&&!client.OffensiveSkill().hitsQueued,
          "Class area delegates damage and mana to the server");
    actorPermit.store(2);client.Cancel();server.Join();
}
void ExerciseMentalSwordShot(){
    actorPermit.store(0);
    Server server([](Socket s){Protocol(s,Scenario::MentalSwordShot);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"start Golpe de espada fixture");
    Wait(client);Check(client.SelectCharacter(0),"select Golpe de espada fixture");
    Wait(client);Check(client.EnterWorld(),"enter Golpe de espada fixture");Wait(client);
    const auto until=[&](auto predicate,const char* detail){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&!predicate()&&std::chrono::steady_clock::now()<end){
            client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(predicate(),detail);
    };
    const auto stage=[&](unsigned n){
        const auto detail="Golpe de espada stage "+std::to_string(n);
        until([&]{return client.PingsAnswered()>=10+n;},detail.c_str());
    };
    stage(1);
    const auto* rule=OffensiveSkillRule(SwordShotSkillId);
    Check(!client.Actors().at(6010).classProjectile.launched,"unpaired class aim is ignored");
    Check(!client.Actors().at(6001).swordCast.aimed,"unpaired fly targeting cannot start a sword shot");
    Check(rule&&rule->delivery==OffensiveDelivery::Projectile&&OffensiveMana(*rule,1)==46,"original projectile and mana rules");
    Check(!client.BeginOffensiveSkill(SwordShotSkillId,5002,90)&&client.UpgradeSkill(SwordShotSkillId),"learn before shooting");
    actorPermit.store(1);stage(2);
    Check(client.Skills().levels[SwordShotSkillId].level==1&&client.SendTarget(5003),"learn and select far enemy");
    actorPermit.store(2);stage(3);
    Check(!client.BeginOffensiveSkill(SwordShotSkillId,5003,90),"target beyond 1200 rejected");
    const auto retarget=std::chrono::steady_clock::now()+std::chrono::milliseconds(110);
    until([&]{return std::chrono::steady_clock::now()>=retarget;},"retarget interval");
    Check(client.SendTarget(5002),"select enemy in range");
    actorPermit.store(3);stage(4);
    Check(client.BeginOffensiveSkill(SwordShotSkillId,5002,90),"shoot at an enemy outside melee range");
    const auto started=std::chrono::steady_clock::now();
    actorPermit.store(4);stage(5);actorPermit.store(5);
    Check(client.Actors().at(6001).swordCast.active&&!client.Actors().at(6001).swordCast.aimed&&
          !client.Actors().at(6002).swordCast.active,"only the remote warrior motion opens a cast window, with a bounded aim");
    Check(client.OffensiveSkill().manaObserved&&!client.OffensiveSkill().shotsQueued&&
          !client.PulseOffensiveSkill({5002,5003}),"mana arrives during the wind-up without melee packets");
    until([&]{return client.OffensiveSkill().shotsSent==1;},"projectile release request");
    const auto time=std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count();
    Check(time+.004>=SwordShotRelease&&time<=rule->LastImpactEnd()+.03,"ship the shot on the original animation cue");
    stage(6);
    constexpr unsigned classShots[]{48,76,91,106};
    for(unsigned i=0;i<4;++i){
        const auto& shot=client.Actors().at(6010+i).classProjectile;
        const auto target=i==1?5003u:5002u;
        Check(shot.skill==classShots[i]&&shot.launched&&shot.x==469900&&shot.targetX==(i==1?470600:470400)&&
              shot.target==target&&shot.targetGeneration==client.Actors().at(target).generation,
              "class and aim select the projectile and bind its first target generation");
    }
    Check(client.Actors().at(6010).rotation==0&&client.Actors().at(6010).classProjectile.heading==90,
          "turning after launch does not overwrite the launch heading");
    Check(!client.Actors().at(6014).classProjectile.launched,"wrong class cannot present a projectile");
    for(unsigned grade=0;grade<SkillMotionGrades;++grade){
        const auto& cast=client.Actors().at(6040+grade).classProjectile;
        Check(cast.launched&&cast.skill==DispelSkillId&&cast.grade==grade&&cast.target==9001&&
              cast.targetX==469300&&cast.launchedMs-cast.startedMs==1190,
              "Dispel preserves the grade and waits for the release motion after the early PC aim packet");
    }
    Check(client.Actors().at(6020).meleeSkill.skill==AmbushSkillId&&
          client.Actors().at(6021).meleeSkill.skill==FingerStrikeSkillId&&client.Actors().at(6021).meleeSkill.grade==3&&
          client.Actors().at(6022).meleeSkill.skill==ThreeWayCut&&!client.Actors().at(6020).classProjectile.launched,
          "selected melee presentations require the right class, survive WAIT and ignore fly targets");
    constexpr unsigned warriorSkills[]{SpinSkillId,PulseSkillId,StrikeSkillId,StompSkillId};
    for(unsigned i=0;i<4;++i){
        const auto& cast=client.Actors().at(6030+i).meleeSkill;
        Check(cast.skill==warriorSkills[i]&&cast.x==470000+int(i)*10&&cast.y==964200&&cast.heading==90,
              "warrior cast preserves skill, original heading and origin across WAIT");
    }
    Check(client.Actors().at(6034).meleeSkill.skill==QuickAttackSkillId,"Ninja slot two resolves to Quick Attack");
    for(unsigned grade=0;grade<4;++grade){
        const auto& cast=client.Actors().at(6023+grade).meleeSkill;
        Check(cast.skill==DragonRoarSkillId&&cast.grade==grade,"Remote Dragon Roar uses the Shaman slot and grade");
    }
    const auto& remote=client.Actors().at(6001).swordCast;
    Check(remote.aimed&&remote.serial==1&&remote.x==469900&&remote.heading==90&&remote.target==5002&&
          remote.targetGeneration==client.Actors().at(5002).generation&&!client.Actors().count(9001),
          "the remote fly packet joins its caster and target without duplicating the local projectile");
    Check(client.Target().hpPercent==64&&client.OffensiveSkill().positiveDamageEvents==1&&
          client.OffensiveSkill().shotsSent==1&&!client.OffensiveSkill().hitsSent&&
          client.SkillCooldownMs(SwordShotSkillId)>18000&&!client.SkillCooldownMs(StompSkillId),
          "server target HP and independent cooldown");
    actorPermit.store(6);stage(7);
    const auto& basic=client.Actors().at(6022).basicSwing;
    Check(basic.step==4&&basic.heading==90&&client.Actors().at(6022).rotation==0,
          "remote combo decodes its slot and preserves heading through WAIT");
    Check(!client.Actors().at(6010).classProjectile.launched,"replacement actor cannot reuse an old projectile");
    const auto& interrupted=client.Actors().at(6012).classProjectile;
    Check(interrupted.launched&&interrupted.poseInterrupted,
          "moving after launch stops the cast pose through WAIT but preserves the projectile");
    Check(client.Actors().at(6011).classProjectile.target==5003&&
          client.Actors().at(6011).classProjectile.targetGeneration!=client.Actors().at(5003).generation,
          "a reused target VID has a different lifetime than the shot's target");
    Check(!client.Actors().at(6020).meleeSkill.skill&&!client.Actors().at(6021).meleeSkill.skill&&
          client.Actors().at(6021).stunned,"movement and stun interrupt remote melee presentation");
    Check(client.Actors().at(6030).dead&&!client.Actors().at(6030).meleeSkill.skill&&
          !client.Actors().at(6031).meleeSkill.skill&&!client.Actors().at(6032).meleeSkill.skill,
          "death, movement and a new skill replace the existing warrior presentation");
    Check(!client.Actors().at(6001).swordCast.active&&!client.Actors().at(6001).swordCast.aimed,
          "a recycled actor VID cannot reuse its old cast");
    until([&]{return !client.SkillCastMs();},"finish original cast animation");
    Check(!client.SkillCooldownMs(SwordShotSkillId)&&client.BeginOffensiveSkill(SwordShotSkillId,5002,90),"reset Golpe de espada by its skill vnum");
    actorPermit.store(7);stage(8);actorPermit.store(8);
    Check(!client.Actors().at(6022).basicSwing.step,"a movement cancels remote combo presentation");
    until([&]{return !client.SkillCastMs();},"complete interrupted shot");
    Check(client.OffensiveSkill().shotsSent==1&&!client.Target().hpKnown,"removed target suppresses the second shot");
    client.Cancel();server.Join();
}
void ExerciseClassAttack(const ClassAttackCase& attack){
    const bool duel=attack.duel;
    actorPermit.store(0);
    Server server([&attack](Socket s){Protocol(s,attack.scenario);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"class attack login");
    Wait(client);Check(client.SelectCharacter(0),"class attack selects");Wait(client);
    Check(client.EnterWorld(),"class attack enters");Wait(client);
    const auto stage=[&](unsigned n){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&client.PingsAnswered()<10+n&&std::chrono::steady_clock::now()<end){
            client.Poll();
            if(attack.id==AmbushSkillId&&!attack.interrupt&&n==6&&client.OffensiveSkill().manaObserved)
                client.PulseOffensiveSkill({5002});
            if(attack.id==FingerStrikeSkillId&&!attack.interrupt&&n==6&&client.OffensiveSkill().manaObserved){
                Check(!client.PulseOffensiveSkill({}),"No Finger Strike packet without contact");
                if(duel){
                    client.PulseOffensiveSkill({5007,5003,5002,5002,5004,5005,5006});
                }else if(!client.OffensiveSkill().hitsQueued){
                    client.PulseOffensiveSkill({5007,5003,5003});
                    if(client.OffensiveSkill().hitsQueued)
                        Check(!client.OffensiveSkill().windowClosed&&client.OffensiveSkill().hitsQueued==1,
                              "First secondary contact leaves the window open");
                }else client.PulseOffensiveSkill({5003,5002,5004,5005,5006});
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if(client.GetState()!=GameState::World||client.PingsAnswered()!=10+n)
            throw std::runtime_error("class attack "+std::to_string(attack.id)+" stage "+std::to_string(n));
    };
    stage(1);
    Check(!client.UpgradeSkill(SpinSkillId)&&!client.BeginOffensiveSkill(attack.id,5002,90)&&
          client.UpgradeSkill(attack.id)&&client.SendTarget(5002),"class skill training and enemy selection");
    actorPermit.store(1);stage(2);
    Check(client.Skills().trainingConfirmed==1&&client.Target().hpKnown!=duel&&
          !client.BeginOffensiveSkill(attack.id,5002,90),"out-of-range confirmed enemy rejected");
    actorPermit.store(2);stage(3);
    if(duel)Check(!client.Actors().at(5002).pvpFightWithLocal&&
                  !client.BeginOffensiveSkill(attack.id,5002,90),"Target acknowledgement and range do not authorize a PvP cast");
    if(attack.arrows)Check(!client.BeginOffensiveSkill(attack.id,5002,90),"fire arrow requires equipped ammunition");
    actorPermit.store(3);stage(4);
    Check(!client.BeginOffensiveSkill(SpinSkillId,5002,90)&&client.BeginOffensiveSkill(attack.id,5002,90)&&
          !client.BeginOffensiveSkill(attack.id,5002,90),"rejects trained wrong-class skill and duplicate");
    actorPermit.store(4);stage(5);
    Check(client.OffensiveSkill().castsSent==1&&!client.OffensiveSkill().manaObserved&&
          !client.OffensiveSkill().shotsQueued&&!client.OffensiveSkill().hitsQueued&&client.Target().hpPercent==(duel?0:80),
          "cast waits for authoritative mana before release");
    actorPermit.store(5);stage(6);
    if(attack.interrupt){
        Check(!client.OffensiveSkill().active&&client.OffensiveSkill().cancellations&&
              !client.Actors().at(5002).pvpFightWithLocal,"Duel closure cancels the windup");
        const auto end=std::chrono::steady_clock::now()+std::chrono::milliseconds(2100);
        while(client.Connected()&&std::chrono::steady_clock::now()<end){
            client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(!client.OffensiveSkill().shotsQueued&&!client.OffensiveSkill().hitsQueued&&
              client.SkillCooldownMs(attack.id),"Closed duel cannot release the queued spell or clear its cooldown");
        actorPermit.store(6);client.Cancel();server.Join();return;
    }
    if(attack.id==FingerStrikeSkillId)
        Check(client.SkillCastMs()>0&&client.OffensiveSkill().active,
              "Finger Strike keeps the original recovery after impact");
    const auto& cast=client.OffensiveSkill();
    const auto expectedHits=attack.id==FingerStrikeSkillId?4u:unsigned(!attack.projectile);
    Check(cast.hitsSent==expectedHits&&cast.shotsSent==unsigned(attack.projectile)&&
          cast.positiveDamageEvents==std::max(1u,expectedHits)&&client.Target().hpPercent==(duel?0:55)&&client.SkillCooldownMs(attack.id),
          "Expected release count and confirmed damage with cooldown");
    if(attack.id==FingerStrikeSkillId)
        Check(cast.windowClosed&&cast.latestVictims==4&&!client.PulseOffensiveSkill({5006}),
              "The fifth contacted enemy cannot consume another impact");
    if(attack.projectile)
        Check(cast.shotAimX==469300+int(attack.range)-55&&cast.shotAimY==964200&&cast.shotTarget==5002&&
              cast.shotTargetGeneration==client.Actors().at(5002).generation,
              "presentation uses the target lifetime and latest aim sent in the shot");
    else Check(!cast.shotAimX&&!cast.shotAimY,"a melee hit does not carry projectile aim");
    if(attack.arrows)Check(!FindInventoryItem(client.Inventory(),{1,279}),"server consumes the arrow");
    if(attack.id==DispelSkillId){
        const auto& opponent=client.Actors().at(5002);
        Check(!opponent.pvpFightWithLocal&&!ActorHasAffect(opponent,17)&&
              ActorHasAffect(opponent,DispelAffectFlag)&&opponent.dispelStartedMs,
              "Server ends the fight and replaces the opponent's buff with the Dispel affect");
        Check(!duel||(client.SkillActiveMs(DispelSkillId)>11000&&client.Skills().dispelStartedMs),
              "The afflicted client starts Dispel only from its own authoritative affect packet");
        actorPermit.store(6);stage(7);
        Check(!ActorHasAffect(client.Actors().at(5002),DispelAffectFlag)&&!client.Actors().at(5002).dispelStartedMs&&
              !client.SkillActiveMs(DispelSkillId)&&!client.Skills().dispelStartedMs,
              "Server removal ends the local and remote Dispel effects");
    }
    actorPermit.store(attack.id==DispelSkillId?7:6);client.Cancel();server.Join();
}
bool ReleaseDuelBow(GameClient& client){
    if(!client.BeginBowAttack(5002,2000,90))return false;
    const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(2);
    while(client.Connected()&&std::chrono::steady_clock::now()<end){
        client.Poll();
        if(client.SendBowAttack(5002,2000))return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return false;
}
void ExerciseDuel(Scenario scenario){
    const bool bow=scenario==Scenario::DuelBow;
    actorPermit.store(0);
    Server server([scenario](Socket s){Protocol(s,scenario);});
    GameClient client;
    Check(!client.PendingDuel()&&!client.RequestDuel(5002),"Duels require a world session");
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"Duel login");
    Wait(client);Check(client.SelectCharacter(0),"Duel selects");Wait(client);
    Check(client.EnterWorld(),"Duel enters");Wait(client);
    const auto stage=[&](unsigned n){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&client.PingsAnswered()<10+n&&std::chrono::steady_clock::now()<end){
            client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(client.GetState()==GameState::World&&client.PingsAnswered()==10+n,"Duel server stage");
    };
    stage(1);
    Check(!client.RequestDuel(9001)&&!client.RequestDuel(5002)&&client.SendTarget(5002),"Duel requires another selected player");
    actorPermit.store(1);stage(2);
    Check(!client.SendMeleeAttack(5002)&&!client.BeginBowAttack(5002,2000,90)&&!client.SendBowAttack(5002,2000),"Acknowledged player cannot be hit before agreement");
    Check(client.RequestDuel(5002)&&!client.RequestDuel(5002),"Duel queues the original command once");
    actorPermit.store(2);stage(3);
    Check(!client.PendingDuel()&&client.Actors().at(5002).duel==DuelState::Requested&&!client.RequestDuel(5002)&&
          !client.Actors().at(5002).pvpFightWithLocal,"Outgoing challenge awaits server agreement");
    actorPermit.store(3);stage(4);
    Check(client.PendingDuel()==&client.Actors().at(5002)&&client.PendingDuel()->duel==DuelState::Challenge,
          "Incoming challenge preserves the PC direction");
    std::this_thread::sleep_for(std::chrono::milliseconds(1250));
    Check(client.RequestDuel(5002),"Accept duel sends the same original command");
    actorPermit.store(4);stage(5);
    Check(client.Actors().at(5002).duel==DuelState::Fighting&&client.Actors().at(5002).pvpFightWithLocal&&
          !client.PendingDuel()&&!client.RequestDuel(5002),"Only the server opens the fight");
    Check(!client.Target().hpKnown&&(bow?ReleaseDuelBow(client):client.SendMeleeAttack(5002)),
          "Duel basic attack works while PC keeps the opponent's HP private");
    actorPermit.store(5);stage(6);
    Check(client.PendingDuel()==&client.Actors().at(5002)&&client.Actors().at(5002).duel==DuelState::Revenge&&!client.Actors().at(5002).pvpFightWithLocal,
          "Revenge requires renewed agreement");
    Check(!client.SendMeleeAttack(5002)&&!client.BeginBowAttack(5002,2000,90)&&!client.SendBowAttack(5002,2000)&&client.Combat().targetDamagePackets==1,
          "Damage comes from the server and revenge closes the attack permission");
    std::this_thread::sleep_for(std::chrono::milliseconds(1250));
    Check(client.RequestDuel(5002),"Revenge uses the original command");
    actorPermit.store(6);stage(7);
    Check(client.Actors().at(5002).pvpFightWithLocal,"Server confirms the renewed duel");
    if(bow)Check(ReleaseDuelBow(client),"Renewed duel permits a basic bow attack");
    else{
        Check(client.BeginMeleeCombo(0,0,90),"Duel allows the original free sword combo");
        const auto start=std::chrono::steady_clock::now();
        while(client.Combat().attacksQueued<2&&std::chrono::steady_clock::now()-start<std::chrono::seconds(2)){
            client.Poll();client.ResolveFreeMeleeImpact(5002);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(client.Combat().attacksQueued==2,"Free sword contact reaches the consenting opponent");
    }
    actorPermit.store(7);stage(8);
    Check(client.Actors().at(5002).duel==DuelState::None&&!client.Actors().at(5002).pvpFightWithLocal,
          "Server closes the duel");
    Check(!client.SendMeleeAttack(5002)&&!client.BeginBowAttack(5002,2000,90)&&!client.SendBowAttack(5002,2000),"Closed duel rejects additional hits");
    actorPermit.store(8);client.Cancel();server.Join();
}
void ExerciseDuelVisibility(){
    GameClient client;
    // Reuse the client so a fight cached for VID 5003 in the first world must
    // not make that same VID hostile after logging into the second world.
    for(unsigned session=0;session<2;++session){
        actorPermit.store(0);
        Server server([](Socket s){Protocol(s,Scenario::DuelVisibility);});
        Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"Visibility duel login");
        Wait(client);Check(client.SelectCharacter(0),"Visibility duel selects");Wait(client);
        Check(client.EnterWorld(),"Visibility duel enters");Wait(client);
        unsigned stage=0;
        const auto next=[&](){
            actorPermit.store(stage++);
            const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
            while(client.Connected()&&client.PingsAnswered()<10+stage&&std::chrono::steady_clock::now()<end){
                client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            if(client.GetState()!=GameState::World||client.PingsAnswered()!=10+stage)
                throw std::runtime_error("Visibility duel stage "+std::to_string(stage));
        };
        const auto state=[&](DuelState expected){
            const auto& actor=client.Actors().at(5002);
            Check(actor.duel==expected&&actor.pvpFightWithLocal==(expected==DuelState::Fighting),
                  "Server duel state survives appearance and replacement");
        };
        std::chrono::steady_clock::time_point nextTarget{},nextMelee{};
        for(unsigned i=0;i<DuelVisibilityCases.size();++i){
            const auto& entry=DuelVisibilityCases[i];
            next();
            Check(!client.Actors().count(5002)&&!client.SendMeleeAttack(5002),"Absent rivals cannot receive a hit");
            Check(client.Actors().at(5003).duel==DuelState::None&&!client.Actors().at(5003).pvpFightWithLocal,
                  "Unrelated players and a new world do not inherit duel permission");
            Check(!client.PendingDuel(),"Absent rivals cannot be selected from the notification");
            next();state(entry.state);
            const bool notified=entry.state==DuelState::Challenge||entry.state==DuelState::Revenge;
            Check(client.PendingDuel()==(notified?&client.Actors().at(5002):nullptr),"Only incoming actions show a shortcut after reappearance");
            Check(!client.SendMeleeAttack(5002),"Reappearing rivals still require target acknowledgement");
            // The loopback server can run seven stages faster than the 100 ms
            // target throttle. Wait for it without retrying a rejected request.
            if(i)std::this_thread::sleep_until(nextTarget);
            Check(client.SendTarget(5002),"Request fresh target after visibility change");
            nextTarget=std::chrono::steady_clock::now()+std::chrono::milliseconds(110);
            next();state(entry.state);
            const bool fighting=entry.state==DuelState::Fighting;
            const auto& rival=client.Actors().at(5002);
            const auto generation=rival.generation;
            Check(!client.Target().hpKnown&&IsAttackableMeleeTarget(rival,client.Target())==fighting,
                  "Retained duel gates basic attacks without exposing player HP");
            for(const auto& rule:OffensiveRules)
                Check(IsAttackableOffensiveTarget(rule.id,rival,client.Target())==fighting,
                      "All migrated offensive skills use the retained server duel state");
            if(i==2){
                Check(client.SendMeleeAttack(5002),"Original melee resumes against the acknowledged reappearing rival");
                nextMelee=std::chrono::steady_clock::now()+std::chrono::milliseconds(
                    m2::input::BasicMeleeAttackIntervalMs(client.World().points[17]));
            }
            else if(!fighting)Check(!client.SendMeleeAttack(5002),"Challenge, revenge and NONE keep attacks closed");
            next();state(entry.state);
            Check(client.Actors().at(5002).generation!=generation&&!client.Target().vid&&!client.SendMeleeAttack(5002),
                  "Legacy replacement retains the duel but invalidates the old target generation");
            next();Check(!client.Actors().count(5002),"Server removes the visible rival");
            next();state(entry.state);
            Check(!client.SendMeleeAttack(5002),"Despawned and respawned rivals require a fresh target");
            next();state(DuelState::None);
            Check(!client.SendMeleeAttack(5002),"NONE received while absent cancels the duel before reappearance");
        }
        next();
        const auto warState=[&](bool war,bool duel){
            const auto& actor=client.Actors().at(5002);
            Check(actor.guildWarWithLocal==war&&actor.pvpFightWithLocal==(war||duel),"Guild and duel permissions");
            Check(IsAttackableMeleeTarget(actor,client.Target())==(war||duel),"Guild melee permission");
            for(const auto& rule:OffensiveRules)
                Check(IsAttackableOffensiveTarget(rule.id,actor,client.Target())==(war||duel),"Guild skill permission");
        };
        std::this_thread::sleep_until(nextTarget);
        Check(client.SendTarget(5002),"Target guild rival");next();warState(false,false);
        next();warState(true,false);
        // Fast loopback can finish the visibility sequence during the previous melee cooldown.
        Check(!client.RequestDuel(5002),"Guild war must not initiate a second duel");
        std::this_thread::sleep_until(nextMelee);
        Check(client.SendMeleeAttack(5002),"Attack without initiating a second duel");
        next();warState(false,false);
        next();warState(true,false);
        next();warState(true,false);
        next();warState(false,false);
        next();warState(false,true);
        next();warState(false,false);
        const auto raider=[&](bool hostile){
            const auto& actor=client.Actors().at(5002);
            Check(actor.duel==DuelState::None&&!actor.guildWarWithLocal&&actor.pvpFightWithLocal==hostile&&
                  IsBasicAttackEnemy(actor)==hostile,"Killers and other empires are hostile as in the PC client");
        };
        next();raider(true);
        next();raider(false);
        next();raider(true);
        Check(IsAttackableMeleeTarget(client.Actors().at(5002),client.Target()),"The selected raider can be attacked");
        std::this_thread::sleep_for(std::chrono::milliseconds(m2::input::BasicMeleeAttackIntervalMs(client.World().points[17])));
        Check(client.SendMeleeAttack(5002),"Strike the raider");
        next();Check(!client.Actors().count(5003),"Fight key can outlive a visible player");
        actorPermit.store(stage);client.Cancel();server.Join();
        Check(client.Actors().empty()&&!client.SendMeleeAttack(5002),"Leaving the world removes duel actors and attack permissions");
    }
}
void ExerciseHostility(){
    GameWorld world;world.vid=9001;world.empire=2;GameActor actor;actor.vid=5002;actor.type=6;actor.empire=2;
    Check(!IsHostilePlayer(world,actor),"Same empire is not hostile");
    actor.stateFlags=1u<<3;Check(IsHostilePlayer(world,actor)&&!IsHostilePlayer(world,actor,true),"Killers are hostile unless they share the party");
    actor.stateFlags=0;actor.empire=0;Check(!IsHostilePlayer(world,actor),"Unknown empire is not hostile yet");
    actor.empire=3;Check(IsHostilePlayer(world,actor)&&IsHostilePlayer(world,actor,true),"Another empire is hostile");
    actor.type=1;Check(!IsHostilePlayer(world,actor),"NPCs are not hostile players");
    actor.type=6;actor.vid=9001;Check(!IsHostilePlayer(world,actor),"The own character is never hostile");
}
void ExerciseArena(){
    GameClient client;
    for(const auto scenario:{Scenario::Arena,Scenario::ArenaSura,Scenario::ArenaBow}){
        actorPermit.store(0);
        Server server([scenario](Socket s){Protocol(s,scenario);});
        Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"Arena login");
        Wait(client);Check(client.SelectCharacter(0),"Arena selects");Wait(client);
        Check(client.EnterWorld(),"Arena enters");Wait(client);
        unsigned stage=0;
        const auto next=[&](){
            actorPermit.store(stage++);
            const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
            while(client.Connected()&&client.PingsAnswered()<10+stage&&std::chrono::steady_clock::now()<end){
                client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            if(client.GetState()!=GameState::World||client.PingsAnswered()!=10+stage)
                throw std::runtime_error("Arena stage "+std::to_string(stage));
        };
        const auto hostile=[&](std::uint32_t vid){return client.Actors().at(vid).pvpFightWithLocal;};
        const auto cannotHit=[&](){return !client.SendMeleeAttack(5002)&&!client.BeginBowAttack(5002,2000,90)&&!client.SendBowAttack(5002,2000);};
        next();
        Check(client.World().arenaMode==ArenaMode::None&&!client.World().arenaUpdates&&!hostile(5002)&&hostile(5003),
              "A new world clears arena mode and rival keys while allowing ordinary PVP");
        Check(client.SendTarget(5002),"Select assigned arena rival");next();
        Check(client.Target().vid==5002&&!client.Target().hpKnown&&cannotHit(),"Arena target acknowledgement exposes no HP or permission");
        next();
        Check(client.World().arenaMode==ArenaMode::CannotAttack&&client.World().arenaUpdates==1&&
              client.Target().vid==5002&&!hostile(5002)&&!hostile(5003)&&cannotHit()&&!client.RequestDuel(5002),
              "Empty DUEL_START freezes player attacks and closes UI without clearing the selected target");
        next();
        Check(client.Actors().at(5002).duel==DuelState::Fighting&&!hostile(5002)&&cannotHit(),
              "Ordinary PVP cannot bypass an arena pause");
        next();
        Check(client.World().arenaMode==ArenaMode::Fighting&&client.World().arenaUpdates==2&&hostile(5002)&&!hostile(5003),
              "DUEL_START permits only the assigned arena opponent, overriding unrelated PVP");
        Check(scenario==Scenario::ArenaBow?ReleaseDuelBow(client):client.SendMeleeAttack(5002),
              "Original arena basic attack reaches the selected rival");
        next();
        Check(client.Actors().at(5002).duel==DuelState::None&&hostile(5002),"Arena keys remain independent of normal PVP closure");
        next();Check(!client.Actors().count(5002)&&cannotHit(),"Arena cannot hit an absent player");
        next();Check(hostile(5002)&&!client.Target().vid&&cannotHit(),"Reappearing arena rival keeps its key and requires a fresh target");
        next();Check(hostile(5002)&&hostile(5004)&&!hostile(5003),"Additional arena packets append keys and handle duplicate and unseen VIDs");
        next();Check(client.World().arenaMode==ArenaMode::CannotAttack&&!hostile(5002)&&!hostile(5004),"Empty list freezes all arena rivals");
        next();Check(hostile(5002)&&hostile(5003)&&hostile(5004),"Starting another round preserves PC arena keys until leaving the world");
        actorPermit.store(stage);client.Cancel();server.Join();
    }
    for(const auto scenario:{Scenario::ArenaBadLength,Scenario::ArenaTruncated}){
        Server server([scenario](Socket s){Protocol(s,scenario);});
        Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"Invalid arena login");
        Wait(client);Check(client.SelectCharacter(0),"Invalid arena selects");Wait(client);
        Check(client.EnterWorld(),"Invalid arena enters");Wait(client);
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        Check(client.GetState()==GameState::Failed&&client.Code()==(scenario==Scenario::ArenaBadLength?"PROTOCOL_ERROR":"DISCONNECTED")&&
              client.World().arenaMode==ArenaMode::None&&client.Actors().empty(),"Malformed or truncated arena lists fail without retaining combat state");
        server.Join();
    }
}
void ExerciseArenaHealthBoard(){
    actorPermit.store(0);
    Server server([](Socket s){Protocol(s,Scenario::ArenaHealthBoard);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"Arena HP board login");
    Wait(client);Check(client.SelectCharacter(0),"Arena HP board selects");Wait(client);
    Check(client.EnterWorld(),"Arena HP board enters");Wait(client);
    const auto stage=[&](unsigned n){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&client.PingsAnswered()<10+n&&std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        Check(client.GetState()==GameState::World&&client.PingsAnswered()==10+n,"Arena HP board stage");
    };
    stage(1);Check(client.SendTarget(5002),"Select a target with visible HP");
    actorPermit.store(1);stage(2);
    Check(client.Target().vid==5002&&client.Target().hpKnown&&client.World().arenaUpdates==1&&client.Target().hpArenaUpdate==0,
          "A later arena closure wins over an earlier HP packet even in the same poll");
    actorPermit.store(2);stage(3);
    Check(client.Target().hpPercent==70&&client.Target().hpArenaUpdate==client.World().arenaUpdates,
          "A later HP update reopens the PC target board");
    actorPermit.store(3);stage(4);
    Check(client.World().arenaUpdates==2&&client.Target().hpPercent==60&&client.Target().hpArenaUpdate==2,
          "HP after a new arena round keeps the received event order");
    actorPermit.store(4);stage(5);
    Check(client.World().arenaUpdates==3&&client.Target().hpArenaUpdate==2&&client.Target().hpPercent==50,
          "Another arena closure hides the board while retaining the combat target and HP");
    actorPermit.store(5);client.Cancel();server.Join();
}
void ExerciseDuelArea(const DuelAreaCase& entry){
    actorPermit.store(0);
    Server server([&entry](Socket s){Protocol(s,entry.scenario);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"Area duel login");
    Wait(client);Check(client.SelectCharacter(0),"Area duel selects");Wait(client);
    Check(client.EnterWorld(),"Area duel enters");Wait(client);
    const auto stage=[&](unsigned n){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&client.PingsAnswered()<10+n&&std::chrono::steady_clock::now()<end){
            client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if(client.GetState()!=GameState::World||client.PingsAnswered()!=10+n)
            throw std::runtime_error("Area duel "+std::to_string(entry.skill)+" stage "+std::to_string(n));
    };
    stage(1);
    Check(client.SendTarget(5002),"Select area duel rival");
    actorPermit.store(1);stage(2);
    const auto& rule=*OffensiveSkillRule(entry.skill);
    const bool self=rule.delivery==OffensiveDelivery::SelfArea;
    Check(!client.Target().hpKnown&&client.BeginOffensiveSkill(entry.skill,self?0:5002,90),
          "Area duel uses the original target policy while keeping player HP private");
    actorPermit.store(2);stage(3);
    if(entry.interrupt){
        Check(!client.OffensiveSkill().active&&client.OffensiveSkill().cancellations,"Closed duel cancels area impacts");
        const auto end=std::chrono::steady_clock::now()+std::chrono::milliseconds(2100);
        while(client.Connected()&&std::chrono::steady_clock::now()<end){
            client.Poll();Check(!client.PulseOffensiveSkill({5002,5003}),"Closed duel blocks subsequent area contact");
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(!client.OffensiveSkill().hitsQueued&&client.SkillCooldownMs(entry.skill),"Area cancellation retains cooldown");
        actorPermit.store(3);client.Cancel();server.Join();return;
    }
    Check(client.OffensiveSkill().manaObserved&&!client.OffensiveSkill().hitsQueued,"Area waits for authoritative mana and contact");
    actorPermit.store(3);
    if(!self){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(3);
        while(client.Connected()&&!client.OffensiveSkill().hitsSent&&std::chrono::steady_clock::now()<end){
            client.Poll();client.PulseOffensiveSkill({5003,5002,5002});
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }else Check(!client.PulseOffensiveSkill({5002,5003}),"Server-resolved areas send no client hits");
    stage(4);
    Check(client.OffensiveSkill().hitsQueued==unsigned(!self)&&client.OffensiveSkill().positiveDamageEvents==1&&
          !client.Target().hpKnown,"Server damage reaches the rival once while neutral players are excluded");
    actorPermit.store(4);stage(5);
    Check(!client.Actors().at(5002).pvpFightWithLocal&&!client.PulseOffensiveSkill({5002,5003}),
          "Duel closure removes the rival from area contacts");
    actorPermit.store(5);client.Cancel();server.Join();
}
void ExerciseSkillRange(unsigned id,Scenario scenario,bool cancel=false){
    const auto* self=SelfSkill(id);const auto* rule=OffensiveSkillRule(id);
    const bool ally=self!=nullptr,huge=scenario==Scenario::SkillRangeHuge,lost=scenario==Scenario::SkillRangeLost;
    actorPermit.store(0);
    Server server([=](Socket s){Protocol(s,scenario,false,0,nullptr,id);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"Skill range login");
    Wait(client);Check(client.SelectCharacter(0),"Skill range selects");Wait(client);
    Check(client.EnterWorld(),"Skill range enters");Wait(client);
    const auto stage=[&](unsigned n){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&client.PingsAnswered()<10+n&&std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        if(client.GetState()!=GameState::World||client.PingsAnswered()!=10+n)
            throw std::runtime_error("Skill range "+std::to_string(id)+" stage "+std::to_string(n));
    };
    const auto cast=[&](){return ally?client.UseSupportSkill(id,5002,90):
        client.BeginOffensiveSkill(id,5002,90,{9001,5002,5102,5100,5101,5101,99999});};
    stage(1);Check(client.SendTarget(5002),"Skill range selects live recipient");
    actorPermit.store(1);stage(2);
    if(id==DragonShotSkillId)Check(std::isinf(OffensiveTargetRange(client.World(),*rule,101)),"Zero PC range skips approach");
    else if(!huge&&id!=RollingDaggerSkillId&&cast())throw std::runtime_error("Base range accepted distant target for skill "+std::to_string(id));
    actorPermit.store(2);stage(3);
    Check(client.World().points[34]==2&&(!ally||client.CanSupportTarget(id,5002)),"Received range bonus extends skill and support targeting");
    actorPermit.store(3);stage(4);
    if(id!=RollingDaggerSkillId)Check(!cast()&&!client.SkillCooldownMs(id),"PC excludes the exact range boundary without starting a cooldown");
    actorPermit.store(4);stage(5);
    if(id==LightningClawSkillId){
        Check(!client.BeginOffensiveSkill(id,0,90),"Claw needs a target");
        for(unsigned i=0;i<8;++i){
            const auto& shot=client.Actors().at(5400+i).classProjectile;
            Check(shot.skill==id&&shot.grade==i%4&&shot.launched&&shot.target==5002&&
                  shot.launchedMs-shot.startedMs==1088&&shot.targetGeneration==client.Actors().at(5002).generation,
                  "Claw wind-up preserves target generation and both aim orders");
        }
    }
    if(id==LightningCallSkillId){
        Check(!client.BeginOffensiveSkill(id,0,90),"Lightning Call requires a target");
        for(unsigned i=0;i<8;++i){
            const auto& remote=client.Actors().at(5400+i);
            const auto& motion=remote.meleeSkill;
            Check(motion.skill==id&&motion.grade==i%4&&motion.aim.valid&&motion.aim.target==5002&&
                  motion.aim.targetGeneration==client.Actors().at(5002).generation&&!remote.classProjectile.launched,
                  "Remote Lightning Call captures both packet orders");
        }
    }
    if(id==PoisonArrowSkillId){
        for(unsigned i=0;i<8;++i){
            const auto& remote=client.Actors().at(5300+i).classProjectile;
            const auto delay=unsigned(std::lround(1000.*PoisonArrowRelease(i<4?1:5,i%4)));
            if(lost)Check(!remote.launched,"Interrupted early aim must not launch a remote arrow");
            else Check(remote.launched&&remote.skill==id&&remote.grade==i%4&&remote.target==5002&&
                       remote.targetGeneration==client.Actors().at(5002).generation&&
                       remote.launchedMs-remote.startedMs==delay,"Remote arrow waits for the PC motion cue");
        }
    }
    if(id==ArrowShowerSkillId&&!huge){
        for(unsigned vid:{5200u,5201u}){
            const auto& motion=client.Actors().at(vid).meleeSkill;
            Check(motion.skill==id&&motion.aim.target==5002&&motion.fan.size()==2&&
                  motion.fan[0].target==5101&&motion.fan[0].targetGeneration==client.Actors().at(5101).generation&&
                  motion.fan[1].target==0,"Remote fan accepts both packet orders and drops duplicate targets");
        }
    }
    Check(cast()&&!cast(),"A target just inside original range plus the server bonus permits one cast");
    actorPermit.store(5);stage(6);
    if(ally)Check(client.Skills().targetVid==5002&&client.Skills().confirmed==1&&!client.Skills().pending&&
                  !client.SkillEffect(id)&&!client.SkillActiveMs(id),"Extended support targets the ally and waits for received effects");
    else Check(client.OffensiveSkill().manaObserved,"Extended offensive cast uses actual server mana");
    if(cancel){
        Check(lost&&rule&&(rule->arrows||id==LightningClawSkillId||id==DragonShotSkillId)&&client.OffensiveSkill().shotsQueued==0,"Cancel before release");
        client.CancelOffensiveSkill();
    }
    actorPermit.store(6);
    if(id==DragonShotSkillId&&!cancel){
        auto advance=[&](double time){
            while(client.Connected()&&client.OffensiveElapsed()<time){
                client.Poll();
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        };
        Check(!client.PulseOffensiveSkill({5002},0),"No premature dragon contact");
        advance(1.21);
        Check(client.OffensiveSkill().shotsSent==1&&!client.PulseOffensiveSkill({5007},1),"Shot precedes second contact");
        Check(client.PulseOffensiveSkill({9001,5002,5002,5003,5004,5005,5006,5007},0)&&
              client.OffensiveSkill().hitsQueued==5&&!client.PulseOffensiveSkill({5007},0),"First wave limited to five");
        advance(1.455);
        Check(client.PulseOffensiveSkill({5002,5007,5008,5009,5010,5011,5012},1)&&
              client.OffensiveSkill().hitsQueued==10&&!client.PulseOffensiveSkill({5012},1),"Second wave excludes earlier victims");
    }
    stage(7);
    if(rule&&rule->delivery==OffensiveDelivery::Projectile)
        Check(client.OffensiveSkill().shotsSent==(lost?0u:id==RepeatedShotSkillId?2u:1u)&&client.OffensiveSkill().positiveDamageEvents==unsigned(!lost),
              "Projectile release rechecks the current range bonus and damage comes only from the server");
    if(id==LightningClawSkillId){
        const auto& jumps=client.LightningJumps();
        Check(client.FlameSpiritFlights().empty()&&jumps.size()==(lost?0u:2u),"Only valid server lightning events");
        if(!lost)Check(jumps[0].source==5002&&jumps[0].target==5400&&jumps[1].source==5400&&
            jumps[0].targetGeneration==client.Actors().at(5400).generation&&jumps[1].target==9001&&
            jumps[1].sequence>jumps[0].sequence&&!client.OffensiveSkill().hitsQueued,"Ordered server jumps, no manual hits");
    }
    if(id==LightningCallSkillId){
        const auto& castState=client.OffensiveSkill();
        Check(castState.castsSent==1&&castState.windowClosed&&!castState.shotsQueued&&!castState.hitsQueued&&
              castState.positiveDamageEvents==1&&!client.PulseOffensiveSkill({5002}),"Server resolves the targeted area once");
    }
    if(id==ArrowShowerSkillId&&!lost){
        const auto& shot=client.OffensiveSkill();
        Check(shot.latestVictims==(huge?1u:2u)&&shot.fan.size()==1&&shot.fan.front().target==(huge?0u:5101u),
              "Empty arrow slots do not count as hits");
    }
    if(id==FingerStrikeSkillId||id==AmbushSkillId)
        Check(!client.OffensiveSkill().hitsQueued,"An extended selection range does not enlarge melee impact spheres");
    Check(client.SkillCooldownMs(id)>0,"Losing range or missing contact preserves the skill cooldown");
    actorPermit.store(7);stage(8);
    Check(client.World().points[34]==0&&(!ally||!client.CanSupportTarget(id,5002)),"Removing the server bonus restores the normal support range");
    actorPermit.store(8);client.Cancel();server.Join();
}
void ExerciseAmbushContact(unsigned grade,Scenario scenario){
    const bool duel=scenario==Scenario::AmbushContactDuel,expired=scenario==Scenario::AmbushContactExpired;
    actorPermit.store(0);
    Server server([=](Socket s){Protocol(s,scenario,false,0,nullptr,grade);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"Ambush contact login");
    Wait(client);Check(client.SelectCharacter(0),"Ambush contact selects");Wait(client);
    Check(client.EnterWorld(),"Ambush contact enters");Wait(client);
    const auto stage=[&](unsigned n){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&client.PingsAnswered()<10+n&&std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        Check(client.GetState()==GameState::World&&client.PingsAnswered()==10+n,"Ambush contact stage");
    };
    stage(1);Check(client.SendTarget(5002),"Select Ambush primary");actorPermit.store(1);stage(2);
    Check(client.BeginOffensiveSkill(AmbushSkillId,5002,90),"Begin original Ambush motion");
    const auto started=std::chrono::steady_clock::now();actorPermit.store(2);stage(3);
    Check(client.OffensiveSkill().manaObserved&&!client.PulseOffensiveSkill({5002}),"Contact cannot precede PC's Ambush event");
    const auto waitUntil=[&](double seconds){
        while(std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count()<seconds){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    };
    waitUntil(expired?AmbushImpact+AmbushHitWindow+.04:AmbushImpact+.01);
    Check(!client.OffensiveSkill().hitsQueued,"SP and elapsed time alone cannot invent an Ambush hit");
    const std::vector<std::uint32_t> contacts{5011,5010,5002,5002,5003,5004,5005,5006,5007,5008,5009};
    if(expired){
        Check(!client.PulseOffensiveSkill(contacts)&&client.OffensiveSkill().windowClosed&&client.SkillCooldownMs(AmbushSkillId),
              "Missing the original contact window sends no late hit and preserves cooldown");
    }else{
        Check(!client.PulseOffensiveSkill({})&&client.PulseOffensiveSkill(contacts),"Only explicit collision contacts can send Ambush impacts");
        Check(client.OffensiveSkill().hitsQueued==(duel?1u:AmbushMaxVictims)&&!client.PulseOffensiveSkill(contacts),
              "Ambush deduplicates contacts, rejects dead and neutral actors, caps six PvE victims and snipes only its selected player");
    }
    actorPermit.store(3);stage(4);
    Check(client.OffensiveSkill().positiveDamageEvents==unsigned(!expired)&&client.SkillCastMs()>0,
          "Ambush damage is received from the server and the original animation recovery remains");
    waitUntil(1.36);Check(!client.SkillCastMs()&&client.SkillCooldownMs(AmbushSkillId),"Recovery ends after the original 1.333333-second clip while cooldown remains");
    actorPermit.store(4);client.Cancel();server.Join();
}
void OffensiveMotionContracts(){
    Check(OffensiveApproachDistance(170)==155&&OffensiveApproachDistance(70)==55&&
          OffensiveApproachDistance(370)==175&&OffensiveApproachDistance(1800)==175,
          "Automatic skill routes stop inside the current range, including melee skills and range penalties");
    const auto* ambushContact=OffensiveSkillRule(AmbushSkillId);
    Check(ambushContact->recoveryMs==1334&&ambushContact->duration==AmbushDuration&&
          ambushContact->FirstImpact()==AmbushImpact&&ambushContact->LastImpactEnd()==AmbushImpact+AmbushHitWindow,
          "Ambush uses PC motion duration and stationary sphere event");
    for(unsigned grade=0;grade<4;++grade){
        const auto center=SkillSphereCenter({100,200,20},90,AmbushCenter(grade));
        Check(std::abs(center[0]-(grade?150:190))<.001&&std::abs(center[1]-200)<.001&&center[2]==120,
              "Ambush sphere follows the original grade-specific forward offset and height");
        Check(FingerStrikeTouches(center,center,center,70)&&
              !FingerStrikeTouches(center,{center[0],center[1],center[2]+201},{center[0],center[1],center[2]+201},70),
              "Ambush shares original 130-radius sphere collision without hitting through height separation");
    }
    GameWorld rangeWorld;
    rangeWorld.points[SkillRangeBonusPoint]=2;
    Check(SkillTargetRange(rangeWorld,800)==1000&&OffensiveTargetRange(rangeWorld,*OffensiveSkillRule(DarkStrikeSkillId),2493)==1900&&
          OffensiveTargetRange(rangeWorld,*OffensiveSkillRule(DarkStrikeSkillId),2492)==1700,
          "Original range point contributes 100 units per point and only race 2493 has the huge-race correction");
    rangeWorld.points[SkillRangeBonusPoint]=std::numeric_limits<std::int32_t>::max();
    Check(SkillTargetRange(rangeWorld,800)==214748365500.,"Server range arithmetic cannot overflow a signed integer");
    rangeWorld.points[SkillRangeBonusPoint]=-1;
    Check(SkillTargetRange(rangeWorld,800)==700,"A range penalty is received without becoming unsigned reach");
    Check(OffensiveSkillRule(AmbushSkillId)->castRange==170&&OffensiveSkillRule(FingerStrikeSkillId)->castRange==170,
          "Melee skill target range follows PC MELEE_SKILL_TARGET_RANGE");
    const auto forward=SkillSphereCenter({100.,200.,20.},90.f,FingerStrikeCenter);
    Check(std::abs(forward[0]-190.)<.001&&std::abs(forward[1]-200.)<.001&&forward[2]==140.,
          "Finger Strike sphere rotates with the caster and uses terrain height");
    Check(FingerStrikeTouches({0,0,0},{-300,0,0},{300,0,0},90.),"A moving defense sphere can cross between frames");
    Check(!FingerStrikeTouches({0,0,0},{-300,0,221},{300,0,221},90.),"Ground projection cannot hit through height separation");
    Check(!FingerStrikeTouches({0,0,0},{221,0,0},{300,0,0},90.),"Sweep is bounded to the target segment");
    Check(FingerStrikeTouches({0,0,0},{220,0,0},{220,0,0},90.),"Stationary tangent contact is valid");
    const auto* finger=OffensiveSkillRule(FingerStrikeSkillId);
    Check(finger&&finger->recoveryMs==1534&&finger->duration==1.533333,"Finger Strike original animation duration");
    constexpr std::array<double,4> starts{.570803,.544688,.522303,.522303};
    for(unsigned grade=0;grade<starts.size();++grade)
        Check(OffensiveFirstImpact(*finger,grade)==starts[grade]&&
              OffensiveLastImpactEnd(*finger,grade)==starts[grade]+.2,"Finger Strike grade-specific hit window");
    const auto* ambush=OffensiveSkillRule(AmbushSkillId);
    Check(ambush&&OffensiveFirstImpact(*ambush,3)==ambush->FirstImpact()&&
          OffensiveLastImpactEnd(*ambush,3)==ambush->LastImpactEnd(),"Existing class skills preserve their impact windows");
    constexpr unsigned skills[]{2,16,17,18,20,31,48,61,76,91,106};
    constexpr unsigned slots[]{2,16,17,18,20,1,18,1,16,1,16};
    constexpr unsigned classes[]{0,0,0,0,0,1,1,2,2,3,3};
    for(unsigned i=0;i<11;++i){
        const auto* rule=OffensiveSkillRule(skills[i]);
        Check(rule,"missing offensive rule");
        for(unsigned grade=0;grade<4;++grade){
            const unsigned motion=slots[i]+25*grade;
            Check(OffensiveMotionIndex(*rule,grade)==motion&&OffensiveSkillForMotion(classes[i],motion)==rule,
                  "supported PC indices round trip with their job and grade");
            Check(!SelfSkillForMotion(classes[i],motion),"buff and attack slots do not overlap");
        }
    }
    Check(!OffensiveSkillForMotion(0,101)&&!OffensiveSkillForMotion(3,109)&&!OffensiveSkillForMotion(4,1),
          "unsupported guild slots, old vnums and jobs are ignored");
    for(unsigned i=0;i<BlackMagicSkills.size();++i){
        const auto id=BlackMagicSkills[i];
        Check(id==76+i,"the Black Magic menu preserves the original eight slots");
        if(i>=6)continue;
        for(unsigned grade=0;grade<SkillMotionGrades;++grade){
            const auto motion=16+i+grade*SkillMotionGradeGap;
            const auto* attack=OffensiveSkillForMotion(2,motion);
            const auto* buff=SelfSkillForMotion(2,motion);
            Check((attack&&attack->id==id)||(buff&&buff->id==id),
                  "each classical Black Magic skill has a grade-specific cast");
        }
    }
}
int main(int argc,char** argv){try{
    const bool showerOnly=argc==2&&std::string(argv[1])=="--arrow-shower";
    OffensiveMotionContracts();
    Check(RemoteBasicSwingStep(2,0)==1&&RemoteBasicSwingStep(3,13)==1&&RemoteBasicSwingStep(3,14)==1&&
          RemoteBasicSwingStep(3,21)==8&&!RemoteBasicSwingStep(3,22)&&!RemoteBasicSwingStep(0,14),
          "normal, supported combo and unknown motion slots");
#ifdef _WIN32
    WSADATA startup;Check(WSAStartup(MAKEWORD(2,2),&startup)==0,"Winsock initialization");
#endif
    Check(sodium_init()>=0,"sodium initialization");
    Check(ArrowShowerCount(0)==0&&ArrowShowerCount(1)==2&&ArrowShowerCount(20)==5&&
          ArrowShowerCount(40)==8&&ArrowShowerCount(41)==0,"Arrow fan level curve and server cap");
    Check(InArrowShowerFan(1,0,300,150)&&!InArrowShowerFan(1,0,1200,600)&&
          !InArrowShowerFan(1,0,-100,0)&&InArrowShowerFan(-1,100,1,100),"Fan distance and angle wrap");
    for(unsigned grade=0;grade<4;++grade){
        const auto* rule=OffensiveSkillForMotion(1,17+grade*SkillMotionGradeGap);
        Check(rule&&rule->id==ArrowShowerSkillId&&rule->arrows&&rule->group==2&&
              rule->cooldownMs==18000&&OffensiveFirstImpact(*rule,grade)==1.45,
              "Arrow shower grade, cooldown and release");
    }
    constexpr double arrowTimes[2][4]={{1.372263,1.304136,1.411192,1.304136},
                                       {1.236010,1.240876,1.318735,1.279805}};
    for(unsigned race:{1u,5u})for(unsigned grade=0;grade<4;++grade){
        const auto* rule=OffensiveSkillForMotion(1,20+grade*SkillMotionGradeGap);
        const auto time=arrowTimes[race/4][grade];
        Check(rule&&rule->id==PoisonArrowSkillId&&rule->arrows&&rule->group==2&&
              rule->cooldownMs==25000&&rule->castRange==2500&&OffensiveMana(*rule,20)==120&&
              OffensiveFirstImpact(*rule,grade,race)==time&&OffensiveLastImpactEnd(*rule,grade,race)==time+.25,
              "Poison arrow PC motion, mana, range and timing");
    }
    if(argc==2&&std::string(argv[1])=="--lightning-claw"){
        const auto* rule=OffensiveSkillRule(LightningClawSkillId);
        Check(rule&&rule->job==3&&rule->group==2&&rule->maxVictims==7&&rule->cooldownMs==10000&&
              OffensiveMana(*rule,20)==130&&rule->castRange==2500,"Claw stats");
        for(unsigned grade=0;grade<4;++grade)
            Check(OffensiveSkillForMotion(3,18+25*grade)==rule&&OffensiveFirstImpact(*rule,grade)==1.087591,"Claw grade");
        ExerciseSkillRange(LightningClawSkillId,Scenario::SkillRangeLost,true);
        ExerciseSkillRange(LightningClawSkillId,Scenario::SkillRangeLost);
        ExerciseSkillRange(LightningClawSkillId,Scenario::SkillRange);
        std::cout<<"PASS lightning claw"<<std::endl;
        return 0;
    }
    if(argc==2&&std::string(argv[1])=="--lightning-call"){
        const auto* rule=OffensiveSkillRule(LightningCallSkillId);
        Check(rule&&rule->job==3&&rule->group==2&&rule->maxVictims==15&&rule->cooldownMs==15000&&
              rule->delivery==OffensiveDelivery::TargetArea&&OffensiveMana(*rule,20)==125&&
              rule->castRange==1500&&rule->areas[0].radius==400,"Lightning Call stats");
        for(unsigned grade=0;grade<4;++grade)
            Check(OffensiveSkillForMotion(3,17+25*grade)==rule&&
                  OffensiveFirstImpact(*rule,grade)==(grade?.321979:.326034),"Lightning Call motion timing");
        ExerciseSkillRange(LightningCallSkillId,Scenario::SkillRange);
        std::cout<<"PASS lightning call"<<std::endl;
        return 0;
    }
    if(argc==2&&std::string(argv[1])=="--dragon-roar"){
        const auto* rule=OffensiveSkillRule(DragonRoarSkillId);
        Check(rule&&rule->job==3&&rule->group==1&&rule->maxVictims==15&&rule->cooldownMs==20000&&
              rule->delivery==OffensiveDelivery::SelfArea&&OffensiveMana(*rule,20)==130,"Dragon Roar stats");
        for(unsigned grade=0;grade<4;++grade){
            Check(OffensiveSkillForMotion(3,3+25*grade)==rule&&
                  OffensiveFirstImpact(*rule,grade)==(grade?.567721:.563666)&&
                  OffensiveLastImpactEnd(*rule,grade)==(grade?.567721:1.528792)+.2,"Dragon Roar grade timing");
        }
        ExerciseClassArea(DragonRoarSkillId);
        ExerciseClassArea(DragonSwirlSkillId);
        ExerciseClassArea(FlameStrikeSkillId);
        ExerciseMentalSwordShot();
        std::cout<<"PASS dragon roar"<<std::endl;
        return 0;
    }
    if(argc==2&&std::string(argv[1])=="--dragon-shot"){
        for(unsigned grade=0;grade<4;++grade){
            const auto* rule=OffensiveSkillForMotion(3,2+25*grade);
            Check(rule&&rule->id==DragonShotSkillId&&rule->cooldownMs==8000&&OffensiveMana(*rule,20)==130&&
                  rule->areas[0].forward==200&&rule->areas[1].forward==600,"Dragon Shot motion, mana and spheres");
        }
        ExerciseSkillRange(DragonShotSkillId,Scenario::SkillRangeLost,true);
        ExerciseSkillRange(DragonShotSkillId,Scenario::SkillRange);
        std::cout<<"PASS dragon shot"<<std::endl;
        return 0;
    }
    if(!showerOnly){
        ExerciseSkillRange(PoisonArrowSkillId,Scenario::SkillRangeLost,true);
        ExerciseSkillRange(PoisonArrowSkillId,Scenario::SkillRangeLost);
        if(argc==2&&std::string(argv[1])=="--poison-arrow"){
            ExerciseSkillRange(PoisonArrowSkillId,Scenario::SkillRange);
            std::cout<<"PASS poison arrow"<<std::endl;
            return 0;
        }
    }
    ExerciseSkillRange(ArrowShowerSkillId,Scenario::SkillRangeHuge);
    ExerciseSkillRange(ArrowShowerSkillId,Scenario::SkillRangeLost,true);
    ExerciseSkillRange(ArrowShowerSkillId,Scenario::SkillRangeLost);
    if(showerOnly){
        ExerciseSkillRange(ArrowShowerSkillId,Scenario::SkillRange);
        std::cout<<"PASS arrow shower"<<std::endl;
        return 0;
    }
    for(unsigned grade=0;grade<4;++grade){
        ExerciseAmbushContact(grade,Scenario::AmbushContact);
        ExerciseAmbushContact(grade,Scenario::AmbushContactDuel);
    }
    ExerciseAmbushContact(3,Scenario::AmbushContactExpired);
    for(const auto& skill:OffensiveRules)
        if(skill.delivery!=OffensiveDelivery::SelfArea)ExerciseSkillRange(skill.id,Scenario::SkillRange);
    for(const auto& skill:SelfSkillRules)
        if(skill.allyRange)ExerciseSkillRange(skill.id,Scenario::SkillRangeAlly);
    ExerciseSkillRange(DarkStrikeSkillId,Scenario::SkillRangeHuge);
    for(const auto id:{FireArrowSkillId,DarkStrikeSkillId,DispelSkillId})ExerciseSkillRange(id,Scenario::SkillRangeLost);
    ExerciseHostility();ExerciseArena();
    ExerciseArenaHealthBoard();
    ExerciseDuelVisibility();
    for(const auto& attack:ClassAttackCases)ExerciseClassAttack(attack);
    for(const auto& area:DuelAreaCases)ExerciseDuelArea(area);
    for(const auto scenario:{Scenario::Duel,Scenario::DuelSura,Scenario::DuelBow})ExerciseDuel(scenario);
    ExerciseSpin(false);
    ExerciseSpin(true);
    ExerciseSpiritPulse();
    ExerciseMentalStrike();
    ExerciseMentalStomp();
    ExerciseClassArea(DragonRoarSkillId);
    ExerciseClassArea(FlameStrikeSkillId);
    ExerciseClassArea(DragonSwirlSkillId);
    ExerciseMentalSwordShot();
    std::cout<<"PASS both weapon styles, offensive skill: original motion/use/typed attacks, timed circular and frontal areas, SP, twelve unique enemies, no fake damage, cooldown, cancellation, death and reset\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL offensive: "<<e.what()<<'\n';return 1;}}
