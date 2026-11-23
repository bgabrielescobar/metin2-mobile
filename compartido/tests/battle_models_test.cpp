#include <m2/input/SwordCombo.h>
#include <m2/model/Skinning.h>
#include <m2/model/AttachmentPose.h>
#include <m2/model/AnimationSet.h>
#include <rapidjson/document.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <cmath>
#include <stdexcept>
using namespace m2::model;using Path=std::filesystem::path;
using Bytes=std::vector<std::uint8_t>;
void CheckAt(bool condition,int line,const char* expression){
    if(!condition)throw std::runtime_error("original battle model contract failed at "+std::to_string(line)+": "+expression);
}
#define Check(condition) CheckAt((condition),__LINE__,#condition)
Bytes Read(const Path& p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("missing animation resource: "+p.string());return Bytes(std::istreambuf_iterator<char>(f),{});}
int main(int argc,char** argv){try{
    Check(argc==4||argc==5||argc==7||argc==8||argc==9||argc==10||argc==11);const bool swordShot=argc==11,stomp=argc>=10,strike=argc>=9,pulse=argc>=8,both=argc>=7,combo=argc>=5;const Path root=argv[1],work=argv[2],armors=argv[3];std::string error;double maxError=0;std::uint64_t vertices=0;unsigned clips=0,armorClips=0,sets=0;std::size_t maxPoseBytes=0;
    std::vector<std::string> names=combo?std::vector<std::string>{"attack","attack2","attack3","attack4","dead"}:std::vector<std::string>{"attack","dead"};
    if(both){
        names.insert(names.end(),{"attack_twohand","attack_twohand2","attack_twohand3","attack_twohand4"});
        const auto data=Read(root/"manifest.json");rapidjson::Document manifest;
        manifest.Parse(reinterpret_cast<const char*>(data.data()),data.size());
        Check(!manifest.HasParseError());
        using m2::input::SwordStyle;
        for(unsigned race:{0u,4u})for(auto style:{SwordStyle::OneHand,SwordStyle::TwoHand}){
            const bool twoHand=style==SwordStyle::TwoHand;
            const auto& group=manifest[twoHand?"twohand":"races"][std::to_string(race).c_str()];
            const auto& timings=m2::input::SwordComboForRace(race,style);
            for(unsigned step=0;step<4;++step){
                const auto& clip=group[names[(twoHand?5:0)+step].c_str()];
                const auto& t=timings[step];
                Check(std::abs(clip["duration"].GetDouble()-t.duration)<.00001&&std::abs(clip["impact"].GetDouble()-t.impact)<.00001&&
                      std::abs(clip["pre"].GetDouble()-t.preInput)<.00001&&std::abs(clip["direct"].GetDouble()-t.directInput)<.00001&&
                      std::abs(clip["limit"].GetDouble()-t.inputLimit)<.00001);
            }
        }
    }
    for(unsigned race:{0u,4u})for(const std::string& clip:names){
        const auto prefix="race"+std::to_string(race)+"-"+clip;auto bytes=Read(root/("race"+std::to_string(race))/(clip+".m2bones"));BoneAnimation bones;
        Check(DecodeBoneAnimation(bytes.data(),bytes.size(),bones,error));bytes=Read(work/(prefix+".m2skin"));SkinMesh mesh;
        Check(DecodeSkinMesh(bytes.data(),bytes.size(),mesh,error));ModelData rebuilt,original;
        Check(BakeSkinAnimation(mesh,bones,rebuilt,error));bytes=Read(work/(prefix+".m2model"));Check(DecodeModel(bytes.data(),bytes.size(),original,error));
        Check(rebuilt.poses.size()==original.poses.size()&&rebuilt.indices==original.indices&&rebuilt.frameCount==original.frameCount&&rebuilt.duration==original.duration);
        for(std::size_t i=0;i<rebuilt.poses.size();++i){const auto& a=rebuilt.poses[i];const auto& b=original.poses[i];maxError=std::max({maxError,double(std::abs(a.x-b.x)),double(std::abs(a.y-b.y)),double(std::abs(a.z-b.z)),double(std::abs(a.nx-b.nx)),double(std::abs(a.ny-b.ny)),double(std::abs(a.nz-b.nz))});}
        bytes=Read(root/("race"+std::to_string(race))/(clip+".m2attach"));AttachmentPose hands;Check(DecodeAttachment(bytes.data(),bytes.size(),hands,error));
        Check(hands.frames==bones.frames&&hands.duration==bones.duration&&hands.fps==bones.fps);
        for(unsigned f=0;f<bones.frames;++f){Matrix4 local;Check(SampleAttachment(hands,{f,f,0},0,local));}
        vertices+=rebuilt.poses.size();++clips;
        bytes=Read(armors/"manifest.json");rapidjson::Document d;d.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());Check(!d.HasParseError());
        for(auto it=d["models"].MemberBegin();it!=d["models"].MemberEnd();++it)if(it->value["race"].GetUint()==race){
            bytes=Read(armors/it->value["file"].GetString());Check(DecodeSkinMesh(bytes.data(),bytes.size(),mesh,error));Check(BakeSkinAnimation(mesh,bones,rebuilt,error));++armorClips;
        }
    }
    if(combo){auto bytes=Read(armors/"manifest.json");rapidjson::Document d;d.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());Check(!d.HasParseError());
        for(auto it=d["models"].MemberBegin();it!=d["models"].MemberEnd();++it){const unsigned race=it->value["race"].GetUint();if(race!=0&&race!=4)continue;
            bytes=Read(armors/it->value["file"].GetString());SkinMesh mesh;Check(DecodeSkinMesh(bytes.data(),bytes.size(),mesh,error));AnimationSet animations;
            std::vector<std::string> all{"idle","walk","run"};all.insert(all.end(),names.begin(),names.end());
            if(both)all.insert(all.end(),{"geomgyeong","jeongwi","cheongeun","palbang"});
            if(pulse)all.push_back("gigongcham");
            if(strike)all.push_back("gyeoksan");
            if(stomp)all.push_back("daejin");
            if(swordShot)all.push_back("geompung");
            for(const auto& clip:all){
                Path source=root;
                if(clip=="idle"||clip=="walk"||clip=="run")source=armors;
                else if(both&&(clip=="geomgyeong"||clip=="jeongwi"||clip=="cheongeun"))source=argv[5];
                else if(both&&clip=="palbang")source=argv[6];
                else if(pulse&&clip=="gigongcham")source=argv[7];
                else if(strike&&clip=="gyeoksan")source=argv[8];
                else if(stomp&&clip=="daejin")source=argv[9];
                else if(swordShot&&clip=="geompung")source=argv[10];
                bytes=Read(source/("race"+std::to_string(race))/(clip+".m2bones"));BoneAnimation bones;ModelData model;
                Check(DecodeBoneAnimation(bytes.data(),bytes.size(),bones,error)&&BakeSkinAnimation(mesh,bones,model,error));
                if(clip=="gigongcham"||clip=="gyeoksan"||clip=="daejin"||clip=="geompung"){
                    bytes=Read(source/("race"+std::to_string(race))/(clip+".m2attach"));AttachmentPose hands;
                    Check(DecodeAttachment(bytes.data(),bytes.size(),hands,error));
                    Check(hands.frames==bones.frames&&hands.duration==bones.duration&&hands.fps==bones.fps);
                    for(unsigned frame=0;frame<bones.frames;++frame){
                        Matrix4 matrix;Check(SampleAttachment(hands,{frame,frame,0},0,matrix));
                    }
                }
                if(!(clip=="idle"?animations.Reset(model,error):animations.Add(clip,model,error))){
                    throw std::runtime_error(std::string(it->name.GetString())+"/"+clip+": "+error);
                }}
            Check(animations.Count()==all.size());maxPoseBytes=std::max(maxPoseBytes,animations.PoseBytes());++sets;
        }
    }
    Check(maxError<=.002&&clips==names.size()*2&&armorClips>0);
    std::cout<<"{\"success\":true,\"clips\":"<<clips<<",\"pose_vertices\":"<<vertices<<",\"max_float_error\":"<<maxError<<",\"armor_clips\":"<<armorClips<<",\"animation_sets\":"<<sets<<",\"clips_per_set\":"<<(swordShot?20:stomp?19:strike?18:pulse?17:both?16:combo?8:0)<<",\"max_pose_bytes\":"<<maxPoseBytes<<"}\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
