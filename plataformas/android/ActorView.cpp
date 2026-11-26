#include "ActorView.h"
#include <m2/assets/TextureDecoder.h>
#include <m2/model/AnimationSet.h>
#include <algorithm>
#include <limits>
#include <set>
#include <stdexcept>

namespace {
bool Key(const std::string& name){
    return !name.empty()&&name.size()<=64&&name.front()>='a'&&name.front()<='z'&&
        std::all_of(name.begin(),name.end(),[](unsigned char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_';});
}
void Need(bool okay,const char* message){if(!okay)throw std::runtime_error(message);}
}
struct ActorView::Impl {
    std::map<std::string,std::unique_ptr<CharacterView>> models;
    ActorViewStats stats;
    m2::world::FogEnvironment fog;
    m2::world::TerrainShadowLight light;bool lightingReady=false;
    std::size_t budget;
    explicit Impl(std::size_t value):budget(std::min(value,DefaultGpuBudget)){}
};
ActorView::ActorView(std::size_t gpuBudget):impl_(new Impl(gpuBudget)){}
ActorView::~ActorView()=default;
bool ActorView::HasModel(const std::string& key)const{
    const auto found=impl_->models.find(key);return found!=impl_->models.end()&&found->second->Ready();
}
bool ActorView::HasAnimation(const std::string& key,const std::string& clip)const{
    const auto found=impl_->models.find(key);return found!=impl_->models.end()&&found->second->HasAnimation(clip);
}
bool ActorView::AddModel(const std::string& key,const Clips& clips,const TextureReader& reader,std::string& error,std::uint64_t expectedBytes,
                         const std::vector<bool>& cutouts,const std::set<std::string>* keep){
    auto& a=*impl_;error.clear();
    try{
        Need(Key(key)&&a.models.find(key)==a.models.end()&&a.models.size()<256,"Nombre o cantidad de modelos de actor inválidos.");
        Need(!clips.empty()&&clips.size()<=m2::model::AnimationSet::MaxClips,"Cantidad de animaciones de actor inválida.");
        const m2::model::ModelData* idle=nullptr;std::set<std::string> names;
        for(const auto& clip:clips){Need(names.insert(clip.first).second,"Animación de actor duplicada.");if(clip.first=="idle")idle=&clip.second;}
        Need(idle,"El actor necesita su reposo original.");
        m2::model::AnimationSet timing;
        if(!timing.Reset(*idle,error))return false;
        for(const auto& clip:clips)if(clip.first!="idle"&&!timing.Add(clip.first,clip.second,error))return false;
        const std::uint64_t geometry=idle->texCoords.size()*sizeof(m2::model::TexCoord)+idle->indices.size()*sizeof(std::uint32_t);
        const std::uint64_t poses=timing.PoseBytes();
        const auto occupied=keep?0:a.stats.totalBytes;
        Need(occupied<=a.budget&&geometry+poses<=a.budget-occupied,"Los modelos de actores exceden el presupuesto GPU.");
        const std::uint64_t remaining=a.budget-occupied-geometry-poses;
        std::uint64_t textures=0,encodedBytes=0;
        std::map<std::string,std::vector<std::uint8_t>> encoded;
        std::set<std::string> measured;
        // Measure before any GL allocation. Retain compressed bytes so the
        // actual upload sees exactly the data whose decoded size was measured.
        for(const auto& material:idle->materials)if(measured.insert(material.texture).second){
            if(material.texture.empty()){
                Need(textures<=remaining&&4<=remaining-textures,"Las texturas de actores exceden el presupuesto GPU.");textures+=4;continue;
            }
            Need(bool(reader),"No hay lector de texturas de actor.");
            auto& bytes=encoded[material.texture];
            if(!reader(material.texture,bytes,error)){if(error.empty())error="No se pudo leer la textura original del actor.";return false;}
            Need(bytes.size()<=16u*1024u*1024u&&encodedBytes+bytes.size()<=DefaultGpuBudget,"Datos de texturas de actor demasiado grandes.");
            encodedBytes+=bytes.size();m2::assets::DecodedTexture image;
            if(!m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,error,16u*1024u*1024u))return false;
            Need(textures<=remaining&&image.rgba.size()<=remaining-textures,"Las texturas de actores exceden el presupuesto GPU.");textures+=image.rgba.size();
        }
        Need(!expectedBytes||expectedBytes==geometry+poses+textures,"Tamaño gráfico del modelo distinto del catálogo.");
        const auto cached=[&encoded](const std::string& name,std::vector<std::uint8_t>& bytes,std::string& failure){
            const auto found=encoded.find(name);if(found==encoded.end()){failure="Textura de actor fuera del catálogo validado.";return false;}bytes=found->second;return true;
        };
        auto candidate=std::make_unique<CharacterView>();
        if(keep&&!MakeRoom(geometry+poses+textures,*keep)){
            error="No hay espacio para más equipo de jugadores";return false;
        }
        if(!candidate->Load(*idle,cached,error,cutouts))return false;
        Need(a.lightingReady&&candidate->SetLighting(a.light),"Falta la luz Character original del actor.");
        for(const auto& clip:clips)if(clip.first!="idle"&&!candidate->AddAnimation(clip.first,clip.second,error))return false;
        const auto& gpu=candidate->Stats();
        Need(gpu.poseBytes==poses&&gpu.textureBytes==textures&&gpu.geometryBytes==geometry,
             "Los datos GPU del actor no coinciden con el presupuesto validado.");
        // Prepare all allocating state before committing the candidate model.
        auto nextStats=a.stats;
        auto& counters=nextStats.clips[key];for(const auto& clip:clips)counters.emplace(clip.first,ActorClipDrawStats{});
        ++nextStats.models;nextStats.animations+=std::uint32_t(clips.size());nextStats.poseBytes+=poses;
        nextStats.textureBytes+=textures;nextStats.geometryBytes+=geometry;nextStats.totalBytes+=poses+textures+geometry;
        a.models.emplace(key,std::move(candidate));a.stats=std::move(nextStats);return true;
    }catch(const std::exception& cause){error=cause.what();return false;}
}
bool ActorView::MakeRoom(std::uint64_t bytes,const std::set<std::string>& protectedModels){
    auto& a=*impl_;
    if(bytes>a.budget)return false;
    const auto maximum=a.budget-bytes;
    for(auto it=a.models.begin();it!=a.models.end()&&a.stats.totalBytes>maximum;){
        if(protectedModels.count(it->first)){++it;continue;}
        const auto& stats=it->second->Stats();
        --a.stats.models;
        a.stats.animations-=stats.animations;
        a.stats.poseBytes-=stats.poseBytes;
        a.stats.textureBytes-=stats.textureBytes;
        a.stats.geometryBytes-=stats.geometryBytes;
        a.stats.totalBytes-=stats.poseBytes+stats.textureBytes+stats.geometryBytes;
        a.stats.clips.erase(it->first);
        it=a.models.erase(it);
    }
    return a.stats.totalBytes<=maximum;
}
bool ActorView::Draw(const std::string& key,const std::string& clip,const std::array<float,16>& worldToClip,
                     const std::array<float,3>& position,float headingDegrees,double seconds,int width,int height,bool loop,const std::array<float,3>& tint,const std::array<float,16>* local,const m2::model::ActorPoseBlend* previous){
    auto& a=*impl_;const auto found=a.models.find(key);if(found==a.models.end())return false;
    found->second->SetFog(a.fog);
    if(!found->second->DrawAnimation(clip,worldToClip,position,headingDegrees,seconds,width,height,loop,tint,local,previous))return false;
    const auto& draw=found->second->Stats();auto& counter=a.stats.clips.at(key).at(clip);
    if(!counter.draws||counter.sampledFrame!=draw.sampledFrame)++counter.frameChanges;
    ++counter.draws;counter.sampledFrame=draw.sampledFrame;counter.interpolation=draw.interpolation;++a.stats.draws;++a.stats.lightingDraws;if(a.fog.mode!=m2::world::FogMode::Disabled)++a.stats.fogDraws;return true;
}
bool ActorView::DrawAttached(const std::string& key,const std::array<float,16>& camera,
                             const std::array<float,3>& position,float heading,const std::array<float,16>& local,
                             int width,int height,const std::array<float,3>& tint){
    auto& a=*impl_;
    const auto found=a.models.find(key);
    if(found==a.models.end())return false;
    found->second->SetFog(a.fog);
    return found->second->DrawAttached(camera,position,heading,local,width,height,tint);
}
bool ActorView::DrawShadowAttached(const std::string& key,const DynamicShadowPass& pass,
                                   const std::array<float,3>& position,float heading,const std::array<float,16>& local){
    auto& a=*impl_;
    const auto found=a.models.find(key);
    return found!=a.models.end()&&found->second->DrawShadowAttached(pass,position,heading,local);
}
const ActorViewStats& ActorView::Stats()const{return impl_->stats;}
bool ActorView::DrawShadow(const std::string& key,const std::string& clip,const DynamicShadowPass& pass,const std::array<float,3>& position,float heading,double seconds,bool loop,const std::array<float,16>* local,const m2::model::ActorPoseBlend* previous){
    auto& a=*impl_;const auto found=a.models.find(key);if(found==a.models.end()||!found->second->DrawShadowAnimation(clip,pass,position,heading,seconds,loop,local,previous))return false;++a.stats.shadowDraws;return true;
}
void ActorView::SetFog(const m2::world::FogEnvironment& f){if(m2::world::ValidFog(f))impl_->fog=f;}
bool ActorView::SetLighting(const m2::world::TerrainShadowLight& light){
    if(!m2::world::ValidTerrainShadow(light))return false;impl_->light=light;impl_->lightingReady=true;
    for(auto& model:impl_->models)if(!model.second->SetLighting(light))return false;return true;
}
void ActorView::Destroy(){impl_->models.clear();impl_->stats={};impl_->fog={};impl_->light={};impl_->lightingReady=false;}
