#include <m2/model/LocalPose.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <cstring>
#include <cmath>
#include <stdexcept>
using namespace m2::model;
using Path=std::filesystem::path;
void CheckAt(bool ok,int line){if(!ok)throw std::runtime_error("Local bone blend failed at line "+std::to_string(line));}
#define Check(v) CheckAt((v),__LINE__)
std::vector<char> Read(const Path& path){std::ifstream f(path,std::ios::binary);Check(bool(f));return {std::istreambuf_iterator<char>(f),{}};}
unsigned U32(std::istream& in){unsigned n=0;for(unsigned i=0;i<4;++i){const int c=in.get();Check(c>=0);n|=unsigned(c)<<(8*i);}return n;}
float F32(std::istream& in){auto n=U32(in);float v;std::memcpy(&v,&n,4);Check(std::isfinite(v));return v;}
LocalPoseAnimation Pose(const Path& path){auto bytes=Read(path);LocalPoseAnimation p;std::string error;Check(DecodeLocalPose(bytes.data(),bytes.size(),p,error));return p;}
int main(int argc,char** argv){try{
    Check(argc==3);const Path clips=argv[1],references=argv[2];unsigned cases=0;float maximum=0;std::string error;
    for(unsigned race:{1u,5u})for(auto previous:{"attack_bow","idle_bow","idle_bow_alt","walk_bow","run_bow"})for(auto current:{"attack_bow","idle_bow","idle_bow_alt","walk_bow","run_bow"}){
        auto a=Pose(clips/("race"+std::to_string(race))/(std::string(previous)+".m2local"));
        auto b=Pose(clips/("race"+std::to_string(race))/(std::string(current)+".m2local"));
        std::ifstream in(references/("race"+std::to_string(race)+"-"+previous+"-"+current+".m2mix"),std::ios::binary);
        char magic[8];in.read(magic,8);Check(in&&std::memcmp(magic,"M2MIXED\0",8)==0&&U32(in)==1);const auto count=U32(in),bones=U32(in);
        Check(count==22*(a.oneShot?4u:3u)*(b.oneShot?4u:3u)&&bones==a.skeleton.size());
        for(unsigned i=0;i<count;++i){const auto to=U32(in),from=U32(in);const float weight=F32(in);LocalFramePose mixed;
            Check(SampleLocalBlend(b,{to,to,0},&a,{from,from,0},weight,mixed,error));
            for(const auto& matrix:mixed.composite)for(float v:matrix)maximum=std::max(maximum,std::abs(v-F32(in)));
            for(const auto& hand:mixed.hands)for(float v:hand)maximum=std::max(maximum,std::abs(v-F32(in)));
            Check(maximum<.02f);++cases;
        }
        Check(in.get()==std::char_traits<char>::eof());
        LocalFramePose result;Check(SampleLocalBlend(b,{0,1,.5f},&a,{0,1,.25f},.5f,result,error));
        const auto first=result;Check(SampleLocalBlend(b,{0,1,.5f},&a,{0,1,.25f},.5f,result,error));Check(first.composite==result.composite&&first.hands==result.hands);
        Check(!SampleLocalBlend(b,{b.frames,0,0},nullptr,{},0,result,error)&&result.composite.empty());
        Check(!SampleLocalBlend(b,{0,0,0},nullptr,{},.5f,result,error)&&result.composite.empty());
        Check(!SampleLocalBlend(b,{0,0,std::numeric_limits<float>::quiet_NaN()},nullptr,{},0,result,error));
        Check(!SampleLocalBlend(b,{0,0,0},&a,{},1.1f,result,error));
        a.skeleton[0].rest.position[0]+=1;Check(!SampleLocalBlend(b,{0,0,0},&a,{},.5f,result,error));
        a.skeleton[0].rest.position[0]-=1;
        a.skeleton[0].name="incompatible";Check(!SampleLocalBlend(b,{0,0,0},&a,{},.5f,result,error));
    }
    LocalTransform identity,turn;turn.flags=2;turn.orientation={0,0,1,0};
    const auto halfway=BlendLocalTransform(identity,turn,.5f);const auto matrix=LocalTransformMatrix(halfway);
    Check(std::abs(matrix[0])<.000001f&&std::abs(matrix[1]-1)<.000001f); // Rotates a rigid limb instead of collapsing it.
    turn.orientation={0,0,-1,0};const auto other=LocalTransformMatrix(BlendLocalTransform(identity,turn,.5f));
    Check(std::abs(other[0])<.000001f&&std::abs(other[1]+1)<.000001f); // Exactly 180 degrees has two equally short paths.
    Matrix4 unit{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};LocalPoseAnimation missing;
    missing.frames=2;missing.fps=15;missing.duration=1;LocalTransform rest;rest.flags=1;rest.position={1,0,0};
    missing.skeleton={{-1,"root",unit,{},false},{0,"equip_right",unit,rest,false},{0,"equip_left",unit,{},false}};
    missing.transforms.resize(6);missing.transforms[1]=missing.transforms[4]=rest;
    auto active=missing;active.skeleton[1].tracked=true;active.transforms[1].position[0]=active.transforms[4].position[0]=5;
    for(float weight:{0.f,.001f,.01f,.1f,.1999f,.2f,.2001f,.5f,1.f}){LocalFramePose pose;
        Check(SampleLocalBlend(missing,{},&active,{},weight,pose,error));
        const float expected=weight<=.001f?1.f:1.f+4.f*std::min(weight/.2f,1.f);
        Check(std::abs(pose.hands[0][12]-expected)<.00001f);
    }
    active.skeleton[1].tracked=false;LocalFramePose pose;Check(SampleLocalBlend(missing,{},&active,{},.5f,pose,error));
    Check(pose.hands[0][12]==1.f); // Two absent tracks keep the original rest transform.
    Check(cases==11264);std::cout<<"PASS original Granny local bone blend: "<<cases<<" controlled poses; max matrix delta "<<maximum<<"; rigid rotation and invalid inputs checked\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
