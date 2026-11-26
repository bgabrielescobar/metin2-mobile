#include <m2/effects/BakedEffect.h>
#include <m2/effects/SwordShotFlight.h>
#include <m2/assets/TextureDecoder.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
void CheckAt(bool ok,int line){if(!ok)throw std::runtime_error("original arrow impact failed at line "+std::to_string(line));}
#define Check(ok) CheckAt((ok),__LINE__)
std::vector<unsigned char> Read(const std::filesystem::path& path){std::ifstream f(path,std::ios::binary);Check(bool(f));return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv){try{
    using namespace m2::effects;Check(argc==2);const std::filesystem::path root=argv[1];std::string error;
    constexpr unsigned expected[]{8,1,5,5};unsigned total=0;
    for(unsigned layer=0;layer<4;++layer){
        auto bytes=Read(root/("layer"+std::to_string(layer)+".m2effect"));BakedEffect effect;
        Check(DecodeBakedEffect(bytes.data(),bytes.size(),effect,error)&&effect.framesPerSecond==60&&effect.textureCount==4);
        unsigned peak=0;
        for(const auto& frame:effect.frames){
            peak=std::max(peak,unsigned(frame.size()));
            for(const auto& entry:frame){
                Check(entry.particle.texture==layer);
                Check(entry.particle.facing==(layer?ParticleFacing::Camera:ParticleFacing::Stretch));
            }
        }
        Check(peak==expected[layer]);total+=peak;
        Check(!SampleBakedEffect(effect,.05).empty()&&SampleBakedEffect(effect,2.).empty());
        for(double t=0;t<1.2;t+=1./240.)for(const auto& p:SampleBakedEffect(effect,t))
            Check(std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&p.halfX>=0&&p.halfY>=0);
        bytes=Read(root/("texture"+std::to_string(layer)+".dds"));m2::assets::DecodedTexture texture;
        Check(m2::assets::DecodeTexture(bytes.data(),bytes.size(),texture,error));
    }
    Check(total==19);
    SwordShotFlight hit,expired;hit.Start({0,0,80},{0,-500,80},NinjaArrowFlightProfile);
    hit.Advance(1.,{0,-500,80});Check(hit.Impacted()&&!hit.Flying());
    const auto fixedPosition=hit.Location();hit.Advance(2.,{900,-500,80});Check(hit.Location()==fixedPosition);
    expired.Start({0,0,80},{0,-10000,80},NinjaArrowFlightProfile);expired.Advance(2.,{0,-10000,80});
    Check(!expired.Flying()&&!expired.Impacted()); // PC __Explode(false): no impact on range exhaustion.
    std::cout<<"PASS original arrow impact: four layers/textures, 19 particle caps, bounded lifetime, fixed collision position and no range-expiry bomb\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
