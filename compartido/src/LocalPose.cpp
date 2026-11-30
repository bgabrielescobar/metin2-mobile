#include <m2/model/LocalPose.h>
#include <cmath>
#include <cstring>
namespace m2::model {
namespace {
unsigned U32(const unsigned char* p){return unsigned(p[0])|(unsigned(p[1])<<8)|(unsigned(p[2])<<16)|(unsigned(p[3])<<24);}
float F32(const unsigned char* p){auto bits=U32(p);float f;std::memcpy(&f,&bits,4);return f;}
bool ValidTransform(const LocalTransform& t){
    if(t.flags&~7u)return false;
    for(float v:t.position)if(!std::isfinite(v)||std::abs(v)>1e6f)return false;
    float norm=0;for(float v:t.orientation){if(!std::isfinite(v))return false;norm+=v*v;}
    if((t.flags&2)&&std::abs(norm-1)>.01f)return false;
    for(float v:t.scaleShear)if(!std::isfinite(v)||std::abs(v)>1e4f)return false;
    return true;
}
bool SameTransform(const LocalTransform& a,const LocalTransform& b){return a.flags==b.flags&&a.position==b.position&&a.orientation==b.orientation&&a.scaleShear==b.scaleShear;}
bool Valid(const LocalPoseAnimation& pose){
    if(pose.frames<2||pose.frames>1000||pose.skeleton.size()<2||pose.skeleton.size()>512||
       !std::isfinite(pose.fps)||pose.fps<=0||pose.fps>120||!std::isfinite(pose.duration)||pose.duration<=0||pose.duration>60||
       pose.transforms.size()!=pose.frames*pose.skeleton.size())return false;
    for(unsigned i=0;i<pose.skeleton.size();++i){const auto& bone=pose.skeleton[i];
        if(bone.parent< -1||bone.parent>=int(i)||bone.name.empty()||bone.name.size()>128)return false;
        for(float v:bone.inverseBind)if(!std::isfinite(v)||std::abs(v)>1e6f)return false;
        if(std::abs(bone.inverseBind[3])>1e-5f||std::abs(bone.inverseBind[7])>1e-5f||
           std::abs(bone.inverseBind[11])>1e-5f||std::abs(bone.inverseBind[15]-1)>1e-5f)return false;
        if(!ValidTransform(bone.rest))return false;
    }
    for(const auto& t:pose.transforms)if(!ValidTransform(t))return false;
    return true;
}
}
Matrix4 LocalTransformMatrix(const LocalTransform& t){
    Matrix4 rotation{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    if(t.flags&2){
        const float x=t.orientation[0],y=t.orientation[1],z=t.orientation[2],w=t.orientation[3];
        rotation={1-2*(y*y+z*z),2*(x*y+w*z),2*(x*z-w*y),0,
                  2*(x*y-w*z),1-2*(x*x+z*z),2*(y*z+w*x),0,
                  2*(x*z+w*y),2*(y*z-w*x),1-2*(x*x+y*y),0,0,0,0,1};
    }
    if(t.flags&4){
        Matrix4 scale{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        // Granny's 3x3 ScaleShear is row-major; world matrices are column-major.
        for(unsigned c=0;c<3;++c)for(unsigned r=0;r<3;++r)scale[c*4+r]=t.scaleShear[r*3+c];
        rotation=ComposeAttachment(rotation,scale);
    }
    if(t.flags&1)for(unsigned i=0;i<3;++i)rotation[12+i]=t.position[i];
    return rotation;
}
bool DecodeLocalPose(const void* data,std::size_t size,LocalPoseAnimation& out,std::string& error){
    out={};error.clear();const auto fail=[&](){error="Pose local original incompatible";return false;};
    if(!data||size<32||size>32*1024*1024)return fail();const auto* p=static_cast<const unsigned char*>(data);
    if(std::memcmp(p,"M2LOCAL\0",8)||U32(p+8)!=3||U32(p+28)>1)return fail();
    LocalPoseAnimation pose;pose.frames=U32(p+12);const auto count=U32(p+16);pose.fps=F32(p+20);pose.duration=F32(p+24);pose.oneShot=U32(p+28)!=0;
    if(pose.frames<2||pose.frames>1000||count<2||count>512||std::uint64_t(pose.frames)*count*68>size-32)return fail();
    std::size_t offset=32;pose.skeleton.reserve(count);
    const auto readTransform=[&](LocalTransform& t){
        t.flags=U32(p+offset);offset+=4;
        const auto read=[&](auto& values){for(auto& v:values){v=F32(p+offset);offset+=4;}};
        read(t.position);read(t.orientation);read(t.scaleShear);
    };
    for(unsigned i=0;i<count;++i){
        if(size-offset<72)return fail();SkeletonBone bone;auto parent=U32(p+offset);bone.parent=parent==0xffffffffu?-1:int(parent);offset+=4;
        const auto length=U32(p+offset);offset+=4;if(length<1||length>128||size-offset<136+length)return fail();
        for(unsigned k=0;k<16;++k){bone.inverseBind[k]=F32(p+offset);offset+=4;}
        for(unsigned k=0;k<length;++k)if(p[offset+k]<32||p[offset+k]>126)return fail();
        bone.name.assign(reinterpret_cast<const char*>(p+offset),length);offset+=length;
        const auto tracked=U32(p+offset);offset+=4;if(tracked>1)return fail();bone.tracked=tracked!=0;
        readTransform(bone.rest);pose.skeleton.push_back(std::move(bone));
    }
    if(std::uint64_t(pose.frames)*count*68!=size-offset)return fail();
    pose.transforms.resize(pose.frames*count);
    for(auto& t:pose.transforms)readTransform(t);
    if(!Valid(pose))return fail();out=std::move(pose);return true;
}
bool RebuildLocalPose(const LocalPoseAnimation& pose,BoneAnimation& out,AttachmentPose& hands,std::string& error,
                      const std::atomic_bool* cancelled){
    out={};hands={};error.clear();const auto fail=[&](){error="No se puede reconstruir el esqueleto original";return false;};
    const auto stopping=[cancelled,&error]{
        if(!cancelled||!cancelled->load(std::memory_order_relaxed))return false;
        error="Reconstrucción del esqueleto cancelada.";
        return true;
    };
    if(stopping())return false;
    if(!Valid(pose))return fail();const auto count=unsigned(pose.skeleton.size());std::array<unsigned,2> indices{count,count};
    for(unsigned i=0;i<count;++i)for(unsigned hand=0;hand<2;++hand)if(pose.skeleton[i].name==(hand?"equip_left":"equip_right")){
        if(indices[hand]!=count)return fail();indices[hand]=i;
    }
    if(indices[0]==count||indices[1]==count)return fail();
    BoneAnimation bones{pose.frames,count,pose.fps,pose.duration,{}};
    bones.completeEndpoint=pose.oneShot;
    AttachmentPose tracks{pose.frames,2,pose.fps,pose.duration,{}};
    bones.matrices.reserve(pose.frames*count);tracks.matrices.reserve(pose.frames*2);std::vector<Matrix4> world(count);
    for(unsigned frame=0;frame<pose.frames;++frame){
        if(stopping())return false;
        for(unsigned i=0;i<count;++i){
            const auto& bone=pose.skeleton[i];const auto local=LocalTransformMatrix(pose.transforms[frame*count+i]);
            world[i]=bone.parent<0?local:ComposeAttachment(world[bone.parent],local);
            auto composite=ComposeAttachment(world[i],bone.inverseBind);
            for(float v:world[i])if(!std::isfinite(v)||std::abs(v)>1e6f)return fail();
            for(float v:composite)if(!std::isfinite(v)||std::abs(v)>1e6f)return fail();
            bones.matrices.push_back(composite);
        }
        for(auto index:indices)tracks.matrices.push_back(world[index]);
    }
    if(stopping())return false;
    out=std::move(bones);hands=std::move(tracks);return true;
}
LocalTransform BlendLocalTransform(const LocalTransform& a,const LocalTransform& b,float alpha){
    if(alpha<=0)return a;if(alpha>=1)return b;LocalTransform out;out.flags=a.flags|b.flags;
    LocalTransform identity;
    const auto& ap=(a.flags&1)?a.position:identity.position;const auto& bp=(b.flags&1)?b.position:identity.position;
    const auto& aq=(a.flags&2)?a.orientation:identity.orientation;const auto& bq=(b.flags&2)?b.orientation:identity.orientation;
    const auto& as=(a.flags&4)?a.scaleShear:identity.scaleShear;const auto& bs=(b.flags&4)?b.scaleShear:identity.scaleShear;
    for(unsigned i=0;i<3;++i)out.position[i]=ap[i]+(bp[i]-ap[i])*alpha;
    for(unsigned i=0;i<9;++i)out.scaleShear[i]=as[i]+(bs[i]-as[i])*alpha;
    float dot=0,norm=0;for(unsigned i=0;i<4;++i)dot+=aq[i]*bq[i];
    const float sign=dot<0?-1.f:1.f;
    for(unsigned i=0;i<4;++i){out.orientation[i]=aq[i]*(1-alpha)+bq[i]*(alpha*sign);norm+=out.orientation[i]*out.orientation[i];}
    if(norm>0){const auto reciprocal=1.f/std::sqrt(norm);for(auto& v:out.orientation)v*=reciprocal;}
    return out;
}
bool SampleLocalBlend(const LocalPoseAnimation& current,const FrameSample& sample,
                      const LocalPoseAnimation* previous,const FrameSample& before,float weight,
                      LocalFramePose& out,std::string& error){
    out={};error.clear();const auto fail=[&](){error="Mezcla de huesos original incompatible";return false;};
    const auto validSample=[](const LocalPoseAnimation& p,const FrameSample& f){return Valid(p)&&f.first<p.frames&&f.second<p.frames&&std::isfinite(f.alpha)&&f.alpha>=0&&f.alpha<=1;};
    if(!validSample(current,sample)||!std::isfinite(weight)||weight<0||weight>1)return fail();
    // Granny skips tracks at/below GrannyTrackWeightEpsilon before normalizing.
    if(weight<=.001f)weight=0;else if(1.f-weight<=.001f)weight=1;
    const auto count=current.skeleton.size();
    if(weight>0){
        if(!previous||!validSample(*previous,before)||previous->skeleton.size()!=count)return fail();
        for(unsigned i=0;i<count;++i){const auto& a=current.skeleton[i];const auto& b=previous->skeleton[i];
            if(a.parent!=b.parent||a.name!=b.name||a.inverseBind!=b.inverseBind||!SameTransform(a.rest,b.rest))return fail();}
    }
    std::vector<Matrix4> world(count);LocalFramePose frame;frame.composite.reserve(count);std::array<unsigned,2> hands{};
    for(unsigned i=0;i<count;++i){
        const auto& bone=current.skeleton[i];auto transform=bone.rest;
        const float incoming=bone.tracked?1.f-weight:0.f;
        const float outgoing=weight>0&&previous->skeleton[i].tracked?weight:0.f;
        const float total=incoming+outgoing;
        if(total>0){
            auto target=BlendLocalTransform(current.transforms[sample.first*count+i],current.transforms[sample.second*count+i],sample.alpha);
            if(outgoing>0){const auto source=BlendLocalTransform(previous->transforms[before.first*count+i],previous->transforms[before.second*count+i],before.alpha);
                target=BlendLocalTransform(target,source,outgoing/total);}
            transform=total<.2f?BlendLocalTransform(bone.rest,target,total/.2f):target;
        }
        auto local=LocalTransformMatrix(transform);
        world[i]=bone.parent<0?local:ComposeAttachment(world[bone.parent],local);
        auto composite=ComposeAttachment(world[i],bone.inverseBind);
        for(float v:composite)if(!std::isfinite(v)||std::abs(v)>1e6f)return fail();frame.composite.push_back(composite);
        for(unsigned h=0;h<2;++h)if(bone.name==(h?"equip_left":"equip_right")){++hands[h];frame.hands[h]=world[i];}
    }
    if(hands[0]!=1||hands[1]!=1)return fail();out=std::move(frame);return true;
}
}
