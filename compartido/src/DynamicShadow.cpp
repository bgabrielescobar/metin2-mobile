#include <m2/world/DynamicShadow.h>
#include <algorithm>
#include <cmath>
#include <cstring>
namespace m2::world {
namespace {
using Vec=std::array<float,3>;using Mat=ShadowMatrix;
float Dot(Vec a,Vec b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
Vec Cross(Vec a,Vec b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
Vec Unit(Vec a){const float d=std::sqrt(Dot(a,a));for(auto& f:a)f/=d;return a;}
Mat Multiply(const Mat& a,const Mat& b){Mat out{};for(unsigned c=0;c<4;++c)for(unsigned r=0;r<4;++r)for(unsigned k=0;k<4;++k)out[c*4+r]+=a[k*4+r]*b[c*4+k];return out;}
bool Finite(Vec a){return std::all_of(a.begin(),a.end(),[](float f){return std::isfinite(f)&&std::abs(f)<=2000000;});}
}
bool ValidDynamicShadow(const DynamicShadowConfig& c){
    if((c.size!=128&&c.size!=512&&c.size!=1024&&c.size!=2048)||c.border!=1||!Finite(c.lightOffset)||c.lightOffset[2]<=0||std::hypot(c.lightOffset[0],c.lightOffset[1])<1)return false;
    for(float f:{c.extent,c.nearPlane,c.farPlane,c.radius})if(!std::isfinite(f)||f<=0||f>100000)return false;
    if(c.nearPlane>=c.farPlane||c.extent<100||c.radius>10000)return false;
    return std::all_of(c.color.begin(),c.color.end(),[](float f){return std::isfinite(f)&&f>=0&&f<=1;});
}
bool DecodeDynamicShadow(const void* bytes,std::size_t size,DynamicShadowConfig& out,std::string& error){
    out={};error.clear();if(!bytes||size!=56||std::memcmp(bytes,"M2DSHD01",8)){error="Configuración de sombra dinámica incompatible";return false;}
    const auto* b=static_cast<const unsigned char*>(bytes);unsigned at=8;
    const auto integer=[&](){std::uint32_t u=0;for(unsigned i=0;i<4;++i)u|=std::uint32_t(b[at++])<<(8*i);return u;};
    const auto number=[&](){auto u=integer();float f;std::memcpy(&f,&u,4);return f;};
    DynamicShadowConfig c;c.size=integer();c.border=integer();c.extent=number();c.nearPlane=number();c.farPlane=number();for(auto& f:c.lightOffset)f=number();for(auto& f:c.color)f=number();c.radius=number();
    if(!ValidDynamicShadow(c)){error="Sombra dinámica fuera de límites";return false;}out=c;return true;
}
bool BuildDynamicShadow(const DynamicShadowConfig& c,Vec focus,DynamicShadowProjection& out){
    out={};if(!ValidDynamicShadow(c)||!Finite(focus))return false;Vec eye;for(unsigned i=0;i<3;++i)eye[i]=focus[i]+c.lightOffset[i];
    const auto z=Unit(c.lightOffset),x=Unit(Cross({0,0,1},z)),y=Cross(z,x);
    const Mat view{x[0],y[0],z[0],0,x[1],y[1],z[1],0,x[2],y[2],z[2],0,-Dot(x,eye),-Dot(y,eye),-Dot(z,eye),1};
    // GLES texture coordinates keep the original numeric D3D V direction;
    // invert clip Y when painting the bottom-origin GLES render target.
    const Mat ortho{2/c.extent,0,0,0,0,-2/c.extent,0,0,0,0,-2/(c.farPlane-c.nearPlane),0,0,0,-(c.farPlane+c.nearPlane)/(c.farPlane-c.nearPlane),1};
    const Mat uv{1/c.extent,0,0,0,0,-1/c.extent,0,0,0,0,1,0,.5f,.5f,0,1};
    out={view,Multiply(ortho,view),Multiply(uv,view)};return true;
}
bool DynamicShadowCaster(Vec main,Vec actor,float radius,bool alive){return alive&&Finite(main)&&Finite(actor)&&std::isfinite(radius)&&radius>0&&radius<=10000&&std::hypot(main[0]-actor[0],main[1]-actor[1])<radius;}
std::array<float,3> TransformShadow(const Mat& m,Vec p){Vec out{};for(unsigned r=0;r<3;++r)out[r]=m[r]*p[0]+m[4+r]*p[1]+m[8+r]*p[2]+m[12+r];return out;}
bool MeasureShadowPixels(const void* rgba,std::size_t bytes,const DynamicShadowConfig& c,ShadowPixels& out){
    out={};if(!ValidDynamicShadow(c)||!rgba||bytes!=std::size_t(c.size)*c.size*4)return false;const auto* p=static_cast<const unsigned char*>(rgba);ShadowPixels s;s.whiteBorder=true;s.hash=2166136261u;
    for(unsigned y=0;y<c.size;++y)for(unsigned x=0;x<c.size;++x){const auto at=(std::size_t(y)*c.size+x)*4;const bool dark=p[at]<240||p[at+1]<240||p[at+2]<240;
        if(dark){++s.dark;s.sumX+=x;s.sumY+=y;}if(x<c.border||y<c.border||x>=c.size-c.border||y>=c.size-c.border)if(p[at]!=255||p[at+1]!=255||p[at+2]!=255)s.whiteBorder=false;
        for(unsigned i=0;i<3;++i){s.hash^=p[at+i];s.hash*=16777619u;}
    }out=s;return true;
}
}
