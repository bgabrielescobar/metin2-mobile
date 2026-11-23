#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
namespace m2::world {
enum class FogMode : std::uint32_t {Disabled=0,Exponential=1,Linear=2};
struct FogEnvironment {
    FogMode mode=FogMode::Disabled;
    std::array<float,3> color{.5f,.5f,.5f};
    float density=0,nearDistance=0,farDistance=1;
};
bool ValidFog(const FogEnvironment&);
bool DecodeFogEnvironment(const void*,std::size_t,FogEnvironment&,std::string&);
// Original vertex fog uses positive camera-space forward distance.
// Visibility multiplies the surface color; the remainder is the fog color.
float FogVisibility(const FogEnvironment&,float forwardDistance);
}
