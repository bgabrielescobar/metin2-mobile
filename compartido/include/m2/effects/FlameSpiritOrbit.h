#pragma once
#include <cmath>

namespace m2::effects {
// Use the steady portion of the baked sequence so particles straddling
// the orbit boundary keep their full lifetime.
inline double FlameSpiritOrbitTime(double elapsed){
    constexpr double loopStart=213./60.;
    constexpr double period=2.;
    return elapsed<loopStart+period?elapsed:loopStart+std::fmod(elapsed-loopStart,period);
}
}
