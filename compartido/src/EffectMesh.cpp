#include <m2/effects/EffectMesh.h>
#include <cmath>
#include <cstring>
#include <utility>

namespace m2::effects {
namespace {
unsigned U32(const unsigned char* p){
    return unsigned(p[0])|(unsigned(p[1])<<8)|(unsigned(p[2])<<16)|(unsigned(p[3])<<24);
}
float F32(const unsigned char* p){
    const auto bits=U32(p);
    float value;
    std::memcpy(&value,&bits,sizeof(value));
    return value;
}
bool FiniteBound(float value,float limit){return std::isfinite(value)&&std::abs(value)<=limit;}
}
namespace {
bool DecodeParts(const void* bytes,std::size_t size,unsigned maxParts,unsigned maxIndices,
                 std::vector<EffectMesh>& out,std::string& error){
    out.clear();
    error.clear();
    const auto fail=[&](){error="Malla original de efecto incompatible";return false;};
    constexpr std::size_t header=19,partHeader=172;
    if(!bytes||size<header||size>2*1024*1024)return fail();
    const auto* data=static_cast<const unsigned char*>(bytes);
    if(std::memcmp(data,"EffectData",11))return fail();
    const auto parts=U32(data+11),frames=U32(data+15);
    if(!parts||parts>maxParts||!frames||frames>256)return fail();
    std::size_t offset=header;
    std::vector<EffectMesh> meshes(parts);
    for(auto& mesh:meshes){
        if(size-offset<partHeader)return fail();
        const auto* part=data+offset;
        const auto positions=U32(part+160),indices=U32(part+164),uvs=U32(part+168);
        // The original Assassin arrow has 547 UV coordinates (53 positions).
        if(!positions||positions>512||!indices||indices%3||indices>maxIndices||!uvs||uvs>2048)return fail();
        offset+=partHeader;
        const std::size_t stride=4+12*positions+8*indices+8*uvs;
        if(size-offset<stride*frames)return fail();
        mesh.frames.resize(frames);
        for(auto& outFrame:mesh.frames){
            const auto* frame=data+offset;
            offset+=stride;
            if(!std::isfinite(F32(frame)))return fail();
            const auto* vertices=frame+4;
            const auto* positionIndices=vertices+12*positions;
            const auto* texcoords=positionIndices+4*indices;
            const auto* texcoordIndices=texcoords+8*uvs;
            outFrame.reserve(indices);
            for(unsigned i=0;i<indices;++i){
                const auto v=U32(positionIndices+4*i),uv=U32(texcoordIndices+4*i);
                if(v>=positions||uv>=uvs)return fail();
                const EffectVertex vertex{F32(vertices+12*v),F32(vertices+12*v+4),F32(vertices+12*v+8),
                                          F32(texcoords+8*uv),1.f-F32(texcoords+8*uv+4)};
                if(!FiniteBound(vertex.x,16384)||!FiniteBound(vertex.y,16384)||!FiniteBound(vertex.z,16384)||
                   !FiniteBound(vertex.u,32)||!FiniteBound(vertex.v,32))return fail();
                outFrame.push_back(vertex);
            }
        }
    }
    if(offset!=size)return fail();
    out=std::move(meshes);
    return true;
}
}
bool DecodeEffectMesh(const void* bytes,std::size_t size,EffectMesh& out,std::string& error){
    out={};
    std::vector<EffectMesh> parts;
    if(!DecodeParts(bytes,size,1,768,parts,error))return false;
    out=std::move(parts.front());
    return true;
}
bool DecodeEffectMeshParts(const void* bytes,std::size_t size,std::vector<EffectMesh>& out,std::string& error){
    return DecodeParts(bytes,size,24,MaxEffectMeshIndices,out,error);
}
std::vector<EffectMeshInstance> SampleStrikeMeshes(const EffectMesh& mesh,double seconds){
    std::vector<EffectMeshInstance> instances;
    if(mesh.frames.empty()||!std::isfinite(seconds))return instances;
    for(const auto& cue:StrikeMeshCues){
        const double age=seconds-(StrikeEffectEvent+cue.start);
        if(age<0||age>=StrikeMeshFrameDelay*mesh.frames.size())continue;
        const auto frame=static_cast<std::size_t>(age/StrikeMeshFrameDelay);
        if(frame<mesh.frames.size())instances.push_back({&mesh.frames[frame],cue.offset});
    }
    return instances;
}
}
