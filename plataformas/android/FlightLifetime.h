#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <m2/effects/BakedEffect.h>

namespace m2::flight {
constexpr std::uint32_t AcceptMs=1000, TimeoutMs=6200;
constexpr unsigned MaxRemote=24;

// SampleBakedEffect interpolates adjacent frames. The final frame is a boundary.
inline std::uint32_t DurationMs(const effects::BakedEffect& track){
    const auto rate=track.framesPerSecond;
    if(!rate||track.frames.size()<2)return 0;
    return std::uint32_t(((track.frames.size()-1)*1000ull+rate-1)/rate);
}
template<std::size_t N>
std::uint32_t DurationMs(const std::array<effects::BakedEffect,N>& tracks){
    std::uint32_t duration=0;
    for(const auto& track:tracks)duration=std::max(duration,DurationMs(track));
    return duration;
}
// Remote claw flight can finish before the baked emitter leaves its
// empty lead-in. Sample only the visual track early, never advance motion.
inline double ClawEmitterAge(const effects::BakedEffect& track,double age,bool remote){
    if(!remote||age<0||!track.framesPerSecond||track.frames.size()<2)return age;
    for(std::size_t i=0;i+1<track.frames.size();++i){
        const double sample=double(i)/track.framesPerSecond;
        if(!track.frames[i].empty())return std::max(age,sample);
    }
    return age;
}
// If a frame stalls, show one in-flight sample before catching up. Do not
// shift the network timestamp or feed simulation time back into combat.
inline std::uint32_t RemoteSampleMs(std::uint32_t elapsed,bool stepped){
    return stepped?elapsed:std::min(elapsed,50u);
}
inline bool Expired(std::uint32_t now,std::uint32_t launched,bool flying,bool impacted,
                    std::uint32_t impactAt,std::uint32_t duration){
    const auto age=std::uint32_t(now-launched);
    // Retain the key until a repeated actor snapshot can no longer restart this cast.
    return age>TimeoutMs||(age>AcceptMs&&!flying&&(!impacted||std::uint32_t(now-impactAt)>=duration));
}
}

