#pragma once
#include <algorithm>
#include <cmath>
namespace m2::input {
// Sample at no more than one terrain square per step. Raise immediately on
// approach, then release gradually to avoid a snap as the camera clears a ridge.
template<class Sample>
float GroundClearance(float horizontal,float rise,float previous,float dt,Sample terrain){
    const int count=std::clamp(int(std::ceil(horizontal/100.f)),1,72);
    float required=rise;
    for(int i=1;i<=count;++i){
        float t=float(i)/count,relative=0;
        if(!terrain(t,relative)||!std::isfinite(relative))continue;
        // Focus is 80 units above the player's ground, eye needs 120.
        required=std::max(required,(relative-80.f+120.f*t)/t);
    }
    const float limit=std::max(rise,horizontal*2.75f);
    float lift=std::clamp(required-rise,0.f,limit-rise);
    return std::min(limit-rise,std::max(lift,previous*std::exp(-10.f*std::max(dt,0.f))));
}
}
