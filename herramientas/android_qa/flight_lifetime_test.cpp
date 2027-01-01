#include "../../plataformas/android/FlightLifetime.h"
#include <cassert>
#include <cstdio>
#include <map>
#include <tuple>

int main(){
    using namespace m2::flight;
    std::array<m2::effects::BakedEffect,3> layers{};
    assert(DurationMs(layers)==0);
    layers[0].framesPerSecond=60;
    layers[0].frames.resize(43);
    layers[1].framesPerSecond=30;
    layers[1].frames.resize(32);
    assert(DurationMs(layers[0])==700);
    assert(DurationMs(layers)==1034);
    for(std::uint32_t start:{0u,0xffffff00u}){
        assert(!Expired(start+1000,start,false,true,start+100,700));
        assert(Expired(start+1001,start,false,true,start+100,700));
        assert(!Expired(start+1533,start,false,true,start+500,DurationMs(layers)));
        assert(Expired(start+1534,start,false,true,start+500,DurationMs(layers)));
        assert(!Expired(start+1000,start,false,false,0,0));
        assert(Expired(start+1001,start,false,false,0,0));
        assert(!Expired(start+6200,start,true,false,0,0));
        assert(Expired(start+6201,start,true,false,0,0));
    }
    // Reprocess the same snapshots every frame through a clock rollover.
    using Key=std::tuple<unsigned,unsigned,std::uint32_t>;
    std::map<Key,unsigned> slots;
    unsigned started=0,released=0;
    for(unsigned wave=0;wave<3;++wave){
        const std::uint32_t start=0xfffffe00u+wave*1600;
        for(unsigned t=0;t<=1550;t+=10){
            auto now=start+t;
            for(auto it=slots.begin();it!=slots.end();){
                const auto at=std::get<2>(it->first);
                if(Expired(now,at,t<500,t>=500,at+500,it->second)){
                    it=slots.erase(it);
                    ++released;
                }else ++it;
            }
            if(std::uint32_t(now-start)<=AcceptMs){
                for(unsigned i=0;i<MaxRemote&&slots.size()<MaxRemote;++i)
                    started+=slots.emplace(Key{i/2,i%2,start},i%2?1034:100).second;
            }
            assert(slots.size()==(t<=1000?24u:t<1534?12u:0u));
        }
    }
    assert(started==72&&started==released);
    std::printf("OK launches=%u released=%u active=%zu wrap=ok layers=ok timeout=ok\n",started,released,slots.size());
}
