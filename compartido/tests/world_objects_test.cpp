#include <m2/world/WorldObjects.h>
#include <m2/model/ModelData.h>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
using namespace m2::world;
void Check(bool v,const char* text){if(!v)throw std::runtime_error(text);}
int main(int argc,char** argv){try{
    std::vector<unsigned char> data{'M','2','O','B','J','0','0','1'};
    auto integer=[&](unsigned n){for(unsigned k=0;k<4;++k)data.push_back((n>>(8*k))&255);};auto number=[&](float f){unsigned n;std::memcpy(&n,&f,4);integer(n);};
    integer(1);integer(865570388);integer(2|(3<<16));for(float f:{10.f,-20.f,30.f,0.f,0.f,90.f})number(f);
    std::vector<WorldObject> objects;std::string error;Check(DecodeWorldObjects(data.data(),data.size(),objects,error)&&objects.size()==1,"bounded original placement");
    auto matrix=WorldObjectMatrix(objects[0]);Check(std::abs(matrix[0])<.000001f&&std::abs(matrix[1]-1)<.000001f&&matrix[12]==10&&matrix[13]==-20&&matrix[14]==30,"original axes, roll, map-local translation");
    std::array<float,3> lo{},hi{};Check(WorldObjectBounds(objects[0],{-1,-2,-3},{1,2,3},lo,hi)&&std::abs(lo[0]-8)<.00001f&&std::abs(hi[1]+19)<.00001f,"all rotated bound corners");
    auto bad=data;bad.push_back(0);Check(!DecodeWorldObjects(bad.data(),bad.size(),objects,error)&&objects.empty(),"trailing bytes rejected atomically");
    for(unsigned n=0;n<data.size();++n){Check(!DecodeWorldObjects(data.data(),n,objects,error),"truncation rejected");}
    bad=data;for(unsigned i=16;i<20;++i)bad[i]=255;Check(!DecodeWorldObjects(bad.data(),bad.size(),objects,error),"invalid cell rejected");
    bad=data;for(unsigned i=20;i<24;++i)bad[i]=255;Check(!DecodeWorldObjects(bad.data(),bad.size(),objects,error),"nonfinite position rejected");
    for(int i=1;i<argc;++i){std::ifstream f(argv[i],std::ios::binary);Check(bool(f),"fixture readable");std::vector<char> bytes((std::istreambuf_iterator<char>(f)),{});
        if(bytes.size()>=8&&!std::memcmp(bytes.data(),"M2MODEL",7)){
            m2::model::ModelData model;Check(m2::model::DecodeModel(bytes.data(),bytes.size(),model,error),"original static mesh decodes");Check(model.frameCount==2&&model.poses.size()==2*model.vertexCount,"static compatibility samples");
            Check(std::memcmp(model.poses.data(),model.poses.data()+model.vertexCount,model.vertexCount*sizeof(m2::model::PoseVertex))==0,"reference samples identical, no fabricated animation");
        }else Check(DecodeWorldObjects(bytes.data(),bytes.size(),objects,error)&&!objects.empty(),"original city scene decodes");}
    std::cout<<"PASS world objects: bounded placements, original axes, rotation, conservative bounds, static SDK meshes and malformed input; fixtures="<<argc-1<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
