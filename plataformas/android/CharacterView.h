#pragma once
#include "ActorUniformCache.h"
namespace m2fxgl {struct State;}
#include <m2/assets/TextureDecoder.h>
#include <m2/model/AnimationSet.h>
#include <m2/model/ModelData.h>
#include <m2/model/ActorPoseBlend.h>
#include <m2/model/LocalPose.h>
#include <map>
#include <array>
#include <m2/world/FogEnvironment.h>
#include <m2/world/TerrainShadow.h>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
struct DynamicShadowPass;
class ActorView;

struct CharacterViewStats {
    std::uint32_t vertices=0,indices=0,materials=0,frames=0;
    std::uint32_t draws=0,frameChanges=0,sampledFrame=0;
    std::uint32_t animations=0,motionChanges=0;
    // Keep poseBytes in source units for the existing transfer and admission limits.
    std::uint64_t staticPoseGpuBytes=0;
    std::uint64_t fogDraws=0,lightingDraws=0,poseBytes=0,textureBytes=0,geometryBytes=0;
    std::string motion;
    float interpolation=0,duration=0;
    std::uint64_t shadowDraws=0;std::uint32_t shadowFrame=0;
    std::uint64_t skeletonDraws=0,skeletonShadowDraws=0;
    std::uint64_t skeletonPoses=0,skeletonCacheHits=0,skeletonPoseFailures=0;
    std::uint64_t skeletonBlendTotalNs=0,skeletonDeformTotalNs=0,skeletonDeformPeakNs=0;
    std::uint64_t skeletonUploadBytes=0;
};
class CharacterView {
    struct Transition {
        unsigned buffer=0;
        m2::model::FrameSample frame{};
        float weight=0;
    };
public:
    // Use within the current frame, before replacing or resampling this model.
    class PreparedPose {
        friend class CharacterView;
        const CharacterView* owner_=nullptr;
        std::string clip_;
        m2::model::FrameSample sample_{};
        Transition transition_{};
        const std::array<m2::model::Matrix4,2>* skeletalHands_=nullptr;
    public:
        const std::string& Clip()const{return clip_;}
        const m2::model::FrameSample& Sample()const{return sample_;}
        bool SampleTransition(m2::model::FrameSample&,float& weight)const;
        bool SampleHand(unsigned hand,m2::model::Matrix4&)const;
    };
    // Keep this scope around consecutive character geometry draws only.
    class DrawPass {
    public:
        DrawPass(int width,int height,const m2fxgl::State* entry=nullptr);
        ~DrawPass();
        DrawPass(const DrawPass&)=delete;
        DrawPass& operator=(const DrawPass&)=delete;
        bool Matches(int width,int height)const;
    private:
        friend class CharacterView;
        mutable ActorUniformCache uniforms_;
        int width_=0,height_=0;
        int program_=0,vao_=0,array_=0,activeTexture_=0,texture_=0,sampler_=0;
        int viewport_[4]{},depthFunction_=0;
        unsigned char depth_=0,blend_=0,cull_=0,scissor_=0,stencil_=0,discard_=0,offset_=0,depthMask_=0,colorMask_[4]{};
        float depthRange_[2]{};
    };
    using TextureReader=std::function<bool(const std::string&,std::vector<std::uint8_t>&,std::string&)>;
    using ClipModels=std::vector<std::pair<std::string,m2::model::ModelData>>;
    using DecodedTextures=std::map<std::string,m2::assets::DecodedTexture>;
    enum class UploadProgress { Pending, Complete, Failed };
    class UploadBatch {
    public:
        explicit UploadBatch(std::uint64_t bytes=0):remaining_(bytes){}
        std::uint64_t RemainingBytes()const{return remaining_;}
        // Keep the same candidate and CPU sources throughout the upload.
        // Release CPU geometry and poses once each stream finishes uploading.
        UploadProgress Step(CharacterView&,ClipModels&,std::size_t idleIndex,DecodedTextures&,
                            const std::vector<bool>& cutouts,std::size_t maxBytes,std::string& error,const m2fxgl::State* entry=nullptr);
    private:
        std::uint64_t remaining_;
        std::size_t geometryOffset_=0,clip_=0,poseOffset_=0;
        std::map<std::string,unsigned> textures_;
        unsigned texture_=0,textureRow_=0;
        bool geometryReady_=false,materialsReady_=false;
    };
    CharacterView();
    ~CharacterView();
    CharacterView(const CharacterView&)=delete;
    CharacterView& operator=(const CharacterView&)=delete;
    bool Load(const m2::model::ModelData&,const TextureReader&,std::string& error,const std::vector<bool>& alphaCutouts={});
    bool BeginPreparedUpload(const m2::model::ModelData&,m2::model::AnimationSet,const std::vector<bool>& alphaCutouts,
                             const CharacterView& previous,std::string& error);
    bool InheritPlayback(const CharacterView& previous,std::string& error);
    // Additional clips share the original mesh/materials and keep resident
    // pose buffers. Switching does not decode or recreate any texture.
    bool AddAnimation(const std::string& name,const m2::model::ModelData&,std::string& error);
    // Local protagonist only: original Ninja bow attack and locomotion clips.
    using BowClips=std::map<std::string,m2::model::LocalPoseAnimation>;
    class PreparedBowSkeleton {
        friend class CharacterView;
        m2::model::PreparedSkinMesh skin_;
        BowClips clips_;
        std::vector<m2::model::PoseVertex> scratch_;
    };
    static bool PrepareBowSkeleton(const m2::model::SkinMesh&,BowClips,const m2::model::AnimationSet&,
                                   PreparedBowSkeleton&,std::string&,const std::atomic_bool* cancelled=nullptr);
    bool InstallBowSkeleton(PreparedBowSkeleton,std::string&);
    // Reuse the active clip sample obtained with SamplePose for these seconds.
    bool SampleSkeletalAttachment(double seconds,const m2::model::FrameSample& sample,
                                  unsigned hand,m2::model::Matrix4&)const;
    bool SampleSkeletalClipAttachment(const std::string&,const m2::model::FrameSample&,unsigned hand,m2::model::Matrix4&)const;
    bool SetAnimation(const std::string& name,double seconds=0,double blendSeconds=0,bool loop=true,bool restart=false,double playbackRate=-1);
    bool SetPlaybackRate(double rate);
    // Pin steady_clock seconds since epoch for the world's body, weapon and shadow passes.
    void SetTransitionClock(double seconds);
    const std::string& CurrentAnimation()const;
    bool SamplePose(double seconds,m2::model::FrameSample&)const;
    std::optional<PreparedPose> PreparePose(double seconds);
    std::optional<PreparedPose> PrepareAnimation(const std::string& clip,double seconds,bool loop,
                                                 const m2::model::ActorPoseBlend* previous)const;
    const std::string& PreviousAnimation()const;
    bool SampleTransition(double seconds,m2::model::FrameSample&,float& weight)const;
    bool DrawAttached(const std::array<float,16>& camera,const std::array<float,3>& position,float heading,
                      const std::array<float,16>& local,int width,int height,
                      const std::array<float,3>& tint={1,1,1},const DrawPass* pass=nullptr);
    // Camera and render-space spawn position come from TerrainView. Model
    // vertices keep their original local units; no display-only scale is used.
    // Tint is the original shadowmap.raw material color; white leaves it unchanged.
    void Draw(const std::array<float,16>& worldToClip,const std::array<float,3>& position,
              float headingDegrees,double seconds,int width,int height,
              const std::array<float,3>& tint={1,1,1},const std::array<float,16>* local=nullptr);
    bool DrawPrepared(const PreparedPose&,const std::array<float,16>& worldToClip,const std::array<float,3>& position,
                      float heading,int width,int height,const std::array<float,3>& tint,
                      const std::array<float,16>* local,const DrawPass* pass);
    // Shared actor meshes use a caller-owned clip clock. This neither selects
    // the protagonist's animation nor changes its playback start time.
    bool DrawAnimation(const std::string& name,const std::array<float,16>& worldToClip,
                       const std::array<float,3>& position,float headingDegrees,
                       double clipSeconds,int width,int height,bool loop=true,
                       const std::array<float,3>& tint={1,1,1},const std::array<float,16>* local=nullptr,
                       const m2::model::ActorPoseBlend* previous=nullptr,const DrawPass* pass=nullptr);
    bool HasAnimation(const std::string& name)const;
    bool DrawShadow(const DynamicShadowPass&,const std::array<float,3>&,float heading,const PreparedPose&,
                    const std::array<float,16>* local=nullptr);
    bool DrawShadowAttached(const DynamicShadowPass&,const std::array<float,3>&,float heading,const std::array<float,16>&);
    void SetFog(const m2::world::FogEnvironment&);
    bool SetLighting(const m2::world::TerrainShadowLight&);
    void Destroy();
    bool Ready()const;
    void Swap(CharacterView& other);
    const CharacterViewStats& Stats()const;
private:
    friend class ActorView;
    struct Program;
    using DecodedTextureReader=std::function<bool(const std::string&,m2::assets::DecodedTexture&,std::string&)>;
    // ActorView can supply a registry validated against this exact model and
    // clip list. Without one, the regular single-model path validates idle.
    bool LoadDecoded(const m2::model::ModelData&,const DecodedTextureReader&,std::string& error,
                     const std::vector<bool>& alphaCutouts,
                     m2::model::AnimationSet animations=m2::model::AnimationSet{},const ClipModels& clips={},
                     std::shared_ptr<const Program>* sharedProgram=nullptr,bool deferResources=false);
    bool UploadPoseChunk(const std::string& clip,const m2::model::ModelData&,std::size_t offset,std::size_t bytes,
                         std::string& error,bool world);
    enum class GeometryBuffer { TexCoords, Indices };
    bool UploadGeometryChunk(GeometryBuffer,const m2::model::ModelData&,std::size_t offset,std::size_t bytes,
                             std::string& error,bool world);
    bool UploadTextureRows(const m2::assets::DecodedTexture&,unsigned firstRow,unsigned rows,
                           unsigned& texture,std::string& error,bool world);
    bool FinishPreparedMaterials(const std::vector<m2::model::MaterialRange>&,
                                 const std::map<std::string,unsigned>& textures,const std::vector<bool>& cutouts,
                                 std::string& error);
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
