#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace m2audio {
struct NearbyMix {
    float gain=0,pan=0;
};

// Remote positions use map X,Y. The renderer uses X,-Y. The first row of
// the projection-view transform is camera right scaled by focal length.
inline NearbyMix Nearby(double dx,double dy,const std::array<float,16>& camera,
                        double nearDistance=300.,double farDistance=1800.,float peak=.65f){
    if(!(nearDistance>=0.&&farDistance>nearDistance&&peak>0.f&&peak<=1.f))return {};
    const double distance=std::hypot(dx,dy);
    if(!std::isfinite(distance)||distance>=farDistance)return {};
    const float gain=peak*float(std::min((farDistance-distance)/(farDistance-nearDistance),1.));
    const double rightX=camera[0],rightY=camera[4];
    const double scale=std::hypot(rightX,rightY);
    if(!std::isfinite(scale)||scale<1.e-6)return {gain,0};
    // Blend through the centre instead of flipping channels at point blank.
    const double side=(rightX*dx-rightY*dy)/(scale*std::max(distance,300.));
    return {gain,.75f*float(std::clamp(side,-1.,1.))};
}
}
