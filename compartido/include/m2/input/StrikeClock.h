#pragma once
#include <cmath>
#include <cstdint>
namespace m2::input {
// One explicit swing. A stalled/backgrounded frame cannot produce a late hit.
class StrikeClock {
public:
    bool Start(std::uint32_t victim,double now,double duration,double impact){
        if(active_||!victim||!std::isfinite(now)||now<0||!std::isfinite(duration)||duration<=0||duration>5||
           !std::isfinite(impact)||impact<=0||impact>=duration)return false;
        victim_=victim;started_=now;duration_=duration;impact_=impact;active_=true;consumed_=false;return true;
    }
    bool Tick(double now,bool eligible){
        if(!active_)return false;
        if(!eligible||!std::isfinite(now)||now<started_){Cancel();return false;}
        const auto elapsed=now-started_;
        if(elapsed>=duration_){Cancel();return false;}
        if(!consumed_&&elapsed>=impact_){consumed_=true;return elapsed<=impact_+.2;}
        return false;
    }
    void Cancel(){active_=false;consumed_=false;victim_=0;}
    bool Active()const{return active_;}
    std::uint32_t Victim()const{return victim_;}
private:
    bool active_=false,consumed_=false;
    std::uint32_t victim_=0;
    double started_=0,duration_=0,impact_=0;
};
}
