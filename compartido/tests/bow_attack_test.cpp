#include <m2/input/BowAttack.h>
#include <m2/effects/SwordShotFlight.h>
#include <m2/effects/EffectMesh.h>
#include <m2/assets/TextureDecoder.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
void CheckAt(bool ok,int line){if(!ok)throw std::runtime_error("Ninja bow contract failed at line "+std::to_string(line));}
#define Check(ok) CheckAt((ok),__LINE__)
std::vector<unsigned char> Read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);Check(bool(f));return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv){try{
    using B=m2::input::BowAttack;
    for(unsigned race:{1u,5u}){
        B bow;Check(!bow.Start(0,10,race)&&bow.Start(7,10,race)&&!bow.Start(7,10,race));
        const auto release=m2::input::NinjaBowRelease(race);
        Check(bow.Tick(10+release-.001,true)==B::Event::None);
        Check(bow.Tick(10+release+.001,true)==B::Event::Release);
        Check(bow.Tick(10+release+.002,true)==B::Event::None);
        Check(bow.Tick(11.001,true)==B::Event::Finished&&!bow.Active());
        Check(bow.Start(7,20,race)&&bow.Tick(20.1,false)==B::Event::Finished);
        for(double speed:{.5,1.,2.}){
            Check(bow.Start(7,30,race));unsigned shots=0;
            for(unsigned i=1;i<100&&bow.Active();++i)if(bow.Tick(30+i*speed/26.,true)==B::Event::Release)++shots;
            Check(shots==1&&!bow.Active());
        }
    }
    using namespace m2::effects;
    SwordShotFlight a,b;a.Start({0,0,0},{0,-1000,0},NinjaArrowFlightProfile);b.Start({0,0,0},{0,-1000,0},NinjaArrowFlightProfile);
    a.Advance(.101,{0,-1000,0});for(unsigned i=1;i<=24;++i)b.Advance(i*.101/24,{0,-1000,0});
    Check(a.Location()==b.Location()&&std::abs(a.Location()[1]+400.f)<.01);
    a.Advance(.201,{100,-1000,0});Check(a.Location()[0]>0&&a.Trail().size()<=11);
    a.Advance(1.,{100,-1000,0});Check(a.Impacted());
    b.Start({0,0,0},{0,-10000,0},NinjaArrowFlightProfile);b.Advance(2.,{0,-10000,0});Check(!b.Flying()&&!b.Impacted());
    Check(argc==2);std::filesystem::path root=argv[1];std::string error;
    auto bytes=Read(root/"arrow_01.mde");EffectMesh mesh;Check(DecodeEffectMesh(bytes.data(),bytes.size(),mesh,error)&&!mesh.frames.empty());
    auto broken=bytes;broken[187]=1;broken[188]=8;broken[189]=broken[190]=0;
    EffectMesh invalid;Check(!DecodeEffectMesh(broken.data(),broken.size(),invalid,error)); // UV count 2049.
    broken=bytes;broken.pop_back();Check(!DecodeEffectMesh(broken.data(),broken.size(),invalid,error));
    bytes=Read(root/"arrow_01.tga");m2::assets::DecodedTexture texture;Check(m2::assets::DecodeTexture(bytes.data(),bytes.size(),texture,error));
    std::cout<<"PASS original Ninja bow: two release times, cancel, 26 FPS/speed scaling, arrow mesh/texture, homing/range/trail\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
