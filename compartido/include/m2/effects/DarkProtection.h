#pragma once
#include <array>
#include <cmath>
#include <cstddef>

namespace m2::effects {
inline constexpr double DarkProtectionCastEvent=.335766;
inline constexpr double DarkProtectionCastDuration=2.62;
inline constexpr double DarkProtectionMeshDelay=.02;
inline constexpr std::array<float,3> DarkProtectionMeshOffset{0.f,3.424f,110.306f};
inline constexpr std::array<float,4> DarkProtectionMeshTint{.321569f,.321569f,.321569f,.278351f};

inline double DarkProtectionAuraTime(unsigned layer,double elapsed){
    constexpr std::array<double,5> periods{1.,2.,1.,.1,.3};
    constexpr std::array<double,5> starts{1.,2.152,1.,.4,.6};
    const auto start=starts[layer];
    const auto period=periods[layer];
    return elapsed<start+period?elapsed:start+std::fmod(elapsed-start,period);
}
}
