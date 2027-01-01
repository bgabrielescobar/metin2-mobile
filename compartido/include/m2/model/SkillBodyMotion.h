#pragma once
#include <m2/model/AttachmentPose.h>
#include <m2/net/OffensiveSkill.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace m2::model {
struct SkillBodyPose {
    float forward=0,side=0,lift=0,turn=0,lean=0,bank=0;
};
struct SkillBodyMotion {
    unsigned id;
    SkillBodyPose windup,followThrough;
    unsigned strikeMs,settleMs;
};
// Original body motion layered over the resident model's idle animation.
// Distances are in model units and angles in degrees.
inline constexpr std::array<SkillBodyMotion,5> SkillBodyMotions{{
    {net::AmbushSkillId,       {-10,-9,4,-28,-5,-5}, {42,13,7,30,12,8}, 55,180},
    {net::FireArrowSkillId,    {-14,5,3,-18,-6,3},   {-8,-4,5,7,-8,-4}, 76,235},
    {net::FlyingTalismanSkillId,{-3,8,4,-12,-6,-5},  {11,12,11,23,6,8}, 92,280},
    {net::LightningShotSkillId,{-9,-2,4,15,-5,3},    {17,-9,6,-17,10,-8}, 48,200},
    {net::HealingSkillId,      {-8,0,7,-9,-12,2},    {12,1,13,12,6,-2},   74,245}
}};

inline SkillBodyPose BlendSkillBodyPose(const SkillBodyPose& from,const SkillBodyPose& to,float t){
    t=std::clamp(t,0.f,1.f);
    const float weight=t*t*(3-2*t);
    const auto blend=[weight](float a,float b){return a+(b-a)*weight;};
    return {blend(from.forward,to.forward),blend(from.side,to.side),blend(from.lift,to.lift),
        blend(from.turn,to.turn),blend(from.lean,to.lean),blend(from.bank,to.bank)};
}
inline std::optional<SkillBodyPose> SampleSkillBodyMotion(unsigned id,std::uint32_t ageMs,unsigned readyMs,
                                                        std::optional<std::uint32_t> releaseAgeMs){
    for(const auto& motion:SkillBodyMotions){
        if(motion.id!=id)continue;
        const auto windup=[&](std::uint32_t elapsed){
            return BlendSkillBodyPose({},motion.windup,float(elapsed)/std::max(1u,readyMs));
        };
        if(!releaseAgeMs)return windup(ageMs);
        const auto elapsed=*releaseAgeMs;
        if(elapsed<motion.strikeMs)return BlendSkillBodyPose(windup(ageMs>=elapsed?ageMs-elapsed:0),
            motion.followThrough,float(elapsed)/motion.strikeMs);
        if(elapsed-motion.strikeMs<motion.settleMs)return BlendSkillBodyPose(motion.followThrough,{},
            float(elapsed-motion.strikeMs)/motion.settleMs);
        return std::nullopt;
    }
    return std::nullopt;
}
inline Matrix4 SkillBodyTilt(const SkillBodyPose& pose){
    constexpr float radians=3.141592654f/180.f;
    const float pitch=-pose.lean*radians,roll=pose.bank*radians;
    const float cp=std::cos(pitch),sp=std::sin(pitch),cr=std::cos(roll),sr=std::sin(roll);
    return {cr,0,-sr,0, -sp*sr,cp,-sp*cr,0, cp*sr,sp,cp*cr,0, 0,0,0,1};
}
}
