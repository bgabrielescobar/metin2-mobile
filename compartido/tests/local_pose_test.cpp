#include <m2/model/LocalPose.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <cmath>
using namespace m2::model;
using Bytes=std::vector<unsigned char>;
void CheckAt(bool ok,int line){if(!ok)throw std::runtime_error("Local pose contract failed at line "+std::to_string(line));}
#define Check(v) CheckAt((v),__LINE__)
Bytes Read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);Check(bool(f));return {std::istreambuf_iterator<char>(f),{}};}
void U32(Bytes& b,std::size_t offset,unsigned n){for(unsigned i=0;i<4;++i)b.at(offset+i)=static_cast<unsigned char>(n>>(i*8));}
unsigned U32(const Bytes& b,std::size_t offset){return b.at(offset)|(unsigned(b.at(offset+1))<<8)|(unsigned(b.at(offset+2))<<16)|(unsigned(b.at(offset+3))<<24);}
float Difference(const std::vector<Matrix4>& a,const std::vector<Matrix4>& b){
    Check(a.size()==b.size());float maximum=0;
    for(unsigned i=0;i<a.size();++i)for(unsigned k=0;k<16;++k)maximum=std::max(maximum,std::abs(a[i][k]-b[i][k]));
    return maximum;
}
int main(int argc,char** argv){try{
    Check(argc==2);const std::filesystem::path root=argv[1];std::string error;unsigned samples=0;float maxDelta=0;
    for(unsigned race:{1u,5u})for(auto clip:{"attack_bow","idle_bow","idle_bow_alt","walk_bow","run_bow"}){
        const auto base=root/("race"+std::to_string(race))/clip;auto bytes=Read(base.string()+".m2local");LocalPoseAnimation pose;
        Check(DecodeLocalPose(bytes.data(),bytes.size(),pose,error));Check(pose.skeleton.size()==(race==1?80:91));
        Check(pose.oneShot==(std::string(clip)=="attack_bow"));
        Check(pose.skeleton.back().name=="__m2_identity");BoneAnimation bones,original;AttachmentPose hands,originalHands;
        Check(RebuildLocalPose(pose,bones,hands,error));auto legacy=Read(base.string()+".m2bones");
        Check(bones.completeEndpoint==pose.oneShot);
        Check(DecodeBoneAnimation(legacy.data(),legacy.size(),original,error));legacy=Read(base.string()+".m2attach");
        Check(DecodeAttachment(legacy.data(),legacy.size(),originalHands,error));
        Check(bones.frames==original.frames&&bones.bones==original.bones&&bones.fps==original.fps&&bones.duration==original.duration);
        Check(hands.frames==originalHands.frames&&hands.hands==2&&hands.fps==originalHands.fps&&hands.duration==originalHands.duration);
        for(unsigned f=0;f<pose.frames;++f){LocalFramePose single;
            Check(SampleLocalBlend(pose,{f,f,0},nullptr,{},0,single,error));
            for(unsigned i=0;i<single.composite.size();++i)for(unsigned k=0;k<16;++k)
                Check(std::abs(single.composite[i][k]-original.matrices[f*original.bones+i][k])<.0003f);
            for(unsigned h=0;h<2;++h)for(unsigned k=0;k<16;++k)
                Check(std::abs(single.hands[h][k]-originalHands.matrices[f*2+h][k])<.0003f);
        }
        const auto delta=std::max(Difference(bones.matrices,original.matrices),Difference(hands.matrices,originalHands.matrices));
        Check(delta<.0003f);maxDelta=std::max(maxDelta,delta);samples+=pose.transforms.size();
        // Both quaternion signs describe the same rotation.
        auto negated=pose;for(auto& t:negated.transforms)for(float& v:t.orientation)v=-v;
        BoneAnimation opposite;AttachmentPose oppositeHands;Check(RebuildLocalPose(negated,opposite,oppositeHands,error));
        Check(Difference(bones.matrices,opposite.matrices)==0&&Difference(hands.matrices,oppositeHands.matrices)==0);
        const auto reject=[&](const Bytes& bad){LocalPoseAnimation output=pose;Check(!DecodeLocalPose(bad.data(),bad.size(),output,error)&&!error.empty());
            Check(output.frames==0&&output.skeleton.empty()&&output.transforms.empty());};
        auto bad=bytes;bad.pop_back();reject(bad);bad=bytes;bad.push_back(0);reject(bad);
        for(auto offset:{8u,12u,16u,20u,24u,28u,32u,36u,40u}){bad=bytes;U32(bad,offset,0x7fc00000u);reject(bad);}
        bad=bytes;U32(bad,32,0);reject(bad); // Root cannot parent itself.
        bad=bytes;U32(bad,8,1);reject(bad); // Old files cannot invent missing track/rest metadata.
        const auto metadata=32+72+U32(bytes,36);
        bad=bytes;U32(bad,metadata,2);reject(bad);
        for(auto offset:{4u,8u,20u,36u}){bad=bytes;U32(bad,metadata+offset,0x7fc00000u);reject(bad);}
        std::size_t at=32;for(unsigned i=0;i<pose.skeleton.size();++i)at+=144+U32(bytes,at+4);
        for(auto offset:{0u,4u,16u,32u}){bad=bytes;U32(bad,at+offset,0x7fc00000u);reject(bad);}
        bad=bytes;U32(bad,at+16,0);U32(bad,at+20,0);U32(bad,at+24,0);U32(bad,at+28,0);U32(bad,at,U32(bytes,at)|2);reject(bad);
        const auto invalid=[&](LocalPoseAnimation badPose){bones=original;hands=originalHands;
            Check(!RebuildLocalPose(badPose,bones,hands,error)&&!error.empty());Check(bones.matrices.empty()&&hands.matrices.empty()&&bones.frames==0&&hands.frames==0);};
        auto invalidPose=pose;invalidPose.skeleton[0].parent=0;invalid(invalidPose);
        invalidPose=pose;invalidPose.transforms.pop_back();invalid(invalidPose);
        invalidPose=pose;invalidPose.transforms[0].position[0]=std::numeric_limits<float>::infinity();invalid(invalidPose);
        invalidPose=pose;for(auto& bone:invalidPose.skeleton)if(bone.name=="equip_left")bone.name="equip_right";invalid(invalidPose);
    }
    LocalPoseAnimation empty;Check(!DecodeLocalPose(nullptr,32,empty,error));
    std::cout<<"PASS original local skeletons: 10 clips, "<<samples<<" bone samples; max SDK matrix delta "<<maxDelta<<"; malformed resources rejected\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
