#include <m2/world/TreeWind.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace m2::world;
void Check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
bool Near(float a,float b,float e=.00001f){return std::abs(a-b)<=e;}
int main(){try{
    TreeWind wind;Check(wind.Update(0,0),"zero wind rejected");
    for(const auto& m:wind.Matrices())for(unsigned i=0;i<16;++i)Check(m[i]==(i%5==0?1.f:0.f),"zero strength is not identity");
    Check(wind.Update(0,.2f),"zero time rejected");const auto initial=wind.Matrices();
    const float angle=.2f*35/57.2957795f;
    Check(Near(initial[0][0],std::cos(angle))&&Near(initial[0][2],-std::sin(angle))&&Near(initial[0][8],std::sin(angle)),"native initial Y rotation changed");
    Check(initial[0][4]==0&&initial[0][5]==1&&initial[0][6]==0&&initial[0][9]==0,"native initial X rotation changed");
    Check(wind.Update(.5,.2),"normal update rejected");const auto moved=wind.Matrices();Check(moved!=initial,"wind matrices did not move");
    const auto movedPosition=TreeWindPosition({10,20,30},0,.5f,moved);Check(movedPosition!=std::array<float,3>{10,20,30},"weighted vertex did not move");
    Check(TreeWindPosition({10,20,30},0,0,moved)==std::array<float,3>{10,20,30},"zero-weight vertex moved");
    const auto phase=wind.Times();Check(wind.Update(.75,.4),"strength change rejected");
    for(unsigned i=0;i<4;++i)Check(Near(wind.Times()[i],(phase[i]+.25f)*.5f),"native strength time rescaling changed");
    Check(wind.Update(1,0),"zero strength transition rejected");for(const auto& m:wind.Matrices())for(unsigned i=0;i<16;++i)Check(m[i]==(i%5==0?1.f:0.f),"zero strength transition is not identity");
    Check(wind.Update(1.25,.2)&&wind.Times()[0]==0,"native resume from zero strength changed");
    const float before=wind.Times()[0];Check(!wind.Update(.5f,.2)&&wind.Times()[0]==before,"backward time mutated state");
    for(float bad:{-1.f,std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()})Check(!wind.Update(bad,.2),"invalid time accepted");
    Check(!wind.Update(2,-.1f)&&!wind.Update(2,std::numeric_limits<float>::quiet_NaN()),"invalid strength accepted");
    TreeGeometry d;d.vertices.resize(1);d.vertices[0].position={100,0,0};d.vertices[0].windWeight=1;d.minimum=d.vertices[0].position;d.maximum=d.vertices[0].position;float margin=0;
    Check(ExpandTreeWindBounds(d,.2f,&margin)&&margin>12&&margin<18,"conservative culling margin changed");
    Check(d.minimum[0]==100-margin&&d.maximum[0]==100+margin&&d.minimum[1]==-margin&&d.maximum[2]==margin,"culling bounds not expanded on every axis");
    std::cout<<"PASS original four-matrix GPU wind, zero strength, phase continuity, weighted vertices and conservative culling\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
