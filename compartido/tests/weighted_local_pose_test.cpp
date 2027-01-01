#include <m2/model/WeightedLocalPose.h>
#include <m2/model/LocalPosePlayback.h>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace m2::model;
namespace {
void Check(bool condition,const char* message){
    if(!condition)throw std::runtime_error(message);
}
void Near(float actual,float expected,const char* message){
    Check(std::abs(actual-expected)<.00001f,message);
}
LocalTransform Translation(float x,float y=0){
    LocalTransform transform;
    transform.flags=1;
    transform.position={x,y,0};
    return transform;
}
LocalPoseAnimation Fixture(float first,float second,bool trackChild){
    const Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    auto childBind=identity;
    childBind[13]=-2;
    LocalPoseAnimation clip;
    clip.frames=2;
    clip.fps=1;
    clip.duration=1;
    clip.skeleton={{-1,"base",identity,{},true},{0,"tip",childBind,Translation(0,2),trackChild}};
    clip.transforms={Translation(first),Translation(0,8),Translation(second),Translation(0,12)};
    return clip;
}

void CheckInterruptedPlayback(){
    auto first=Fixture(0,8,false);
    first.oneShot=true;
    auto second=Fixture(10,20,false);
    auto third=Fixture(20,30,false);
    LocalPosePlayback playback;
    std::vector<WeightedLocalControl> samples;
    SkeletalPose before,after;
    std::string error;

    Check(playback.Play(first,0,1,2),"Start the first control");
    Check(playback.Play(second,.25,1,.5),"Start a fade to the second control");
    Check(playback.Sample(.5,samples)&&samples.size()==2,"Two controls at first interruption");
    Check(playback.Evaluate(first,.5,before,error),"Evaluate pose before interruption");
    Check(playback.Play(third,.5,1,0),"Interrupt the fade with a paused clip");
    Check(playback.Sample(.5,samples)&&samples.size()==2,"A new clip begins at zero weight");
    Check(playback.Evaluate(first,.5,after,error),"Evaluate pose immediately after interruption");
    Check(before.world==after.world,"The interruption preserves the displayed pose");

    Check(playback.Sample(.75,samples)&&samples.size()==3,"All three controls survive the interruption");
    Near(samples[0].weight,.5f,"Older outgoing control keeps its fade schedule");
    Near(samples[0].sample.alpha,1,"Outgoing one-shot holds the terminal frame");
    Near(samples[1].weight,.1318359375f,"Interrupted fade starts at the actual weight");
    Near(samples[1].sample.alpha,.25f,"Outgoing loop keeps its own playback speed");
    Near(samples[2].sample.alpha,0,"Paused incoming control remains at frame zero");
    Check(playback.Sample(1.25,samples)&&samples.size()==2,"First control expires at its own deadline");
    Check(playback.Sample(1.5,samples)&&samples.size()==1&&samples[0].clip==&third,
          "Only the current control remains after both fades");

    Check(playback.Play(third,1.5,.25,1),"Restarting the same clip creates a separate control");
    Check(playback.Sample(1.625,samples)&&samples.size()==2,"Both instances contribute during restart");
    Near(samples[0].sample.alpha,0,"Old instance remains paused");
    Near(samples[1].sample.alpha,.125f,"New instance advances independently");
    Check(!playback.Play(first,1.25,0,1),"Reject a backwards change");
    Check(!playback.Evaluate(first,1.25,after,error)&&after.world.empty()&&after.composite.empty(),
          "Invalid timeline sample clears both matrix outputs");
    Check(playback.Sample(1.625,samples)&&samples.size()==2,"Rejected changes preserve active controls");
    Check(playback.Play(first,2,0,1),"A cut replaces every control");
    Check(playback.Sample(2,samples)&&samples.size()==1&&samples[0].clip==&first,"Cut selects only its destination");
    playback.Reset();
    Check(playback.Sample(0,samples)&&samples.empty(),"Reset permits a fresh timeline");
}

void CheckRateChanges(){
    auto outgoing=Fixture(0,8,false);
    auto incoming=Fixture(10,20,false);
    LocalPosePlayback playback;
    std::vector<WeightedLocalControl> samples;
    Check(!playback.SetRate(0,1),"Empty playback cannot change rate");
    Check(playback.Play(outgoing,0,0,.5),"Start a slow loop");
    Check(playback.Play(incoming,.25,1,1),"Start the incoming loop");
    Check(playback.Sample(.5,samples)&&samples.size()==2,"Both controls are visible before pause");
    Near(samples[1].sample.alpha,.25f,"Expected phase before pause");
    const float weightBeforePause=samples[1].weight;
    Check(playback.SetRate(.5,0),"Pause during a fade");
    Check(playback.Sample(.5,samples)&&samples.size()==2,"Pause preserves both controls");
    Near(samples[1].sample.alpha,.25f,"Pause preserves current phase");
    Near(samples[1].weight,weightBeforePause,"Pause preserves blend weight at the same time");
    Check(playback.Sample(.75,samples)&&samples.size()==2,"Fade keeps running while the clip is paused");
    Near(samples[0].sample.alpha,.375f,"Outgoing control retains its rate");
    Near(samples[1].weight,.5f,"Incoming fade uses real time");
    Near(samples[1].sample.alpha,.25f,"Paused clock holds its phase");
    Check(playback.SetRate(.75,2),"Resume at double speed");
    Check(!playback.SetRate(.74,1)&&!playback.SetRate(.8,std::numeric_limits<double>::infinity()),
          "Invalid rate changes leave the clock intact");
    Check(playback.Sample(.875,samples)&&samples.size()==2,"Sample after resume");
    Near(samples[1].sample.alpha,.5f,"Resume accumulates only unpaused time");
    Check(playback.Sample(1.125,samples)&&samples.size()==2,"Resumed loop reaches the seam");
    Near(samples[1].sample.alpha,0,"Loop wraps after changes of rate");

    auto once=incoming;
    once.oneShot=true;
    Check(playback.Play(once,2,0,1),"Start a one-shot");
    Check(playback.SetRate(2.5,2)&&playback.SetRate(3,0),"Pause after reaching the endpoint");
    Check(playback.SetRate(4,.5)&&playback.Sample(5,samples)&&samples.size()==1,
          "Sample completed one-shot after resuming");
    Near(samples[0].sample.alpha,1,"Completed one-shot keeps its endpoint at a new rate");
    Check(playback.Play(incoming,6,0,3),"Start a fast loop");
    Check(playback.Sample(std::numeric_limits<double>::max(),samples)&&samples.size()==1,
          "Finite elapsed times remain valid when scaling would overflow");
}

void CheckBoneMasks(){
    const auto locomotion=Fixture(4,8,true);
    auto gesture=Fixture(30,40,true);
    gesture.transforms[1]=Translation(0,14);
    SkeletalPose pose;
    std::string error;
    std::vector<float> weights;
    Check(BuildBoneWeights(locomotion.skeleton,0,{{"tip",1}},weights,error),"Build the gesture mask by name");
    const auto torsoOnly=std::make_shared<const std::vector<float>>(weights);
    Check(BuildBoneWeights(locomotion.skeleton,0,{{"tip",.5f}},weights,error),"Build a fractional branch mask");
    const auto partialTorso=std::make_shared<const std::vector<float>>(weights);
    Check(SampleLocalControls(locomotion,{{&locomotion,{0,1,.5f},1},{&gesture,{},1,torsoOnly}},pose,error),
          "Mix a masked gesture over a walking pose");
    Near(pose.world[0][12],6,"The gesture cannot change root locomotion");
    Near(pose.world[1][12],6,"The masked child still inherits parent locomotion");
    Near(pose.world[1][13],12,"Both tracks influence the unmasked child");
    Check(SampleLocalControls(locomotion,{{&locomotion,{0,1,.5f},1},{&gesture,{},1,partialTorso}},pose,error),
          "Fractional mask evaluates");
    Near(pose.world[1][13],17.f/1.5f,"Partial mask scales the contribution before normalization");
    const auto invalid=std::make_shared<const std::vector<float>>(1,1.f);
    Check(!SampleLocalControls(locomotion,{{&gesture,{},1,invalid}},pose,error)&&pose.world.empty(),
          "Mask size must match the skeleton");

    LocalPosePlayback playback;
    Check(playback.Play(gesture,0,0,1,*torsoOnly),"Register a mask built from the hierarchy");
    Check(!playback.Play(locomotion,.25,1,1,{1,-1}),"Invalid mask leaves playback intact");
    Check(playback.Play(locomotion,.5,1,1),"Fade from a masked control to a full clip");
    Check(playback.Evaluate(locomotion,1,pose,error),"Evaluate masked outgoing control");
    Near(pose.world[0][12],6,"The outgoing mask persists through its fade");
    Near(pose.world[1][13],12,"The outgoing control can still affect the torso");
}

void CheckBranchMaskInheritance(){
    std::vector<SkeletonBone> skeleton(8);
    skeleton[0].name="root";
    skeleton[1].name="torso"; skeleton[1].parent=0;
    skeleton[2].name="leg"; skeleton[2].parent=0;
    skeleton[3].name="arm"; skeleton[3].parent=1;
    skeleton[4].name="hand"; skeleton[4].parent=3;
    skeleton[5].name="finger"; skeleton[5].parent=4;
    skeleton[6].name="other_root";
    skeleton[7].name="head"; skeleton[7].parent=1;

    std::vector<float> weights;
    std::string error;
    const std::vector<float> expected{0,1,0,1,0,0,0,.5f};
    Check(BuildBoneWeights(skeleton,0,{{"hand",0},{"head",.5f},{"torso",1}},weights,error)&&weights==expected,
          "Nested exclusions and partial weights override the torso only in their branches");
    Check(BuildBoneWeights(skeleton,0,{{"torso",1},{"head",.5f},{"hand",0}},weights,error)&&weights==expected,
          "Branch mask meaning is independent of override order");
    Check(!BuildBoneWeights(skeleton,0,{{"missing",1}},weights,error)&&weights.empty()&&!error.empty(),
          "Unknown bone clears previous mask");
    Check(!BuildBoneWeights(skeleton,0,{{"hand",0},{"hand",1}},weights,error),"Duplicate override fails");
    Check(!BuildBoneWeights(skeleton,0,{{"arm",std::numeric_limits<float>::quiet_NaN()}},weights,error),
          "Non-finite branch weight fails");
    skeleton[6].name="torso";
    Check(!BuildBoneWeights(skeleton,0,{{"torso",1}},weights,error),"Ambiguous bone name fails");
    skeleton[6].name="other_root";
    Check(BuildBoneWeights(skeleton,.25f,{},weights,error)&&weights==std::vector<float>(8,.25f)&&error.empty(),
          "Every root and its descendants inherit the default without overrides");
    skeleton[0].parent=4;
    Check(!BuildBoneWeights(skeleton,0,{},weights,error)&&weights.empty(),"Invalid hierarchy fails");
}

void CheckBoneSocket(){
    auto first=Fixture(2,2,true);
    auto second=Fixture(6,6,true);
    constexpr float diagonal=.7071067812f;
    for(auto* clip:{&first,&second}){
        clip->transforms[0].flags|=2;
        clip->transforms[0].orientation={0,0,diagonal,diagonal};
    }

    BoneSocket socket;
    std::string error;
    Check(BindBoneSocket(first.skeleton,"tip",Translation(2),socket,error),
          "Resolve the attachment to a named joint");
    LocalPosePlayback playback;
    Check(playback.Play(first,0,0,0)&&playback.Play(second,0,1,0),"Start a blend for the attachment");
    SkeletalPose pose;
    Check(playback.Evaluate(first,.5,pose,error),"Build the shared pose for body and accessories");
    Matrix4 matrix;
    Check(SampleBoneSocket(pose,socket,matrix),"Compute the socket from the mixed world matrix");
    Near(matrix[12],-4,"The socket includes the blended root and rotated child translation");
    Near(matrix[13],2,"The local socket offset follows the bone rotation");
    Near(matrix[1],1,"The socket inherits orientation");
    Near(pose.composite[1][12],-2,"Skinning applies the inverse bind separately");

    auto invalid=Translation(0);
    invalid.position[1]=std::numeric_limits<float>::quiet_NaN();
    Check(!BindBoneSocket(first.skeleton,"tip",invalid,socket,error),"Reject a non-finite socket offset");
    Check(!SampleBoneSocket(pose,socket,matrix)&&matrix==Matrix4{},"Failed binding clears the socket and sample output");
    first.skeleton[0].name="tip";
    Check(!BindBoneSocket(first.skeleton,"tip",{},socket,error),"Reject an ambiguous attachment name");
}
}
int main(){
    try{
        auto a=Fixture(0,8,false),b=Fixture(10,10,true),c=Fixture(20,20,false);
        SkeletalPose pose;
        std::string error;
        const std::vector<WeightedLocalControl> overlap{{&a,{0,1,.5f},.4f},{&b,{0,1,.25f},.1f},{&c,{},.3f}};
        Check(SampleLocalControls(a,overlap,pose,error),"Three overlapping controls must evaluate");
        Near(pose.world[0][12],10.75f,"All three sampled root translations contribute");
        Near(pose.world[1][12],10.75f,"Child inherits parent translation");
        Near(pose.world[1][13],5.5f,"Sparse child track blends halfway from rest");
        Near(pose.composite[1][13],3.5f,"Composite removes inverse binding offset");
        Check(SampleLocalControls(a,{},pose,error),"Empty blend must evaluate rest");
        Near(pose.world[1][13],2,"Rest preserves the original local offset");
        Near(pose.composite[1][13],0,"Rest composite cancels the binding");

        constexpr float diagonal=.7071067812f;
        for(auto* clip:{&a,&b,&c}){
            clip->transforms[0].flags|=2;
            clip->transforms[0].orientation={0,0,diagonal,diagonal};
        }
        for(auto& component:b.transforms[0].orientation)component=-component;
        Check(SampleLocalControls(a,{{&a,{},.3f},{&b,{},.3f},{&c,{},.4f}},pose,error),"Quaternion blend must evaluate");
        Near(pose.world[0][0],0,"Equivalent quaternion signs keep a quarter turn");
        Near(pose.world[0][1],1,"Weighted rotation remains normalized");

        auto foreign=c;
        foreign.skeleton[1].name="foreign";
        Check(!SampleLocalControls(a,{{&foreign,{},.5f}},pose,error)&&pose.world.empty()&&pose.composite.empty(),"Foreign skeleton must clear output");
        Check(!SampleLocalControls(a,{{&a,{2,2,0},1}},pose,error),"Bad frame index must fail");
        Check(!SampleLocalControls(a,{{&a,{},std::numeric_limits<float>::quiet_NaN()}},pose,error),"Invalid weight must fail");
        Check(!SampleLocalControls(a,std::vector<WeightedLocalControl>(65),pose,error),"Control count is bounded");
        CheckInterruptedPlayback();
        CheckRateChanges();
        CheckBoneMasks();
        CheckBranchMaskInheritance();
        CheckBoneSocket();
        std::cout<<"PASS weighted local poses, sparse tracks, hierarchy, quaternion signs and input validation\n";
        return 0;
    }catch(const std::exception& error){
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
