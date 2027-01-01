#include <m2/world/SkyEnvironment.h>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace m2::world;
void Check(bool v,const char* m){if(!v)throw std::runtime_error(m);}
int main(int argc,char** argv){try{
    std::vector<std::uint8_t> bytes{'M','2','S','K','Y','0','0','1'};
    auto integer=[&](std::uint32_t n){for(unsigned k=0;k<4;++k)bytes.push_back((n>>(k*8))&255);};
    auto number=[&](float f){std::uint32_t n;std::memcpy(&n,&f,4);integer(n);};
    integer(4);integer(1);for(float f:{3500.f,3500.f,3500.f,200000.f,200000.f,30000.f,4.f,4.f,.004f,.004f})number(f);
    for(int i=0;i<8;++i)number(0);for(int i=0;i<5;++i){for(int j=0;j<4;++j)number(j==3?0.f:float(i)/5);for(int j=0;j<4;++j)number(j==3?0.f:float(i+1)/5);}
    SkyEnvironment e;std::string error;Check(DecodeSkyEnvironment(bytes.data(),bytes.size(),e,error),"valid bounded environment");
    auto vertices=BuildSkyMesh(e);Check(vertices.size()==132,"four subdivided walls plus caps");
    Check(vertices[0].z==2625&&vertices[0].r==.2f&&vertices[2].z==3500&&vertices[2].r==0,"top/bottom color ordering");
    Check(vertices[120].z==3500&&vertices[120].r==0&&vertices[126].z==-3500&&vertices[126].r==1,"solid pole caps");
    auto clouds=BuildCloudMesh(e);Check(clouds.size()==6&&clouds[0].x==200000&&clouds[0].z==30000&&clouds[0].v==1,"original cloud plane and UVs");
    Check(std::abs(CloudOffset(e,250.5)[0]-.002)<.00001,"cloud scrolling wraps with elapsed time");
    Check(CloudOffset(e,std::numeric_limits<double>::infinity())[0]==0,"nonfinite time ignored");
    for(std::size_t i=0;i<bytes.size();++i){SkyEnvironment bad;Check(!DecodeSkyEnvironment(bytes.data(),i,bad,error)&&bad.bands.empty(),"truncated input rejected atomically");}
    auto texture=bytes;texture[7]='5';
    Check(DecodeSkyEnvironment(texture.data(),texture.size(),e,error)&&e.textured,"textured mode");
    const auto textured=BuildSkyMesh(e);
    Check(textured.size()==30,"five original faces");
    const float starts[5][3]={{1,-1,-1},{-1,1,-1},{1,1,-1},{-1,-1,-1},{1,-1,1}};
    for(unsigned i=0;i<5;++i){
        const auto& a=textured.at(6*i);const auto& b=textured.at(6*i+4);
        Check(a.x==3500*starts[i][0]&&a.y==3500*starts[i][1]&&a.z==3500*starts[i][2],"PC face orientation");
        Check(a.u==0&&a.v==1&&b.u==1&&b.v==0,"face UV order");
    }
    texture[7]='6';
    Check(!DecodeSkyEnvironment(texture.data(),texture.size(),e,error),"unknown texture mode");
    auto bad=bytes;bad.push_back(0);Check(!DecodeSkyEnvironment(bad.data(),bad.size(),e,error),"trailing input rejected");
    bad=bytes;bad[8]=255;Check(!DecodeSkyEnvironment(bad.data(),bad.size(),e,error),"unbounded bands rejected");
    bad=bytes;bad[18]=128;bad[19]=127;Check(!DecodeSkyEnvironment(bad.data(),bad.size(),e,error),"infinite scale rejected");
    for(int i=1;i<argc;++i){
        std::ifstream in(argv[i],std::ios::binary);Check(bool(in),"original sky fixture readable");
        std::vector<char> data((std::istreambuf_iterator<char>(in)),{});
        Check(DecodeSkyEnvironment(data.data(),data.size(),e,error),"original sky fixture decodes");
        Check(e.upper==4&&e.lower==1&&e.cloudHeight==30000&&BuildSkyMesh(e).size()==132,"original city geometry");
        Check(std::abs(e.bands[0].top[0]-.094118)<.000001&&e.cloudColor.top[0]==0,"original city colors");
    }
    std::cout<<"PASS sky: original wall/cap colors, cloud UVs, clock wrap, malformed and truncated resources; fixtures="<<argc-1<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
