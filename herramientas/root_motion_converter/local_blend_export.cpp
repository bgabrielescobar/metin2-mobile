#include <granny.h>
#include <m2/model/LocalPose.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace m2::model;
void Check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
void U32(std::ostream& out,unsigned v){for(unsigned i=0;i<4;++i)out.put(char(v>>(i*8)));}
void F32(std::ostream& out,float v){unsigned bits;std::memcpy(&bits,&v,4);U32(out,bits);}
struct File {granny_file* file;explicit File(const char* p):file(GrannyReadEntireFile(p)){Check(file,"Missing GR2");}~File(){GrannyFreeFile(file);}granny_file_info* Info(){return GrannyGetFileInfo(file);}};
LocalPoseAnimation Read(const char* path){std::ifstream f(path,std::ios::binary);Check(bool(f),"Missing exported local pose");std::vector<char> b{std::istreambuf_iterator<char>(f),{}};LocalPoseAnimation pose;std::string error;Check(DecodeLocalPose(b.data(),b.size(),pose,error),error.c_str());return pose;}
int main(int argc,char** argv){try{
    Check(argc==7,"Usage: m2_local_blend_export output body.gr2 previous.gr2 current.gr2 previous.m2local current.m2local");
    File body(argv[2]),a(argv[3]),b(argv[4]);auto previous=Read(argv[5]),current=Read(argv[6]);
    auto* model=body.Info()->Models[0];auto* instance=GrannyInstantiateModel(model);const auto count=model->Skeleton->BoneCount;
    auto* old=GrannyPlayControlledAnimation(0,a.Info()->Animations[0],instance);auto* next=GrannyPlayControlledAnimation(0,b.Info()->Animations[0],instance);
    Check(instance&&old&&next,"Cannot create original controls");
    const auto* bindingA=GrannyGetAnimationBindingFromControlBinding(GrannyControlModelsBegin(old));
    const auto* bindingB=GrannyGetAnimationBindingFromControlBinding(GrannyControlModelsBegin(next));
    Check(bindingA&&bindingB&&bindingA->TrackBindingCount==count&&bindingB->TrackBindingCount==count,"Missing original track bindings");
    // Exported local keys already include the SDK binding's quaternion sign.
    // Missing tracks, unlike equivalent quaternion signs, need per-bone weights.
    for(unsigned i=0;i<unsigned(count);++i)
        Check((bindingA->TrackBindings[i].SourceTrack!=nullptr)==(bindingB->TrackBindings[i].SourceTrack!=nullptr),
              "Different original per-bone track presence requires masked accumulation");
    for(auto* c:{old,next}){GrannySetControlLoopCount(c,0);GrannySetControlEaseIn(c,false);GrannySetControlEaseOut(c,false);}
    auto* scratch=GrannyNewLocalPose(count);auto* world=GrannyNewWorldPose(count);Check(scratch&&world,"Cannot allocate original pose");
    constexpr float weights[]={0,.00001f,.0005f,.001f,.01f,.1f,.25f,.5f,.75f,.9f,.99f,.999f,.9995f,1};
    std::ofstream out(argv[1],std::ios::binary|std::ios::trunc);Check(bool(out),"Cannot write references");out.write("M2MIXED\0",8);U32(out,1);U32(out,9*std::size(weights));U32(out,count+1);
    float maximum=0;unsigned checks=0;
    for(unsigned from:{0u,previous.frames/3,previous.frames-2})for(unsigned to:{0u,current.frames/3,current.frames-2})for(float weight:weights){
        GrannySetControlRawLocalClock(old,previous.duration*float(from)/float(previous.frames-1));
        GrannySetControlRawLocalClock(next,current.duration*float(to)/float(current.frames-1));
        GrannySetControlWeight(old,weight);GrannySetControlWeight(next,1-weight);
        GrannySampleModelAnimationsAccelerated(instance,count,nullptr,scratch,world);
        LocalFramePose portable;std::string error;Check(SampleLocalBlend(current,{to,to,0},&previous,{from,from,0},weight,portable,error),error.c_str());
        float delta=0;U32(out,to);U32(out,from);F32(out,weight);
        for(unsigned i=0;i<unsigned(count);++i){const auto* sdk=GrannyGetWorldPoseComposite4x4(world,i);
            for(unsigned k=0;k<16;++k){F32(out,sdk[k]);delta=std::max(delta,std::abs(sdk[k]-portable.composite[i][k]));}}
        for(unsigned k=0;k<16;++k)F32(out,k%5==0?1.f:0.f);
        for(unsigned hand=0;hand<2;++hand){const char* name=hand?"equip_left":"equip_right";unsigned index=0;
            while(index<unsigned(count)&&std::strcmp(model->Skeleton->Bones[index].Name,name))++index;Check(index<unsigned(count),"Missing hand");
            const auto* sdk=GrannyGetWorldPose4x4(world,index);for(unsigned k=0;k<16;++k){F32(out,sdk[k]);delta=std::max(delta,std::abs(sdk[k]-portable.hands[hand][k]));}}
        // The portable path uses full sqrt normalization; Granny's optimized
        // normalization has small numeric differences, bounded by these probes.
        if(delta>=.01f){std::cerr<<"frames="<<from<<'/'<<to<<" weight="<<weight<<" SDK matrix delta="<<delta<<'\n';Check(false,"Original controlled blend differs");}
        maximum=std::max(maximum,delta);++checks;
    }
    Check(bool(out),"Cannot write references");GrannyFreeControl(old);GrannyFreeControl(next);GrannyFreeLocalPose(scratch);GrannyFreeWorldPose(world);GrannyFreeModelInstance(instance);
    std::cout<<"PASS original controlled blend: "<<checks<<" cases; max matrix delta "<<maximum<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
