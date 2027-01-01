#pragma once
#include <m2/model/ModelData.h>
#include <map>
#include <memory>

namespace m2::model {
struct AnimationClip {
    std::uint32_t frames=0;
    float fps=0,duration=0;
    std::size_t poseBytes=0;
    bool repeatsFirstFrame=false;
};

// CPU contract for clips that share one mesh, UV stream and material table.
// Pose data stays with the renderer; this class retains only geometry identity
// and timing. Failed additions/selections preserve the current animation.
class AnimationSet {
public:
    static constexpr std::size_t MaxClips=48;
    explicit AnimationSet(std::size_t poseBudget=DefaultModelByteLimit);
    bool Reset(const ModelData& idle,std::string& error,const std::atomic_bool* cancelled=nullptr);
    bool Add(const std::string& name,const ModelData&,std::string& error,const std::atomic_bool* cancelled=nullptr);
    bool MatchesTopology(std::size_t vertices,const std::vector<std::uint32_t>& indices)const;
    // seconds is the same monotonic clock passed to Sample. Selecting the
    // current clip is idempotent unless restart is explicitly requested.
    // An explicit blendClock uses elapsed real time for the transition while
    // seconds remains the independently scaled clip playback clock.
    bool Select(const std::string& name,double seconds,double blendSeconds=0,bool loop=true,bool restart=false,double blendClock=-1,double playbackRate=-1);
    // Metadata for an outgoing control. Current playback still uses seconds.
    bool SetPlaybackRate(double rate);
    // Keep the playback clocks when replacing a mesh with the same motions.
    bool InheritPlayback(const AnimationSet& source);
    bool Sample(double seconds,FrameSample& output)const;
    const AnimationClip* FindClip(const std::string& name)const;
    const AnimationClip* CurrentClip()const;
    const std::string& Previous()const{return previous_;}
    bool SampleTransition(double seconds,FrameSample& previous,float& weight,double blendClock=-1)const;
    const std::string& Current()const{return current_;}
    std::size_t Count()const{return clips_.size();}
    std::size_t PoseBytes()const{return poseBytes_;}
    std::uint32_t Changes()const{return changes_;}
private:
    struct Geometry {
        std::uint32_t vertexCount;
        std::vector<TexCoord> texCoords;
        std::vector<std::uint32_t> indices;
        std::vector<MaterialRange> materials;
    };
    std::size_t budget_,poseBytes_=0;
    std::shared_ptr<const Geometry> geometry_;
    std::map<std::string,AnimationClip> clips_;
    std::string current_,previous_;
    FrameSample previousFrame_;
    double started_=0,blendSeconds_=0,blendStarted_=0;
    bool externalBlendClock_=false;
    double playbackRate_=-1,previousRate_=-1,previousElapsed_=0;
    bool advancePrevious_=false;
    bool previousLoop_=true;
    bool loop_=true;
    std::uint32_t changes_=0;
};
}
