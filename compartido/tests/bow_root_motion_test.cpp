#include <m2/model/RootMotion.h>
#include <m2/model/Skinning.h>
#include <rapidjson/document.h>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace m2::model;using Path=std::filesystem::path;
void CheckAt(bool ok,int line){if(!ok)throw std::runtime_error("Original bow root motion failed at "+std::to_string(line));}
#define Check(ok) CheckAt((ok),__LINE__)
std::vector<unsigned char> Read(const Path& p){std::ifstream f(p,std::ios::binary);Check(bool(f));return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv){try{
    Check(argc==2);const Path root=argv[1];auto bytes=Read(root/"manifest.json");rapidjson::Document catalog;
    catalog.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());Check(!catalog.HasParseError());
    unsigned probes=0;std::string error;
    for(unsigned race:{1u,5u})for(const char* clip:{"walk_bow","run_bow"}){
        const auto stem=root/("race"+std::to_string(race))/clip;bytes=Read(stem.string()+".m2root");RootMotion motion;
        Check(DecodeRootMotion(bytes.data(),bytes.size(),motion,error));
        const auto& reference=catalog["root_motion"][std::to_string(race).c_str()][clip];
        Check(reference["sdk_checks"].GetUint()==80&&reference["probes"].Size()==36);
        for(unsigned i=0;i<3;++i)Check(std::abs(motion.velocity[i]-reference["velocity"][i].GetDouble())<.00001);
        for(const auto& row:reference["probes"].GetArray()){
            const auto offset=RootMotionOffset(motion,row[2].GetDouble(),row[0].GetFloat(),row[1].GetDouble());
            Check(std::abs(offset[0]-row[3].GetDouble())<.001&&std::abs(offset[1]-row[4].GetDouble())<.001);++probes;
        }
        for(unsigned fps:{26u,60u,144u})for(double speed:{.5,1.,2.})for(double strength:{.25,1.}){
            double total=0;for(unsigned frame=0;frame<fps*10;++frame)total+=RootMotionDistance(motion,1./fps,speed)*strength;
            Check(std::abs(total+double(motion.velocity[1])*10*speed*strength)<.0001);
        }
        Check(RootMotionDistance(motion,.1,0)==0&&RootMotionDistance(motion,-1)==0);
        Check(RootMotionDistance(motion,.1,4)==0&&RootMotionDistance(motion,std::numeric_limits<double>::infinity())==0);
        auto broken=bytes;broken.push_back(0);RootMotion rejected;Check(!DecodeRootMotion(broken.data(),broken.size(),rejected,error)&&!rejected.duration);
        broken=bytes;broken[8]=0;Check(!DecodeRootMotion(broken.data(),broken.size(),rejected,error));
        broken=bytes;broken[19]=0x3f;Check(!DecodeRootMotion(broken.data(),broken.size(),rejected,error)); // Non-planar/lateral extraction.
        broken=bytes;broken[23]&=0x7f;Check(!DecodeRootMotion(broken.data(),broken.size(),rejected,error)); // Positive Y.
        bytes=Read(stem.string()+".m2bones");BoneAnimation bones;Check(DecodeBoneAnimation(bytes.data(),bytes.size(),bones,error));
        Check(motion.duration==bones.duration);
    }
    Check(probes==144);std::cout<<"PASS four GR2 root profiles: 320 constant-extraction SDK checks, 144 rotated SDK references, 26/60/144 FPS and analog/speed scaling\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
