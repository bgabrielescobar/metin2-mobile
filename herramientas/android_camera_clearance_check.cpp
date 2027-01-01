#include "../plataformas/android/CameraClearance.h"
#include <cassert>
#include <limits>
int main(){
    using m2::input::GroundClearance;
    auto flat=[](float,float& z){z=0;return true;};
    auto ridge=[](float t,float& z){z=t==.5f?270.f:0.f;return true;};
    assert(GroundClearance(1000,200,0,.016f,flat)==0);
    float lift=GroundClearance(1000,200,0,.016f,ridge);
    assert(lift==300.f);
    float released=GroundClearance(1000,200,lift,.016f,flat);
    assert(released>0 && released<lift);
    auto invalid=[](float,float& z){z=std::numeric_limits<float>::quiet_NaN();return true;};
    assert(GroundClearance(600,150,0,.016f,invalid)==0);
    for(int i=0;i<120;i++)released=GroundClearance(1000,200,released,.016f,flat);
    assert(released<.001f);
    auto cliff=[](float,float& z){z=100000.f;return true;};
    assert(GroundClearance(1000,200,0,.016f,cliff)==2550.f);
    assert(GroundClearance(0,200,0,.016f,cliff)==0.f);
    float a=lift,b=lift;
    for(int i=0;i<30;++i)a=GroundClearance(1000,200,a,1.f/30,flat);
    for(int i=0;i<60;++i)b=GroundClearance(1000,200,b,1.f/60,flat);
    assert(std::abs(a-b)<.00001f);
}
