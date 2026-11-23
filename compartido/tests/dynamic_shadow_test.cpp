#include <m2/world/DynamicShadow.h>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <vector>
using namespace m2::world;
void Check(bool b,const char* e){if(!b)throw std::runtime_error(e);}
int main(int argc,char** argv){try{
    DynamicShadowConfig c;DynamicShadowProjection p;Check(BuildDynamicShadow(c,{67800,-57100,20080},p),"Native shadow projection missing");const auto center=TransformShadow(p.texture,{67800,-57100,20080});Check(std::abs(center[0]-.5f)<.00001f&&std::abs(center[1]-.5f)<.00001f,"Native focus was not centered");
    for(const auto q:{std::array<float,3>{67800,-57100,20080},std::array<float,3>{67900,-57200,20200},std::array<float,3>{67000,-58000,19000}}){const auto clip=TransformShadow(p.clip,q),uv=TransformShadow(p.texture,q);Check(std::abs(uv[0]-(clip[0]*.5f+.5f))<.00001f&&std::abs(uv[1]-(clip[1]*.5f+.5f))<.00001f,"GLES raster and native receiver UV disagree");}
    // Real a1 wall: native render position (65400,43900). The first QA actor
    // stood at +130 Y, towards the light, so its forward ray cannot hit it.
    const std::array<float,3> ray{2165,1250,-4330};
    Check((43900-44030)/ray[1]<0,"Wall towards the light unexpectedly receives a forward shadow");
    const std::array<float,3> actor{65400,43877,20000},body{actor[0],actor[1],actor[2]+180};
    const float wallTime=(43900-body[1])/ray[1];std::array<float,3> wall{};for(unsigned i=0;i<3;++i)wall[i]=body[i]+ray[i]*wallTime;
    Check(wallTime>0&&wall[2]>actor[2]&&wall[2]<body[2],"Controlled vertical wall intersection missing");
    Check(BuildDynamicShadow(c,{actor[0],actor[1],actor[2]+80},p),"Wall shadow projection missing");
    const auto bodyUV=TransformShadow(p.texture,body),wallUV=TransformShadow(p.texture,wall),bodyClip=TransformShadow(p.clip,body),wallClip=TransformShadow(p.clip,wall);
    Check(std::abs(bodyUV[0]-wallUV[0])<.00001f&&std::abs(bodyUV[1]-wallUV[1])<.00001f&&wallClip[2]>bodyClip[2],"Vertical receiver does not sample the caster silhouette");
    for(unsigned i=0;i<2;++i)Check(wallUV[i]>0&&wallUV[i]<1,"Controlled wall shadow falls outside the mask");
    Check(DynamicShadowCaster({0,0,0},{2499,0,900},2500)&&!DynamicShadowCaster({0,0,0},{2500,0,0},2500)&&!DynamicShadowCaster({0,0,0},{0,0,0},2500,false),"Native strict planar caster range/death changed");
    auto bad=c;bad.extent=0;Check(!ValidDynamicShadow(bad),"Invalid shadow extent accepted");bad=c;bad.lightOffset={0,0,1};Check(!BuildDynamicShadow(bad,{0,0,0},p),"Degenerate light basis accepted");bad=c;bad.color[1]=std::numeric_limits<float>::quiet_NaN();Check(!ValidDynamicShadow(bad),"Nonfinite shadow color accepted");
    std::vector<unsigned char> rgba(c.size*c.size*4,255);ShadowPixels pixels;Check(MeasureShadowPixels(rgba.data(),rgba.size(),c,pixels)&&!pixels.dark&&pixels.whiteBorder,"Empty shadow target changed");
    auto at=(20*c.size+30)*4;rgba[at]=rgba[at+1]=rgba[at+2]=128;Check(MeasureShadowPixels(rgba.data(),rgba.size(),c,pixels)&&pixels.dark==1&&pixels.sumX==30&&pixels.sumY==20&&pixels.whiteBorder,"Silhouette measurement changed");const auto hash=pixels.hash;rgba[0]=0;Check(MeasureShadowPixels(rgba.data(),rgba.size(),c,pixels)&&!pixels.whiteBorder&&pixels.hash!=hash,"Border leak not detected");Check(!MeasureShadowPixels(rgba.data(),rgba.size()-1,c,pixels),"Truncated readback accepted");
    unsigned fixtures=0;if(argc==2){std::ifstream f(argv[1],std::ios::binary);std::vector<unsigned char> b{std::istreambuf_iterator<char>(f),{}};std::string error;Check(DecodeDynamicShadow(b.data(),b.size(),c,error),error.c_str());Check(c.size==512&&c.border==1&&c.extent==2550&&c.radius==2500&&c.lightOffset==std::array<float,3>{-2165,-1250,4330},"Original shadow config changed");
        for(unsigned n:{0u,8u,55u})Check(!DecodeDynamicShadow(b.data(),n,c,error),"Truncated configuration accepted");b.push_back(0);Check(!DecodeDynamicShadow(b.data(),b.size(),c,error),"Trailing configuration accepted");++fixtures;}
    std::cout<<"PASS dynamic shadows: native light projection, inverted GLES raster, strict range, pixel mask and white border; fixtures="<<fixtures<<"\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
