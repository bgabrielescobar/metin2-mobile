#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace m2::world {
struct SkyBand {std::array<float,4> top{},bottom{};};
struct SkyEnvironment {
    unsigned upper=0,lower=0;
    std::array<float,3> scale{};
    std::array<float,2> cloudScale{},cloudUV{},cloudSpeed{};
    float cloudHeight=0;
    SkyBand cloudColor;
    std::vector<SkyBand> bands;
    bool textured=false;
};
struct SkyVertex {float x,y,z,r,g,b,u,v;};
// Portable, bounded derivative of the original SkyBox.cpp diffuse geometry.
// Resource decoding and mesh generation have no graphics/platform dependency.
bool DecodeSkyEnvironment(const void*,std::size_t,SkyEnvironment&,std::string&);
std::vector<SkyVertex> BuildSkyMesh(const SkyEnvironment&);
std::vector<SkyVertex> BuildCloudMesh(const SkyEnvironment&);
std::array<float,2> CloudOffset(const SkyEnvironment&,double seconds);
}
