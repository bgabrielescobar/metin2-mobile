#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
namespace m2::world {
using ShadowMatrix=std::array<float,16>;
struct DynamicShadowConfig {
    unsigned size=512,border=1;
    float extent=2550,nearPlane=1,farPlane=15000;
    std::array<float,3> lightOffset{-2165,-1250,4330},color{128.f/255,128.f/255,128.f/255};
    float radius=2500;
};
struct DynamicShadowProjection {ShadowMatrix view{},clip{},texture{};};
bool ValidDynamicShadow(const DynamicShadowConfig&);
bool DecodeDynamicShadow(const void*,std::size_t,DynamicShadowConfig&,std::string&);
bool BuildDynamicShadow(const DynamicShadowConfig&,std::array<float,3> focus,DynamicShadowProjection&);
bool DynamicShadowCaster(std::array<float,3> main,std::array<float,3> actor,float radius,bool alive=true);
std::array<float,3> TransformShadow(const ShadowMatrix&,std::array<float,3>);
struct ShadowPixels {std::uint32_t dark=0,hash=0;std::uint64_t sumX=0,sumY=0;bool whiteBorder=false;};
bool MeasureShadowPixels(const void* rgba,std::size_t,const DynamicShadowConfig&,ShadowPixels&);
}
