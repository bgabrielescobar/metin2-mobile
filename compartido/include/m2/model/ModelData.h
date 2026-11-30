#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace m2::model {
inline constexpr std::size_t DefaultModelByteLimit=64u*1024u*1024u;
struct TexCoord { float u=0,v=0; };
struct PoseVertex { float x=0,y=0,z=0,nx=0,ny=0,nz=1; };
struct MaterialRange {
    std::uint32_t firstIndex=0,indexCount=0;
    // Relative exported texture name, not an absolute original PC path.
    // Empty means the original material has no diffuse texture.
    std::string texture;
};
struct ModelData {
    std::uint32_t vertexCount=0,frameCount=0;
    float fps=0,duration=0;
    std::vector<TexCoord> texCoords;
    std::vector<std::uint32_t> indices;
    std::vector<MaterialRange> materials;
    // Frame-major order, vertexCount records per sampled real source frame.
    std::vector<PoseVertex> poses;
    float minX=0,minY=0,minZ=0,maxX=0,maxY=0,maxZ=0;
    // A genuine SDK one-shot endpoint, even when it resembles the first pose.
    bool completeEndpoint=false;
};
struct FrameSample { std::uint32_t first=0,second=0;float alpha=0; };

// M2MODEL v1: 48-byte LE header, UVs, uint32 indices, material ranges/names,
// then frame-major position/normal records sampled offline from original GR2.
// Failure leaves output empty. No Granny or platform API is required here.
bool DecodeModel(const void* bytes,std::size_t size,ModelData& output,
                 std::string& error,std::size_t maxBytes=DefaultModelByteLimit,const std::atomic_bool* cancelled=nullptr);
// Select adjacent baked frames using exact source duration, looping at its end.
// This interpolates real sampled animation; it does not synthesize motion.
bool SampleFrames(const ModelData&,double seconds,FrameSample& output);
// Caller-owned timeline for body, shadow and attachment tracks. Non-looping
// tracks stop just before the wrap point to retain legacy endpoint sampling.
bool SampleExternalFrames(std::uint32_t frames,float duration,double seconds,bool loop,FrameSample& output);
}
