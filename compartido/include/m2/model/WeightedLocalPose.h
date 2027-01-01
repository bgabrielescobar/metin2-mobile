#pragma once
#include <m2/model/LocalPose.h>
#include <memory>
#include <string_view>

namespace m2::model {
struct WeightedLocalControl {
    const LocalPoseAnimation* clip=nullptr;
    FrameSample sample;
    float weight=0;
    // Optional multiplier for each bone in skeleton order. Zero excludes the
    // local track, while descendants still inherit their parent's world pose.
    std::shared_ptr<const std::vector<float>> boneWeights;
};
struct SkeletalPose {
    std::vector<Matrix4> world,composite;
};
struct BoneSocket {
    std::size_t index=static_cast<std::size_t>(-1);
    Matrix4 offset{};
};
// Resolve once against the skeleton used to evaluate poses for this socket.
bool BindBoneSocket(const std::vector<SkeletonBone>& skeleton,std::string_view bone,
                    const LocalTransform& offset,BoneSocket& output,std::string& error);
// Returns the socket in skeleton space. Apply the actor transform separately.
// Use the same skeleton as BindBoneSocket, with identical bone order.
bool SampleBoneSocket(const SkeletalPose& pose,const BoneSocket& socket,Matrix4& output);
bool ValidBoneWeights(const std::vector<float>& weights,std::size_t boneCount);
struct BoneBranchWeight {
    std::string_view bone;
    float weight;
};
// Roots start at defaultWeight. An override changes the named bone and all
// descendants until a closer override is found. Rule order does not matter.
// Unknown or ambiguous names, repeated overrides and invalid input clear output.
bool BuildBoneWeights(const std::vector<SkeletonBone>& skeleton,float defaultWeight,
                      const std::vector<BoneBranchWeight>& overrides,
                      std::vector<float>& output,std::string& error);
// Evaluate up to 64 independently sampled controls on the same skeleton.
// The first active orientation on each bone anchors quaternion signs. Missing
// tracks contribute no weight. An empty control list evaluates the rest pose.
// Reference supplies the rest pose and binding; it is not a contributing clip.
bool SampleLocalControls(const LocalPoseAnimation& reference,
                         const std::vector<WeightedLocalControl>&,
                         SkeletalPose&,std::string&);
}
