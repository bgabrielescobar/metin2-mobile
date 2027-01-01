#include <m2/model/ActorMotion.h>
#include <m2/model/ActorResidency.h>
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace m2;
void Need(bool value,const char* reason){if(!value)throw std::runtime_error(reason);}
int main(){try{
    const model::ActorMotionDurations durations{1,1,1,1,1.5f,.8f,1.2f};net::GameActor actor;net::GameActorPose pose;
    auto sample=[&](unsigned now){return model::SampleActorMotion(actor,pose,now,durations);};
    Need(sample(1000).motion==model::ActorMotion::Idle,"No invented attacks");
    actor.attackSerial=1;actor.attackStartedMs=1000;actor.attackSpeed=100;
    auto s=sample(1400);Need(s.motion==model::ActorMotion::Attack&&!s.loop&&std::abs(s.seconds-.4)<.00001,"First real attack");
    Need(sample(2100).motion==model::ActorMotion::Idle,"Attack returns to idle without looping");
    actor.attackStartedMs=2700;pose.moving=true;
    Need(sample(2500).motion==model::ActorMotion::Run,"a pending attack shows the original run while approaching");
    pose.moving=false;
    Need(sample(2700).motion==model::ActorMotion::Attack&&sample(2700).seconds==0,
         "the original attack starts at its first frame on arrival");
    actor.attackSerial=2;actor.attackStartedMs=3000;actor.attackSpeed=200;
    Need(sample(3600).motion==model::ActorMotion::Attack2&&sample(3800).motion==model::ActorMotion::Idle,"Second variant and attack speed");
    actor.hitSerial=1;actor.hitStartedMs=4000;
    Need(sample(4200).motion==model::ActorMotion::Damage&&sample(4900).motion==model::ActorMotion::Idle,"Received damage has a bounded reaction");
    pose.moving=true;pose.walking=false;Need(sample(4200).motion==model::ActorMotion::Run,"Received locomotion supersedes old reactions");
    pose.walking=true;Need(sample(4200).motion==model::ActorMotion::Walk,"Walking mode preserved");
    actor.dead=true;actor.deathStartedMs=5000;s=sample(5500);
    Need(s.motion==model::ActorMotion::Dead&&!s.loop&&std::abs(s.seconds-.5)<.00001,"Death remains drawn and overrides movement/attacks");
    s=sample(10000);Need(s.motion==model::ActorMotion::Dead&&s.seconds>1.19&&s.seconds<1.2,"Corpse holds last frame instead of looping or disappearing");
    actor.dead=false;actor.stunned=true;Need(sample(10000).motion==model::ActorMotion::Damage,"Stun holds damage pose");
    actor.stunned=false;pose.moving=false;actor.attackSerial=3;actor.attackStartedMs=0xfffffff0u;actor.attackSpeed=100;
    s=sample(0x54u);Need(s.motion==model::ActorMotion::Attack&&std::abs(s.seconds-.1)<.00001,"Monotonic clock wrap handled");
    actor.attackSerial=5;actor.attackStartedMs=20000;s=sample(20001);Need(s.seconds<.002,"Repeated same clip restarts from new server event");
    auto bear=durations;bear[4]=0;actor.attackSerial=2;actor.attackStartedMs=3000;actor.attackSpeed=100;actor.hitSerial=0;
    s=model::SampleActorMotion(actor,pose,3400,bear);Need(s.motion==model::ActorMotion::Attack&&std::abs(s.seconds-.4)<.00001,"Single original attack is reused on even events");
    bear[4]=NAN;s=model::SampleActorMotion(actor,pose,3400,bear);Need(s.motion==model::ActorMotion::Attack,"Invalid alternate attack cannot suppress the original attack");
    auto tiger=durations;tiger[1]=0;pose.moving=true;pose.walking=true;
    Need(model::SampleActorMotion(actor,pose,4000,tiger).motion==model::ActorMotion::Run,"Missing walk uses original run without changing network position");
    tiger[2]=0;Need(model::SampleActorMotion(actor,pose,4000,tiger).motion==model::ActorMotion::Idle,"No fabricated movement clip when both are absent");
    tiger[1]=1;pose.walking=false;Need(model::SampleActorMotion(actor,pose,4000,tiger).motion==model::ActorMotion::Walk,"Missing run can use the original walk");
    pose.moving=false;bear[3]=bear[4]=0;Need(model::SampleActorMotion(actor,pose,3400,bear).motion==model::ActorMotion::Idle,"No fabricated attack if no original attack exists");
    auto thief=durations;thief[unsigned(model::ActorMotion::Attack3)]=1.25f;
    actor.attackSerial=3;
    Need(model::SampleActorMotion(actor,pose,3400,thief).motion==model::ActorMotion::Attack3,"Third original attack plays on the third event");
    actor.attackSerial=4;
    Need(model::SampleActorMotion(actor,pose,3400,thief).motion==model::ActorMotion::Attack,"Original three-attack sequence wraps");
    net::GameActor player;
    player.type=6;player.race=3;player.nameReceived=true;
    player.buffCast={net::BlessingSkillId,0xfffffff0u,0,0,90.f};
    const auto cast=[&](std::uint32_t now){return model::SampleRemoteClassSkill(player,pose,now);};
    Need(!cast(0xffffffefu),"A cast must not start until its event time");
    const auto blessing=cast(0x54u);
    Need(blessing&&blessing->skill==net::BlessingSkillId&&blessing->seconds==.1&&blessing->heading==90.f,
         "Remote support uses the event clock and cast heading through wrap");
    pose.moving=true;Need(!cast(0x54u),"Locomotion overrides remote skill poses");pose.moving=false;
    player.buffCast={};player.race=2;
    player.meleeSkill={net::FingerStrikeSkillId,1000,0,0,45.f};
    const auto melee=cast(1250);
    Need(melee&&melee->skill==net::FingerStrikeSkillId&&melee->seconds==.25,
         "Remote melee skill starts at its own event");
    player.stunned=true;Need(!cast(1250),"Remote skill stops on stun");player.stunned=false;
    player.meleeSkill={};player.race=5;
    player.classProjectile={net::FireArrowSkillId,1300,1500,0,0,0,0,true};
    const auto shot=cast(1500);
    Need(shot&&shot->skill==net::FireArrowSkillId&&shot->seconds==.2,
         "Projectile release does not restart the cast motion");
    player.classProjectile.poseInterrupted=true;
    Need(!cast(1550)&&player.classProjectile.launched,"An interrupted pose preserves the released projectile");
    player.classProjectile.poseInterrupted=false;player.race=0;
    Need(!cast(1550),"Warrior casts keep their existing motion path");
    using Request=model::ActorModelRequest;
    const std::vector<Request> requests{{"far",80,5},{"near",1,3},{"near",10,3},{"target",-1,4},{"small",100,2}};
    Need(model::PlanActorModels(requests,9)==std::vector<std::string>({"target","near","small"}),"Selected and nearby actors fit before a farther model");
    Need(model::PlanActorModels(requests,3)==std::vector<std::string>({"near"}),"An oversized model does not block the remaining budget");
    std::cout<<"PASS actor motion: server events, native optional clips, attack variants/speed, hit, stun, locomotion, nonlooping death, wrap and repeated actions\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
