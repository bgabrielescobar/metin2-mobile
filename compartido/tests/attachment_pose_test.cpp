#include <m2/model/AttachmentPose.h>
#include <m2/model/SkillBodyMotion.h>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace m2::model;
namespace {
using Bytes=std::vector<unsigned char>;
void Check(bool v,const char* why){if(!v)throw std::runtime_error(why);}
void U32(Bytes& b,unsigned v){for(unsigned i=0;i<4;++i)b.push_back(static_cast<unsigned char>(v>>(i*8)));}
void F32(Bytes& b,float f){unsigned v;std::memcpy(&v,&f,4);U32(b,v);}
Bytes Fixture(){Bytes b={'M','2','A','T','T','A','C','H'};U32(b,1);U32(b,2);U32(b,2);F32(b,15);F32(b,1);U32(b,0);
    for(unsigned frame=0;frame<2;++frame)for(unsigned hand=0;hand<2;++hand){Matrix4 m{1,0,0,0,0,1,0,0,0,0,1,0,float(frame*10+hand),2,3,1};for(float f:m)F32(b,f);}return b;}
Bytes Read(const std::filesystem::path& p){std::ifstream in(p,std::ios::binary);Check(bool(in),"missing exported asset");return Bytes(std::istreambuf_iterator<char>(in),{});}
void Contracts(){auto bytes=Fixture();AttachmentPose d;std::string error;Check(DecodeAttachment(bytes.data(),bytes.size(),d,error),"decode exact two-hand track");Matrix4 m;
    Check(SampleAttachment(d,{0,1,.25f},1,m)&&std::abs(m[12]-3.5f)<.00001f,"left hand interpolation uses exact body sample");
    Check(!SampleAttachment(d,{0,2,0},0,m)&&!SampleAttachment(d,{0,1,1.1f},0,m)&&!SampleAttachment(d,{0,1,0},2,m),"sample bounds");
    const Matrix4 parent{0,1,0,0,-1,0,0,0,0,0,1,0,100,200,300,1};const Matrix4 child{1,0,0,0,0,1,0,0,0,0,1,0,10,20,30,1};
    m=ComposeAttachment(parent,child);Check(m[12]==80&&m[13]==210&&m[14]==330,"column-major attachment follows global heading and translation");
    m=BlendAttachment(child,parent,.5f);
    Check(m[12]==55&&m[13]==110&&m[14]==165&&std::abs(std::hypot(m[0],m[1])-1)<.00001f,
          "combo transition moves the hand without shrinking the weapon");
    Check(std::abs(m[0]*m[4]+m[1]*m[5]+m[2]*m[6])<.00001f&&BlendAttachment(child,parent,0)==child&&
          BlendAttachment(child,parent,1)==parent,"attachment blend preserves orthogonality and exact endpoints");
    for(unsigned change=0;change<8;++change){auto broken=bytes;
        if(change==0)broken[0]='X';if(change==1)broken.resize(31);if(change==2)broken.pop_back();if(change==3)broken.push_back(0);
        if(change==4)broken[12]=0xff;if(change==5)broken[16]=3;if(change==6)broken[28]=1;if(change==7){broken[32]=0;broken[33]=0;broken[34]=0xc0;broken[35]=0x7f;}
        d.frames=10;Check(!DecodeAttachment(broken.data(),broken.size(),d,error)&&d.frames==0&&d.matrices.empty(),"malformed track atomically clears state");}
    Check(!DecodeAttachment(nullptr,bytes.size(),d,error),"null input");
}
void SkillMotionContracts(){
    constexpr Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    constexpr unsigned ready=240,release=535;
    Check(!SampleSkillBodyMotion(m2::net::SwordShotSkillId,25,ready,std::nullopt),
        "warrior keeps its existing authored clip");
    for(const auto& motion:SkillBodyMotions){
        const auto* rule=m2::net::OffensiveSkillRule(motion.id);
        Check(((rule&&rule->job)||motion.id==m2::net::HealingSkillId)&&motion.strikeMs&&motion.settleMs,
              "motion maps to a class skill");
        const auto start=SampleSkillBodyMotion(motion.id,0,ready,std::nullopt);
        Check(start&&start->forward==0&&start->turn==0&&SkillBodyTilt(*start)==identity,"cast begins at rest");
        const auto middle=SampleSkillBodyMotion(motion.id,ready/2,ready,std::nullopt);
        Check(middle&&middle->lean==motion.windup.lean*.5f,"windup interpolates the bend");
        const auto waiting=SampleSkillBodyMotion(motion.id,release,ready,std::nullopt);
        const auto released=SampleSkillBodyMotion(motion.id,release,ready,0);
        Check(waiting&&released&&waiting->turn==motion.windup.turn&&released->turn==waiting->turn&&
              SkillBodyTilt(*released)==SkillBodyTilt(*waiting),"delayed release is continuous from the prepared pose");
        const auto peak=SampleSkillBodyMotion(motion.id,release+motion.strikeMs,ready,motion.strikeMs);
        Check(peak&&peak->forward==motion.followThrough.forward&&peak->turn==motion.followThrough.turn,"peak matches skill");
        const auto tilt=SkillBodyTilt(*peak);
        Check(std::abs(tilt[0]*tilt[4]+tilt[1]*tilt[5]+tilt[2]*tilt[6])<.0001f&&
            std::abs(std::hypot(tilt[8],tilt[9],tilt[10])-1)<.0001f&&
            tilt[9]*peak->lean<0,"rigid tilt follows the character forward axis");
        const auto hand=ComposeAttachment(tilt,Matrix4{1,0,0,0,0,1,0,0,0,0,1,0,0,0,100,1});
        Check(std::abs(hand[12]-tilt[8]*100)<.0001f&&std::abs(hand[13]-tilt[9]*100)<.0001f&&
            std::abs(hand[14]-tilt[10]*100)<.0001f,"weapon keeps the body tilt at hand height");
        const auto halfway=motion.strikeMs+motion.settleMs/2;
        const auto settling=SampleSkillBodyMotion(motion.id,release+halfway,ready,halfway);
        Check(settling&&std::abs(settling->forward)<std::abs(peak->forward),"recovers toward rest");
        const auto done=motion.strikeMs+motion.settleMs;
        Check(!SampleSkillBodyMotion(motion.id,release+done,ready,done),"cast stops at the end of recovery");
    }
}
void Originals(const std::filesystem::path& root,const std::filesystem::path& bodies){
    unsigned tracks=0,models=0;std::string error;
    for(unsigned race=0;race<8;++race)for(const char* clip:{"idle","walk","run"}){
        auto bytes=Read(root/("race"+std::to_string(race))/(std::string(clip)+".m2attach"));AttachmentPose d;Check(DecodeAttachment(bytes.data(),bytes.size(),d,error),"original track valid");
        bytes=Read(bodies/("race"+std::to_string(race))/(std::string(clip)+".m2model"));ModelData body;Check(DecodeModel(bytes.data(),bytes.size(),body,error),"original body valid");
        Check(d.frames==body.frameCount&&d.fps==body.fps&&std::abs(d.duration-body.duration)<.00001f,"exact same sampling as original body");
        Check(d.hands==((race%4==1||race%4==3)?2u:1u),"race equip bones match PC declarations");
        Matrix4 a,b;Check(SampleAttachment(d,{0,0,0},0,a)&&SampleAttachment(d,{d.frames/2,d.frames/2,0},0,b),"sample original hand");
        float delta=0;for(unsigned i=0;i<16;++i)delta+=std::abs(a[i]-b[i]);Check(delta>.001f,"hand actually animates");++tracks;}
    for(const auto& entry:std::filesystem::directory_iterator(root/"models")){auto bytes=Read(entry.path());ModelData data;Check(DecodeModel(bytes.data(),bytes.size(),data,error),"original static weapon valid");
        Check(data.frameCount==2&&data.duration==1,"static mesh has no invented animation");
        for(unsigned i=0;i<data.vertexCount;++i){const auto& a=data.poses[i];const auto& b=data.poses[data.vertexCount+i];Check(a.x==b.x&&a.y==b.y&&a.z==b.z,"static weapon geometry preserved");}++models;}
    Check(tracks==24&&models>100,"full export present");std::cout<<"PASS original attachments: "<<tracks<<" tracks, "<<models<<" meshes\n";
}
}
int main(int argc,char** argv){try{Contracts();SkillMotionContracts();if(argc==3)Originals(argv[1],argv[2]);std::cout<<"PASS attachment contract\n";return 0;}catch(const std::exception& e){std::cerr<<"FAIL attachments: "<<e.what()<<'\n';return 1;}}
