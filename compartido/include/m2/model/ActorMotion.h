#pragma once
#include <m2/net/GameClient.h>
#include <array>
#include <optional>
namespace m2::model {
enum class ActorMotion {Idle,Walk,Run,Attack,Attack2,Damage,Dead,Attack3};
using ActorMotionDurations=std::array<float,8>;
inline const char* ActorMotionName(ActorMotion motion){
    static const char* names[]={"idle","walk","run","attack","attack2","damage","dead","attack3"};return names[unsigned(motion)];
}
struct ActorMotionSample {ActorMotion motion=ActorMotion::Idle;double seconds=0;bool loop=true;};
// Each received event has its own clock, even if the clip name is unchanged.
// Temporarily leaving the view does not restart its one-shot pose.
ActorMotionSample SampleActorMotion(const net::GameActor&,const net::GameActorPose&,std::uint32_t now,
                                   const ActorMotionDurations& originalDurations);

struct RemoteClassSkillSample {unsigned skill;double seconds;float heading;};
std::optional<RemoteClassSkillSample> SampleRemoteClassSkill(const net::GameActor&,const net::GameActorPose&,
                                                            std::uint32_t now);
}
