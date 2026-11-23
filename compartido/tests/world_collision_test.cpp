#include <m2/world/WorldCollision.h>
#include <cmath>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <stdexcept>
using namespace m2::world;
void Check(bool b,const char* e){if(!b)throw std::runtime_error(e);}
int main(int argc,char** argv){try{
    WorldObject o;o.property=1;AttributeData a;AttributeShape wall;wall.type=0;wall.dimensions={200,200,0};wall.position={0,0,100};
    // Vertical XZ wall, using original quaternion (90 degrees about X).
    wall.rotation={.70710678f,0,0,.70710678f};a.shapes.push_back(wall);WorldCollision c;std::string error;CollisionHit h;
    Check(c.Build({o},{{1,a}},error),error.c_str());
    Check(c.Sweep({0,-1000,100},{0,1000,100},40,h)&&std::abs(h.fraction-.48f)<.001f,"Fast sweep crossed a thin wall");
    Check(!c.Sweep({200,-1000,100},{200,1000,100},40,h),"Finite wall blocked a doorway");
    Check(!c.Sweep({0,-1000,300},{0,1000,300},40,h),"Wall blocked an actor above it");
    Check(!c.Sweep({0,-10,100},{0,-100,100},40,h),"Initial overlap could not escape");
    Check(c.Sweep({0,-10,100},{0,100,100},40,h)&&h.fraction==0,"Initial overlap crossed the wall");
    Check(!c.Sweep({-200,-50,100},{200,-50,100},40,h),"Sliding beside a wall was blocked");
    Check(c.Sweep({135,-100,100},{135,100,100},40,h),"Rounded wall edge was missed");
    Check(!c.Sweep({141,-100,100},{141,100,100},40,h),"Wall edge radius was inflated");
    Check(c.Sweep({0,-500,100},{0,500,100},50,h)&&h.fraction<.451f,"Camera sweep crossed a wall");
    o.rotation={0,0,90};Check(c.Build({o},{{1,a}},error),error.c_str());
    Check(c.Sweep({-500,0,100},{500,0,100},40,h),"Rotated wall collision failed");
    AttributeData round;AttributeShape sphere;sphere.type=2;sphere.dimensions={50,0,0};round.shapes={sphere};o.rotation={};
    Check(c.Build({o},{{1,round}},error)&&c.Sweep({-1000,0,0},{1000,0,0},40,h)&&std::abs(h.fraction-.455f)<.001f,"Sphere sweep failed");
    sphere.type=3;sphere.dimensions={50,200,0};round.shapes={sphere};Check(c.Build({o},{{1,round}},error),error.c_str());
    Check(c.Sweep({-1000,0,100},{1000,0,100},40,h)&&!c.Sweep({-1000,0,300},{1000,0,300},40,h),"Cylinder height ignored");
    round.shapes.clear();round.heights={{0,0,10},{100,0,110},{0,100,10}};o.position={100,-100,20};
    Check(c.Build({o},{{1,round}},error),error.c_str());float height=0;
    Check(c.Height(125,-75,height)&&std::abs(height-55)<.01f,"Bridge height transform failed");
    Check(!c.Height(200,0,height),"Bridge height leaked outside triangle");
    Check(!c.Build({o},{},error)&&c.Ready()&&c.Triangles()==1,"Failed build did not preserve scene");
    AttributeData decoded;std::vector<unsigned char> raw(22,0);std::memcpy(raw.data(),"AttributeData\0",14);
    Check(DecodeAttribute(raw.data(),raw.size(),decoded,error)&&decoded.shapes.empty(),"Empty original attribute rejected");
    for(unsigned n=0;n<22;++n)Check(!DecodeAttribute(raw.data(),n,decoded,error),"Truncated MDATR accepted");
    raw.push_back(0);Check(!DecodeAttribute(raw.data(),raw.size(),decoded,error),"Trailing MDATR accepted");
    raw.resize(22);raw[14]=255;raw[15]=255;Check(!DecodeAttribute(raw.data(),raw.size(),decoded,error),"Unbounded MDATR accepted");
    const auto read=[](const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);return std::vector<unsigned char>((std::istreambuf_iterator<char>(f)),{});};
    unsigned originals=0;
    if(argc==3&&std::filesystem::is_directory(argv[1])){
        std::map<std::uint32_t,AttributeData> attributes;
        for(const auto& file:std::filesystem::directory_iterator(std::filesystem::path(argv[1])/"models")){
            auto b=read(file.path());Check(DecodeAttribute(b.data(),b.size(),decoded,error),error.c_str());attributes.emplace(std::stoul(file.path().stem().string()),decoded);++originals;
        }
        for(const auto* map:{"metin2_map_a1","metin2_map_b1","metin2_map_c1"}){
            auto b=read(std::filesystem::path(argv[2])/(std::string(map)+".m2objects"));std::vector<WorldObject> objects;
            Check(DecodeWorldObjects(b.data(),b.size(),objects,error)&&c.Build(objects,attributes,error),error.c_str());
            Check(c.Shapes()>100&&c.Triangles()>0&&c.IndexEntries()<1000000,"Original collision index missing or unbounded");
            std::cout<<map<<" shapes="<<c.Shapes()<<" triangles="<<c.Triangles()<<" index="<<c.IndexEntries()<<"\n";
        }
    }else for(int i=1;i<argc;++i){auto b=read(argv[i]);Check(DecodeAttribute(b.data(),b.size(),decoded,error),error.c_str());++originals;}
    c.Clear();Check(!c.Ready()&&c.Shapes()==0&&c.IndexEntries()==0,"Collision resources retained");
    std::cout<<"PASS world collision continuous/doorway/height/parser fixtures="<<originals<<"\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
