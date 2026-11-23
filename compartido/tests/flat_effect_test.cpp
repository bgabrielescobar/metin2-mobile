#include <m2/effects/FlatEffect.h>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
using namespace m2::effects;
void Need(bool v,const char* why){if(!v)throw std::runtime_error(why);}
void Near(float a,float b){Need(std::abs(a-b)<.001f,"Unexpected original curve value");}
void U32(std::vector<unsigned char>& b,unsigned n){for(unsigned i=0;i<4;++i)b.push_back((n>>(i*8))&255);}
void F32(std::vector<unsigned char>& b,float f){unsigned n;std::memcpy(&n,&f,4);U32(b,n);}
int main(int argc,char** argv){try{
    std::vector<unsigned char> raw{'M','2','F','X','F','L','A','T'};U32(raw,1);U32(raw,1);F32(raw,.5f);U32(raw,0);
    U32(raw,1);U32(raw,0);
    for(float f:{.2f,.5f,20.f,1.f,64.f,64.f,94.f,-1000.f,1.f,1.f,1.f,0.f})F32(raw,f);
    U32(raw,2);U32(raw,2);U32(raw,2);
    for(float f:{0.f,2.f,1.f,5.f,0.f,2.f,1.f,5.f,0.f,1.f,1.f,0.f})F32(raw,f);
    FlatEffect effect;std::string error;Need(DecodeFlatEffect(raw.data(),raw.size(),effect,error),"Valid original subset rejected");
    Need(SampleFlatEffect(effect,.74).empty(),"Effect emitted before scheduled birth");
    auto q=SampleFlatEffect(effect,1.25);Need(q.size()==1,"Live-particle cap not respected");
    Near(q[0].halfX,224);Near(q[0].color[3],.5f);Near(q[0].rotation,-500);
    Need(SampleFlatEffect(effect,2).empty(),"Expired effect remains visible");
    Need(SampleFlatEffect(effect,-1).empty()&&SampleFlatEffect(effect,std::numeric_limits<double>::quiet_NaN()).empty(),"Invalid clock accepted");
    for(std::size_t cut=0;cut<raw.size();++cut){FlatEffect out=effect;Need(!DecodeFlatEffect(raw.data(),cut,out,error)&&out.emitters.empty(),"Truncation retained a partial effect");}
    auto changed=raw;changed.push_back(0);Need(!DecodeFlatEffect(changed.data(),changed.size(),effect,error),"Trailing bytes accepted");
    changed=raw;changed[24]=255;Need(!DecodeFlatEffect(changed.data(),changed.size(),effect,error),"Unbounded particle count accepted");
    changed=raw;const unsigned nan=0x7fc00000;for(unsigned j=0;j<4;++j)changed[32+j]=(nan>>(j*8))&255;
    Need(!DecodeFlatEffect(changed.data(),changed.size(),effect,error),"NaN emitter accepted");
    changed=raw;changed[100]=0;changed[101]=0;changed[102]=0;changed[103]=0;
    Need(!DecodeFlatEffect(changed.data(),changed.size(),effect,error),"Duplicate curve time accepted");
    if(argc==2){
        std::ifstream f(argv[1],std::ios::binary);Need(bool(f),"Original fixture missing");raw.assign(std::istreambuf_iterator<char>(f),{});
        Need(DecodeFlatEffect(raw.data(),raw.size(),effect,error),"Original palbang MSE rejected");
        Need(effect.emitters.size()==2,"Original emitter count changed");Near(effect.event,.676923f);
        Near(effect.emitters[0].rotation,-1000);Near(effect.emitters[1].rotation,-1500);
        Need(effect.emitters[0].maximum==1&&effect.emitters[1].maximum==2,"Original particle caps changed");
        Near(Curve(effect.emitters[0].scaleX,.5),3.5f);Near(Curve(effect.emitters[0].alpha,.5),.5f);
        for(unsigned frame=0;frame<=300;++frame){auto particles=SampleFlatEffect(effect,frame/120.0);Need(particles.size()<=3,"Original effect cap exceeded");
            for(const auto& p:particles)Need(p.texture<2&&std::isfinite(p.halfX)&&p.color[3]>=0&&p.color[3]<=1,"Invalid original particle");}
        Need(SampleFlatEffect(effect,.88).empty(),"Original start time ignored");Need(SampleFlatEffect(effect,1.1).size()==3,"Original rings missing");
        Need(SampleFlatEffect(effect,2.5).empty(),"Original effect did not end");
    }
    std::cout<<"PASS flat MSE effects: original curves, additive rings, bounded emission, lifetime, deterministic clock, malformed input and expiry\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
