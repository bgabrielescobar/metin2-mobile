#include <m2/world/WorldObjects.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
namespace m2::world {
namespace {
bool Valid(const WorldObject& o){
    if(!o.property||o.cellX>63||o.cellY>63)return false;
    for(float f:o.position)if(!std::isfinite(f)||std::abs(f)>2000000)return false;
    for(float f:o.rotation)if(!std::isfinite(f)||std::abs(f)>36000)return false;return true;
}
ObjectMatrix Multiply(const ObjectMatrix& a,const ObjectMatrix& b){ObjectMatrix out{};for(unsigned c=0;c<4;++c)for(unsigned r=0;r<4;++r)for(unsigned k=0;k<4;++k)out[c*4+r]+=a[k*4+r]*b[c*4+k];return out;}
}
bool DecodeWorldObjects(const void* data,std::size_t size,std::vector<WorldObject>& out,std::string& error){
    out.clear();error.clear();if(!data||size<12||size>12+8192*32||std::memcmp(data,"M2OBJ001",8)){error="Cabecera de objetos incompatible";return false;}
    const auto* p=static_cast<const std::uint8_t*>(data);std::size_t at=8;
    auto integer=[&](){std::uint32_t n=0;for(unsigned k=0;k<4;++k)n|=std::uint32_t(p[at++])<<(8*k);return n;};
    auto number=[&](){auto bits=integer();float v;std::memcpy(&v,&bits,4);return v;};
    const auto count=integer();if(count>8192||size!=12+count*32){error="Cantidad de objetos incompatible";return false;}
    std::vector<WorldObject> objects;objects.reserve(count);
    for(unsigned i=0;i<count;++i){WorldObject o;o.property=integer();auto cell=integer();o.cellX=cell&65535;o.cellY=cell>>16;for(auto& v:o.position)v=number();for(auto& v:o.rotation)v=number();
        if(!Valid(o)){error="Objeto fuera de límites";return false;}objects.push_back(o);}
    out=std::move(objects);return true;
}
ObjectMatrix WorldObjectMatrix(const WorldObject& o){
    if(!Valid(o))throw std::invalid_argument("Invalid world object");constexpr float rad=3.141592654f/180;
    const auto y=o.rotation[0]*rad,p=o.rotation[1]*rad,r=o.rotation[2]*rad;
    const float cy=std::cos(y),sy=std::sin(y),cp=std::cos(p),sp=std::sin(p),cr=std::cos(r),sr=std::sin(r);
    const ObjectMatrix yaw{cy,0,-sy,0,0,1,0,0,sy,0,cy,0,0,0,0,1},pitch{1,0,0,0,0,cp,sp,0,0,-sp,cp,0,0,0,0,1},roll{cr,sr,0,0,-sr,cr,0,0,0,0,1,0,0,0,0,1};
    auto matrix=Multiply(yaw,Multiply(pitch,roll));for(unsigned i=0;i<3;++i)matrix[12+i]=o.position[i];return matrix;
}
bool WorldObjectBounds(const WorldObject& o,const std::array<float,3>& minimum,const std::array<float,3>& maximum,std::array<float,3>& outMin,std::array<float,3>& outMax){
    if(!Valid(o))return false;for(unsigned i=0;i<3;++i)if(!std::isfinite(minimum[i])||!std::isfinite(maximum[i])||minimum[i]>maximum[i]||std::abs(minimum[i])>1000000||std::abs(maximum[i])>1000000)return false;
    const auto m=WorldObjectMatrix(o);std::array<float,3> lo{1e30f,1e30f,1e30f},hi{-1e30f,-1e30f,-1e30f};
    for(unsigned corner=0;corner<8;++corner){const std::array<float,3> p{corner&1?maximum[0]:minimum[0],corner&2?maximum[1]:minimum[1],corner&4?maximum[2]:minimum[2]};
        for(unsigned i=0;i<3;++i){const auto v=m[i]*p[0]+m[4+i]*p[1]+m[8+i]*p[2]+m[12+i];lo[i]=std::min(lo[i],v);hi[i]=std::max(hi[i],v);}}
    outMin=lo;outMax=hi;return true;
}
}
