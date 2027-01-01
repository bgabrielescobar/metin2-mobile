#include "NearbyMix.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

using m2audio::Nearby;
#define REQUIRE(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)
int main(){
    std::array<float,16> camera{};
    camera[0]=2;
    REQUIRE(Nearby(0,0,camera).pan==0&&Nearby(0,0,camera).gain==.65f);
    REQUIRE(Nearby(300,0,camera).pan==.75f&&Nearby(-300,0,camera).pan==-.75f);
    REQUIRE(Nearby(150,0,camera).pan==.375f&&Nearby(0,500,camera).pan==0);
    REQUIRE(Nearby(1050,0,camera).gain==.325f);
    REQUIRE(!Nearby(1800,0,camera).gain&&!Nearby(1900,0,camera).gain);
    REQUIRE(Nearby(0,0,camera,0.,2200.,1.f).gain==1.f);
    REQUIRE(Nearby(1100,0,camera,0.,2200.,1.f).gain==.5f);
    REQUIRE(!Nearby(2200,0,camera,0.,2200.,1.f).gain);
    camera[0]=0;camera[4]=1;
    REQUIRE(Nearby(0,-500,camera).pan==.75f&&Nearby(0,500,camera).pan==-.75f);
    REQUIRE(Nearby(0,-500,{}).pan==0);
    REQUIRE(!Nearby(std::numeric_limits<double>::quiet_NaN(),0,camera).gain);
    for(int a=0;a<360;++a){
        camera[0]=float(std::cos(a*.01745329252));
        camera[4]=float(std::sin(a*.01745329252));
        for(int i=0;i<2000;i+=25){
            const auto one=Nearby(i,0,camera),other=Nearby(-i,0,camera);
            REQUIRE(one.gain==other.gain&&one.pan==-other.pan);
            REQUIRE(std::abs(one.pan)<=.75f&&one.gain<=.65f&&one.gain>=0);
            const auto expected=.65f*float(std::clamp((1800.-i)/1500.,0.,1.));
            REQUIRE(one.gain==expected);
        }
    }
}
