#include <granny.h>
#include <m2/model/LocalPose.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace m2::model;
void Check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
struct File {
    granny_file* file;
    explicit File(const char* path):file(GrannyReadEntireFile(path)){Check(file,"Cannot read original GR2");}
    ~File(){GrannyFreeFile(file);}
    granny_file_info* Info(){auto* info=GrannyGetFileInfo(file);Check(info,"Missing GR2 info");return info;}
};
void U32(std::ostream& out,std::uint32_t value){for(unsigned i=0;i<4;++i)out.put(char(value>>(i*8)));}
void F32(std::ostream& out,float value){std::uint32_t bits;std::memcpy(&bits,&value,4);U32(out,bits);}
LocalTransform Copy(const granny_transform& original){LocalTransform t;t.flags=original.Flags;
    std::memcpy(t.position.data(),original.Position,12);std::memcpy(t.orientation.data(),original.Orientation,16);std::memcpy(t.scaleShear.data(),original.ScaleShear,36);return t;}
void Transform(std::ostream& out,const LocalTransform& t){U32(out,t.flags);for(float v:t.position)F32(out,v);for(float v:t.orientation)F32(out,v);for(float v:t.scaleShear)F32(out,v);}
void CheckTransformConventions(){
    for(unsigned flags=0;flags<8;++flags)for(float sign:{-1.f,1.f}){
        LocalTransform t;t.flags=flags;t.position={3,-7,11};t.orientation={.3f*sign,.4f*sign,0,.8660254038f*sign};
        t.scaleShear={2,.15f,.3f,-.2f,3,.4f,.1f,-.3f,.75f};
        if(!(flags&1))t.position={0,0,0};
        if(!(flags&2))t.orientation={0,0,0,1};
        if(!(flags&4))t.scaleShear={1,0,0,0,1,0,0,0,1};
        granny_transform original{};original.Flags=flags;std::memcpy(original.Position,t.position.data(),12);
        std::memcpy(original.Orientation,t.orientation.data(),16);std::memcpy(original.ScaleShear,t.scaleShear.data(),36);
        Matrix4 sdk;GrannyBuildCompositeTransform4x4(&original,sdk.data());const auto portable=LocalTransformMatrix(t);
        for(unsigned k=0;k<16;++k)if(std::abs(sdk[k]-portable[k])>=.00001f){
            std::cerr<<"flags="<<flags<<" component="<<k<<" SDK="<<sdk[k]<<" portable="<<portable[k]<<'\n';
            Check(false,"Local transform flags/quaternion/shear convention differs from SDK");
        }
    }
}
int main(int argc,char** argv){try{
    CheckTransformConventions();
    Check(argc==4,"Usage: m2_local_pose_export output.m2local body.gr2 motion.gr2");File body(argv[2]),motion(argv[3]);
    const auto* b=body.Info();const auto* a=motion.Info();Check(b->ModelCount==1&&a->AnimationCount==1,"Expected one model and animation");
    auto* model=b->Models[0];auto* skeleton=model->Skeleton;auto* animation=a->Animations[0];
    Check(skeleton&&skeleton->BoneCount>0&&skeleton->BoneCount<512,"Unsupported skeleton");
    LocalPoseAnimation pose;pose.fps=15;pose.duration=animation->Duration;
    Check(std::isfinite(pose.duration)&&pose.duration>0&&pose.duration<=60,"Unsupported duration");
    pose.frames=unsigned(std::ceil(pose.duration*pose.fps-.00001f))+1;
    const auto count=unsigned(skeleton->BoneCount);
    for(unsigned i=0;i<count;++i){const auto& bone=skeleton->Bones[i];SkeletonBone entry;
        Check(bone.Name&&bone.ParentIndex>=-1&&bone.ParentIndex<int(i),"Invalid original hierarchy");
        entry.parent=bone.ParentIndex;entry.name=bone.Name;entry.rest=Copy(bone.LocalTransform);std::memcpy(entry.inverseBind.data(),bone.InverseWorld4x4,64);pose.skeleton.push_back(entry);
    }
    Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};pose.skeleton.push_back({-1,"__m2_identity",identity});
    auto* instance=GrannyInstantiateModel(model);Check(instance,"Cannot instantiate model");
    auto* local=GrannyNewLocalPose(count);auto* world=GrannyNewWorldPose(count);Check(local&&world,"Cannot allocate sample poses");
    auto* control=GrannyPlayControlledAnimation(0,animation,instance);Check(control,"Cannot bind original animation");
    const auto* binding=GrannyGetAnimationBindingFromControlBinding(GrannyControlModelsBegin(control));
    Check(binding&&binding->TrackBindingCount==int(count),"Missing original per-bone bindings");
    for(unsigned i=0;i<count;++i)pose.skeleton[i].tracked=binding->TrackBindings[i].SourceTrack!=nullptr;
    GrannySetControlLoopCount(control,0);GrannySetControlEaseIn(control,false);GrannySetControlEaseOut(control,false);
    BoneAnimation reference;AttachmentPose hands;hands.hands=2;
    float maxLocalError=0;
    for(unsigned frame=0;frame<pose.frames;++frame){
        GrannySetModelClock(instance,pose.duration*float(frame)/float(pose.frames-1));
        GrannySampleModelAnimationsAccelerated(instance,count,nullptr,local,world);
        // Accelerated sampling may leave Scratch unpopulated. Obtain the actual
        // local pose separately while keeping the accelerated world reference.
        GrannySampleModelAnimations(instance,0,count,local);
        for(unsigned i=0;i<count;++i){const auto* original=GrannyGetLocalPoseTransform(local,i);Check(original,"Missing local transform");
            LocalTransform t;t.flags=original->Flags;std::memcpy(t.position.data(),original->Position,12);
            std::memcpy(t.orientation.data(),original->Orientation,16);std::memcpy(t.scaleShear.data(),original->ScaleShear,36);
            pose.transforms.push_back(t);Matrix4 sdk;GrannyBuildCompositeTransform4x4(original,sdk.data());
            const auto portable=LocalTransformMatrix(t);for(unsigned k=0;k<16;++k)maxLocalError=std::max(maxLocalError,std::abs(sdk[k]-portable[k]));
            Matrix4 composite;std::memcpy(composite.data(),GrannyGetWorldPoseComposite4x4(world,i),64);reference.matrices.push_back(composite);
        }
        pose.transforms.emplace_back();reference.matrices.push_back(identity);
        for(const auto* name:{"equip_right","equip_left"}){
            auto it=std::find_if(pose.skeleton.begin(),pose.skeleton.end(),[&](const auto& bone){return bone.name==name;});
            Check(it!=pose.skeleton.end(),"Missing original hand bone");Matrix4 hand;
            std::memcpy(hand.data(),GrannyGetWorldPose4x4(world,int(it-pose.skeleton.begin())),64);hands.matrices.push_back(hand);
        }
    }
    std::cout<<"Local matrix max SDK delta: "<<maxLocalError<<'\n';Check(maxLocalError<.00001f,"Portable local matrices differ from SDK");
    BoneAnimation rebuilt;AttachmentPose rebuiltHands;std::string error;Check(RebuildLocalPose(pose,rebuilt,rebuiltHands,error),error.c_str());
    float maxComposite=0,maxHand=0;
    for(unsigned i=0;i<reference.matrices.size();++i)for(unsigned k=0;k<16;++k)maxComposite=std::max(maxComposite,std::abs(reference.matrices[i][k]-rebuilt.matrices[i][k]));
    for(unsigned i=0;i<hands.matrices.size();++i)for(unsigned k=0;k<16;++k)maxHand=std::max(maxHand,std::abs(hands.matrices[i][k]-rebuiltHands.matrices[i][k]));
    std::cout<<"Composite/hand max SDK deltas: "<<maxComposite<<'/'<<maxHand<<'\n';
    Check(maxComposite<.002f&&maxHand<.002f,"Portable hierarchy differs from SDK world pose");
    std::ofstream out(argv[1],std::ios::binary|std::ios::trunc);Check(bool(out),"Cannot write local pose");
    out.write("M2LOCAL\0",8);U32(out,2);U32(out,pose.frames);U32(out,count+1);F32(out,pose.fps);F32(out,pose.duration);U32(out,0);
    for(const auto& bone:pose.skeleton){U32(out,std::uint32_t(bone.parent));U32(out,unsigned(bone.name.size()));for(float v:bone.inverseBind)F32(out,v);out.write(bone.name.data(),bone.name.size());U32(out,bone.tracked?1:0);Transform(out,bone.rest);}
    for(const auto& t:pose.transforms)Transform(out,t);
    Check(bool(out),"Cannot write local pose");
    GrannyFreeControl(control);GrannyFreeWorldPose(world);GrannyFreeLocalPose(local);GrannyFreeModelInstance(instance);
    std::cout<<"PASS original local pose: "<<pose.frames<<" frames, "<<count<<" original bones\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
