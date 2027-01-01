#include <m2/world/TerrainShadow.h>
#include <m2/assets/TextureDecoder.h>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <vector>
using namespace m2::world;
void Check(bool b,const char* e){if(!b)throw std::runtime_error(e);}
void Float(std::vector<unsigned char>& b,unsigned at,float f){std::uint32_t bits;std::memcpy(&bits,&f,4);for(unsigned i=0;i<4;++i)b.at(at+i)=(bits>>(8*i))&255;}
std::vector<unsigned char> Read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);return {(std::istreambuf_iterator<char>(f)),{}};}
int main(int argc,char** argv){try{
    std::vector<unsigned char> bytes(84);std::memcpy(bytes.data(),"M2SHDW01",8);bytes[8]=1;Float(bytes,20,-1);for(unsigned at=36;at<48;at+=4)Float(bytes,at,1);for(unsigned at=48;at<60;at+=4)Float(bytes,at,1);
    TerrainShadowLight light;std::string error;Check(DecodeTerrainShadow(bytes.data(),bytes.size(),light,error),error.c_str());
    Check(TerrainShadowLighting(light,{0,0,1})==std::array<float,3>{1,1,1},"Directional light sign changed");Check(TerrainShadowLighting(light,{0,0,-1})==std::array<float,3>{0,0,0},"Back face diffuse changed");
    light.enabled=false;light.emissive={.1f,.2f,.3f};Check(TerrainShadowLighting(light,{0,0,1})==light.emissive,"Disabled light retained directional contribution");
    TerrainShadowLight background,character;background.enabled=character.enabled=true;background.direction=character.direction={0,0,-1};
    background.ambient={.1f,.2f,.3f};background.diffuse={.4f,.5f,.6f};background.materialAmbient={.5f,.5f,.5f};background.materialDiffuse={.25f,.5f,.75f};background.emissive={.01f,.02f,.03f};
    character=background;character.ambient={.15f,.15f,.15f};character.diffuse={.8f,.8f,.8f};
    const auto backgroundLit=TerrainShadowLighting(background,{0,0,1}),characterLit=TerrainShadowLighting(character,{0,0,1});
    Check(backgroundLit!=characterLit,"Background and Character roles were aliased");
    const std::array<float,3> expected{.01f+.5f*.1f+.25f*.4f,.02f+.5f*.2f+.5f*.5f,.03f+.5f*.3f+.75f*.6f};
    for(unsigned i=0;i<3;++i)Check(std::abs(backgroundLit[i]-expected[i])<.000001f,"Shared material/directional calculation changed");
    const auto back=TerrainShadowLighting(background,{0,0,-1});for(unsigned i=0;i<3;++i)Check(std::abs(back[i]-background.emissive[i]-background.materialAmbient[i]*background.ambient[i])<.000001f,"Back face retained diffuse light");
    Check(TerrainShadowUv(12800,-6400)==std::array<float,2>{.5f,.25f},"Native cell shadow UV changed");
    const std::array<float,3> base{.8f,.6f,.4f},tex{.2f,.5f,.8f},lit{1,1,1};Check(CompositeTerrainShadow(base,tex,lit,0)==base,"Far shadow darkened fog");
    const auto near=CompositeTerrainShadow(base,tex,lit,1),middle=CompositeTerrainShadow(base,tex,lit,.5f);
    for(unsigned i=0;i<3;++i){Check(std::abs(near[i]-base[i]*tex[i])<.000001f,"Native ZERO/SRCCOLOR blend changed");Check(std::abs(middle[i]-base[i]*(.5f+.5f*tex[i]))<.000001f,"White shadow-pass fog changed");}
    for(unsigned n:{0u,8u,83u})Check(!DecodeTerrainShadow(bytes.data(),n,light,error),"Truncated light accepted");
    {auto b=bytes;b.push_back(0);Check(!DecodeTerrainShadow(b.data(),b.size(),light,error),"Trailing light accepted");}
    for(unsigned at:{12u,24u,48u,72u}){auto b=bytes;Float(b,at,std::numeric_limits<float>::quiet_NaN());Check(!DecodeTerrainShadow(b.data(),b.size(),light,error),"Non-finite light accepted");}
    {auto b=bytes;b[8]=2;Check(!DecodeTerrainShadow(b.data(),b.size(),light,error),"Invalid light enable accepted");}
    {auto b=bytes;Float(b,24,1.040196f);Float(b,60,.407843f);
     Check(DecodeTerrainShadow(b.data(),b.size(),light,error),"Trent02 ambient rejected");
     Check(std::abs(TerrainShadowLighting(light,{0,0,-1})[0]-1.040196f*.407843f)<1e-6f,"premature ambient clamp");
     Float(b,24,1.151f);Check(!DecodeTerrainShadow(b.data(),b.size(),light,error),"out-of-range ambient accepted");}
    {auto b=bytes;Float(b,48,2);Check(!DecodeTerrainShadow(b.data(),b.size(),light,error),"Invalid material accepted");}
    unsigned fixtures=0,lights=0;std::uint64_t dark=0;
    if(argc==2){const std::filesystem::path root=argv[1];for(const auto& entry:std::filesystem::recursive_directory_iterator(root)){
        const auto ext=entry.path().extension();if(ext==".m2shadow"){const auto b=Read(entry.path());Check(DecodeTerrainShadow(b.data(),b.size(),light,error),error.c_str());++lights;}
        if(ext!=".dds")continue;const auto b=Read(entry.path());m2::assets::DecodedTexture image;Check(m2::assets::DecodeTexture(b.data(),b.size(),image,error,256*256*4),error.c_str());Check(image.width==256&&image.height==256,"Original shadow dimensions changed");
        unsigned cellDark=0;for(std::size_t i=0;i<image.rgba.size();i+=4)if(image.rgba[i]<240||image.rgba[i+1]<240||image.rgba[i+2]<240)++cellDark;dark+=cellDark;
        std::cout<<entry.path().parent_path().filename().string()<<"/"<<entry.path().stem().string()<<" dark_pixels="<<cellDark<<"\n";++fixtures;
    }Check(fixtures==108&&lights==12&&dark>10000,"Original shadow/light data incomplete");}
    std::cout<<"PASS terrain shadows: bounded original light, UV, multiply, white fog, fixtures="<<fixtures<<" lights="<<lights<<" dark_pixels="<<dark<<"\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
