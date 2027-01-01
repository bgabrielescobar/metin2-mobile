#define M2_GAME_FIXTURE_HELPERS_ONLY
#include "game_client_test.cpp"
void ExerciseBuffs(bool twoHand){
    actorPermit.store(0);
    Check(SkillMana(*SelfSkill(3),1)==57&&SkillMana(*SelfSkill(4),1)==110&&SkillMana(*SelfSkill(19),1)==91,"public running server costs");
    Check(SkillCooldown(*SelfSkill(3),1,100)==63000&&SkillCooldown(*SelfSkill(4),1,100)==30000&&SkillCooldown(*SelfSkill(19),1,200)==31500,"current server cooldowns and casting speed");
    Server server([=](Socket s){Protocol(s,twoHand?Scenario::TwoHandSkills:Scenario::Skills);});GameClient client;
    Check(!client.UseSelfSkill(3,90)&&!client.UpgradeSelfSkill(3),"no skills before world");
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"skills start");Wait(client);Check(client.SelectCharacter(0),"skills select");Wait(client);Check(client.EnterWorld(),"skills enter");Wait(client);
    auto until=[&](const std::function<bool()>& done){auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);while(client.Connected()&&!done()&&std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}Check(done(),"skills fixture timed out");};
    auto stage=[&](unsigned n){until([&]{return client.PingsAnswered()>=10+n;});};stage(1);
    Check(client.Skills().ready&&!client.UseSelfSkill(3,90)&&!client.UpgradeSelfSkill(19)&&!client.UpgradeSelfSkill(1),"unlearned/wrong doctrine/not implemented rejected");
    Check(client.UpgradeSelfSkill(3)&&!client.UpgradeSelfSkill(3),"one ordinary skill training request");actorPermit.store(1);stage(2);
    Check(client.Skills().pending&&!client.Skills().levels[3].level&&client.World().points[28]==4,"queue cannot invent learned level or point debit");actorPermit.store(2);stage(3);
    Check(!client.Skills().pending&&client.Skills().trainingConfirmed==1&&client.Skills().levels[3].level==1&&client.World().points[28]==3,"real levels/point update confirms training");
    Check(!client.UseSelfSkill(3,std::numeric_limits<float>::quiet_NaN()),"invalid heading blocked");
    Check(client.UseSelfSkill(3,90)&&!client.UseSelfSkill(3,90)&&!client.SendMove(469400,964200,90),"one cast, cannot spam or move during recovery");actorPermit.store(3);stage(4);
    Check(client.Skills().pending&&!client.SkillActiveMs(3)&&client.World().points[7]==1000,"socket send or wrong affect point cannot confirm skill or debit mana");actorPermit.store(4);stage(5);
    Check(client.Skills().confirmed==1&&!client.Skills().pending&&client.SkillActiveMs(3)&&client.World().points[7]==943&&client.Skills().manaChanges==1,"mana before primary affect confirms actual buff");
    Check(client.SkillCooldownMs(3)>60000&&!client.UseSelfSkill(3,90),"cooldown rejects repeated use");until([&]{return !client.SkillCastMs();});actorPermit.store(5);stage(6);
    Check(!client.SkillActiveMs(3)&&client.World().skillGroup==2&&client.UseSelfSkill(19,90),"affect removal, doctrine update and body cast");actorPermit.store(6);stage(7);
    Check(client.Skills().confirmed==2&&client.World().points[7]==943,"effect before mana is not invented mana debit");actorPermit.store(7);stage(8);Check(client.World().points[7]==852&&client.Skills().manaChanges==2,"late SP confirms independently");
    until([&]{return !client.SkillCastMs();});actorPermit.store(8);stage(9);
    const auto* weapon=FindInventoryItem(client.Inventory(),{1,274});
    Check(weapon&&weapon->vnum==(twoHand?3000u:15u),"observed the expected equipped weapon from the server");
    Check(client.UseSelfSkill(4,90),"aura with actually received sword");actorPermit.store(9);stage(10);
    Check(client.Skills().confirmed==3&&client.World().points[7]==742&&client.Skills().usesSent==3&&client.Skills().motionsSent==3,"three original casts/effects, exact encrypted transport");actorPermit.store(10);stage(11);
    Check(!client.SkillCooldownMs(4)&&client.SkillCooldownMs(3)&&
          client.SkillActiveMs(4)&&client.SkillActiveMs(19)&&client.World().points[7]==742,
          "Resetting Aura by vnum leaves Berserk cooldown, active affects and mana unchanged");
    actorPermit.store(11);stage(12);
    Check(!client.UseSelfSkill(4,90)&&!client.UpgradeSelfSkill(4),"death blocks skills and training");actorPermit.store(12);until([&]{return !client.Connected();});
    Check(client.Code()=="PROTOCOL_ERROR"&&!client.Skills().ready&&!client.Skills().usesSent&&!client.SkillActiveMs(4),"invalid level fails closed and clears session effects");server.Join();
}
void ExerciseClassBuff(const ClassBuffCase& buff){
    actorPermit.store(0);
    Server server([&buff](Socket s){Protocol(s,buff.scenario);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"class buff login");
    Wait(client);Check(client.SelectCharacter(0),"class buff selects");Wait(client);
    Check(client.EnterWorld(),"class buff enters");Wait(client);
    const auto stage=[&](unsigned n){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&client.PingsAnswered()<10+n&&std::chrono::steady_clock::now()<end){
            client.Poll();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(client.GetState()==GameState::World&&client.PingsAnswered()==10+n,"class buff stage");
    };
    stage(1);
    Check(!client.UpgradeSkill(3)&&!client.UseSelfSkill(buff.id,90)&&client.UpgradeSkill(buff.id),
          "only current class and doctrine can train, and cast requires learned skill");
    actorPermit.store(1);stage(2);
    Check(client.Skills().trainingConfirmed==1&&!client.UseSelfSkill(3,90)&&!client.UseSelfSkill(buff.id,90),
          "server confirmed training, wrong class and insufficient mana rejected");
    if(buff.alongside)Check(client.SkillEffect(buff.alongside)&&!client.Skills().confirmed,
          "existing support effect is present before new cast");
    actorPermit.store(2);stage(3);
    Check(client.UseSelfSkill(buff.id,90)&&!client.UseSelfSkill(buff.id,90),"one cast request at a time");
    actorPermit.store(3);stage(4);
    Check(client.Skills().pending&&!client.SkillActiveMs(buff.id)&&client.World().points[7]==200,
          "unrelated affect cannot confirm cast or spend mana");
    actorPermit.store(4);stage(5);
    Check(client.Skills().confirmed==1&&client.SkillActiveMs(buff.id)>0&&client.SkillCooldownMs(buff.id)>0&&
          client.World().points[7]==int(200-buff.cost),"primary server affect and real mana debit");
    actorPermit.store(5);stage(6);
    Check(!client.SkillActiveMs(buff.id)&&client.SkillCooldownMs(buff.id)>0,"server removal ends effect, cooldown persists");
    if(buff.alongside)Check(client.SkillEffect(buff.alongside)&&client.SkillActiveMs(buff.alongside),
          "removing one support spell leaves the other active");
    actorPermit.store(6);client.Cancel();server.Join();
}
void ExerciseSuraToggle(const ClassBuffCase& buff){
    actorPermit.store(0);
    Server server([&buff](Socket s){Protocol(s,buff.scenario);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"toggle login");
    Wait(client);Check(client.SelectCharacter(0),"toggle selects");Wait(client);
    Check(client.EnterWorld(),"toggle enters");Wait(client);
    const auto until=[&](auto ready){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&!ready()&&std::chrono::steady_clock::now()<end){
            client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(ready()&&client.GetState()==GameState::World,"Sura toggle state");
    };
    const auto stage=[&](unsigned n){until([&]{return client.PingsAnswered()==10+n;});};
    stage(1);
    Check(!client.UseSelfSkill(buff.id,90)&&client.UpgradeSkill(buff.id),"toggle must be learned");
    actorPermit.store(1);stage(2);
    Check(client.Skills().trainingConfirmed==1,"toggle training received");
    if(buff.id==EnchantedBladeSkillId)Check(!client.UseSelfSkill(buff.id,90),"blade requires a weapon");
    actorPermit.store(2);stage(3);
    Check(client.UseSelfSkill(buff.id,90),"activation queues");
    actorPermit.store(3);stage(4);
    Check(client.Skills().pending&&!client.SkillEffect(buff.id)&&client.World().points[7]==200,
          "secondary affect cannot confirm activation");
    actorPermit.store(4);stage(5);
    const auto* active=client.SkillEffect(buff.id);
    Check(active&&active->manaPerSecond==int(buff.drain)&&client.Skills().confirmed==1&&
          client.World().points[7]==int(200-buff.cost),"primary affect supplies actual state and maintenance cost");
    until([&]{return !client.SkillCastMs();});
    actorPermit.store(5);stage(6);
    const auto cooldown=client.SkillCooldownMs(buff.id);
    Check((cooldown>0)==(buff.id!=EnchantedBladeSkillId)&&client.World().points[7]==0,
          "protection and flame spirit retain their independent cooldowns");
    Check(client.UseSelfSkill(buff.id,90)&&client.Skills().deactivating&&
          !client.UseSelfSkill(buff.id,90)&&!client.SkillCastMs(),"deactivation bypasses mana and cooldown, rejects duplicates");
    actorPermit.store(6);stage(7);
    Check(client.SkillEffect(buff.id)&&client.Skills().motionsSent==1&&client.Skills().usesSent==2,
          "deactivation has no movement packet or optimistic removal");
    actorPermit.store(7);stage(8);
    Check(client.SkillEffect(buff.id)&&client.Skills().deactivating,"secondary removal keeps primary effect");
    actorPermit.store(8);stage(9);
    Check(!client.SkillEffect(buff.id)&&!client.Skills().pending&&!client.Skills().deactivating&&
          client.Skills().deactivationsConfirmed==1&&client.SkillCooldownMs(buff.id)<=cooldown&&
          client.World().points[7]==0,"primary removal confirms deactivation and preserves cooldown");
    actorPermit.store(9);client.Cancel();server.Join();
}
void ExerciseShamanHeal(bool full){
    actorPermit.store(0);
    Server server([full](Socket s){Protocol(s,full?Scenario::ShamanHealFull:Scenario::ShamanHeal);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"heal login");
    Wait(client);Check(client.SelectCharacter(0),"heal selects");Wait(client);
    Check(client.EnterWorld(),"heal enters");Wait(client);
    const auto stage=[&](unsigned n){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&client.PingsAnswered()<10+n&&std::chrono::steady_clock::now()<end){
            client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(client.GetState()==GameState::World&&client.PingsAnswered()==10+n,"heal fixture stage");
    };
    stage(1);
    Check(!client.UseSelfSkill(109,90)&&client.UpgradeSkill(109),"heal must be learned");
    actorPermit.store(1);stage(2);
    Check(client.Skills().trainingConfirmed==1&&!client.UseSelfSkill(109,90),"needs fifty mana at level one");
    actorPermit.store(2);stage(3);
    const int hp=full?60000:19000;
    Check(client.World().points[5]==hp&&client.UseSelfSkill(109,90)&&!client.UseSelfSkill(109,90),
          "one heal allowed, including at full HP");
    actorPermit.store(3);stage(4);
    Check(client.Skills().pending&&client.Skills().confirmed==0&&!client.SkillEffect(109)&&
          client.World().points[5]==hp&&client.World().points[7]==195,"other debits or affects cannot confirm healing");
    actorPermit.store(4);stage(5);
    Check(!client.Skills().pending&&client.Skills().confirmed==1&&!client.SkillActiveMs(109)&&
          client.World().points[5]==hp&&client.World().points[7]==145&&client.SkillCooldownMs(109)>0,
          "confirmed after own matching SP debit, preserves current life and cooldown");
    actorPermit.store(5);stage(6);
    Check(client.PlayerHud().hp.current==(full?hp:19950)&&!client.Skills().pending&&
          client.Skills().confirmed==1&&client.Skills().timeouts==0,"HUD uses actual server HP or remains full");
    actorPermit.store(6);client.Cancel();server.Join();
}
void ExerciseAllySupport(bool heal){
    actorPermit.store(0);
    Server server([heal](Socket s){Protocol(s,heal?Scenario::ShamanAllyHeal:Scenario::ShamanAllyBuff);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"ally login");
    Wait(client);Check(client.SelectCharacter(0),"ally selects");Wait(client);
    Check(client.EnterWorld(),"ally enters");Wait(client);
    const auto pollUntil=[&](auto ready){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&!ready()&&std::chrono::steady_clock::now()<end){
            client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(client.GetState()==GameState::World&&ready(),"ally fixture stage");
    };
    const auto stage=[&](unsigned n){pollUntil([&]{return client.PingsAnswered()>=10+n;});};
    const unsigned id=heal?109:94;
    stage(1);
    const auto generation=client.Actors().at(5005).generation;
    const auto auraBit=[](unsigned id){
        const auto found=std::find_if(RemoteSkillAuras.begin(),RemoteSkillAuras.end(),[&](const auto& aura){return aura.skill==id;});
        return found==RemoteSkillAuras.end()?0u:1u<<unsigned(found-RemoteSkillAuras.begin());
    };
    Check(RemoteSkillAuraMask(client.Actors().at(5005))==auraBit(SwiftSkillId)&&
          !client.Actors().at(5005).auraPulseMask,"initial snapshot has aura but no application pulse");
    Check(client.Actors().at(5005).parts[0]==11800&&client.Actors().at(5005).parts[1]==7000,
          "initial player armor and weapon use the two equipment parts");
    Check(!client.CanSupportTarget(id,5005)&&!client.UseSupportSkill(id,5005,90)&&client.SendTarget(5006),
          "requires server-confirmed player selection");
    actorPermit.store(1);stage(2);
    Check(client.Target().vid==5006&&!client.CanSupportTarget(id,5006),"foreign empire is not an allied support target outside arena");
    const auto retarget=std::chrono::steady_clock::now()+std::chrono::milliseconds(120);
    pollUntil([&]{return std::chrono::steady_clock::now()>=retarget;});
    Check(client.SendTarget(5005),"nearby player can be selected");
    actorPermit.store(2);stage(3);
    Check(client.Target().vid==5005&&!client.Target().hpKnown&&!client.CanSupportTarget(id,5005),
          "server masks player HP and out-of-range players cannot be buffed");
    actorPermit.store(3);stage(4);
    Check(client.Actors().at(5005).generation==generation&&client.Actors().at(5005).parts[0]==11810&&
          client.Actors().at(5005).parts[1]==5000,"player outfit changes without replacing the actor");
    const auto& support=client.Actors().at(5005).buffCast;
    Check(support.skill==id&&support.heading==90&&support.x==469900,
          "original Shaman motion survives WAIT");
    const auto suraSkill=heal?DarkProtectionSkillId:FearSkillId;
    Check(client.Actors().at(5007).buffCast.skill==suraSkill,
          "the same motion index resolves to Dark Protection or Fear on a Sura");
    Check(!client.Actors().at(5005).auraPulseMask,"cast motion alone does not apply an aura or show a target heal");
    const auto hp=client.World().points[5];
    Check(client.CanSupportTarget(id,5005)&&client.UseSupportSkill(id,5005,90)&&!client.UseSupportSkill(id,5005,90),
          "one allied cast queues after range and empire checks");
    actorPermit.store(4);stage(5);
    Check(client.Skills().pending&&client.Skills().confirmed==0,"local affect does not confirm remote cast");
    const auto& spirit=client.Actors().at(5007).buffCast;
    Check(spirit.skill==FlameSpiritSkillId&&spirit.grade==3,
          "remote Flame Spirit retains the original grand master slot");
    actorPermit.store(5);stage(6);
    Check(client.Skills().confirmed==1&&!client.Skills().pending&&client.Skills().targetVid==5005&&
          client.Skills().targetGeneration==client.Actors().at(5005).generation&&client.World().points[5]==hp,
          "mana confirms ally cast without changing caster HP");
    Check(!client.Actors().at(5005).buffCast.skill&&!client.Actors().at(5007).buffCast.skill,
          "movement and stun interrupt remote buff gestures");
    const auto expectedAuras=auraBit(SwiftSkillId)|(heal?0u:auraBit(BlessingSkillId));
    Check(RemoteSkillAuraMask(client.Actors().at(5005))==expectedAuras&&!auraBit(HealingSkillId),
          "support updates coexist and instantaneous healing does not gain an aura");
    const auto beforeRepeat=client.Actors().at(5005).auraPulseStartedMs;
    const auto pulse=heal?0u:auraBit(BlessingSkillId);
    Check(client.Actors().at(5005).auraPulseMask==pulse,"only a newly received persistent effect starts a pulse");
    actorPermit.store(6);stage(7);
    Check(client.Actors().at(5005).auraPulseMask==pulse&&client.Actors().at(5005).auraPulseStartedMs==beforeRepeat,
          "a repeated affect snapshot does not replay the pulse");
    Check(!client.Actors().at(5005).parts[0]&&!client.Actors().at(5005).parts[1]&&client.Target().vid==5005,
          "unequipping resets both parts and preserves player selection");
    actorPermit.store(7);stage(8);
    Check(!RemoteSkillAuraMask(client.Actors().at(5005))&&!client.Actors().at(5005).auraPulseMask,
          "server clears the aura and cancels its pulse");
    actorPermit.store(8);stage(9);
    Check(!client.CanSupportTarget(id,5005)&&!client.Target().vid,"departed ally cannot be targeted");
    actorPermit.store(9);client.Cancel();server.Join();
}
void ExerciseSupportRouting(){
    GameClient client;
    for(const auto id:{BlessingSkillId,ReflectSkillId,DragonAidSkillId,HealingSkillId,SwiftSkillId,AttackBuffSkillId}){
        for(const auto route:{SupportRoute::DuelSelf,SupportRoute::ForeignSelf,SupportRoute::ArenaSelf,SupportRoute::ArenaForeignAlly}){
            const SupportRoutingCase entry{id,route};
            const bool ally=route==SupportRoute::ArenaForeignAlly;
            const auto& rule=*SelfSkill(id);
            actorPermit.store(0);
            Server server([&](Socket s){Protocol(s,Scenario::SupportRouting,false,0,&entry);});
            Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"Support routing login");
            Wait(client);Check(client.SelectCharacter(0),"Support routing selects");Wait(client);
            Check(client.EnterWorld(),"Support routing enters");Wait(client);
            unsigned stage=0;
            const auto next=[&](){
                actorPermit.store(stage++);
                const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
                while(client.Connected()&&client.PingsAnswered()<10+stage&&std::chrono::steady_clock::now()<end){
                    client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
                if(client.GetState()!=GameState::World||client.PingsAnswered()!=10+stage)
                    throw std::runtime_error("Support routing "+std::to_string(id)+" stage "+std::to_string(stage));
            };
            next();
            Check(!client.CanSupportTarget(id,5002)&&!client.UseSupportSkill(id,5002,90)&&client.SendTarget(5002),
                  "Support redirection still requires a selected, acknowledged living player");
            next();
            Check(!client.Target().hpKnown&&!client.CanSupportTarget(id,5002)&&!client.UseSupportSkill(id,5002,90),
                  "PC support range excludes the exact boundary and does not spend mana");
            next();Check(client.CanSupportTarget(id,5002),"An allied player one unit inside the PC range is eligible");
            next();Check(client.CanSupportTarget(id,5002),"A pending challenge does not make its recipient an enemy");
            next();Check(client.CanSupportTarget(id,5002),"Revenge awaiting consent permits allied support");
            next();Check(!client.CanSupportTarget(id,5002),"A confirmed fight excludes the rival from allied support");
            next();Check(client.CanSupportTarget(id,5002),"Closing the fight restores allied support");
            next();Check(client.CanSupportTarget(id,5002),"Arena pauses give precedence to arena attackability over empire");
            next();
            Check(client.CanSupportTarget(id,5002)==ally&&client.UseSupportSkill(id,5002,90)&&!client.UseSupportSkill(id,5002,90),
                  "Selected enemies redirect to self even beyond ally range; arena allies retain their VID");
            Check(client.Skills().targetVid==(ally?5002u:9001u)&&
                  client.Skills().targetGeneration==(ally?client.Actors().at(5002).generation:0u)&&client.Target().vid==5002,
                  "Support routing retains the selected combat target and records the actual recipient generation");
            next();
            Check(client.Skills().usesSent==1&&client.Skills().motionsSent==1&&client.Skills().confirmed==1&&!client.Skills().pending&&
                  client.World().points[7]==1000-int(SkillMana(rule,1))&&client.World().points[5]==19000&&client.SkillCooldownMs(id),
                  "One original motion/use pair is confirmed by server SP or affect, without invented healing");
            Check(bool(client.SkillActiveMs(id))==(!ally&&!rule.instant),"Only an authoritative persistent self affect creates a local active buff");
            next();
            Check(client.World().points[5]==(rule.instant&&!ally?19100:19000),"Only a received self HP update changes the caster's health");
            if(ally&&!rule.instant){
                const auto aura=std::find_if(RemoteSkillAuras.begin(),RemoteSkillAuras.end(),[&](const auto& a){return a.skill==id;});
                Check(aura!=RemoteSkillAuras.end()&&ActorHasAffect(client.Actors().at(5002),aura->flag)&&!client.SkillEffect(id),
                      "A remote buff appears only on the ally's received affect state");
            }
            Check(!client.UseSupportSkill(id,5002,90),"Support redirection preserves cooldown and prevents duplicate casts");
            actorPermit.store(stage);client.Cancel();server.Join();
        }
    }
}
void ExerciseCooldownReset(unsigned id){
    const auto* self=SelfSkill(id);const auto* attack=OffensiveSkillRule(id);
    actorPermit.store(0);
    Server server([id](Socket s){Protocol(s,Scenario::SkillCooldownReset,false,0,nullptr,id);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"Cooldown reset login");
    Wait(client);Check(client.SelectCharacter(0),"Cooldown reset selects");Wait(client);
    Check(client.EnterWorld(),"Cooldown reset enters");Wait(client);
    unsigned stage=0;
    const auto next=[&](){
        actorPermit.store(stage++);
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&client.PingsAnswered()<10+stage&&std::chrono::steady_clock::now()<end){
            client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if(client.GetState()!=GameState::World||client.PingsAnswered()!=10+stage)
            throw std::runtime_error("Cooldown reset "+std::to_string(id)+" stage "+std::to_string(stage));
    };
    next();Check(client.SendTarget(5002),"Reset fixture selects a live target");next();
    if(self)Check(id==DarkAuraSkillId?client.UseAimedSkill(id,469300,964600,960000,90):client.UseSelfSkill(id,90),
                  "Reset fixture queues the original self or ground skill");
    else if(!client.BeginOffensiveSkill(id,attack->delivery==OffensiveDelivery::SelfArea?0:5002,90))
        throw std::runtime_error("Cooldown reset could not cast skill "+std::to_string(id));
    next();
    const bool cooldown=id!=EnchantedBladeSkillId;
    Check(bool(client.SkillCooldownMs(id))==cooldown,"Original cast starts its own cooldown");
    const int mana=client.World().points[7];
    const bool effect=self&&!self->instant;
    Check(bool(client.SkillEffect(id))==effect&&bool(client.SkillActiveMs(id))==effect,
          "Persistent self effects come from the received affect packet");
    const auto recoveryEnd=std::chrono::steady_clock::now()+std::chrono::milliseconds(client.SkillCastMs());
    next();Check(bool(client.SkillCooldownMs(id))==cooldown,"Unknown skill IDs and menu slots cannot reset this skill's cooldown");
    next();
    Check(!client.SkillCooldownMs(id)&&client.World().points[7]==mana&&bool(client.SkillEffect(id))==effect&&
          bool(client.SkillActiveMs(id))==effect,"A repeated vnum reset clears only cooldown, retaining mana and active effects");
    if(std::chrono::steady_clock::now()+std::chrono::milliseconds(30)<recoveryEnd)
        Check(client.SkillCastMs()>0,"Cooldown completion preserves the original animation recovery");
    if(attack)Check(client.OffensiveSkill().castsSent==1&&!client.OffensiveSkill().hitsQueued&&!client.OffensiveSkill().shotsQueued,
                    "A cooldown completion cannot invent SP, release a projectile or repeat an impact");
    if(id==FireArrowSkillId||id==DarkStrikeSkillId||id==FlyingTalismanSkillId){
        actorPermit.store(stage);
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(3);
        while(client.SkillCastMs()&&std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        Check(!client.SkillCastMs()&&client.BeginOffensiveSkill(id,5002,90),"Server cooldown completion permits a new class cast after recovery");
    }
    next();
    Check(bool(client.SkillCooldownMs(id))==(id==FireArrowSkillId||id==DarkStrikeSkillId||id==FlyingTalismanSkillId),
          "Only a new cast restarts cooldown after a reset");
    actorPermit.store(stage);client.Cancel();server.Join();
}
void ExerciseDarkSummon(){
    actorPermit.store(0);
    Server server([](Socket s){Protocol(s,Scenario::SuraDarkSummon);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"summon login");
    Wait(client);Check(client.SelectCharacter(0),"summon character select");Wait(client);
    Check(client.EnterWorld(),"summon world enter");Wait(client);
    const auto stage=[&](unsigned n){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&client.PingsAnswered()<10+n&&std::chrono::steady_clock::now()<end){
            client.Poll();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if(client.GetState()!=GameState::World||client.PingsAnswered()!=10+n){
            auto error="summon protocol stage "+std::to_string(n)+" code="+client.Code()+" trace="+client.PacketTrace();
            client.Cancel();
            try{server.Join();}catch(const std::exception& e){error+=" server="+std::string(e.what());}
            throw std::runtime_error(error);
        }
    };
    const auto* rule=SelfSkill(DarkSummonSkillId);
    Check(rule&&rule->instant&&SkillMana(*rule,1)==78&&SkillCooldown(*rule,1,100)==68000,
          "summon uses original skill cost and truncated server cooldown");
    stage(1);
    Check(client.UseSelfSkill(DarkSummonSkillId,90)&&!client.UseSelfSkill(DarkSummonSkillId,90),"summon queues once");
    actorPermit.store(1);stage(2);
    Check(client.Skills().pending&&client.Skills().confirmed==0,"summon remains pending until the server spends mana");
    actorPermit.store(2);stage(3);
    const auto& clone=client.Actors().at(5007);
    const auto generation=clone.generation;
    Check(!client.Skills().pending&&client.Skills().confirmed==1&&client.World().points[7]==127&&
          !client.SkillActiveMs(DarkSummonSkillId)&&client.SkillCooldownMs(DarkSummonSkillId)>60000,
          "summon completes on server mana without inventing an affect");
    Check(clone.race==DarkSummonFemaleRace&&clone.renderScale==.60f&&
          client.Actors().at(5008).renderScale==1.f&&client.ChatLines().size()==1,
          "only a valid server command changes a summoned actor scale");
    actorPermit.store(3);stage(4);
    Check(client.Actors().at(5007).attackSerial==1,"summoned NPC consumes server attack animation");
    actorPermit.store(4);stage(5);
    const auto& replacement=client.Actors().at(5007);
    Check(replacement.generation!=generation&&replacement.race==DarkSummonMaleRace&&replacement.renderScale==1.f,
          "a recycled summoned actor does not inherit the old scale");
    actorPermit.store(5);client.Cancel();server.Join();
}
void ExerciseDarkAura(){
    actorPermit.store(0);
    Server server([](Socket s){Protocol(s,Scenario::SuraDarkAura);});
    GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"Dark Aura login");
    Wait(client);Check(client.SelectCharacter(0),"Dark Aura character select");Wait(client);
    Check(client.EnterWorld(),"Dark Aura world enter");Wait(client);
    const auto stage=[&](unsigned n){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&client.PingsAnswered()<10+n&&std::chrono::steady_clock::now()<end){
            client.Poll();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if(client.GetState()==GameState::World&&client.PingsAnswered()==10+n)return;
        auto error="Dark Aura protocol stage "+std::to_string(n)+" trace="+client.PacketTrace();
        client.Cancel();
        try{server.Join();}catch(const std::exception& e){error+=" server="+std::string(e.what());}
        throw std::runtime_error(error);
    };
    stage(1);
    Check(client.DarkAuraAimRadius()==322&&client.DarkAuras().empty(),"only valid radius updates the preview");
    Check(!client.UseSelfSkill(DarkAuraSkillId,0)&&!client.UseAimedSkill(DarkAuraSkillId,469300,965401,960000,0),
          "Dark Aura requires a reachable point");
    Check(client.UseAimedSkill(DarkAuraSkillId,469300,964600,960000,0),"original Dark Aura cast queued");
    actorPermit.store(1);stage(2);
    const auto& aura=client.DarkAuras().at(100);
    Check(aura.x==469300&&aura.y==964600&&aura.radius==322&&aura.expiresMs-aura.appearsMs==8400&&
          static_cast<std::int32_t>(aura.appearsMs-GameClient::ActorTimeMs())>0,"server area data and PC visual delay");
    Check(client.Skills().confirmed==1&&client.SkillCooldownMs(DarkAuraSkillId)>28000&&client.ChatLines().empty(),
          "launch consumes server SP and applies the PC cooldown");
    actorPermit.store(2);stage(3);
    Check(client.DarkAuras().empty(),"end command cancels an area that has not appeared");
    actorPermit.store(3);client.Cancel();server.Join();
}
void CheckRemoteSkillAuraFlags(){
    GameActor actor;
    actor.type=6;actor.race=2;actor.nameReceived=true;
    actor.affects={0,1u<<1};
    const auto body=RemoteSkillAuraMask(actor);
    Check(ActorHasAffect(actor,34)&&!ActorHasAffect(actor,0)&&!ActorHasAffect(actor,65)&&body==(1u<<2),
          "alternate Cuerpo fuerte occupies the second affect word");
    actor.affects[0]|=1u<<16;
    Check(RemoteSkillAuraMask(actor)==body,"both Cuerpo fuerte flags still show one aura");
    actor.affects[0]|=1u<<18;
    Check(!RemoteSkillAuraMask(actor),"stealth does not leak auras");
    actor.affects[0]&=~(1u<<18);
    actor.dead=true;
    Check(!RemoteSkillAuraMask(actor),"death hides leftover affect flags");
}
int main(){try{
    CheckRemoteSkillAuraFlags();
    constexpr unsigned ids[]{4,3,19,34,49,65,94,110,63,79,95,96,111,109};
    constexpr unsigned slots[]{4,3,19,4,19,5,4,20,3,19,5,6,21,19};
    constexpr unsigned jobs[]{0,0,0,1,1,2,3,3,2,2,3,3,3,3};
    for(unsigned i=0;i<14;++i){
        const auto* rule=SelfSkill(ids[i]);
        Check(rule,"missing buff rule");
        for(unsigned grade=0;grade<4;++grade){
            const auto motion=slots[i]+25*grade;
            Check(SelfSkillMotionIndex(*rule,grade)==motion&&SelfSkillForMotion(jobs[i],motion)==rule,
                  "buff casts use the class and grade-specific PC slot");
            Check(!OffensiveSkillForMotion(jobs[i],motion),"buff and attack slots do not overlap");
        }
    }
    Check(!SelfSkillForMotion(3,109)&&!SelfSkillForMotion(4,4),"unsupported motion and job are ignored");
#ifdef _WIN32
    WSADATA startup;Check(WSAStartup(MAKEWORD(2,2),&startup)==0,"Winsock initialization");
#endif
    Check(sodium_init()>=0,"sodium initialization");
    for(const auto& skill:SelfSkillRules)ExerciseCooldownReset(skill.id);
    for(const auto& skill:OffensiveRules)ExerciseCooldownReset(skill.id);
    ExerciseSupportRouting();
    ExerciseBuffs(false);
    ExerciseBuffs(true);
    ExerciseDarkSummon();
    ExerciseDarkAura();
    ExerciseShamanHeal(false);
    ExerciseShamanHeal(true);
    ExerciseAllySupport(false);
    ExerciseAllySupport(true);
    for(const auto& buff:ClassBuffCases){if(buff.drain)ExerciseSuraToggle(buff);else ExerciseClassBuff(buff);}
    std::cout<<"PASS warrior and ten class buffs, including Sura toggles and concurrent Shaman support: real training, both time_t widths, original motion/use, three affects, SP orders, cooldown/recovery, death and reset\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL skills: "<<e.what()<<'\n';return 1;}}
