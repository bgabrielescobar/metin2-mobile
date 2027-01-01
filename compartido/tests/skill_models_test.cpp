#include <m2/model/Skinning.h>
#include <m2/model/AnimationSet.h>
#include <m2/model/AttachmentPose.h>
#include <m2/net/Skills.h>
#include <m2/net/OffensiveSkill.h>
#include <rapidjson/document.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
using Path=std::filesystem::path;using namespace m2::model;
std::vector<char> Read(const Path& p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("Missing original skill asset");return {(std::istreambuf_iterator<char>(f)),{}};}
void Check(bool v,const std::string& s){if(!v)throw std::runtime_error(s);}
int main(int argc,char** argv){try{
    Check(argc==4||argc==5,"Expected skin, battle and skill roots");const Path skin=argv[1],battle=argv[2],skills=argv[3],offensive=argc==5?Path(argv[4]):Path();
    auto bytes=Read(skin/"manifest.json");rapidjson::Document d;d.Parse(bytes.data(),bytes.size());Check(!d.HasParseError(),"Skin manifest");
    unsigned checked=0;std::size_t maximum=0;
    for(const auto& appearance:d["appearances"].GetArray()){
        const auto race=appearance["race"].GetUint();if(race!=0&&race!=4)continue;
        SkinMesh mesh;std::string error;bytes=Read(skin/"models"/(std::string(appearance["model"].GetString())+".m2skin"));
        Check(DecodeSkinMesh(bytes.data(),bytes.size(),mesh,error),error);AnimationSet set;
        std::vector<std::string> names{"idle","walk","run","attack","attack2","attack3","attack4","dead","geomgyeong","jeongwi","cheongeun"};if(argc==5)names.push_back("palbang");
        for(const std::string& name:names){
            const bool skill=name=="palbang"||name=="geomgyeong"||name=="jeongwi"||name=="cheongeun";
            const Path root=name=="palbang"?offensive:skill?skills:name=="idle"||name=="walk"||name=="run"?skin:battle;
            const auto base=root/("race"+std::to_string(race))/name;BoneAnimation bones;bytes=Read(base.string()+".m2bones");
            Check(DecodeBoneAnimation(bytes.data(),bytes.size(),bones,error),error);ModelData model;Check(BakeSkinAnimation(mesh,bones,model,error),error);
            Check(name=="idle"?set.Reset(model,error):set.Add(name,model,error),error);
            if(skill){AttachmentPose hand;bytes=Read(base.string()+".m2attach");Check(DecodeAttachment(bytes.data(),bytes.size(),hand,error),error);
                Check(hand.frames==bones.frames&&std::abs(hand.duration-bones.duration)<.00001f&&std::abs(hand.fps-bones.fps)<.00001f,"Body and equipped hand must share original time");
                const auto id=name=="geomgyeong"?4:name=="jeongwi"?3:19;
                Check(std::abs(bones.duration*1000-(name=="palbang"?2000:m2::net::SelfSkill(id)->castMs))<1,"Network recovery matches original motion");}
        }
        Check(set.Count()==unsigned(argc==5?12:11)&&set.PoseBytes()<=DefaultModelByteLimit,"Eleven clips retain 64 MiB bound");maximum=std::max(maximum,set.PoseBytes());++checked;
    }
    Check(checked==28,"All warrior appearances tested");std::cout<<"PASS original skills: "<<checked<<" armor appearances, "<<(argc==5?12:11)<<" clips, max pose bytes "<<maximum<<" / "<<DefaultModelByteLimit<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
