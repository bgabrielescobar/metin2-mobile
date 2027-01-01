#pragma once
#include <cstdint>
#include <optional>

namespace m2::input {
// Android event time and NDK steady_clock use the same monotonic clock.
// Only date the tap. Impact, recovery and motion validation keep their own clocks.
inline std::optional<double> StrikeTouchTime(std::int64_t eventNs,std::int64_t startNs,
                                             std::int64_t nowNs,double modelStart,double speed){
    if(eventNs<=0||eventNs<startNs||startNs<0||eventNs>nowNs)return std::nullopt;
    return modelStart+double(eventNs-startNs)*1.e-9*speed;
}
}
