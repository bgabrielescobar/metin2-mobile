#include <m2/world/SkyEnvironment.h>
#include <cmath>
#include <cstring>
#include <stdexcept>
namespace m2::world {
namespace {
bool Valid(const SkyEnvironment& e){
    if(!e.upper||!e.lower||e.upper>16||e.lower>16||e.bands.size()!=e.upper+e.lower)return false;
    auto range=[](float f,float lo,float hi){return std::isfinite(f)&&f>=lo&&f<=hi;};
    for(float f:e.scale)if(!range(f,1,1000000))return false;
    for(float f:e.cloudScale)if(!range(f,1,1000000))return false;
    for(float f:e.cloudUV)if(!range(f,.001f,64))return false;
    for(float f:e.cloudSpeed)if(!range(f,-1,1))return false;
    if(!range(e.cloudHeight,1,1000000))return false;
    auto color=[&](const SkyBand& b){for(float f:b.top)if(!range(f,0,1))return false;for(float f:b.bottom)if(!range(f,0,1))return false;return true;};
    if(!color(e.cloudColor))return false;for(const auto& b:e.bands)if(!color(b))return false;return true;
}
using Point=std::array<float,3>;
void Quad(std::vector<SkyVertex>& out,const std::array<Point,4>& p,const SkyBand& b){
    // Original SetVertex remaps [0,1,2,3] to strip [0,2,1,3].
    for(unsigned i:{0u,2u,1u,2u,3u,1u}){const auto& c=(i==0||i==2)?b.bottom:b.top;out.push_back({p[i][0],p[i][1],p[i][2],c[0],c[1],c[2],i<2?0.f:1.f,(i==0||i==2)?1.f:0.f});}
}
}
bool DecodeSkyEnvironment(const void* data,std::size_t size,SkyEnvironment& out,std::string& error){
    out={};error.clear();
    if(!data||size<88||size>1112||(std::memcmp(data,"M2SKY001",8)&&std::memcmp(data,"M2SKY005",8))){error="Cabecera de cielo incompatible";return false;}
    const auto* p=static_cast<const std::uint8_t*>(data);std::size_t at=8;
    auto integer=[&](){std::uint32_t v=0;for(unsigned k=0;k<4;++k)v|=std::uint32_t(p[at++])<<(8*k);return v;};
    auto number=[&](){auto bits=integer();float f;std::memcpy(&f,&bits,4);return f;};
    SkyEnvironment e;e.textured=p[7]=='5';e.upper=integer();e.lower=integer();
    if(!e.upper||!e.lower||e.upper>16||e.lower>16||size!=88+32*(e.upper+e.lower)){error="Bandas de cielo incompatibles";return false;}
    for(auto& f:e.scale)f=number();for(auto& f:e.cloudScale)f=number();e.cloudHeight=number();
    for(auto& f:e.cloudUV)f=number();for(auto& f:e.cloudSpeed)f=number();
    for(auto& f:e.cloudColor.top)f=number();for(auto& f:e.cloudColor.bottom)f=number();
    e.bands.resize(e.upper+e.lower);for(auto& b:e.bands){for(auto& f:b.top)f=number();for(auto& f:b.bottom)f=number();}
    if(!Valid(e)){error="Valores de cielo fuera de límites";return false;}out=std::move(e);return true;
}
std::vector<SkyVertex> BuildSkyMesh(const SkyEnvironment& e){
    if(!Valid(e))throw std::invalid_argument("Invalid sky environment");std::vector<SkyVertex> out;
    const std::array<std::array<float,4>,4> faces{{{1,-1,-1,-1},{-1,1,1,1},{-1,-1,-1,1},{1,1,1,-1}}};
    if(e.textured){
        // CSkyBox texture mode interchanges the two side walls and rotates the top.
        const float x=e.scale[0],y=e.scale[1],z=e.scale[2];
        const SkyBand white{{1,1,1,1},{1,1,1,1}};
        for(unsigned i:{0u,1u,3u,2u}){
            const auto& f=faces[i];
            Quad(out,{{{f[0]*x,f[1]*y,-z},{f[0]*x,f[1]*y,z},
                       {f[2]*x,f[3]*y,-z},{f[2]*x,f[3]*y,z}}},white);
        }
        Quad(out,{{{x,-y,z},{x,y,z},{-x,-y,z},{-x,y,z}}},white);
        return out;
    }
    for(const auto& f:faces)for(unsigned i=0;i<e.bands.size();++i){
        const float top=i<e.upper?1.f-float(i)/e.upper:-float(i-e.upper)/e.lower;
        const float bottom=i<e.upper?1.f-float(i+1)/e.upper:-float(i-e.upper+1)/e.lower;
        Quad(out,{{{f[0]*e.scale[0],f[1]*e.scale[1],bottom*e.scale[2]},
                   {f[0]*e.scale[0],f[1]*e.scale[1],top*e.scale[2]},
                   {f[2]*e.scale[0],f[3]*e.scale[1],bottom*e.scale[2]},
                   {f[2]*e.scale[0],f[3]*e.scale[1],top*e.scale[2]}}},e.bands[i]);
    }
    const float x=e.scale[0],y=e.scale[1],z=e.scale[2];
    Quad(out,{{{x,y,z},{-x,y,z},{x,-y,z},{-x,-y,z}}},{e.bands.front().top,e.bands.front().top});
    Quad(out,{{{x,-y,-z},{x,y,-z},{-x,-y,-z},{-x,y,-z}}},{e.bands.back().bottom,e.bands.back().bottom});return out;
}
std::vector<SkyVertex> BuildCloudMesh(const SkyEnvironment& e){
    if(!Valid(e))throw std::invalid_argument("Invalid sky environment");std::vector<SkyVertex> out;
    const auto x=e.cloudScale[0],y=e.cloudScale[1],z=e.cloudHeight;
    Quad(out,{{{x,y,z},{-x,y,z},{x,-y,z},{-x,-y,z}}},e.cloudColor);return out;
}
std::array<float,2> CloudOffset(const SkyEnvironment& e,double seconds){
    if(!Valid(e)||!std::isfinite(seconds)||seconds<0)return {};
    std::array<float,2> out{};for(unsigned i=0;i<2;++i){double v=std::fmod(seconds*e.cloudSpeed[i],1.0);out[i]=float(v<0?v+1:v);}return out;
}
}
