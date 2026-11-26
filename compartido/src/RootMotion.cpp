#include <m2/model/RootMotion.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
namespace m2::model {
namespace {
constexpr double LocomotionBlendSeconds=.15;
std::uint32_t U32(const unsigned char* p){return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}
float F32(const unsigned char* p){const auto bits=U32(p);float value;std::memcpy(&value,&bits,4);return value;}
bool Valid(const RootMotion& m){return std::isfinite(m.duration)&&m.duration>0&&m.duration<=60&&
    std::isfinite(m.velocity[0])&&std::abs(m.velocity[0])<.00001f&&std::isfinite(m.velocity[2])&&std::abs(m.velocity[2])<.00001f&&
    std::isfinite(m.velocity[1])&&m.velocity[1]<=-50&&m.velocity[1]>=-1200;}
}
bool DecodeRootMotion(const void* data,std::size_t size,RootMotion& output,std::string& error){
    output={};error.clear();
    if(!data||size!=28){error="Tamaño de movimiento GR2 incompatible";return false;}
    const auto* p=static_cast<const unsigned char*>(data);
    if(std::memcmp(p,"M2ROOT\0\0",8)||U32(p+8)!=1){error="Formato de movimiento GR2 incompatible";return false;}
    RootMotion next;next.duration=F32(p+12);for(unsigned i=0;i<3;++i)next.velocity[i]=F32(p+16+i*4);
    if(!Valid(next)){error="El movimiento GR2 no es constante, frontal y plano";return false;}
    output=next;return true;
}
double RootMotionDistance(const RootMotion& motion,double seconds,double speedRatio){
    if(!Valid(motion)||!std::isfinite(seconds)||seconds<0||seconds>1||!std::isfinite(speedRatio)||speedRatio<0||speedRatio>3)return 0;
    return -double(motion.velocity[1])*seconds*speedRatio;
}
std::array<float,2> RootMotionOffset(const RootMotion& motion,double seconds,float heading,double speedRatio){
    if(!std::isfinite(heading))return {};
    const auto distance=RootMotionDistance(motion,seconds,speedRatio);const auto radians=heading*3.14159265358979323846f/180.f;
    // PC rotates negative model Y; the game coordinate Y is inverted at the render boundary.
    return {float(distance*std::sin(radians)),float(distance*std::cos(radians))};
}
void RootMotionMixer::Reset(){count_=0;configured_=false;lastTime_=0;}
bool RootMotionMixer::Configure(const RootMotion& walk,const RootMotion& run){
    Reset();if(!Valid(walk)||!Valid(run))return false;
    profiles_={walk,run};configured_=true;return true;
}
void RootMotionMixer::Prune(double now){
    unsigned kept=0;for(unsigned i=0;i<count_;++i)if(!controls_[i].fading||controls_[i].end>now)controls_[kept++]=controls_[i];
    count_=kept;
}
bool RootMotionMixer::Select(RootGait gait,double now,double speedRatio){
    if(!configured_||!std::isfinite(now)||now<0||!std::isfinite(speedRatio)||speedRatio<0||speedRatio>3||
       (gait!=RootGait::Idle&&gait!=RootGait::Walk&&gait!=RootGait::Run))return false;
    if(count_&&now<lastTime_)count_=0;
    lastTime_=now;Prune(now);
    if(count_&&controls_[count_-1].gait==gait&&(gait==RootGait::Idle||controls_[count_-1].rate==speedRatio)){
        controls_[count_-1].rate=speedRatio;return true;
    }
    if(count_==controls_.size())return false;
    const bool first=count_==0;
    if(!first){auto& old=controls_[count_-1];old.fading=true;old.start=now;old.end=now+LocomotionBlendSeconds;}
    controls_[count_++]={gait,speedRatio,now,0,false,first};return true;
}
double RootMotionMixer::Distance(double now,double seconds)const{
    if(!configured_||!count_||!std::isfinite(now)||now<lastTime_||!std::isfinite(seconds)||seconds<0||seconds>1||
       controls_[count_-1].gait==RootGait::Idle)return 0; // PC skips accumulation while WAIT is current.
    double weightSum=0,velocity=0;
    for(unsigned i=0;i<count_;++i){
        const auto& control=controls_[i];if(control.gait==RootGait::Idle)continue; // No extracted root track: absent from normalization.
        const auto t=std::clamp((now-control.start)/LocomotionBlendSeconds,0.,1.);
        const double smooth=t*t*(3-2*t),weight=control.fading?1-smooth:control.first?1:smooth;
        if(weight<.001f)continue; // GrannyTrackWeightEpsilon from the supplied PC SDK.
        const auto& motion=profiles_[control.gait==RootGait::Walk?0:1];
        weightSum+=weight;velocity+=weight*(-motion.velocity[1])*control.rate;
    }
    return weightSum>0?velocity/weightSum*seconds:0;
}
}
