#pragma once
#include <m2/model/WeightedLocalPose.h>

namespace m2::model {
class LocalPosePlayback {
public:
    // Clips are borrowed and must stay alive and unchanged until removed or Reset.
    // Playing a clip again creates a fresh control. A zero fade cuts to it.
    bool Play(const LocalPoseAnimation& clip,double now,double fadeSeconds,double rate);
    bool Sample(double now,std::vector<WeightedLocalControl>& output)const;
    void Reset();

private:
    struct Control {
        const LocalPoseAnimation* clip=nullptr;
        double started=0,rate=1,fadeStarted=0,fadeDuration=0;
        float from=0,to=1;
        float Weight(double now)const;
        bool Finished(double now)const;
    };
    std::array<Control,64> controls_{};
    std::size_t count_=0;
    double lastChange_=0;
};
}
