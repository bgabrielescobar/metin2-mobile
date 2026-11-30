#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace m2::world {
struct TreeVertex {
    std::array<float,3> position{};
    std::array<float,2> uv{},shadowUv{};
    std::uint32_t color=0xffffffff; // Native D3DCOLOR ARGB.
    std::int32_t leaf=-1; // SDK billboard table vec4 index; -1 is static geometry.
    std::uint32_t windMatrix=0; // Original SDK matrix index, directly 0..3.
    float windWeight=0; // 0 is rigid; M2TREE01/02 remain rigid when decoded.
};
struct TreePart {std::uint32_t first=0,count=0,texture=0,shadow=0,alpha=84;};
struct TreeLod {
    std::uint32_t firstPart=0,partCount=0;
    float maxDistance=0,leafScalar=1;
};
struct TreeGeometry {
    std::vector<TreeVertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<TreePart> parts;
    std::vector<TreeLod> levels;
    std::array<std::string,3> textures; // branch, composite, self-shadow.
    std::array<float,3> minimum{},maximum{};
    std::uint32_t tableFloats=0,pitchSamples=0;
    float pitchStep=0,leafScalar=1; // LOD0 scalar, retained for M2TREE01.
    std::vector<float> leafTables;
};
// M2TREE01 contains original LOD0. M2TREE02 adds the original discrete SDK
// levels, shared branch/frond vertices, per-level leaf scalars and limits.
// M2TREE03 adds original per-vertex wind matrix/weight and wind-safe bounds.
// Failure clears the complete output.
bool DecodeTree(const void*,std::size_t,TreeGeometry&,std::string&,const std::atomic_bool* cancelled=nullptr);
bool TreeLodLevel(const TreeGeometry&,std::array<float,3> eye,std::array<float,3> translation,unsigned& level);
// Original WIND_NONE configuration: interpolate densely sampled SDK pitch
// tables and rotate around Z for the actual view direction (toward the world).
bool TreeLeafOffsets(const TreeGeometry&,std::array<float,3> direction,std::vector<std::array<float,4>>&,unsigned level=0);
}
