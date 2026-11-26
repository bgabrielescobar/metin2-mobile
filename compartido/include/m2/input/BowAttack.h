#pragma once
#include <cmath>
#include <cstdint>
namespace m2::input {
inline constexpr double NinjaBowDuration=1.; // Both original GR2 clips.
inline constexpr double NinjaBowRelease(unsigned race){return race==5?.559611:.85;}
inline constexpr unsigned NinjaBowMotion=14;
class BowAttack {
public:
    enum class Event {None,Release,Finished};
    bool Start(std::uint32_t victim,double now,unsigned race){
        if(active_||!victim||!std::isfinite(now)||now<0||(race!=1&&race!=5))return false;
        active_=true;released_=false;victim_=victim;started_=now;race_=race;return true;
    }
    Event Tick(double now,bool eligible){
        if(!active_)return Event::None;
        const auto elapsed=now-started_;
        if(!eligible||!std::isfinite(now)||elapsed<0||elapsed>=NinjaBowDuration){Cancel();return Event::Finished;}
        if(!released_&&elapsed>=NinjaBowRelease(race_)){
            if(elapsed>NinjaBowRelease(race_)+.2){Cancel();return Event::Finished;}
            released_=true;return Event::Release;
        }
        return Event::None;
    }
    void Cancel(){active_=released_=false;victim_=0;}
    bool Active()const{return active_;}
    std::uint32_t Victim()const{return victim_;}
private:
    bool active_=false,released_=false;
    std::uint32_t victim_=0;unsigned race_=0;double started_=0;
};
}
