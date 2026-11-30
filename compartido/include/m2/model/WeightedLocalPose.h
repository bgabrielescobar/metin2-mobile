#pragma once
#include <m2/model/LocalPose.h>

namespace m2::model {
struct WeightedLocalControl {
    const LocalPoseAnimation* clip=nullptr;
    FrameSample sample;
    float weight=0;
};
struct SkeletalPose {
    std::vector<Matrix4> world,composite;
};
// Evaluate up to 64 independently sampled controls on the same skeleton.
// The first active orientation on each bone anchors quaternion signs. Missing
// tracks contribute no weight. An empty control list evaluates the rest pose.
// Reference supplies the rest pose and binding; it is not a contributing clip.
bool SampleLocalControls(const LocalPoseAnimation& reference,
                         const std::vector<WeightedLocalControl>&,
                         SkeletalPose&,std::string&);
}
