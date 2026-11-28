#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>
namespace m2::model {
inline constexpr std::array<const char*,4> BowLocomotionClips{"idle_bow","idle_bow_alt","walk_bow","run_bow"};
inline constexpr std::array<const char*,5> BowSkeletonClips{"attack_bow","idle_bow","idle_bow_alt","walk_bow","run_bow"};
inline bool IsBowLocomotion(std::string_view clip){
    for(auto name:BowLocomotionClips)if(clip==name)return true;
    return false;
}
enum class BowGait {Idle,Walk,Run};
struct BowLocomotionFrame {const char* clip=nullptr;double seconds=0,blend=.15;bool changed=false;};
// PC registers WAIT variants with weights 70/30 and queues the next WAIT with a 0.5 s blend.
// The caller supplies the original GR2 durations and a random integer in [0,99].
class BowLocomotion {
public:
    void Reset(){active_=false;}
    template<typename Roll>
    BowLocomotionFrame Sample(BowGait gait,double now,const std::array<double,2>& idleDurations,
                              std::uint32_t generation,Roll roll){
        if(!std::isfinite(now)||now<0||!std::isfinite(idleDurations[0])||!std::isfinite(idleDurations[1])||
           idleDurations[0]<=0||idleDurations[1]<=0){Reset();return {};}
        const bool entry=!active_||generation!=generation_||gait!=gait_||now<started_;
        const bool repeat=!entry&&gait==BowGait::Idle&&now-started_>=idleDurations[variant_];
        if(entry||repeat){
            active_=true;gait_=gait;generation_=generation;started_=now;
            if(gait==BowGait::Idle)variant_=unsigned(roll())%100>=70?1:0;
        }
        const auto index=gait==BowGait::Idle?variant_:gait==BowGait::Walk?2:3;
        return {BowLocomotionClips[index],now-started_,repeat?.5:.15,entry||repeat};
    }
private:
    bool active_=false;BowGait gait_=BowGait::Idle;unsigned variant_=0;
    std::uint32_t generation_=0;double started_=0;
};
}
