#include <m2/world/TerrainShadow.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
namespace m2::world {
bool ValidTerrainShadow(const TerrainShadowLight& s){
    float length=0;for(float v:s.direction){if(!std::isfinite(v)||std::abs(v)>100)return false;length+=v*v;}
    if(length<.000001f)return false;
    // Original character lights may add 0.15 to ambient before modulation.
    for(float f:s.ambient)if(!std::isfinite(f)||f<0||f>1.15f)return false;
    for(const auto& c:{s.diffuse,s.materialDiffuse,s.materialAmbient,s.emissive})for(float f:c)if(!std::isfinite(f)||f<0||f>1)return false;
    return true;
}
bool DecodeTerrainShadow(const void* bytes,std::size_t size,TerrainShadowLight& out,std::string& error){
    out={};error.clear();if(!bytes||size!=84||std::memcmp(bytes,"M2SHDW01",8)){error="Iluminación de sombra incompatible";return false;}
    const auto* b=static_cast<const unsigned char*>(bytes);std::uint32_t enabled=b[8]|(std::uint32_t(b[9])<<8)|(std::uint32_t(b[10])<<16)|(std::uint32_t(b[11])<<24);
    if(enabled>1){error="Estado de luz inválido";return false;}TerrainShadowLight s;s.enabled=enabled!=0;unsigned at=12;
    for(auto* c:{&s.direction,&s.ambient,&s.diffuse,&s.materialDiffuse,&s.materialAmbient,&s.emissive})for(float& f:*c){const std::uint32_t bits=b[at]|(std::uint32_t(b[at+1])<<8)|(std::uint32_t(b[at+2])<<16)|(std::uint32_t(b[at+3])<<24);std::memcpy(&f,&bits,4);at+=4;}
    if(!ValidTerrainShadow(s)){error="Parámetros de luz fuera de límites";return false;}out=s;return true;
}
std::array<float,2> TerrainShadowUv(float x,float y){return {x*(1.f/25600),y*(-1.f/25600)};}
std::array<float,3> TerrainShadowLighting(const TerrainShadowLight& s,std::array<float,3> n){
    if(!ValidTerrainShadow(s))return {1,1,1};float d=0,length=0;for(unsigned i=0;i<3;++i){if(!std::isfinite(n[i]))return {1,1,1};d-=n[i]*s.direction[i];length+=s.direction[i]*s.direction[i];}d=std::max(0.f,d/std::sqrt(length));std::array<float,3> color{};
    for(unsigned i=0;i<3;++i)color[i]=std::clamp(s.emissive[i]+(s.enabled?s.materialAmbient[i]*s.ambient[i]+s.materialDiffuse[i]*s.diffuse[i]*d:0.f),0.f,1.f);return color;
}
std::array<float,3> CompositeTerrainShadow(std::array<float,3> base,std::array<float,3> texture,std::array<float,3> light,float visibility){
    const float f=std::isfinite(visibility)?std::clamp(visibility,0.f,1.f):0.f;
    for(unsigned i=0;i<3;++i)base[i]*=1-f+texture[i]*light[i]*f;return base;
}
}
