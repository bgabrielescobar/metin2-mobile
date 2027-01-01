#include <m2/model/AnimationSet.h>
#include <m2/model/GpuPose.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>

namespace {
using namespace m2::model;
void Check(bool okay,const char* text){if(!okay)throw std::runtime_error(text);}
ModelData Fixture(unsigned frames=5,float duration=2){
    ModelData data;data.vertexCount=4;data.frameCount=frames;data.fps=(frames-1)/duration;data.duration=duration;
    data.texCoords={{0,0},{1,0},{1,1},{0,1}};data.indices={0,1,2,0,2,3};
    data.materials={{0,3,"body.dds"},{3,3,"hair.dds"}};
    for(unsigned frame=0;frame<frames;++frame)for(unsigned vertex=0;vertex<4;++vertex)
        data.poses.push_back({float(vertex),float(frame),0,0,0,1});
    return data;
}
void Contracts(){
    std::string error;const auto idle=Fixture(),walk=Fixture(3,1),run=Fixture(4,.75f);
    AnimationSet set;FrameSample sample;
    Check(!set.Select("idle",0) && !set.Sample(0,sample),"empty collection is not playable");
    Check(set.Reset(idle,error) && error.empty(),"idle initializes shared geometry");
    Check(set.Current()=="idle" && set.Count()==1 && set.Changes()==0,"idle starts without a transition");
    Check(set.Add("walk",walk,error) && set.Add("run",run,error),"real clips may have independent duration and sample count");
    Check(set.Count()==3 && set.PoseBytes()==(idle.poses.size()+walk.poses.size()+run.poses.size())*sizeof(PoseVertex),"aggregate pose accounting");
    Check(set.Select("walk",10) && set.Changes()==1 && set.CurrentClip()->frames==3,"walk transition selects its own timing");
    Check(set.Sample(10.25,sample) && sample.first==0 && sample.second==1 && std::abs(sample.alpha-.5f)<1e-6f,"clip uses elapsed time since transition");
    Check(set.Select("walk",10.2) && set.Sample(10.25,sample) && std::abs(sample.alpha-.5f)<1e-6f && set.Changes()==1,"repeated movement state does not restart animation");
    Check(set.Sample(11,sample) && sample.first==0 && sample.alpha==0,"source clip loops at its exact duration");
    Check(set.Select("run",11) && set.Sample(11.125,sample) && sample.first==0 && std::abs(sample.alpha-.5f)<1e-6f,"run changes duration without sharing walk phase");
    Check(!set.Select("missing",12) && !set.Select("idle",-1) && !set.Select("idle",std::numeric_limits<double>::infinity()),"invalid transition rejected");
    Check(set.Current()=="run" && set.Changes()==2 && set.Sample(11.125,sample) && std::abs(sample.alpha-.5f)<1e-6f,"failed transition preserves playback");
    Check(set.Sample(10,sample) && sample.first==0 && sample.alpha==0,"clock before transition clamps to clip start");
    Check(!set.Sample(std::numeric_limits<double>::quiet_NaN(),sample) && !set.Sample(-.1,sample),"invalid draw clock rejected");
    Check(!set.Add("walk",walk,error) && !set.Add("../clip",walk,error),"duplicate and malformed names rejected");
    auto changed=walk;changed.texCoords[1].u=.9f;Check(!set.Add("uv",changed,error),"different UV stream rejected");
    changed=walk;changed.indices[0]=1;Check(!set.Add("indices",changed,error),"different topology rejected");
    changed=walk;changed.materials[0].texture="other.dds";Check(!set.Add("texture",changed,error),"different material texture rejected");
    changed=walk;changed.materials={{0,6,"body.dds"}};Check(!set.Add("ranges",changed,error),"different material grouping rejected");
    changed=walk;changed.vertexCount=3;Check(!set.Add("vertices",changed,error),"different vertex count rejected");
    changed=walk;changed.poses.pop_back();Check(!set.Add("truncated",changed,error),"partial frame rejected before GPU upload");
    changed=walk;changed.poses[3].x=std::numeric_limits<float>::infinity();Check(!set.Add("nonfinite",changed,error),"nonfinite pose rejected before GPU upload");
    changed=walk;changed.fps=0;Check(!set.Add("fps",changed,error),"invalid clip timing rejected");
    Check(set.Count()==3 && set.Current()=="run" && !error.empty(),"failed additions preserve active collection");
    auto transition=set;
    float weight=0;
    Check(transition.Select("walk",14,.12,false)&&transition.Previous()=="run","transition retains the previous clip");
    Check(transition.SampleTransition(14,sample,weight)&&weight==1,"crossfade starts from the exact previous pose");
    Check(transition.SampleTransition(14.06,sample,weight)&&std::abs(weight-.5f)<.001f,"body, weapon and shadow use one transition factor");
    Check(!transition.SampleTransition(14.121,sample,weight),"crossfade ends after the configured time");
    Check(transition.Sample(15,sample)&&sample.second==2&&sample.alpha==1,"completed attack holds the final frame instead of looping");
    Check(transition.Select("idle",15.1,.14)&&transition.SampleTransition(15.1,sample,weight)&&sample.second==2&&sample.alpha==1,
          "recovery blends from the final attack pose even after a slow frame");
    auto wrapped=Fixture(4,1.5f);
    std::copy_n(wrapped.poses.begin(),wrapped.vertexCount,wrapped.poses.end()-wrapped.vertexCount);
    Check(transition.Add("wrap",wrapped,error)&&transition.Select("wrap",16,.10,false),"loop asset also plays as one shot");
    Check(transition.Sample(17.49,sample)&&sample.second==2&&sample.alpha==1,"one shot excludes the repeated start pose");
    Check(transition.Select("idle",17.5,.14)&&transition.SampleTransition(17.5,sample,weight)&&sample.second==2,
          "recovery starts from the last genuine sampled pose");
    wrapped.completeEndpoint=true;
    Check(transition.Add("complete",wrapped,error)&&transition.Select("complete",20,0,false),"explicit SDK endpoint is retained");
    Check(transition.Sample(21.49,sample)&&sample.second==3&&sample.alpha>.9f,"genuine last interval plays even when endpoint resembles the first");
    Check(transition.Sample(22,sample)&&sample.second==3&&sample.alpha==1,"genuine SDK endpoint holds without a wrap");
    AnimationSet capacity;Check(capacity.Reset(idle,error),"capacity idle");
    for(unsigned i=0;i<AnimationSet::MaxClips-1;++i)Check(capacity.Add("skill"+std::to_string(i),walk,error),"bounded resident clips");
    Check(!capacity.Add("overflow",walk,error)&&capacity.Count()==AnimationSet::MaxClips,"clip limit rejects overflow without changing collection");
    Check(capacity.Select("skill0",100)&&capacity.Select("skill0",101)&&capacity.Changes()==1,"selection remains idempotent");
    Check(capacity.Select("skill0",102,.5,true,true)&&capacity.Changes()==2,"explicit loop restart reselects the same clip");
    FrameSample restarted;Check(capacity.Sample(102,restarted)&&restarted.first==0,"restarted loop begins at frame zero");
    AnimationSet limited(idle.poses.size()*sizeof(PoseVertex)+walk.poses.size()*sizeof(PoseVertex));
    Check(limited.Reset(idle,error) && limited.Add("walk",walk,error) && !limited.Add("run",run,error),"aggregate GPU pose budget enforced");
    Check(limited.Count()==2 && limited.Current()=="idle","budget failure preserves resident clips");
    AnimationSet tiny(1);Check(!tiny.Reset(idle,error) && tiny.Count()==0,"oversized initial clip rejected");
    Check(!set.Reset(changed,error) && set.Current()=="run" && set.Count()==3,"invalid reset leaves current set intact");
    Check(set.Reset(idle,error) && set.Current()=="idle" && set.Count()==1 && set.Changes()==0,"new mesh clears old clips and playback origin");
}
ModelData Read(const std::filesystem::path& path){
    std::ifstream input(path,std::ios::binary);Check(bool(input),"original animation file missing");
    const std::vector<char> bytes((std::istreambuf_iterator<char>(input)),{});ModelData data;std::string error;
    if(!DecodeModel(bytes.data(),bytes.size(),data,error))throw std::runtime_error(path.string()+": "+error);
    return data;
}
void Originals(const std::filesystem::path& root){
    for(unsigned race=0;race<8;++race){
        const auto directory=root/("race"+std::to_string(race));AnimationSet set;std::string error;
        Check(set.Reset(Read(directory/"idle.m2model"),error),"original idle collection");
        for(const char* name:{"walk","run"}){
            const auto data=Read(directory/(std::string(name)+".m2model"));
            if(!set.Add(name,data,error))throw std::runtime_error("race"+std::to_string(race)+" "+name+": "+error);
            float motion=0;
            for(std::size_t i=data.vertexCount;i<data.poses.size();++i){
                const auto& a=data.poses[i];const auto& b=data.poses[i%data.vertexCount];
                motion=std::max(motion,std::abs(a.x-b.x)+std::abs(a.y-b.y)+std::abs(a.z-b.z));
            }
            Check(motion>.01f,"original motion clip contains actual sampled deformation");
        }
        Check(set.Select("walk",123) && set.Select("run",124) && set.Changes()==2,"original clips can transition");
        std::cout<<"race="<<race<<" clips="<<set.Count()<<" poseBytes="<<set.PoseBytes()<<'\n';
    }
}
}
static void PackedPoses(){
    std::vector<PoseVertex> vertices(5001);
    vertices[0]={1,-2,3,0,0,0};
    for(unsigned i=1;i<vertices.size();++i)
        vertices[i]={float(i),-float(i),.125f,std::sin(float(i)),std::cos(float(i)),0};
    std::vector<GpuPose> result;
    const auto total=vertices.size()*sizeof(PoseVertex);
    for(std::size_t offset=0;offset<total;){
        const auto size=std::min<std::size_t>(offset?65537:11,total-offset);
        PackPoseRange(vertices.data(),offset,size,[&](auto start,auto bytes,const auto* block){
            Check(start==result.size()*sizeof(GpuPose)&&bytes<=32768,"contiguous bounded uploads");
            result.insert(result.end(),block,block+bytes/sizeof(GpuPose));
        });
        offset+=size;
    }
    Check(result.size()==vertices.size()&&result.size()*sizeof(GpuPose)*3==total*2,"packed size");
    for(unsigned i=0;i<vertices.size();++i){
        const auto& v=vertices[i];const auto& p=result[i];
        Check(p.x==v.x&&p.y==v.y&&p.z==v.z,"preserve positions");
        Check(std::abs(p.nx/127.f-v.nx)<.004f&&std::abs(p.ny/127.f-v.ny)<.004f&&p.nz==0,"normal precision");
    }
    Check(PackPose({0,0,0,0,0,-2}).nz==-127,"signed direction");
}
int main(int argc,char** argv){
    try{PackedPoses();Contracts();if(argc>1)Originals(argv[1]);std::cout<<"animation collection contracts passed\n";return 0;}
    catch(const std::exception& failure){std::cerr<<failure.what()<<'\n';return 1;}
}
