#include <m2/effects/BakedEffect.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace m2::effects {
namespace {
constexpr unsigned MaxFrameParticles=128,MaxFrames=360,MaxParticleId=512;
constexpr unsigned MaxEnhancedParticleId=2048;
constexpr std::size_t HeaderBytes=24,ParticleBytesV1=52,ParticleBytesV2=56,MaxBytes=2*1024*1024;

unsigned U16(const unsigned char* p){
    return unsigned(p[0])|(unsigned(p[1])<<8);
}
unsigned U32(const unsigned char* p){
    return U16(p)|(U16(p+2)<<16);
}
float F32(const unsigned char* p){
    auto bits=U32(p);
    float value;
    std::memcpy(&value,&bits,sizeof(value));
    return value;
}
bool Range(float v,float low,float high){
    return std::isfinite(v)&&v>=low&&v<=high;
}
}

bool DecodeBakedEffect(const void* bytes,std::size_t size,BakedEffect& out,std::string& error,bool continuous){
    out={};
    error.clear();
    const auto fail=[&](){error="Secuencia de partículas incompatible";return false;};
    if(!bytes||size<HeaderBytes||size>MaxBytes)return fail();
    const auto* p=static_cast<const unsigned char*>(bytes);
    if(std::memcmp(p,"M2FXBAKE",8))return fail();
    const auto version=U32(p+8);
    if(version<1||version>3)return fail();
    const auto particleBytes=version==1?ParticleBytesV1:ParticleBytesV2;
    const auto count=U32(p+12),rate=U32(p+16),textures=U32(p+20);
    if(count<2||count>MaxFrames||rate<30||rate>120||!textures||textures>(version==3?MaxEffectTextures:8u))return fail();
    BakedEffect next;
    next.framesPerSecond=rate;
    next.textureCount=textures;
    next.frames.resize(count);
    std::size_t offset=HeaderBytes;
    std::array<unsigned,MaxEnhancedParticleId+1> birthFrames{};
    for(unsigned frameIndex=0;frameIndex<count;++frameIndex){
        auto& frame=next.frames[frameIndex];
        if(size-offset<2)return fail();
        const auto live=U16(p+offset);
        offset+=2;
        if(live>(version==1?MaxFrameParticles:MaxEffectParticles)||size-offset<live*particleBytes)return fail();
        frame.reserve(live);
        for(unsigned i=0;i<live;++i){
            const auto* row=p+offset;
            offset+=particleBytes;
            ParticleFrameEntry entry;
            entry.id=static_cast<std::uint16_t>(U16(row));
            auto& q=entry.particle;
            q.texture=row[2];
            q.modulate2x=version==3&&(row[3]&128);
            q.facing=static_cast<ParticleFacing>(version==3?row[3]&127:row[3]);
            const auto maxFacing=version==3?ParticleFacing::ThreeFaceStretch:ParticleFacing::Stretch;
            if(!entry.id||entry.id>(version==3?MaxEnhancedParticleId:MaxParticleId)||
               (!frame.empty()&&entry.id<=frame.back().id)||q.texture>=textures||
               q.facing>maxFacing||(version==1&&q.facing==ParticleFacing::Ground))return fail();
            auto& birth=birthFrames[entry.id];
            if(!birth)birth=frameIndex+1;
            q.birthFrame=birth-1;
            float* values[]={&q.x,&q.y,&q.z,&q.halfX,&q.halfY,&q.displacement[0],&q.displacement[1],&q.displacement[2],
                             &q.color[0],&q.color[1],&q.color[2],&q.color[3]};
            for(unsigned k=0;k<12;++k)*values[k]=F32(row+4+k*4);
            if(version>=2){
                q.rotation=F32(row+52);
                if(!Range(q.rotation,version==3?-720.f:-360.f,version==3?720.f:360.f))return fail();
            }
            if(!Range(q.x,-10000,10000)||!Range(q.y,-10000,10000)||!Range(q.z,-10000,10000)||
               !Range(q.halfX,0,2048)||!Range(q.halfY,0,2048))return fail();
            for(auto d:q.displacement)if(!Range(d,-1000,1000))return fail();
            for(auto c:q.color)if(!Range(c,0,1))return fail();
            frame.push_back(entry);
        }
    }
    if(offset!=size||(!continuous&&(!next.frames.front().empty()||!next.frames.back().empty())))return fail();
    out=std::move(next);
    return true;
}

std::vector<FlatParticle> SampleBakedEffect(const BakedEffect& effect,double seconds,bool omitTransparent){
    std::vector<FlatParticle> particles;
    if(!effect.framesPerSecond||effect.frames.size()<2||!std::isfinite(seconds)||seconds<0)return particles;
    const double frame=seconds*effect.framesPerSecond;
    if(frame>=effect.frames.size()-1)return particles;
    const auto index=static_cast<std::size_t>(frame);
    const auto alpha=static_cast<float>(frame-index);
    const auto blend=[alpha](float a,float b){return a+(b-a)*alpha;};
    const auto& current=effect.frames[index];
    const auto& following=effect.frames[index+1];
    auto next=following.begin();
    particles.reserve(current.size());
    for(const auto& entry:current){
        auto q=entry.particle;
        while(next!=following.end()&&next->id<entry.id)++next;
        if(next!=following.end()&&next->id==entry.id){
            const auto& r=next->particle;
            q.x=blend(q.x,r.x);
            q.y=blend(q.y,r.y);
            q.z=blend(q.z,r.z);
            q.halfX=blend(q.halfX,r.halfX);
            q.halfY=blend(q.halfY,r.halfY);
            if(q.facing==ParticleFacing::Camera||q.facing==ParticleFacing::Vertical||q.facing==ParticleFacing::TwoFaces||q.facing==ParticleFacing::ThreeFaces)
                q.rotation+=alpha*std::remainder(r.rotation-q.rotation,360.f);
            for(unsigned j=0;j<3;++j)q.displacement[j]=blend(q.displacement[j],r.displacement[j]);
            for(unsigned j=0;j<4;++j)q.color[j]=blend(q.color[j],r.color[j]);
        }
        if(!omitTransparent||q.color[3]>0)particles.push_back(q);
    }
    return particles;
}
}
