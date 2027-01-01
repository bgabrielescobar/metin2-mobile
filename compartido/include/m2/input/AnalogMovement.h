#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace m2::input {
// Screen right/up, rotated by camera yaw, into server +X/+Y coordinates.
inline std::array<float,2> CameraRelativeAxis(std::array<float,2> axis,float yaw){
    if(!std::isfinite(axis[0])||!std::isfinite(axis[1])||!std::isfinite(yaw))return {};
    const float length=std::hypot(axis[0],axis[1]);if(length>1){axis[0]/=length;axis[1]/=length;}
    const float a=yaw*.01745329252f,c=std::cos(a),s=std::sin(a);
    return {axis[0]*c+axis[1]*s,-axis[0]*s+axis[1]*c};
}
// Ignore sub-degree stick rounding only when choosing a wall slide axis.
// A near-normal push must stop even on long frames at low refresh rates.
inline bool WallSlideAxis(float component,float other,float displacement){
    return std::abs(displacement)>.01f&&std::abs(component)>.015f*std::abs(other);
}
// Short swept steps, no diagonal corner cutting, no path finding each frame.
// Check all crossed original attribute cells, including diagonal side cells.
template<class Walkable> bool AnalogStepFree(float x,float y,float nx,float ny,Walkable free){
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(nx)||!std::isfinite(ny)||x<0||y<0||nx<0||ny<0||
       x>10000000||y>10000000||nx>10000000||ny>10000000)return false;
    const float distance=std::hypot(nx-x,ny-y);if(distance>100)return false;
    const bool blockedStart=!free(x,y);const int startX=int(x/100),startY=int(y/100);
    const unsigned steps=std::max(1u,unsigned(std::ceil(distance/10)));
    float px=x,py=y;
    for(unsigned i=1;i<=steps;++i){const float qx=x+(nx-x)*i/steps,qy=y+(ny-y)*i/steps;
        if(!free(qx,qy)&&!(blockedStart&&int(qx/100)==startX&&int(qy/100)==startY))return false;
        if(int(px/100)!=int(qx/100)&&int(py/100)!=int(qy/100)&&(!free(qx,py)||!free(px,qy)))return false;
        px=qx;py=qy;
    }
    return true;
}
}
