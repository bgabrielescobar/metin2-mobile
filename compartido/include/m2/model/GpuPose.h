#pragma once
#include <m2/model/ModelData.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace m2::model {
// Static VBO format. The serialized model and CPU skinning retain float normals.
struct GpuPose {
    float x,y,z;
    std::int8_t nx,ny,nz,pad;
};
static_assert(sizeof(GpuPose)==16 && offsetof(GpuPose,nx)==12);
inline GpuPose PackPose(const PoseVertex& v){
    const float n=v.nx*v.nx+v.ny*v.ny+v.nz*v.nz;
    const float scale=n>0?127.f/std::sqrt(n):0.f;
    const auto encode=[scale](float a){return static_cast<std::int8_t>(std::round(std::clamp(a*scale,-127.f,127.f)));};
    return {v.x,v.y,v.z,encode(v.nx),encode(v.ny),encode(v.nz),0};
}
// Transfer budgets count source bytes. Upload a vertex when its last byte
// enters the window, including vertices split across consecutive calls.
template<class Write>
void PackPoseRange(const PoseVertex* source,std::size_t offset,std::size_t bytes,Write write){
    std::array<GpuPose,2048> block;
    auto first=offset/sizeof(PoseVertex);
    const auto end=(offset+bytes)/sizeof(PoseVertex);
    while(first<end){
        const auto count=std::min(block.size(),end-first);
        for(std::size_t i=0;i<count;++i)block[i]=PackPose(source[first+i]);
        write(first*sizeof(GpuPose),count*sizeof(GpuPose),block.data());
        first+=count;
    }
}
}
