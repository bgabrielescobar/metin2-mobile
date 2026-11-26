#pragma once
#include <array>
#include <cstddef>
#include <string>
namespace m2::model {
struct RootMotion {float duration=0;std::array<float,3> velocity{};};
// M2ROOT v1: GR2 duration and the SDK's constant forward extraction vector.
// Curved, rotating or non-planar extraction must use a different format.
bool DecodeRootMotion(const void*,std::size_t,RootMotion&,std::string& error);
double RootMotionDistance(const RootMotion&,double seconds,double speedRatio=1);
std::array<float,2> RootMotionOffset(const RootMotion&,double seconds,float heading,double speedRatio=1);
enum class RootGait {Idle,Walk,Run};
class RootMotionMixer {
public:
    bool Configure(const RootMotion& walk,const RootMotion& run);
    void Reset();
    bool Select(RootGait,double now,double speedRatio=1);
    double Distance(double now,double seconds)const;
    unsigned Controls()const{return count_;}
private:
    struct Control {RootGait gait=RootGait::Idle;double rate=1,start=0,end=0;bool fading=false,first=false;};
    void Prune(double now);
    std::array<RootMotion,2> profiles_{};
    std::array<Control,64> controls_{};
    unsigned count_=0;bool configured_=false;double lastTime_=0;
};
}
