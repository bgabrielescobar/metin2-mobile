// Standalone Android contract for the world-space aura strips.
#include "../../plataformas/android/SkillAuraBatch.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <limits>

struct Vertex {
    float x,y,z,rhw;
    std::uint32_t color;
    float u,v;
    bool operator==(const Vertex&)const=default;
};

int main(){
    m2::effects::AuraBatch<Vertex> batch;
    int calls=0;
    const auto project=[&](float x,float y,Vertex& v){
        ++calls;
        v={x,y,0,1,0,0,0};
        return true;
    };
    constexpr auto color=0xbbaa7722u;
    assert(!batch.Ring(project,30,8,0x00ffffff));
    assert(!calls&&batch.Data().empty());
    assert(batch.Ring(project,30,8,color));
    const auto& v=batch.Data();
    assert(calls==64&&v.size()==66&&v[0]==v[64]&&v[1]==v[65]);
    for(unsigned i=0;i<66;++i){
        assert(std::abs(std::hypot(v[i].x,v[i].y)-(i%2?38.f:30.f))<.001f);
        assert(v[i].color==(i%2?color&0xffffff:color));
    }
    // A clipped halo cannot leave stray vertices in the next draw.
    auto first=v;
    assert(!batch.Ring([](float x,float,Vertex&){return x>0;},40,6,color));
    assert(first==v);
    assert(batch.Ring(project,44,8,color,3,.8f));
    assert(v.size()==134&&v[65]==v[66]&&v[67]==v[68]);
    assert(v[68].color!=v[78].color);
    for(unsigned i=2;i<80;++i){
        const auto n=v.size();
        assert(batch.Ring(project,44+i,3,color,2,float(i)));
        assert(v.size()==n+68&&v[n-1]==v[n]&&v[n+1]==v[n+2]);
    }
    const auto reserved=v.capacity();
    batch.Clear();
    assert(v.empty()&&v.capacity()==reserved);
    assert(batch.Ring(project,30,8,color)&&v==first);
    std::puts("PASS aura strips: geometry, alpha, clipping, connectors, 80 rings, reuse");
}

