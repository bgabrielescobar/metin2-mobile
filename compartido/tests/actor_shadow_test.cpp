#include <m2/world/ActorShadow.h>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
using namespace m2::world;
void Check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
std::vector<unsigned char> Read(const std::filesystem::path& path){std::ifstream file(path,std::ios::binary);return {(std::istreambuf_iterator<char>(file)),{}};}
void Word(std::vector<unsigned char>& bytes,unsigned x,unsigned y,std::uint16_t word){
    const std::size_t at=(std::size_t(y)*ActorShadowMapSize+x)*2;bytes.at(at)=word&0xff;bytes.at(at+1)=(word>>8)&0xff;
}
int main(int argc,char** argv){try{
    std::vector<unsigned char> bytes(ActorShadowMapBytes);std::string error;
    Check(DecodeActorShadowMap(bytes.data(),bytes.size(),error),"Valid actor shadow map rejected");
    for(std::size_t size:{std::size_t(0),ActorShadowMapBytes-1,ActorShadowMapBytes+1})Check(!DecodeActorShadowMap(bytes.data(),size,error),"Truncated actor shadow map accepted");
    Check(!DecodeActorShadowMap(nullptr,ActorShadowMapBytes,error),"Absent actor shadow map accepted");
    Check(ActorShadowColor(nullptr,0,0,0)==0xFFFFFFFFu,"Absent map did not return white");
    Check(ActorShadowColor(bytes.data(),bytes.size(),-0.001f,0)==0xFFFFFFFFu,"Negative X did not return white");
    Check(ActorShadowColor(bytes.data(),bytes.size(),0,-0.001f)==0xFFFFFFFFu,"Negative Y did not return white");
    Check(ActorShadowColor(bytes.data(),bytes.size(),ActorShadowCellSize,0)==0xFFFFFFFFu,"Maximum X did not return white");
    Check(ActorShadowColor(bytes.data(),bytes.size(),0,ActorShadowCellSize)==0xFFFFFFFFu,"Maximum Y did not return white");
    Check(ActorShadowColor(bytes.data(),bytes.size(),std::numeric_limits<float>::quiet_NaN(),0)==0xFFFFFFFFu,"NaN did not return white");
    Word(bytes,0,0,0xFFFF);Check(ActorShadowColor(bytes.data(),bytes.size(),0,0)==0xFFF8F8F8u,"Native (g,g,r) decode changed");
    const auto white=ActorShadowTint(bytes.data(),bytes.size(),0,0);for(float f:white)Check(std::abs(f-248.f/255.f)<.000001f,"White tint channel changed");
    bytes.assign(ActorShadowMapBytes,0);Word(bytes,127,63,0x8421);Check(ActorShadowColor(bytes.data(),bytes.size(),12800,6400)==0xFF080808u,"Centered native RGB555 word changed");
    const auto tint=ActorShadowTint(bytes.data(),bytes.size(),12800,6400);
    for(float f:tint)Check(std::abs(f-8.f/255.f)<.000001f,"Normalized actor tint changed");
    Word(bytes,0,0,0x7FFF);for(float f:ActorShadowTint(bytes.data(),bytes.size(),0,0))Check(std::abs(f-248.f/255.f)<.000001f,"RGB555 white must remain neutral");
    Word(bytes,0,0,0x7C00);const auto blue=ActorShadowTint(bytes.data(),bytes.size(),0,0);
    Check(blue[0]==0&&blue[1]==0&&std::abs(blue[2]-248.f/255.f)<.000001f,"Native DWORD must use D3DXCOLOR ARGB channel order");
    Word(bytes,0,0,0x03E0);const auto yellow=ActorShadowTint(bytes.data(),bytes.size(),0,0);
    Check(std::abs(yellow[0]-248.f/255.f)<.000001f&&yellow[0]==yellow[1]&&yellow[2]==0,"Native duplicated-green material must remain RGB yellow");
    bytes.assign(ActorShadowMapBytes,0);Word(bytes,254,254,0xFFFF);
    Check(ActorShadowColor(bytes.data(),bytes.size(),25599,25599)==0xFFF8F8F8u,"Last representable shadow texel changed");
    unsigned cellX=99,cellY=99;float localX=99,localY=99;
    Check(ActorShadowCell(0,0,cellX,cellY,localX,localY)&&cellX==0&&cellY==0&&localX==0&&localY==0,"First cell changed");
    Check(ActorShadowCell(25599.5f,25599.5f,cellX,cellY,localX,localY)&&cellX==0&&cellY==0&&localX==25599.5f&&localY==25599.5f,"Cell edge changed");
    Check(ActorShadowCell(25600,51200,cellX,cellY,localX,localY)&&cellX==1&&cellY==2&&localX==0&&localY==0,"Cell rollover changed");
    Check(!ActorShadowCell(-1,0,cellX,cellY,localX,localY)&&!ActorShadowCell(0,std::numeric_limits<float>::infinity(),cellX,cellY,localX,localY),"Invalid map position accepted");
    unsigned maps=0,cells=0,tinted=0,unshadowedMaps=0;
    if(argc==2){
        const std::filesystem::path root=argv[1];
        for(const auto& entry:std::filesystem::recursive_directory_iterator(root)){
            if(entry.path().extension()!=".raw")continue;const auto raw=Read(entry.path());
            Check(DecodeActorShadowMap(raw.data(),raw.size(),error),error.c_str());++cells;unsigned localTinted=0;
            for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x){
                const auto value=ActorShadowTint(raw.data(),raw.size(),(x+.5f)*ActorShadowCellSize/32.f,(y+.5f)*ActorShadowCellSize/32.f);
                Check(value[0]==value[1]&&value[0]<=248.f/255.f&&value[2]<=248.f/255.f,"Original tint channel outside native RGB555/ARGB range");
                if(value[0]<.9999f||value[1]<.9999f)++localTinted;
            }
            if(!localTinted)++unshadowedMaps;tinted+=localTinted;
        }
        maps=static_cast<unsigned>(std::distance(std::filesystem::directory_iterator(root/"cells"),std::filesystem::directory_iterator{}));
        Check(cells==108&&maps==6&&tinted>1000&&unshadowedMaps==0,"Original actor shadow maps incomplete");
    }
    std::cout<<"PASS actor shadows: native RGB555/ARGB tint, cell mapping, white bounds, maps="<<maps<<" cells="<<cells<<" tinted_samples="<<tinted<<"\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
