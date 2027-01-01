#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

// Filter only the clock for visual motion. Input, movement, hits and network
// timestamps use monotonic wall time. There is no wait on the render thread.
class WorldFrameGate {
public:
    void Reset(){*this={};}
    std::int64_t Step(std::int64_t nowUs){
        if(!valid_ || nowUs<=last_ || nowUs-last_>50000){
            Reset();
            valid_=true;
            last_=shown_=nowUs;
            return nowUs;
        }
        // An even window cancels consecutive short/long presentation pairs.
        // Keep a running sum so that each step is constant time and allocation-free.
        const auto elapsed=nowUs-last_;
        last_=nowUs;
        sum_+=elapsed-periods_[index_];
        periods_[index_]=elapsed;
        index_=(index_+1)%Window;
        count_=std::min(count_+1,Window);
        // Leave half a frame in reserve on startup. Clamp against real time,
        // including at refresh-rate changes, so delay cannot accumulate.
        const auto step=count_==1 ? std::max<std::int64_t>(1,elapsed/2)
                                  : (sum_+count_/2)/count_;
        const auto next=std::clamp(shown_+step,nowUs-20000,nowUs);
        delta_=next-shown_;
        shown_=next;
        return shown_;
    }
    std::int64_t DeltaUs()const{return delta_;}
private:
    static constexpr int Window=8;
    std::array<std::int64_t,Window> periods_{};
    std::int64_t last_=0,shown_=0,delta_=0,sum_=0;
    int index_=0,count_=0;
    bool valid_=false;
};
