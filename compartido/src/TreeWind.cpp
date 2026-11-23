#include <m2/world/TreeWind.h>
#include <algorithm>
#include <cmath>
#include <limits>

namespace m2::world {
bool TreeWind::Update(float time,float strength){
    if(!std::isfinite(time)||!std::isfinite(strength)||time<0||strength<0||time<lastTime_)return false;
    if(!initialized_){oldStrength_=strength;initialized_=true;}
    const float elapsed=time-lastTime_;lastTime_=time;
    for(auto& value:times_)value+=elapsed;
    static constexpr float frequencies[4][2]={{.15f,.17f},{.25f,.15f},{.19f,.05f},{.15f,.22f}};
    const float baseAngle=strength*35.0f,baseFrequency=strength*20.0f,degrees=57.2957795f;
    for(unsigned j=0;j<4;++j){
        if(strength!=0)times_[j]=times_[j]*oldStrength_/strength;
        const float x=std::sin(baseFrequency*frequencies[j][0]*times_[j]);
        const float y=std::cos(baseFrequency*frequencies[j][1]*times_[j]);
        const float sinX=std::sin(baseAngle*x/degrees),sinY=std::sin(baseAngle*y/degrees);
        const float cosX=std::cos(baseAngle*x/degrees),cosY=std::cos(baseAngle*y/degrees);
        auto& m=matrices_[j];m={};
        m[0]=cosY;m[2]=-sinY;m[4]=sinX*sinY;m[5]=cosX;m[6]=sinX*cosY;
        m[8]=sinY*cosX;m[9]=-sinX;m[10]=cosX*cosY;m[15]=1;
    }
    oldStrength_=strength;return true;
}
std::array<float,3> TreeWindPosition(const std::array<float,3>& p,unsigned matrix,float weight,const TreeWindMatrices& matrices){
    if(matrix>=matrices.size()||!std::isfinite(weight))return {};
    const auto& m=matrices[matrix];std::array<float,3> full{};
    for(unsigned row=0;row<3;++row)full[row]=m[row]*p[0]+m[4+row]*p[1]+m[8+row]*p[2]+m[12+row];
    for(unsigned row=0;row<3;++row)full[row]=p[row]+(full[row]-p[row])*weight;
    return full;
}
bool ExpandTreeWindBounds(TreeGeometry& d,float strength,float* outputMargin){
    if(!std::isfinite(strength)||strength<0||d.vertices.empty())return false;
    const float angle=strength*35.0f/57.2957795f;
    const float factor=2*std::sin(std::sqrt(2.0f)*angle*.5f);float margin=0;
    for(const auto& v:d.vertices){
        if(v.windMatrix>=4||!std::isfinite(v.windWeight)||v.windWeight<0||v.windWeight>1)return false;
        const float radius=std::sqrt(v.position[0]*v.position[0]+v.position[1]*v.position[1]+v.position[2]*v.position[2]);
        margin=std::max(margin,factor*radius*v.windWeight);
    }
    if(!std::isfinite(margin))return false;margin=std::nextafter(margin,std::numeric_limits<float>::infinity());
    for(unsigned j=0;j<3;++j){d.minimum[j]-=margin;d.maximum[j]+=margin;}
    if(outputMargin)*outputMargin=margin;return true;
}
}
