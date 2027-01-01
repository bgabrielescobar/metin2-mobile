#pragma once
#include "CharacterView.h"
#include <m2/assets/TextureDecoder.h>
#include <atomic>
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
struct ActorViewMemory {
    std::uint64_t budgetBytes=0,residentBytes=0,reservedBytes=0,transferRemainingBytes=0;
};

// One resident mesh/pose/texture set per original model, shared by all of its
// visible actors. The caller owns actor lifetimes, culling and clip clocks.
// Except for CPU preparation, methods belong to the native rendering thread.
class ActorView {
    struct Reservation {
        std::uint64_t bytes=0,transferRemaining=0;
    };
public:
    using Clips=CharacterView::ClipModels;
    using TextureReader=CharacterView::TextureReader;
    static constexpr std::size_t DefaultGpuBudget=64u*1024u*1024u;
    static constexpr std::size_t MaxResidentModels=256;
    static constexpr std::size_t MaxTextureBytes=16u*1024u*1024u;
    class PreparedModel {
        friend class ActorView;
        Clips clips;
        std::size_t idleIndex=0;
        std::uint64_t geometry=0,textures=0;
        m2::model::AnimationSet animations;
        std::map<std::string,ActorClipDrawStats> counters;
        CharacterView::DecodedTextures images;
    public:
        PreparedModel()=default;
        PreparedModel(PreparedModel&&)=default;
        PreparedModel& operator=(PreparedModel&&)=default;
        std::size_t PoseBytes()const{return animations.PoseBytes();}
        std::uint64_t TransferBytes()const{return geometry+PoseBytes()+textures;}
    };
    class PendingUpload {
        friend class ActorView;
        std::string key;
        PreparedModel model;
        std::unique_ptr<CharacterView> view;
        std::shared_ptr<Reservation> reservation;
        std::size_t poseBytes=0;
        CharacterView::UploadBatch batch;
        std::vector<bool> cutouts;
    public:
        const std::string& Key()const{return key;}
    };
    using UploadProgress=CharacterView::UploadProgress;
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
    // Prepare on a worker with a thread-safe reader, then publish on the GL thread.
    static bool PrepareModel(Clips&&,const TextureReader&,PreparedModel&,std::string& error,
                             std::uint64_t expectedBytes,const std::atomic_bool& cancelled,
                             std::uint64_t budget=DefaultGpuBudget,const std::vector<bool>& cutouts={});
    bool AddPreparedModel(const std::string& key,PreparedModel,std::string& error,
                          const std::set<std::string>& keep,bool* retryable,const std::vector<bool>& cutouts={});
    std::uint64_t AvailableModelBytes(const std::set<std::string>& keep)const;
    std::unique_ptr<PendingUpload> BeginPreparedUpload(const std::string& key,PreparedModel&&,
        const std::set<std::string>& keep,std::string& error,bool* retryable,const std::vector<bool>& cutouts);
    UploadProgress StepPreparedUpload(PendingUpload&,std::size_t maxBytes,std::string& error,const m2fxgl::State* entry=nullptr);
    bool HasModel(const std::string& key)const;
    bool HasAnimation(const std::string& key,const std::string& clip)const;
    std::optional<CharacterView::PreparedPose> PrepareAnimation(const std::string& key,const std::string& clip,
        double seconds,bool loop,const m2::model::ActorPoseBlend* previous)const;
    bool DrawPrepared(const std::string& key,const CharacterView::PreparedPose&,const std::array<float,16>& worldToClip,
                      const std::array<float,3>& position,float heading,int width,int height,const std::array<float,3>& tint,
                      const std::array<float,16>* local,const CharacterView::DrawPass* pass);
    bool DrawAttached(const std::string& key,const std::array<float,16>& camera,const std::array<float,3>& position,
                      float heading,const std::array<float,16>& local,int width,int height,const std::array<float,3>& tint,
                      const CharacterView::DrawPass* pass=nullptr);
    bool DrawShadowAttached(const std::string& key,const DynamicShadowPass&,const std::array<float,3>& position,
                            float heading,const std::array<float,16>& local);
    const ActorViewStats& Stats()const;
    const CharacterViewStats* ModelStats(const std::string& key)const;
    ActorViewMemory Memory()const;
    bool DrawShadow(const std::string& key,const CharacterView::PreparedPose&,const DynamicShadowPass&,
                    const std::array<float,3>& position,float heading,const std::array<float,16>* local);
    void SetFog(const m2::world::FogEnvironment&);
    bool SetLighting(const m2::world::TerrainShadowLight&);
    void BeginFrame();
    void MarkNeeded(const std::string& key);
    std::uint64_t TrimColdModel();
    std::uint64_t TrimUnusedModels();
    void Destroy();
    void Clear(){Destroy();}
private:
    static bool PrepareModelData(const Clips&,const TextureReader&,PreparedModel&,std::string& error,
                                 std::uint64_t expectedBytes,std::uint64_t budget,const std::vector<bool>& cutouts,
                                 const std::atomic_bool* cancelled=nullptr);
    bool CanAddModel(const std::string& key,std::string& error,const std::set<std::string>* keep,bool* retryable)const;
    bool UploadModel(const std::string& key,const Clips&,PreparedModel&,std::string& error,
                     const std::vector<bool>& cutouts,const std::set<std::string>* keep,bool* retryable);
    std::unique_ptr<CharacterView> UploadModelResources(const Clips&,PreparedModel&,std::string& error,
        const std::vector<bool>& cutouts,const std::set<std::string>* keep,bool* retryable,bool deferResources);
    void PublishModel(const std::string& key,std::unique_ptr<CharacterView>,PreparedModel&,std::size_t poses);
    bool MakeRoom(std::uint64_t bytes,const std::set<std::string>& protectedModels);
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
