#pragma once
#include <array>
#include <cstddef>
#include <string>
namespace m2::world {
struct TerrainShadowLight {
    bool enabled=false;
    std::array<float,3> direction{0,0,-1},ambient{},diffuse{},materialDiffuse{1,1,1},materialAmbient{1,1,1},emissive{};
};
bool ValidTerrainShadow(const TerrainShadowLight&);
bool DecodeTerrainShadow(const void*,std::size_t,TerrainShadowLight&,std::string&);
std::array<float,2> TerrainShadowUv(float localX,float renderY);
std::array<float,3> TerrainShadowLighting(const TerrainShadowLight&,std::array<float,3> normal);
// Native two-pass multiplication: ZERO/SRCCOLOR and white shadow-pass fog.
std::array<float,3> CompositeTerrainShadow(std::array<float,3> foggedBase,std::array<float,3> texture,std::array<float,3> light,float visibility);
}
