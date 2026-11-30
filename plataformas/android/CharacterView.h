#pragma once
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
        DrawPass(int width,int height);
        ~DrawPass();
        DrawPass(const DrawPass&)=delete;
        DrawPass& operator=(const DrawPass&)=delete;
        bool Matches(int width,int height)const;
    private:
        int width_=0,height_=0;
        int program_=0,vao_=0,array_=0,activeTexture_=0,texture_=0,sampler_=0;
        int viewport_[4]{},depthFunction_=0;
        unsigned char depth_=0,blend_=0,cull_=0,scissor_=0,stencil_=0,discard_=0,offset_=0,depthMask_=0,colorMask_[4]{};
        float depthRange_[2]{};
    };
    using TextureReader=std::function<bool(const std::string&,std::vector<std::uint8_t>&,std::string&)>;
    using ClipModels=std::vector<std::pair<std::string,m2::model::ModelData>>;
    CharacterView();
    ~CharacterView();
    CharacterView(const CharacterView&)=delete;
    CharacterView& operator=(const CharacterView&)=delete;
    bool Load(const m2::model::ModelData&,const TextureReader&,std::string& error,const std::vector<bool>& alphaCutouts={});
    bool LoadPrepared(const m2::model::ModelData&,const ClipModels&,m2::model::AnimationSet,
                      std::map<std::string,m2::assets::DecodedTexture>&,const std::vector<bool>& alphaCutouts,
                      const CharacterView& previous,std::string& error);
    // Additional clips share the original mesh/materials and keep resident
    // pose buffers. Switching does not decode or recreate any texture.
    bool AddAnimation(const std::string& name,const m2::model::ModelData&,std::string& error);
    // Local protagonist only: original Ninja bow attack and locomotion clips.
    bool ConfigureBowSkeleton(const m2::model::SkinMesh&,
                              std::map<std::string,m2::model::LocalPoseAnimation>,std::string&);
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
                         std::string& error);
    enum class GeometryBuffer { TexCoords, Indices };
    bool UploadGeometryChunk(GeometryBuffer,const m2::model::ModelData&,std::size_t offset,std::size_t bytes,
                             std::string& error);
    bool UploadTextureRows(const m2::assets::DecodedTexture&,unsigned firstRow,unsigned rows,
                           unsigned& texture,std::string& error);
    bool FinishPreparedMaterials(const std::vector<m2::model::MaterialRange>&,
                                 const std::map<std::string,unsigned>& textures,const std::vector<bool>& cutouts,
                                 std::string& error);
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
