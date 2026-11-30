#pragma once
#include "CharacterView.h"
#include <map>
#include <memory>
#include <set>
#include <utility>

struct ActorClipDrawStats {
    std::uint64_t draws=0,frameChanges=0;
    std::uint32_t sampledFrame=0;
    float interpolation=0;
};
struct ActorViewStats {
    std::uint32_t models=0,animations=0;
    std::uint64_t draws=0,fogDraws=0,lightingDraws=0,poseBytes=0,textureBytes=0,geometryBytes=0,totalBytes=0;
    std::uint64_t shadowDraws=0;
    std::uint64_t evictions=0,evictedBytes=0;
    // Asset keys and clip names only; no actor identifiers or player names.
    std::map<std::string,std::map<std::string,ActorClipDrawStats>> clips;
};

// One resident mesh/pose/texture set per original model, shared by all of its
// visible actors. The caller owns actor lifetimes, culling and clip clocks.
// Like CharacterView, all methods are owned by the native rendering thread.
class ActorView {
public:
    using Clips=std::vector<std::pair<std::string,m2::model::ModelData>>;
    using TextureReader=CharacterView::TextureReader;
    static constexpr std::size_t DefaultGpuBudget=64u*1024u*1024u;
    explicit ActorView(std::size_t gpuBudget=DefaultGpuBudget);
    ~ActorView();
    ActorView(const ActorView&)=delete;
    ActorView& operator=(const ActorView&)=delete;
    // Requires one idle clip. Other clips must share geometry and materials.
    // With keep, room is reserved after CPU validation and may evict unprotected
    // models before upload. An impossible reservation leaves all models resident.
    // retryable is set when the context or protected residents block this load.
    bool AddModel(const std::string& key,const Clips&,const TextureReader&,std::string& error,std::uint64_t expectedBytes=0,
                  const std::vector<bool>& cutouts={},const std::set<std::string>* keep=nullptr,bool* retryable=nullptr);
    bool HasModel(const std::string& key)const;
    bool HasAnimation(const std::string& key,const std::string& clip)const;
    bool Draw(const std::string& key,const std::string& clip,const std::array<float,16>& worldToClip,
              const std::array<float,3>& position,float headingDegrees,double clipSeconds,int width,int height,bool loop=true,
              const std::array<float,3>& tint={1,1,1},const std::array<float,16>* local=nullptr,const m2::model::ActorPoseBlend* previous=nullptr);
    bool DrawAttached(const std::string& key,const std::array<float,16>& camera,const std::array<float,3>& position,
                      float heading,const std::array<float,16>& local,int width,int height,const std::array<float,3>& tint);
    bool DrawShadowAttached(const std::string& key,const DynamicShadowPass&,const std::array<float,3>& position,
                            float heading,const std::array<float,16>& local);
    const ActorViewStats& Stats()const;
    bool DrawShadow(const std::string& key,const std::string& clip,const DynamicShadowPass&,const std::array<float,3>&,float heading,double seconds,bool loop=true,const std::array<float,16>* local=nullptr,const m2::model::ActorPoseBlend* previous=nullptr);
    void SetFog(const m2::world::FogEnvironment&);
    bool SetLighting(const m2::world::TerrainShadowLight&);
    void Destroy();
    void Clear(){Destroy();}
private:
    bool MakeRoom(std::uint64_t bytes,const std::set<std::string>& protectedModels);
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
