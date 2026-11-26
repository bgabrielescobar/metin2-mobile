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
}
