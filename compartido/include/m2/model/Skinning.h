#pragma once
#include <m2/model/ModelData.h>
#include <array>
namespace m2::model {
struct SkinVertex {
    PoseVertex bind;
    TexCoord uv;
    std::array<std::uint8_t,4> weights{};
    std::array<std::uint16_t,4> bones{};
};
struct SkinMesh {
    std::uint32_t boneCount=0;
    std::vector<SkinVertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<MaterialRange> materials;
};
struct BoneAnimation {
    std::uint32_t frames=0,bones=0;
    float fps=0,duration=0;
    // Frame-major column-major composite (inverse bind -> animated) matrices.
    std::vector<std::array<float,16>> matrices;
    bool completeEndpoint=false;
};
// M2SKIN v1: 32-byte LE header, 44 bytes/weighted vertex, indices/materials.
// M2BONES v1: 32-byte LE header, frames*bones*64 bytes. No SDK/platform code.
// Every failure empties output. Serialized data and reconstruction are bounded.
bool DecodeSkinMesh(const void*,std::size_t,SkinMesh&,std::string&);
bool DecodeBoneAnimation(const void*,std::size_t,BoneAnimation&,std::string&);
// Rebuild the existing GPU-ready sampled format once at equipment load time.
// Keeps original frame count, durations and interpolation. No per-draw skinning.
bool BakeSkinAnimation(const SkinMesh&,const BoneAnimation&,ModelData&,std::string&);
// One CPU-skinned frame for the local skeleton renderer. Failure clears output.
bool DeformSkinPose(const SkinMesh&,const std::vector<std::array<float,16>>&,
                    std::vector<PoseVertex>&,std::string&);
}
