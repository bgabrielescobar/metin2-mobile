#include <m2/world/FogEnvironment.h>
#include <algorithm>
#include <cmath>
#include <cstring>
namespace m2::world {
bool ValidFog(const FogEnvironment& f){
    if(f.mode!=FogMode::Disabled&&f.mode!=FogMode::Exponential&&f.mode!=FogMode::Linear)return false;
    for(float c:f.color)if(!std::isfinite(c)||c<0||c>1)return false;
    return std::isfinite(f.density)&&f.density>=0&&f.density<=.01f&&
        std::isfinite(f.nearDistance)&&std::isfinite(f.farDistance)&&f.nearDistance>=0&&f.farDistance>f.nearDistance&&f.farDistance<=1000000;
}
bool DecodeFogEnvironment(const void* data,std::size_t size,FogEnvironment& out,std::string& error){
    out={};error.clear();if(!data||size!=36||std::memcmp(data,"M2FOG001",8)){error="Recurso de niebla incompatible";return false;}
    const auto* bytes=static_cast<const std::uint8_t*>(data);unsigned at=8;
    auto integer=[&](){std::uint32_t v=0;for(unsigned k=0;k<4;++k)v|=std::uint32_t(bytes[at++])<<(8*k);return v;};
    auto number=[&](){auto bits=integer();float v;std::memcpy(&v,&bits,4);return v;};
    FogEnvironment f;f.mode=static_cast<FogMode>(integer());for(auto& c:f.color)c=number();f.density=number();f.nearDistance=number();f.farDistance=number();
    if(!ValidFog(f)){error="Valores de niebla fuera de límites";return false;}out=f;return true;
}
float FogVisibility(const FogEnvironment& f,float distance){
    if(!ValidFog(f)||f.mode==FogMode::Disabled||!std::isfinite(distance))return 1;
    distance=std::max(0.f,distance);
    if(f.mode==FogMode::Exponential)return std::exp(-f.density*distance);
    return std::clamp((f.farDistance-distance)/(f.farDistance-f.nearDistance),0.f,1.f);
}
}
