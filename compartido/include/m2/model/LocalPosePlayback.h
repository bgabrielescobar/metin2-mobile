#pragma once
#include <m2/model/WeightedLocalPose.h>

namespace m2::model {
class LocalPosePlayback {
public:
    // Clips are borrowed and must stay alive and unchanged until removed or Reset.
    // Playing a clip again creates a fresh control. A zero fade cuts to it.
    // An empty bone mask gives every track full influence.
    bool Play(const LocalPoseAnimation& clip,double now,double fadeSeconds,double rate,
              std::vector<float> boneWeights={});
    // Changes only the current control. Rate zero pauses its clip clock while
    // fades continue on the caller's clock. Timeline changes are monotonic.
    bool SetRate(double now,double rate);
    bool Sample(double now,std::vector<WeightedLocalControl>& output)const;
    // Samples the timeline and builds the world and skinning matrices together.
    bool Evaluate(const LocalPoseAnimation& reference,double now,SkeletalPose& output,std::string& error)const;
    void Reset();

private:
    struct Control {
        const LocalPoseAnimation* clip=nullptr;
        double clockAnchor=0,phaseAtAnchor=0,rate=1,fadeStarted=0,fadeDuration=0;
        float from=0,to=1;
        std::shared_ptr<const std::vector<float>> boneWeights;
        float Weight(double now)const;
        bool Finished(double now)const;
        double Phase(double now)const;
    };
    std::array<Control,64> controls_{};
    std::size_t count_=0;
    double lastChange_=0;
};
}
