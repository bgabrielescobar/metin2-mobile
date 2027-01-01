#pragma once
#include <cstdint>

namespace m2::world {
// Keep input, simulation and terrain running every frame. Only reuse a valid
// shadow map at a stationary projection and never for two consecutive frames.
struct ShadowCadence {
    unsigned slow=0, fast=0;
    bool limited=false, reused=false;
    std::uint64_t frames=0, over33=0, over50=0, over100=0, peakUs=0, reuses=0, pressureFrames=0;

    // Keep discontinuities separate from pacing statistics and shadow policy.
    std::uint64_t stalls=0,stallPeakUs=0;
    bool Step(std::int64_t us, bool canReuse) {
        if(us>1000000){
            ++stalls;
            if(std::uint64_t(us)>stallPeakUs)stallPeakUs=std::uint64_t(us);
        }
        if(us<=0 || us>1000000){
            slow=fast=0;
            limited=reused=false;
            return false;
        }
        ++frames;
        over33+=us>33333;
        over50+=us>50000;
        over100+=us>100000;
        if(std::uint64_t(us)>peakUs)peakUs=std::uint64_t(us);
        if(us>22000){
            fast=0;
            if(slow<4)++slow;
            if(slow==4)limited=true;
        }else{
            if(slow) --slow;
            if(us<19000){
                if(fast<30)++fast;
                if(fast==30)limited=false;
            }else fast=0;
        }
        pressureFrames+=limited;
        reused=limited && canReuse && !reused && us<80000;
        reuses+=reused;
        return reused;
    }
};
}
