#include <m2/model/WeightedLocalPose.h>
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
        std::cout<<"PASS weighted local poses, sparse tracks, hierarchy, quaternion signs and input validation\n";
        return 0;
    }catch(const std::exception& error){
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
