#pragma once
#include <m2/model/Skinning.h>
#include <m2/model/AttachmentPose.h>
namespace m2::model {
struct LocalTransform {
    unsigned flags=0;
    std::array<float,3> position{};
    std::array<float,4> orientation{0,0,0,1};
    std::array<float,9> scaleShear{1,0,0,0,1,0,0,0,1};
};
struct SkeletonBone {int parent=-1;std::string name;Matrix4 inverseBind{};LocalTransform rest;bool tracked=false;};
struct LocalPoseAnimation {
    unsigned frames=0;float fps=0,duration=0;
    std::vector<SkeletonBone> skeleton;
    std::vector<LocalTransform> transforms; // Frame-major, includes rigid identity bone.
    bool oneShot=false;
};
// M2LOCAL v3: LE header (32 bytes, last word: one-shot flag), parent/name/inverse-bind per bone,
// original rest transform and track-presence flag,
// then flags + position + quaternion + scale/shear (68 bytes) per sample.
// Hierarchy is parent-before-child. Decoding/reconstruction clear outputs on failure.
bool DecodeLocalPose(const void*,std::size_t,LocalPoseAnimation&,std::string&);
Matrix4 LocalTransformMatrix(const LocalTransform&);
bool RebuildLocalPose(const LocalPoseAnimation&,BoneAnimation&,AttachmentPose&,std::string&,
                      const std::atomic_bool* cancelled=nullptr);
struct LocalFramePose {std::vector<Matrix4> composite;std::array<Matrix4,2> hands;};
// Normalized quaternion interpolation, with equivalent signs in one hemisphere.
LocalTransform BlendLocalTransform(const LocalTransform&,const LocalTransform&,float alpha);
// Sample original local keys, blend controls before hierarchy/skin deformation.
// Missing tracks contribute no weight; below the SDK's 0.2 fill threshold,
// the original rest pose fills the remaining contribution per bone.
// previousWeight is zero for a single clip. Outputs are cleared on failure.
bool SampleLocalBlend(const LocalPoseAnimation&,const FrameSample&,
                      const LocalPoseAnimation* previous,const FrameSample&,float previousWeight,
                      LocalFramePose&,std::string&);
}
