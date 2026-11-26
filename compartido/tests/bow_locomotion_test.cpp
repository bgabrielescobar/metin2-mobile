#include <m2/model/BowLocomotion.h>
#include <m2/model/AnimationSet.h>
#include <m2/model/Skinning.h>
#include <rapidjson/document.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace m2::model;
using Path=std::filesystem::path;
void Check(bool ok){if(!ok)throw std::runtime_error("Bow locomotion contract failed");}
std::vector<unsigned char> Read(const Path& p){std::ifstream f(p,std::ios::binary);Check(bool(f));return {std::istreambuf_iterator<char>(f),{}};}
void Controller(){
    const std::array<double,2> durations{4./3.,2.};unsigned base=0,alt=0,calls=0;
    for(unsigned roll=0;roll<100;++roll){BowLocomotion state;auto f=state.Sample(BowGait::Idle,0,durations,1,[&]{++calls;return roll;});
        Check(f.changed&&f.seconds==0);base+=std::string_view(f.clip)=="idle_bow";alt+=std::string_view(f.clip)=="idle_bow_alt";}
    Check(base==70&&alt==30&&calls==100);
    BowLocomotion state;unsigned roll=0;auto rng=[&]{++calls;return roll;};
    auto f=state.Sample(BowGait::Idle,10,durations,1,rng);Check(f.changed);
    const auto before=calls;f=state.Sample(BowGait::Idle,11.3,durations,1,rng);Check(!f.changed&&calls==before);
    f=state.Sample(BowGait::Idle,11.34,durations,1,rng);Check(f.changed&&f.blend==.5&&f.seconds==0); // Same variant restarts.
    roll=99;f=state.Sample(BowGait::Idle,12.68,durations,1,rng);Check(f.changed&&std::string_view(f.clip)=="idle_bow_alt");
    Check(!state.Sample(BowGait::Idle,14.67,durations,1,rng).changed);
    Check(state.Sample(BowGait::Idle,14.69,durations,1,rng).changed);
    f=state.Sample(BowGait::Walk,15,durations,1,rng);Check(f.changed&&std::string_view(f.clip)=="walk_bow");
    f=state.Sample(BowGait::Walk,15.2,durations,1,rng);Check(!f.changed&&std::abs(f.seconds-.2)<.0001);
    f=state.Sample(BowGait::Run,16,durations,1,rng);Check(f.changed&&std::string_view(f.clip)=="run_bow");
    Check(state.Sample(BowGait::Run,16,durations,2,rng).changed); // Reused actor VID.
    Check(!state.Sample(BowGait::Run,16,durations,2,rng).changed); // Shadow/body sample the same frame.
    Check(state.Sample(BowGait::Run,3,durations,2,rng).changed); // Clock reset.
    Check(!state.Sample(BowGait::Idle,std::numeric_limits<double>::quiet_NaN(),durations,2,rng).clip);
    Check(state.Sample(BowGait::Idle,17,durations,2,rng).changed);
    state.Reset();Check(state.Sample(BowGait::Idle,17,durations,2,rng).changed); // Return from attack/equipment change.
    const auto count=calls;f=state.Sample(BowGait::Idle,10000,durations,2,rng);Check(f.changed&&calls==count+1);
    Check(!state.Sample(BowGait::Idle,10000,durations,2,rng).changed);
}
void Catalog(const Path& root,const Path& skins){
    auto bytes=Read(skins/"manifest.json");rapidjson::Document manifest;manifest.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());Check(!manifest.HasParseError());
    unsigned armors=0;
    for(unsigned race:{1u,5u}){
        std::map<std::string,BoneAnimation> tracks;std::string error;
        const auto add=[&](const Path& folder,const std::string& name){auto b=Read(folder/("race"+std::to_string(race))/(name+".m2bones"));Check(DecodeBoneAnimation(b.data(),b.size(),tracks[name],error));};
        for(auto name:{"idle","walk","run"})add(skins,name);
        add(root,"attack_bow");for(auto name:BowLocomotionClips)add(root,name);
        for(unsigned step=1;step<=7;++step)add(root.parent_path()/"combos-espada-ninja",step==1?"attack":"attack"+std::to_string(step));
        for(unsigned step=1;step<=8;++step)add(root.parent_path()/"combos-dagas-ninja",step==1?"attack_dagger":"attack_dagger"+std::to_string(step));
        for(auto name:{"amseup","eunhyeong","hwajo","gyeonggong"})add(root.parent_path()/"ninja-shaman-skills",name);
        Check(tracks.size()==27);
        for(const auto& model:manifest["models"].GetObject())if(model.value["race"].GetUint()==race){
            bytes=Read(skins/model.value["file"].GetString());SkinMesh mesh;Check(DecodeSkinMesh(bytes.data(),bytes.size(),mesh,error));
            AnimationSet set;ModelData data;Check(BakeSkinAnimation(mesh,tracks.at("idle"),data,error)&&set.Reset(data,error));
            for(const auto& [name,bones]:tracks)if(name!="idle"){
                Check(BakeSkinAnimation(mesh,bones,data,error));
                if(!set.Add(name,data,error))throw std::runtime_error("Ninja race "+std::to_string(race)+" "+name+": "+error);
            }
            Check(set.Count()==27&&set.PoseBytes()<=DefaultModelByteLimit);++armors;
        }
    }
    Check(armors>=2);std::cout<<"PASS complete Ninja catalogs: 27 resident clips across "<<armors<<" armor models, unchanged 64 MiB pose budget\n";
}
int main(int argc,char** argv){try{Controller();Check(argc==3);Catalog(argv[1],argv[2]);std::cout<<"PASS bow locomotion weights, idle renewals, gait/identity/clock changes and duplicate render samples\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
