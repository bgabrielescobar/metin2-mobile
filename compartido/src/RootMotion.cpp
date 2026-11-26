#include <m2/model/RootMotion.h>
#include <cmath>
#include <cstdint>
#include <cstring>
namespace m2::model {
namespace {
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
}
