#pragma once
#include <m2/effects/FlatEffect.h>

namespace m2::effects {
struct EffectVertex {float x,y,z,u,v;};
struct EffectMesh {
    std::vector<std::vector<EffectVertex>> frames;
};
struct EffectMeshCue {double start;std::array<float,3> offset;};
struct EffectMeshInstance {
    const std::vector<EffectVertex>* vertices;
    std::array<float,3> offset;
    std::array<float,4> tint{1,1,1,1};
};
inline constexpr double StrikeEffectEvent=.943590,StrikeMeshFrameDelay=.007;
inline constexpr std::array<EffectMeshCue,3> StrikeMeshCues{{
    {0.,{0,0,0}},
    {.044,{0,-209.577682f,0}},
    {.100,{0,-407.930389f,0}}
}};
inline constexpr float StrikeEffectForward=-100.f;

inline constexpr unsigned MaxEffectMeshIndices=2048;
// Read the original EffectData (MDE v1) format directly.
bool DecodeEffectMeshParts(const void*,std::size_t,std::vector<EffectMesh>&,std::string&);
bool DecodeEffectMesh(const void*,std::size_t,EffectMesh&,std::string&);
std::vector<EffectMeshInstance> SampleStrikeMeshes(const EffectMesh&,double motionSeconds);
}
