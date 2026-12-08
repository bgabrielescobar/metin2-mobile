#include <m2/model/ActorMotion.h>
#include <algorithm>
#include <cmath>
namespace m2::model {
namespace {
double Age(std::uint32_t now,std::uint32_t start){const auto delta=std::uint32_t(now-start);return delta>0x7fffffffu?0:delta/1000.;}
}
ActorMotionSample SampleActorMotion(const net::GameActor& actor,const net::GameActorPose& pose,std::uint32_t now,const ActorMotionDurations& duration){
    const auto available=[&](ActorMotion motion){const auto d=duration[unsigned(motion)];return std::isfinite(d)&&d>0;};
    const auto once=[&](ActorMotion motion,double age){const auto d=duration[unsigned(motion)];
        return ActorMotionSample{motion,std::clamp(age,0.,std::max(0.,double(d)-.00001)),false};};
    if(actor.dead)return once(ActorMotion::Dead,Age(now,actor.deathStartedMs));
    if(actor.stunned)return once(ActorMotion::Damage,duration[unsigned(ActorMotion::Damage)]);
    if(!pose.moving&&actor.attackSerial){
        std::array<ActorMotion,3> variants{};
        unsigned count=0;
        for(const auto kind:{ActorMotion::Attack,ActorMotion::Attack2,ActorMotion::Attack3}){
            if(available(kind))variants[count++]=kind;
        }
        if(count){
            const auto kind=variants[(actor.attackSerial-1)%count];
            const auto elapsed=Age(now,actor.attackStartedMs)*std::clamp(actor.attackSpeed/100.,.1,3.);
            if(elapsed<duration[unsigned(kind)])return once(kind,elapsed);
        }
    }
    if(!pose.moving&&actor.hitSerial){const auto elapsed=Age(now,actor.hitStartedMs);
        if(available(ActorMotion::Damage)&&elapsed<duration[unsigned(ActorMotion::Damage)])return once(ActorMotion::Damage,elapsed);}
    auto locomotion=pose.walking?ActorMotion::Walk:ActorMotion::Run;
    if(!available(locomotion))locomotion=available(ActorMotion::Run)?ActorMotion::Run:available(ActorMotion::Walk)?ActorMotion::Walk:ActorMotion::Idle;
    return {pose.moving?locomotion:ActorMotion::Idle,0,true};
}
std::optional<RemoteClassSkillSample> SampleRemoteClassSkill(const net::GameActor& actor,const net::GameActorPose& pose,
                                                            std::uint32_t now){
    if(!net::IsPlayerActor(actor)||actor.race%4==0||pose.moving||actor.dead||actor.stunned)return std::nullopt;
    const auto sample=[now](const auto& cast)->std::optional<RemoteClassSkillSample>{
        const auto elapsed=std::uint32_t(now-cast.startedMs);
        if(!cast.skill||elapsed>0x7fffffffu)return std::nullopt;
        return RemoteClassSkillSample{cast.skill,elapsed/1000.,cast.heading};
    };
    if(actor.buffCast.skill)return sample(actor.buffCast);
    if(actor.meleeSkill.skill){
        auto motion=sample(actor.meleeSkill);
        if(motion&&motion->skill==net::RepeatedShotSkillId)
            motion->seconds=net::SampleRepeatedShot(motion->seconds,actor.meleeSkill.motionCount).clipTime;
        return motion;
    }
    if(!actor.classProjectile.poseInterrupted)return sample(actor.classProjectile);
    return std::nullopt;
}
}
