#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
namespace m2::world {
struct WorldObject {
    std::uint32_t property=0;
    std::uint16_t cellX=0,cellY=0;
    std::array<float,3> position{},rotation{}; // native X,-Y,Z and yaw/pitch/roll
};
using ObjectMatrix=std::array<float,16>;
bool DecodeWorldObjects(const void*,std::size_t,std::vector<WorldObject>&,std::string&);
ObjectMatrix WorldObjectMatrix(const WorldObject&);
// Conservative world-space bounds include all eight rotated model corners.
bool WorldObjectBounds(const WorldObject&,const std::array<float,3>& minimum,
                       const std::array<float,3>& maximum,std::array<float,3>& outMin,std::array<float,3>& outMax);
}
