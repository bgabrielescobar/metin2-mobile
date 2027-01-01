#include <m2/model/WeightedLocalPose.h>
#include <algorithm>
#include <cmath>
#include <utility>

namespace m2::model {
namespace {
bool UnitWeight(float weight){
    return std::isfinite(weight)&&weight>=0&&weight<=1;
}

enum class BoneLookup { Missing, Ambiguous, Found };
BoneLookup FindBone(const std::vector<SkeletonBone>& skeleton,std::string_view name,std::size_t& index){
    index=skeleton.size();
    if(name.empty())return BoneLookup::Missing;
    for(std::size_t i=0;i<skeleton.size();++i){
        if(skeleton[i].name!=name)continue;
        if(index!=skeleton.size())return BoneLookup::Ambiguous;
        index=i;
    }
    return index==skeleton.size()?BoneLookup::Missing:BoneLookup::Found;
}

bool ValidTransform(const LocalTransform& t){
    if(t.flags&~7u)return false;
    for(float v:t.position)if(!std::isfinite(v)||std::abs(v)>1e6f)return false;
    float norm=0;for(float v:t.orientation){if(!std::isfinite(v))return false;norm+=v*v;}
    if((t.flags&2)&&std::abs(norm-1)>.01f)return false;
    for(float v:t.scaleShear)if(!std::isfinite(v)||std::abs(v)>1e4f)return false;
    return true;
}
bool SameTransform(const LocalTransform& a,const LocalTransform& b){return a.flags==b.flags&&a.position==b.position&&a.orientation==b.orientation&&a.scaleShear==b.scaleShear;}
bool SameSkeleton(const std::vector<SkeletonBone>& a,const std::vector<SkeletonBone>& b){
    if(a.size()!=b.size())return false;
    for(std::size_t i=0;i<a.size();++i){
        if(a[i].parent!=b[i].parent||a[i].name!=b[i].name||a[i].inverseBind!=b[i].inverseBind||
           !SameTransform(a[i].rest,b[i].rest))return false;
    }
    return true;
}
bool ValidBinding(const LocalPoseAnimation& clip){
    const auto count=clip.skeleton.size();
    if(count<2||count>512||clip.frames<2||clip.frames>1000||clip.transforms.size()!=count*clip.frames)
        return false;
    for(std::size_t i=0;i<count;++i){
        const auto& bone=clip.skeleton[i];
        if(bone.parent< -1||bone.parent>=static_cast<int>(i)||bone.name.empty()||
           !ValidTransform(bone.rest))return false;
        for(float value:bone.inverseBind)
            if(!std::isfinite(value)||std::abs(value)>1e6f)return false;
        if(std::abs(bone.inverseBind[3])>1e-5f||std::abs(bone.inverseBind[7])>1e-5f||
           std::abs(bone.inverseBind[11])>1e-5f||std::abs(bone.inverseBind[15]-1)>1e-5f)return false;
    }
    return true;
}
}

bool ValidBoneWeights(const std::vector<float>& weights,std::size_t boneCount){
    return boneCount<=512&&weights.size()==boneCount&&std::all_of(weights.begin(),weights.end(),UnitWeight);
}

bool BindBoneSocket(const std::vector<SkeletonBone>& skeleton,std::string_view bone,
                    const LocalTransform& offset,BoneSocket& output,std::string& error){
    output={};
    error.clear();
    if(skeleton.empty()||skeleton.size()>512||!ValidTransform(offset)){
        error="Esqueleto o transformación inválidos para el punto de anclaje";
        return false;
    }
    std::size_t index=0;
    const auto match=FindBone(skeleton,bone,index);
    if(match!=BoneLookup::Found){
        error=match==BoneLookup::Ambiguous?"Nombre de anclaje ambiguo":"Hueso de anclaje ausente";
        return false;
    }
    output={index,LocalTransformMatrix(offset)};
    return true;
}

bool SampleBoneSocket(const SkeletalPose& pose,const BoneSocket& socket,Matrix4& output){
    if(socket.index>=pose.world.size()){
        output={};
        return false;
    }
    const auto transform=ComposeAttachment(pose.world[socket.index],socket.offset);
    if(!std::all_of(transform.begin(),transform.end(),[](float value){return std::isfinite(value);})){
        output={};
        return false;
    }
    output=transform;
    return true;
}

bool BuildBoneWeights(const std::vector<SkeletonBone>& skeleton,float defaultWeight,
                      const std::vector<BoneBranchWeight>& overrides,
                      std::vector<float>& output,std::string& error){
    output.clear();
    error.clear();
    const auto fail=[&](const char* reason){error=reason;return false;};
    const auto count=skeleton.size();
    if(count==0||count>512||overrides.size()>count||!UnitWeight(defaultWeight))
        return fail("Dimensiones o peso base inválidos para la máscara");

    std::vector<float> weights(count,-1.f);
    for(const auto& rule:overrides){
        if(rule.bone.empty()||!UnitWeight(rule.weight))
            return fail("Nombre o peso inválido en la máscara");
        std::size_t index=0;
        const auto match=FindBone(skeleton,rule.bone,index);
        if(match==BoneLookup::Ambiguous)return fail("Nombre de hueso ambiguo en la máscara");
        if(match==BoneLookup::Missing)return fail("Hueso de máscara ausente en el esqueleto");
        if(weights[index]>=0)return fail("Hueso de máscara repetido");
        weights[index]=rule.weight;
    }

    for(std::size_t i=0;i<count;++i){
        const int parent=skeleton[i].parent;
        if(parent< -1||parent>=static_cast<int>(i))
            return fail("Jerarquía inválida para la máscara");
        if(weights[i]<0)weights[i]=parent<0?defaultWeight:weights[parent];
    }
    output=std::move(weights);
    return true;
}

bool SampleLocalControls(const LocalPoseAnimation& reference,
                         const std::vector<WeightedLocalControl>& controls,
                         SkeletalPose& output,std::string& error){
    output={};
    error.clear();
    const auto fail=[&](){error="Controles esqueléticos incompatibles";return false;};
    if(controls.size()>64||!ValidBinding(reference))return fail();
    std::vector<const LocalPoseAnimation*> validated{&reference};
    std::vector<const WeightedLocalControl*> active;
    for(const auto& control:controls){
        if(!UnitWeight(control.weight))return fail();
        if(control.boneWeights&&!ValidBoneWeights(*control.boneWeights,reference.skeleton.size()))return fail();
        if(control.weight<=.001f)continue;
        if(!control.clip)return fail();
        const auto& clip=*control.clip;
        if(control.sample.first>=clip.frames||control.sample.second>=clip.frames||
           !std::isfinite(control.sample.alpha)||control.sample.alpha<0||control.sample.alpha>1)return fail();
        bool seen=false;
        for(const auto* entry:validated)seen|=entry==&clip;
        if(!seen){
            if(!ValidBinding(clip)||!SameSkeleton(reference.skeleton,clip.skeleton))return fail();
            validated.push_back(&clip);
        }
        active.push_back(&control);
    }

    const LocalTransform identity;
    const auto boneCount=reference.skeleton.size();
    SkeletalPose result;
    result.world.reserve(boneCount);
    result.composite.reserve(boneCount);
    for(std::size_t i=0;i<boneCount;++i){
        const auto& bone=reference.skeleton[i];
        LocalTransform mixed;
        mixed.orientation.fill(0);
        mixed.scaleShear.fill(0);
        std::array<float,4> anchor{};
        float total=0;
        for(const auto* control:active){
            const auto& clip=*control->clip;
            const float weight=control->boneWeights?control->weight*(*control->boneWeights)[i]:control->weight;
            if(weight<=.001f||!clip.skeleton[i].tracked)continue;
            const auto& sample=control->sample;
            const auto& first=clip.transforms[sample.first*boneCount+i];
            const auto& second=clip.transforms[sample.second*boneCount+i];
            if(!ValidTransform(first)||!ValidTransform(second))return fail();
            const auto pose=BlendLocalTransform(first,second,sample.alpha);
            const auto& rotation=(pose.flags&2)?pose.orientation:identity.orientation;
            if(total==0)anchor=rotation;
            float dot=0;
            for(unsigned j=0;j<4;++j)dot+=anchor[j]*rotation[j];
            const float signedWeight=dot<0?-weight:weight;
            for(unsigned j=0;j<4;++j)mixed.orientation[j]+=rotation[j]*signedWeight;
            if(pose.flags&1)
                for(unsigned j=0;j<3;++j)mixed.position[j]+=pose.position[j]*weight;
            const auto& scale=(pose.flags&4)?pose.scaleShear:identity.scaleShear;
            for(unsigned j=0;j<9;++j)mixed.scaleShear[j]+=scale[j]*weight;
            mixed.flags|=pose.flags;
            total+=weight;
        }
        auto transform=bone.rest;
        if(total>0){
            for(auto& component:mixed.position)component/=total;
            for(auto& component:mixed.scaleShear)component/=total;
            float norm=0;
            for(float component:mixed.orientation)norm+=component*component;
            const float length=std::sqrt(norm);
            if(!std::isfinite(length)||length<=0)return fail();
            for(auto& component:mixed.orientation)component/=length;
            transform=total<.2f?BlendLocalTransform(bone.rest,mixed,total/.2f):mixed;
        }
        const auto local=LocalTransformMatrix(transform);
        const auto world=bone.parent<0?local:ComposeAttachment(result.world[bone.parent],local);
        const auto composite=ComposeAttachment(world,bone.inverseBind);
        for(float component:world)if(!std::isfinite(component)||std::abs(component)>1e6f)return fail();
        for(float component:composite)if(!std::isfinite(component)||std::abs(component)>1e6f)return fail();
        result.world.push_back(world);
        result.composite.push_back(composite);
    }
    output=std::move(result);
    return true;
}
}
