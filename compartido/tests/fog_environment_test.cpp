#include <m2/world/FogEnvironment.h>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <vector>
using namespace m2::world;
void Check(bool v,const char* message){if(!v)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    FogEnvironment e;e.mode=FogMode::Exponential;e.density=.000036f;e.nearDistance=12800;e.farDistance=17920;
    Check(std::abs(FogVisibility(e,10000)-.6976763f)<.000001f,"original A1 exponential density");
    Check(FogVisibility(e,-100)==1&&FogVisibility(e,0)==1,"near geometry remains bounded");
    Check(FogVisibility(e,5000)>FogVisibility(e,10000)&&FogVisibility(e,10000)>FogVisibility(e,50000),"visibility decreases with distance");
    e.mode=FogMode::Linear;Check(FogVisibility(e,12800)==1&&FogVisibility(e,17920)==0&&FogVisibility(e,15360)==.5f,"original linear fallback");
    e.mode=FogMode::Disabled;Check(FogVisibility(e,50000)==1,"disabled preserves surface color");
    e.mode=FogMode::Exponential;Check(FogVisibility(e,std::numeric_limits<float>::infinity())==1,"invalid distance cannot contaminate color");
    std::vector<std::uint8_t> bytes{'M','2','F','O','G','0','0','1'};
    auto integer=[&](std::uint32_t v){for(unsigned k=0;k<4;++k)bytes.push_back((v>>(8*k))&255);};
    auto number=[&](float f){std::uint32_t n;std::memcpy(&n,&f,4);integer(n);};
    integer(1);for(float f:{.690196f,.741176f,.839216f,.000036f,12800.f,17920.f})number(f);
    std::string error;Check(DecodeFogEnvironment(bytes.data(),bytes.size(),e,error),"bounded LE resource");
    for(unsigned i=0;i<bytes.size();++i){Check(!DecodeFogEnvironment(bytes.data(),i,e,error)&&e.mode==FogMode::Disabled,"truncation clears output");}
    auto bad=bytes;bad.push_back(0);Check(!DecodeFogEnvironment(bad.data(),bad.size(),e,error),"trailing bytes rejected");
    for(unsigned offset:{8u,12u,24u,28u,32u}){bad=bytes;for(unsigned i=0;i<4;++i)bad[offset+i]=255;Check(!DecodeFogEnvironment(bad.data(),bad.size(),e,error),"invalid mode and nonfinite parameters rejected");}
    for(int i=1;i<argc;++i){std::ifstream in(argv[i],std::ios::binary);Check(bool(in),"fixture readable");std::vector<char> data((std::istreambuf_iterator<char>(in)),{});
        Check(DecodeFogEnvironment(data.data(),data.size(),e,error)&&e.mode==FogMode::Exponential,"original city fog decodes");
        Check(e.density>=.0000239f&&e.density<=.0000361f&&FogVisibility(e,10000)<.79f&&FogVisibility(e,10000)>.69f,"original city density range");}
    std::cout<<"PASS fog: exponential/linear/disabled, original density, monotonic visibility, invalid values and truncation; fixtures="<<argc-1<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
