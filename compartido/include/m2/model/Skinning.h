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
bool DecodeBoneAnimation(const void*,std::size_t,BoneAnimation&,std::string&,const std::atomic_bool* cancelled=nullptr);
// Rebuild the existing GPU-ready sampled format once at equipment load time.
// Keeps original frame count, durations and interpolation. No per-draw skinning.
bool BakeSkinAnimation(const SkinMesh&,const BoneAnimation&,ModelData&,std::string&,
                       const std::atomic_bool* cancelled=nullptr);
// One CPU-skinned frame for the local skeleton renderer. Failure clears output.
bool DeformSkinPose(const SkinMesh&,const std::vector<std::array<float,16>>&,
                    std::vector<PoseVertex>&,std::string&);

// Keeps validated geometry and referenced vertices for repeated deformation.
// A failed Prepare preserves the previous mesh. Deform reuses output capacity
// and clears its contents on failure.
class PreparedSkinMesh {
public:
    bool Prepare(const SkinMesh&,std::string&);
    bool Deform(const std::vector<std::array<float,16>>&,
                std::vector<PoseVertex>&,std::string&)const;
private:
    struct Vertex {
        PoseVertex bind;
        std::array<float,4> weights{};
        std::array<std::uint16_t,4> bones{};
        unsigned influences=0;
    };
    std::uint32_t boneCount_=0;
    std::vector<Vertex> vertices_;
    std::vector<bool> drawn_;
};
}
