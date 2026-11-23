#include <m2/world/ActorShadow.h>
#include <cmath>
#include <cstring>
namespace m2::world {
namespace {
constexpr std::uint32_t White=0xFFFFFFFFu;
bool Finite(float x,float y){return std::isfinite(x)&&std::isfinite(y);}
}
bool DecodeActorShadowMap(const void* bytes,std::size_t size,std::string& error){
    error.clear();if(!bytes||size!=ActorShadowMapBytes){error="Mapa de sombra de actores incompatible";return false;}return true;
}
std::uint32_t ActorShadowColor(const void* bytes,std::size_t size,float cellX,float cellY){
    if(!bytes||size!=ActorShadowMapBytes||!Finite(cellX,cellY)||cellX<0||cellY<0||cellX>=ActorShadowCellSize||cellY>=ActorShadowCellSize)return White;
    const float scale=1.f/ActorShadowCellSize*float(ActorShadowMapSize-1);
    const int x=static_cast<int>(cellX*scale),y=static_cast<int>(cellY*scale);
    const auto* b=static_cast<const unsigned char*>(bytes);
    const std::size_t at=(std::size_t(y)*ActorShadowMapSize+std::size_t(x))*2;
    const std::uint16_t word=std::uint16_t(b[at]|(std::uint16_t(b[at+1])<<8));
    const unsigned r=((word>>10)&0x1f)<<3,g=((word>>5)&0x1f)<<3;
    // PC discards the blue channel and uses green twice.
    return 0xFF000000u|(g<<16)|(g<<8)|r;
}
std::array<float,3> ActorShadowTint(const void* bytes,std::size_t size,float cellX,float cellY){
    const std::uint32_t color=ActorShadowColor(bytes,size,cellX,cellY);
    return {float((color>>16)&0xff)/255.f,float((color>>8)&0xff)/255.f,float(color&0xff)/255.f};
}
bool ActorShadowCell(float mapX,float mapY,unsigned& cellX,unsigned& cellY,float& localX,float& localY){
    cellX=cellY=0;localX=localY=0;
    if(!Finite(mapX,mapY)||mapX<0||mapY<0||mapX>float(0x7fffffffu)||mapY>float(0x7fffffffu))return false;
    const float x=std::floor(mapX/ActorShadowCellSize),y=std::floor(mapY/ActorShadowCellSize);
    if(x<0||y<0)return false;
    cellX=static_cast<unsigned>(x);cellY=static_cast<unsigned>(y);
    localX=mapX-x*ActorShadowCellSize;localY=mapY-y*ActorShadowCellSize;
    return true;
}
}
