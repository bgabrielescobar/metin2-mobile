#include <m2/input/SwordCombo.h>
#include <m2/model/Skinning.h>
#include <m2/model/AttachmentPose.h>
#include <rapidjson/document.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <cmath>
using namespace m2::model;
using Path=std::filesystem::path;
std::vector<std::uint8_t> Read(const Path& path){
    std::ifstream f(path,std::ios::binary);
    if(!f)throw std::runtime_error("Missing Ninja sword fixture: "+path.string());
    return {std::istreambuf_iterator<char>(f),{}};
}
void CheckAt(bool ok,int line){if(!ok)throw std::runtime_error("Ninja sword skin/weapon contract failed at line "+std::to_string(line));}
#define Check(ok) CheckAt((ok),__LINE__)
int main(int argc,char** argv){try{
    Check(argc==3);const Path root=argv[1],skins=argv[2];std::string error;
    auto bytes=Read(skins/"manifest.json");rapidjson::Document catalog;
    catalog.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());Check(!catalog.HasParseError());
    unsigned clips=0,armors=0;
    for(unsigned race:{1u,5u})for(unsigned step=0;step<7;++step){
        const std::string clip=step?"attack"+std::to_string(step+1):"attack";
        const auto base=root/("race"+std::to_string(race))/clip;
        bytes=Read(base.string()+".m2bones");BoneAnimation bones;
        Check(DecodeBoneAnimation(bytes.data(),bytes.size(),bones,error));
        bytes=Read(base.string()+".m2attach");AttachmentPose hands;
        Check(DecodeAttachment(bytes.data(),bytes.size(),hands,error));
        const auto& timing=step<4?m2::input::SwordComboForRace(race)[step]:m2::input::NinjaSwordMotions[step];
        Check(std::abs(bones.duration-timing.duration)<.00001&&bones.frames==hands.frames&&
              bones.duration==hands.duration&&bones.fps==hands.fps);
        Check(hands.hands==1&&std::any_of(hands.matrices.begin(),hands.matrices.end(),
            [&](const Matrix4& matrix){return matrix!=hands.matrices.front();}));
        for(unsigned frame=0;frame<hands.frames;++frame){
            Matrix4 hand;Check(SampleAttachment(hands,{frame,frame,0},0,hand));
        }
        for(const auto& model:catalog["models"].GetObject())if(model.value["race"].GetUint()==race){
            bytes=Read(skins/model.value["file"].GetString());SkinMesh mesh;ModelData baked;
            Check(DecodeSkinMesh(bytes.data(),bytes.size(),mesh,error));
            Check(BakeSkinAnimation(mesh,bones,baked,error)&&baked.frameCount==bones.frames);
            ++armors;
        }
        ++clips;
    }
    Check(clips==14&&armors>=14);
    std::cout<<"PASS original Ninja sword: "<<clips<<" clips, "<<armors<<" armor reconstructions and matching weapon tracks\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
