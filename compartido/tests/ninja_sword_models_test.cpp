#include <m2/input/BowAttack.h>
#include <m2/model/BowLocomotion.h>
#include <m2/input/SwordCombo.h>
#include <m2/model/Skinning.h>
#include <m2/model/LocalPose.h>
#include <m2/model/AnimationSet.h>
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
    Check(argc==3||argc==4);const bool daggers=argc==4&&std::string(argv[3])=="--daggers",bow=argc==4&&std::string(argv[3])=="--bow";
    const Path root=argv[1],skins=argv[2];std::string error;
    auto manifestBytes=Read(root/"manifest.json");rapidjson::Document manifest;
    manifest.Parse(reinterpret_cast<const char*>(manifestBytes.data()),manifestBytes.size());Check(!manifest.HasParseError());
    auto bytes=Read(skins/"manifest.json");rapidjson::Document catalog;
    catalog.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());Check(!catalog.HasParseError());
    unsigned clips=0,armors=0;
    for(unsigned race:{1u,5u})for(unsigned step=0;step<(bow?5u:daggers?8u:7u);++step){
        const std::string prefix=bow?"attack_bow":daggers?"attack_dagger":"attack";
        const std::string clip=bow&&step?BowLocomotionClips[step-1]:step?prefix+std::to_string(step+1):prefix;
        const auto base=root/("race"+std::to_string(race))/clip;
        bytes=Read(base.string()+".m2bones");BoneAnimation bones;
        Check(DecodeBoneAnimation(bytes.data(),bytes.size(),bones,error));
        bytes=Read(base.string()+".m2attach");AttachmentPose hands;
        Check(DecodeAttachment(bytes.data(),bytes.size(),hands,error));
        BoneAnimation legacyBones;LocalPoseAnimation local,attackLocal;
        if(bow){
            legacyBones=bones;
            bytes=Read(base.string()+".m2local");
            Check(DecodeLocalPose(bytes.data(),bytes.size(),local,error));
            Check(RebuildLocalPose(local,bones,hands,error));
            bytes=Read(root/("race"+std::to_string(race))/"attack_bow.m2local");
            Check(DecodeLocalPose(bytes.data(),bytes.size(),attackLocal,error));
        }
        const auto& timing=daggers?m2::input::NinjaDaggerMotionsForRace(race)[step]:
            step<4?m2::input::SwordComboForRace(race)[step]:m2::input::NinjaSwordMotions[step];
        const auto duration=bow?(step?manifest["locomotion"][std::to_string(race).c_str()][clip.c_str()]["duration"].GetDouble():m2::input::NinjaBowDuration):timing.duration;
        Check(std::abs(bones.duration-duration)<.00001&&bones.frames==hands.frames&&
              bones.duration==hands.duration&&bones.fps==hands.fps);
        Check(hands.hands==((bow||daggers)?2u:1u));
        for(unsigned side=0;side<hands.hands;++side){
            bool animated=false;
            for(unsigned frame=0;frame<hands.frames;++frame){
                Matrix4 hand;Check(SampleAttachment(hands,{frame,frame,0},side,hand));
                animated|=hand!=hands.matrices[side];
            }
            Check(animated);
        }
        if(daggers){
            const auto& original=manifest["timings"][std::to_string(race).c_str()][clip.c_str()];
            Check(std::abs(original["pre"].GetDouble()-timing.preInput)<.000001&&
                  std::abs(original["direct"].GetDouble()-timing.directInput)<.000001&&
                  std::abs(original["limit"].GetDouble()-timing.inputLimit)<.000001);
            const auto count=m2::input::StrikeContactCount(m2::input::SwordStyle::DualHand,step);
            Check(original["contacts"].Size()==count);
            for(unsigned i=0;i<count;++i){
                const auto contact=m2::input::StrikeContact(race,m2::input::SwordStyle::DualHand,step,i);
                Check(std::abs(contact.begin-original["contacts"][i]["begin"].GetDouble())<.000001&&
                      std::abs(contact.end-original["contacts"][i]["end"].GetDouble())<.000001);
            }
            if(step<4){
                const auto advance=m2::input::SwordAdvance(m2::input::SwordStyle::DualHand,race)[step];
                Check(std::abs(advance[0]-original["accumulation"][0].GetDouble())<.00001&&
                      std::abs(advance[1]+original["accumulation"][1].GetDouble())<.00001);
            }
        }
        for(const auto& model:catalog["models"].GetObject())if(model.value["race"].GetUint()==race){
            bytes=Read(skins/model.value["file"].GetString());SkinMesh mesh;ModelData baked;
            Check(DecodeSkinMesh(bytes.data(),bytes.size(),mesh,error));
            Check(BakeSkinAnimation(mesh,bones,baked,error)&&baked.frameCount==bones.frames);
            if(bow){
                Check(baked.completeEndpoint==local.oneShot);
                if(local.oneShot){AnimationSet playback;Check(playback.Reset(baked,error)&&playback.Select("idle",0,0,false,true,0,1));FrameSample sample;
                    Check(!playback.CurrentClip()->repeatsFirstFrame);
                    Check(playback.Sample(baked.duration,sample)&&sample.second==baked.frameCount-1&&sample.alpha==1);
                    const double tail=baked.duration*(baked.frameCount-1.5)/(baked.frameCount-1);
                    Check(playback.Sample(tail,sample)&&sample.first==baked.frameCount-2&&std::abs(sample.alpha-.5f)<.00001f);
                }
                for(float weight:{0.f,.1f,.5f,.9f,1.f})for(bool middle:{false,true}){
                    LocalFramePose mixed;std::vector<PoseVertex> vertices;const auto f=middle?local.frames/3:0u,old=middle?attackLocal.frames/3:0u;
                    Check(SampleLocalBlend(local,{f,f,0},&attackLocal,{old,old,0},weight,mixed,error));
                    Check(DeformSkinPose(mesh,mixed.composite,vertices,error)&&vertices.size()==baked.vertexCount);
                }
                ModelData reference;Check(BakeSkinAnimation(mesh,legacyBones,reference,error));Check(reference.poses.size()==baked.poses.size());
                for(unsigned frame=0;frame<bones.frames;++frame){
                    const auto start=bones.matrices.begin()+frame*bones.bones;std::vector<Matrix4> matrices(start,start+bones.bones);std::vector<PoseVertex> deformed;
                    Check(DeformSkinPose(mesh,matrices,deformed,error)&&deformed.size()==baked.vertexCount);
                    for(unsigned i=0;i<deformed.size();++i){const auto& a=deformed[i];const auto& b=baked.poses[frame*baked.vertexCount+i];
                        Check(std::abs(a.x-b.x)<.00001f&&std::abs(a.y-b.y)<.00001f&&std::abs(a.z-b.z)<.00001f);
                        Check(std::abs(a.nx-b.nx)<.00001f&&std::abs(a.ny-b.ny)<.00001f&&std::abs(a.nz-b.nz)<.00001f);
                    }
                    if(frame==0){matrices.pop_back();Check(!DeformSkinPose(mesh,matrices,deformed,error)&&deformed.empty());}
                }
                for(unsigned i=0;i<baked.poses.size();++i){const auto& a=baked.poses[i];const auto& b=reference.poses[i];
                    Check(std::abs(a.x-b.x)<.001f&&std::abs(a.y-b.y)<.001f&&std::abs(a.z-b.z)<.001f);
                    Check(std::abs(a.nx-b.nx)<.00001f&&std::abs(a.ny-b.ny)<.00001f&&std::abs(a.nz-b.nz)<.00001f);
                }
            }
            ++armors;
        }
        ++clips;
    }
    Check(clips==(bow?10u:daggers?16u:14u)&&armors>=clips);
    std::cout<<"PASS original Ninja "<<(bow?"bow":daggers?"daggers":"sword")<<": "<<clips<<" clips, "<<armors<<" armor reconstructions and matching weapon tracks\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
