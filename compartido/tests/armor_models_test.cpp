#include <m2/model/AnimationSet.h>
#include <rapidjson/document.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <cmath>
using namespace m2::model;
using Path=std::filesystem::path;
void Check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::string Read(const Path& path){std::ifstream in(path,std::ios::binary);Check(bool(in),"missing original armor asset");return std::string(std::istreambuf_iterator<char>(in),{});}
ModelData Model(const Path& path){auto bytes=Read(path);ModelData d;std::string error;Check(DecodeModel(bytes.data(),bytes.size(),d,error),"portable armor decoder rejected original");return d;}
int main(int argc,char** argv){try{
    Check(argc==3,"armor and base dependency roots required");const Path root=argv[1],base=argv[2];auto bytes=Read(root/"manifest.json");rapidjson::Document m;m.Parse(bytes.data(),bytes.size());
    Check(!m.HasParseError()&&m.IsObject()&&m.HasMember("models")&&m["models"].IsObject(),"invalid fixture manifest");unsigned count=0;
    for(auto it=m["models"].MemberBegin();it!=m["models"].MemberEnd();++it){const auto& row=it->value;AnimationSet set;std::string error;
        const auto race=row["race"].GetUint();
        for(const auto* clip:{"idle","walk","run"}){auto d=Model(root/row["clips"][clip].GetString());auto b=Model(base/("race"+std::to_string(race))/(std::string(clip)+".m2model"));
            Check(d.frameCount==b.frameCount&&d.fps==b.fps&&std::abs(d.duration-b.duration)<.00001f,"armor and weapon hand track timing diverged");
            Check(d.vertexCount>100&&d.maxZ-d.minZ>100&&d.maxZ-d.minZ<400&&std::abs(d.minX)<500&&std::abs(d.maxX)<500&&std::abs(d.minY)<500&&std::abs(d.maxY)<500,"armor skeleton binding or world scale invalid");
            Check(std::string(clip)=="idle"?set.Reset(d,error):set.Add(clip,d,error),"armor clips change topology/materials or exceed resident pose budget");++count;
        }
        FrameSample sample;Check(set.Select("walk",10)&&set.Sample(10.2,sample)&&sample.first>0,"armor walking playback failed");
    }
    Check(count==180,"expected 60 original armor geometries with three clips");
    std::cout<<"PASS "<<count<<" original armor clips, timings, skeleton bounds and animation sets\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
