// NDK test. Link BakedEffect.cpp and pass the directory containing the
// four <grade>-1-1.m2effect flight tracks from effects/lightning-claw.
#include "FlightLifetime.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

int main(int argc,char** argv){
    assert(argc==2);
    using m2::flight::ClawEmitterAge;
    using namespace m2::effects;
    BakedEffect track;
    assert(ClawEmitterAge(track,.012,true)==.012);
    for(unsigned grade=0;grade<4;++grade){
        const auto path=std::string(argv[1])+"/"+std::to_string(grade)+"-1-1.m2effect";
        std::ifstream stream(path,std::ios::binary);
        assert(stream.good());
        const std::string data((std::istreambuf_iterator<char>(stream)),{});
        std::string error;
        assert(DecodeBakedEffect(data.data(),data.size(),track,error));
        assert(track.framesPerSecond==60&&track.frames.size()>4);
        for(unsigned ms=0;ms<=100;++ms){
            const double age=ms/1000.;
            assert(ClawEmitterAge(track,age,false)==age);
            const double corrected=ClawEmitterAge(track,age,true);
            if(ms<50){
                assert(SampleBakedEffect(track,age).empty());
                assert(corrected==.05);
            }else assert(corrected==age);
            const auto particles=SampleBakedEffect(track,corrected);
            assert(!particles.empty()&&particles.front().halfX>0&&particles.front().halfY>0);
        }
    }
    std::puts("PASS 4 real claw grades, 404 remote and 404 unchanged local ages");
}
