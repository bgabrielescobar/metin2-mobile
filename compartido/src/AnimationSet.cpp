#include <m2/model/AnimationSet.h>
#include <algorithm>
#include <cmath>
#include <utility>

namespace m2::model {
namespace {
bool ClipName(const std::string& name){
    return !name.empty() && name.size()<=32 && name.front()>='a' && name.front()<='z' &&
        std::all_of(name.begin(),name.end(),[](char c){return (c>='a' && c<='z') || (c>='0' && c<='9') || c=='_';});
}
bool Cancelled(const std::atomic_bool* cancelled,std::string& error){
    if(!cancelled||!cancelled->load(std::memory_order_relaxed))return false;
    error="Validación de la animación cancelada.";
    return true;
}
bool Validate(const ModelData& data,std::string& error,const std::atomic_bool* cancelled){
    if(Cancelled(cancelled,error))return false;
    if(data.vertexCount<3 || data.vertexCount>100000 || data.frameCount<2 || data.frameCount>1000 ||
       data.texCoords.size()!=data.vertexCount || data.indices.size()<3 || data.indices.size()>600000 || data.indices.size()%3 ||
       data.materials.empty() || data.materials.size()>128 || std::uint64_t(data.vertexCount)*data.frameCount!=data.poses.size() ||
       data.poses.size()>DefaultModelByteLimit/sizeof(PoseVertex) || !std::isfinite(data.fps) || data.fps<=0 || data.fps>240 ||
       !std::isfinite(data.duration) || data.duration<=0 || data.duration>3600){
        error="Datos de animación incompletos o fuera de límites.";return false;
    }
    for(const auto& uv:data.texCoords)if(!std::isfinite(uv.u) || !std::isfinite(uv.v) || std::abs(uv.u)>10000 || std::abs(uv.v)>10000){
        error="Coordenadas de textura de animación inválidas.";return false;
    }
    std::vector<bool> referenced(data.vertexCount,false);
    for(auto index:data.indices){
        if(index>=data.vertexCount){error="Índice de animación fuera de límites.";return false;}
        referenced[index]=true;
    }
    std::size_t covered=0;
    for(const auto& material:data.materials){
        if(material.firstIndex!=covered || !material.indexCount || material.indexCount%3 || material.indexCount>data.indices.size()-covered){
            error="Materiales de animación fuera de límites.";return false;
        }
        covered+=material.indexCount;
    }
    if(covered!=data.indices.size()){error="Materiales de animación incompletos.";return false;}
    std::size_t i=0;
    for(const auto& pose:data.poses){
        if((i&1023u)==0&&Cancelled(cancelled,error))return false;
        const double normal=double(pose.nx)*pose.nx+double(pose.ny)*pose.ny+double(pose.nz)*pose.nz;
        if(!std::isfinite(pose.x) || !std::isfinite(pose.y) || !std::isfinite(pose.z) || !std::isfinite(normal) ||
           std::abs(pose.x)>10000000 || std::abs(pose.y)>10000000 || std::abs(pose.z)>10000000 || normal>100 ||
           (referenced[i%data.vertexCount] && normal<1e-12)){
            error="Pose de animación inválida.";return false;
        }
        ++i;
    }
    return true;
}
AnimationClip Timing(const ModelData& data){
    const auto first=data.poses.begin(),last=data.poses.end()-data.vertexCount;
    // The Granny loop endpoint can land back on frame zero. Retain it for
    // loops, but avoid tweening back to it at the end of a one-shot attack.
    const bool repeats=!data.completeEndpoint&&data.frameCount>2&&std::equal(first,first+data.vertexCount,last,[](const PoseVertex& a,const PoseVertex& b){
        return std::abs(a.x-b.x)<.025f&&std::abs(a.y-b.y)<.025f&&std::abs(a.z-b.z)<.025f&&
               std::abs(a.nx-b.nx)<.001f&&std::abs(a.ny-b.ny)<.001f&&std::abs(a.nz-b.nz)<.001f;
    });
    return {data.frameCount,data.fps,data.duration,data.poses.size()*sizeof(PoseVertex),repeats};
}
bool SampleClip(const AnimationClip& clip,double elapsed,bool loop,FrameSample& output){
    output={};if(!std::isfinite(elapsed)||elapsed<0)return false;
    if(!loop){
        const auto last=clip.frames-(clip.repeatsFirstFrame?2u:1u);
        const double endpoint=double(clip.duration)*last/(clip.frames-1);
        if(elapsed>=endpoint){output={last-1,last,1.f};return true;}
    }
    ModelData timing;timing.frameCount=clip.frames;timing.duration=clip.duration;timing.fps=clip.fps;
    return SampleFrames(timing,elapsed,output);
}
}
AnimationSet::AnimationSet(std::size_t poseBudget):budget_(std::min(poseBudget,DefaultModelByteLimit)){}
bool AnimationSet::Reset(const ModelData& idle,std::string& error,const std::atomic_bool* cancelled){
    error.clear();if(!Validate(idle,error,cancelled))return false;
    const auto clip=Timing(idle);
    if(clip.poseBytes>budget_){error="Las poses exceden el presupuesto gráfico del personaje.";return false;}
    AnimationSet next(budget_);
    next.geometry_=std::make_shared<const Geometry>(
        Geometry{idle.vertexCount,idle.texCoords,idle.indices,idle.materials});
    next.clips_.emplace("idle",clip);next.poseBytes_=clip.poseBytes;next.current_="idle";
    if(Cancelled(cancelled,error))return false;
    *this=std::move(next);return true;
}
bool AnimationSet::MatchesTopology(std::size_t vertices,const std::vector<std::uint32_t>& indices)const{
    return geometry_&&vertices==geometry_->vertexCount&&indices==geometry_->indices;
}
bool AnimationSet::Add(const std::string& name,const ModelData& data,std::string& error,const std::atomic_bool* cancelled){
    error.clear();
    if(!geometry_ || clips_.empty() || clips_.size()>=MaxClips || !ClipName(name) || clips_.find(name)!=clips_.end()){
        error="Nombre o cantidad de animaciones incompatible.";return false;
    }
    if(!Validate(data,error,cancelled))return false;
    const auto& geometry=*geometry_;
    bool same=MatchesTopology(data.vertexCount,data.indices) &&
        data.texCoords.size()==geometry.texCoords.size() && data.materials.size()==geometry.materials.size();
    for(std::size_t i=0;same && i<data.texCoords.size();++i)
        same=data.texCoords[i].u==geometry.texCoords[i].u && data.texCoords[i].v==geometry.texCoords[i].v;
    for(std::size_t i=0;same && i<data.materials.size();++i){
        const auto& a=data.materials[i];const auto& b=geometry.materials[i];
        same=a.firstIndex==b.firstIndex && a.indexCount==b.indexCount && a.texture==b.texture;
    }
    if(!same){error="La animación no comparte geometría, UV, índices y materiales con el personaje.";return false;}
    const auto clip=Timing(data);
    if(clip.poseBytes>budget_-poseBytes_){error="Las poses exceden el presupuesto gráfico del personaje.";return false;}
    if(Cancelled(cancelled,error))return false;
    clips_.emplace(name,clip);poseBytes_+=clip.poseBytes;return true;
}
bool AnimationSet::Select(const std::string& name,double seconds,double blendSeconds,bool loop,bool restart,double blendClock,double playbackRate){
    if(!std::isfinite(seconds)||seconds<0||!std::isfinite(blendSeconds)||blendSeconds<0||
       (blendClock!=-1&&(!std::isfinite(blendClock)||blendClock<0))||
       (playbackRate!=-1&&(!std::isfinite(playbackRate)||playbackRate<0||playbackRate>3))||
       clips_.find(name)==clips_.end())return false;
    if(name==current_&&!restart){if(playbackRate>=0)playbackRate_=playbackRate;return true;}
    previous_.clear();
    if(blendSeconds>0&&Sample(seconds,previousFrame_))previous_=current_;
    previousRate_=playbackRate_;previousElapsed_=std::max(0.,seconds-started_);
    previousLoop_=loop_;
    advancePrevious_=!previous_.empty()&&previousRate_>=0&&blendClock>=0;
    current_=name;started_=seconds;blendSeconds_=blendSeconds;loop_=loop;
    externalBlendClock_=blendClock>=0;blendStarted_=externalBlendClock_?blendClock:seconds;
    playbackRate_=playbackRate;
    ++changes_;return true;
}
bool AnimationSet::SetPlaybackRate(double rate){
    if(!CurrentClip()||!std::isfinite(rate)||rate<0||rate>3)return false;
    playbackRate_=rate;return true;
}
bool AnimationSet::InheritPlayback(const AnimationSet& source){
    const auto matches=[this,&source](const std::string& name){
        const auto* next=FindClip(name);
        const auto* prior=source.FindClip(name);
        return next&&prior&&next->frames==prior->frames&&std::abs(next->fps-prior->fps)<=.00001f&&
            std::abs(next->duration-prior->duration)<=.00001f;
    };
    if(!matches(source.current_))return false;
    current_=source.current_;
    started_=source.started_;
    loop_=source.loop_;
    playbackRate_=source.playbackRate_;
    changes_=source.changes_;
    previous_=matches(source.previous_)?source.previous_:std::string{};
    previousFrame_=source.previousFrame_;
    blendSeconds_=source.blendSeconds_;
    blendStarted_=source.blendStarted_;
    externalBlendClock_=source.externalBlendClock_;
    previousRate_=source.previousRate_;
    previousElapsed_=source.previousElapsed_;
    advancePrevious_=source.advancePrevious_;
    previousLoop_=source.previousLoop_;
    return true;
}
bool AnimationSet::SampleTransition(double seconds,FrameSample& previous,float& weight,double blendClock)const{
    if(!std::isfinite(seconds)||seconds<0)return false;
    if(externalBlendClock_&&(!std::isfinite(blendClock)||blendClock<0))return false;
    const auto elapsed=(externalBlendClock_?blendClock:seconds)-blendStarted_;
    if(previous_.empty()||!std::isfinite(elapsed)||elapsed<0||elapsed>=blendSeconds_)return false;
    const float t=float(elapsed/blendSeconds_);
    if(advancePrevious_){
        if(!SampleClip(clips_.at(previous_),previousElapsed_+elapsed*previousRate_,previousLoop_,previous))return false;
    }else previous=previousFrame_;
    weight=1.f-t*t*(3.f-2.f*t);
    return true;
}
const AnimationClip* AnimationSet::FindClip(const std::string& name)const{
    const auto found=clips_.find(name);
    return found==clips_.end()?nullptr:&found->second;
}
const AnimationClip* AnimationSet::CurrentClip()const{
    return FindClip(current_);
}
bool AnimationSet::Sample(double seconds,FrameSample& output)const{
    output={};const auto* clip=CurrentClip();if(!clip || !std::isfinite(seconds) || seconds<0)return false;
    const auto elapsed=std::max(0.0,seconds-started_);
    return SampleClip(*clip,elapsed,loop_,output);
}
}
