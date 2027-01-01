#include <m2/world/TerrainNavigation.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace m2::world;
constexpr unsigned Side=MapTerrain::Attributes;
constexpr float Extent=MapTerrain::CellSize;
void Check(bool okay,const char* message){if(!okay)throw std::runtime_error(message);}
bool Close(float a,float b,float tolerance=.001f){return std::abs(a-b)<=tolerance;}
bool Same(TerrainPoint a,TerrainPoint b){return Close(a.x,b.x)&&Close(a.y,b.y);}
TerrainData Grid(){
    TerrainData data;data.attributes.resize(Side*Side);
    for(unsigned y=0;y<=MapTerrain::Quads;++y)for(unsigned x=0;x<=MapTerrain::Quads;++x)
        data.vertices.push_back({float(x*MapTerrain::CellScale),-float(y*MapTerrain::CellScale),0});
    return data;
}
void Block(TerrainData& data,unsigned x,unsigned y,bool blocked=true){data.attributes.at(y*Side+x)=blocked?1:0;}
void RejectPath(const TerrainData& data,TerrainPoint start,TerrainPoint goal){
    std::vector<TerrainPoint> path{{-1,-1}};std::string error="old";
    Check(!TerrainPath(data,start,goal,path,error),"invalid or unreachable path accepted");
    Check(path.empty()&&!error.empty(),"failed path retained stale waypoints or omitted reason");
}
std::vector<TerrainPoint> Path(const TerrainData& data,TerrainPoint start,TerrainPoint goal){
    std::vector<TerrainPoint> path;std::string error="old";
    Check(TerrainPath(data,start,goal,path,error),"expected a reachable path");
    Check(!path.empty()&&error.empty()&&Same(path.back(),goal),"path must clear error and preserve exact goal");
    auto previous=start;
    for(const auto point:path){
        Check(TerrainWalkable(data,point.x,point.y),"path entered blocked or out-of-bounds waypoint");
        // An edge may leave the initially blocked spawn cell only. All other
        // crossed attribute cells must be free, including exact goal segments.
        const auto distance=std::hypot(point.x-previous.x,point.y-previous.y);
        const auto steps=static_cast<unsigned>(std::ceil(distance));
        for(unsigned n=1;n<=steps;++n){
            const float amount=float(n)/steps,x=previous.x+(point.x-previous.x)*amount,y=previous.y+(point.y-previous.y)*amount;
            const bool initialCell=unsigned(x/100)==unsigned(start.x/100)&&unsigned(y/100)==unsigned(start.y/100);
            Check(initialCell||TerrainWalkable(data,x,y),"path segment crossed a blocked attribute");
        }
        previous=point;
    }
    return path;
}
void HeightContracts(){
    auto data=Grid();float height=-123;
    data.vertices[0].z=10;data.vertices[1].z=30;data.vertices[129].z=50;data.vertices[130].z=100;
    Check(TerrainHeight(data,50,150,height)&&Close(height,52.5f),"left triangle uses PC a00->d11 diagonal");
    Check(TerrainHeight(data,150,50,height)&&Close(height,42.5f),"right triangle uses PC a00->d11 diagonal");
    Check(TerrainHeight(data,100,100,height)&&Close(height,55),"height is continuous on diagonal");
    Check(TerrainHeight(data,0,0,height)&&Close(height,10),"height at top-left sample");
    for(unsigned y=0;y<129;++y)for(unsigned x=0;x<129;++x)data.vertices[y*129+x].z=float(x*200)*.01f+float(y*200)*.02f;
    Check(TerrainHeight(data,25599,25599,height)&&Close(height,767.97f,.002f),"last interior point accesses valid border height samples");
    for(const auto point:{TerrainPoint{-1,0},TerrainPoint{0,-1},TerrainPoint{Extent,0},TerrainPoint{0,Extent},TerrainPoint{std::numeric_limits<float>::quiet_NaN(),0},TerrainPoint{0,std::numeric_limits<float>::infinity()}}){
        height=-123;Check(!TerrainHeight(data,point.x,point.y,height)&&height==-123,"invalid height query must not change output");
    }
    {auto bad=data;bad.vertices.pop_back();height=-123;Check(!TerrainHeight(bad,1,1,height)&&height==-123,"height requires original 129x129 grid");}
    {auto bad=data;bad.vertices[0].z=std::numeric_limits<float>::quiet_NaN();height=-123;Check(!TerrainHeight(bad,50,50,height)&&height==-123,"nonfinite sampled height rejected atomically");}
}
void PathContracts(){
    auto data=Grid();
    Check(TerrainWalkable(data,0,0)&&TerrainWalkable(data,Extent-1,Extent-1),"attribute grid includes both interior corners");
    data.attributes[0]=0x20;Check(TerrainWalkable(data,50,50),"only ATTR_BLOCK bit obstructs navigation");data.attributes[0]=0;
    const auto diagonal=Path(data,{50,50},{550,550});Check(diagonal.size()==5,"A* chooses shortest unobstructed diagonal");
    Check(Path(data,{11,37},{573,527}).size()==5,"path keeps non-centered start and exact goal");
    const auto within=Path(data,{1,1},{99,99});Check(within.size()==1,"same attribute cell yields only exact goal");
    Check(Path(data,{50,50},{Extent-50,Extent-50}).size()==255,"path remains bounded at last attribute index");
    for(unsigned y=0;y<Side;++y)Block(data,3,y);
    RejectPath(data,{50,50},{650,50});
    Block(data,3,4,false);const auto detour=Path(data,{50,50},{650,50});
    Check(std::any_of(detour.begin(),detour.end(),[](TerrainPoint p){return unsigned(p.x/100)==3&&unsigned(p.y/100)==4;}),"A* must use the only wall opening");
    data=Grid();data.attributes.assign(Side*Side,1);Block(data,1,1,false);Block(data,2,2,false);
    RejectPath(data,{150,150},{250,250}); // Diagonal-only contact is blocked.
    Block(data,2,1,false);Check(Path(data,{150,150},{250,250}).size()==2,"one free side requires two cardinal steps");
    Block(data,1,2,false);Check(Path(data,{150,150},{250,250}).size()==1,"two free sides allow the diagonal");
    // Original spawns may be in ATTR_BLOCK. This exception applies to the
    // start only and does not permit diagonal escape through blocked sides.
    Block(data,1,1);Block(data,2,1);Block(data,1,2);RejectPath(data,{150,150},{250,250});
    Block(data,2,1,false);Check(Path(data,{150,150},{250,250}).size()==2,"blocked spawn can leave for a free neighbor");
    RejectPath(data,{250,250},{150,150});
    data=Grid();
    for(const auto point:{TerrainPoint{-1,50},TerrainPoint{50,-1},TerrainPoint{Extent,50},TerrainPoint{50,Extent},TerrainPoint{std::numeric_limits<float>::quiet_NaN(),50},TerrainPoint{50,std::numeric_limits<float>::infinity()}}){
        RejectPath(data,{50,50},point);RejectPath(data,point,{50,50});
        Check(!TerrainWalkable(data,point.x,point.y),"walkability rejects nonfinite or out-of-cell coordinates");
    }
    {auto bad=data;bad.attributes.pop_back();RejectPath(bad,{50,50},{150,150});Check(!TerrainWalkable(bad,50,50),"attribute grid size validated before lookup");}
    // A single winding corridor exceeds the output budget without hanging or
    // leaking a partial path to the movement controller.
    data.attributes.assign(Side*Side,1);
    for(unsigned y=0;y<Side;y+=2){for(unsigned x=0;x<Side;++x)Block(data,x,y,false);if(y+1<Side)Block(data,(y/2)%2?0:255,y+1,false);}
    RejectPath(data,{50,50},{50,25450});
}
std::array<float,16> Identity(){std::array<float,16> matrix{};matrix[0]=matrix[5]=matrix[10]=matrix[15]=1;return matrix;}
std::array<float,16> Perspective(){std::array<float,16> matrix{};matrix[0]=matrix[5]=1;matrix[10]=-11.f/9;matrix[11]=-1;matrix[14]=-20.f/9;return matrix;}
TerrainData Quad(float z=0,float extent=1){
    TerrainData data;data.vertices={{0,0,z},{0,-extent,z},{extent,-extent,z},{extent,0,z}};data.customIndices={0,1,2,0,2,3};return data;
}
void RejectPick(const TerrainData& data,const std::array<float,16>& matrix,float x=.75f,float y=.75f){
    TerrainPoint output{-11,-12};Check(!PickTerrain(data,matrix,x,y,output)&&Same(output,{-11,-12}),"rejected pick changed its output or succeeded");
}
void RejectProject(const std::array<float,16>& matrix,float x,float y,float z){
    float sx=-11,sy=-12;Check(!ProjectTerrain(matrix,x,y,z,sx,sy)&&sx==-11&&sy==-12,"rejected projection changed its output or succeeded");
}
void ProjectionContracts(){
    const auto identity=Identity();float x=-1,y=-1;TerrainPoint hit;
    Check(ProjectTerrain(identity,.5f,-.5f,0,x,y)&&Close(x,.75f)&&Close(y,.75f),"column-major projection and top-left normalized screen");
    Check(PickTerrain(Quad(),identity,x,y,hit)&&Same(hit,{.5f,.5f}),"picking returns positive local Y and preserves triangle diagonal");
    Check(ProjectTerrain(identity,-1,1,-1,x,y)&&x==0&&y==0,"near clip and top-left edge included");
    Check(ProjectTerrain(identity,1,-1,1,x,y)&&x==1&&y==1,"far clip and bottom-right edge included");
    RejectProject(identity,0,0,1.01f);RejectProject(identity,0,0,-1.01f);
    RejectProject(identity,1.01f,0,0);RejectProject(identity,0,-1.01f,0);
    RejectProject(identity,std::numeric_limits<float>::quiet_NaN(),0,0);
    RejectProject(identity,0,0,std::numeric_limits<float>::infinity());
    auto bad=identity;bad[10]=std::numeric_limits<float>::quiet_NaN();RejectProject(bad,0,0,0);RejectPick(Quad(),bad);
    bad=identity;bad[15]=0;RejectProject(bad,0,0,0);RejectPick(Quad(),bad);
    bad=identity;bad[15]=-1;RejectProject(bad,0,0,0);
    RejectPick(Quad(),identity,-.01f,.75f);RejectPick(Quad(),identity,.75f,1.01f);RejectPick(Quad(),identity,std::numeric_limits<float>::quiet_NaN());
    RejectPick(Quad(1.01f),identity);RejectPick(Quad(-1.01f),identity);
    Check(PickTerrain(Quad(-1),identity,.75f,.75f,hit)&&Same(hit,{.5f,.5f}),"picking accepts intersection on near clip plane");
    Check(PickTerrain(Quad(1),identity,.75f,.75f,hit)&&Same(hit,{.5f,.5f}),"picking accepts intersection on far clip plane");
    const auto perspective=Perspective();
    Check(ProjectTerrain(perspective,.5f,-.5f,-2,x,y)&&Close(x,.625f)&&Close(y,.625f),"perspective divide projects a visible terrain point");
    Check(PickTerrain(Quad(-2,2),perspective,x,y,hit)&&Same(hit,{.5f,.5f}),"inverse perspective ray recovers projected terrain point");
    RejectProject(perspective,0,0,2);RejectProject(perspective,0,0,-.5f);RejectProject(perspective,0,0,-11);
    auto layers=Quad(-4,2);const auto front=Quad(-2,2);layers.vertices.insert(layers.vertices.end(),front.vertices.begin(),front.vertices.end());
    for(const auto index:front.customIndices)layers.customIndices.push_back(static_cast<std::uint16_t>(index+4));
    Check(PickTerrain(layers,perspective,.625f,.625f,hit)&&Same(hit,{.5f,.5f}),"ray picks nearest of multiple terrain intersections regardless of index order");
    {auto mesh=Quad();mesh.customIndices.push_back(0);RejectPick(mesh,identity);}
    {auto mesh=Quad();mesh.customIndices.back()=99;RejectPick(mesh,identity);}
    {auto mesh=Quad();mesh.vertices[3].z=std::numeric_limits<float>::quiet_NaN();RejectPick(mesh,identity);}
    {auto mesh=Quad();mesh.customIndices={0,0,0};RejectPick(mesh,identity);}
    {TerrainData mesh;RejectPick(mesh,identity);}
    // Exercise the actual 129x129 layout and the renderer's full-cell axes.
    auto grid=Grid();for(unsigned yy=0;yy<128;++yy)for(unsigned xx=0;xx<128;++xx){const auto a=static_cast<std::uint16_t>(yy*129+xx),c=static_cast<std::uint16_t>(a+129);for(auto index:{a,c,std::uint16_t(c+1),a,std::uint16_t(c+1),std::uint16_t(a+1)})grid.customIndices.push_back(index);}
    auto full=Identity();full[0]=full[5]=2/Extent;full[12]=-1;full[13]=1;
    Check(ProjectTerrain(full,12345,-23456,0,x,y)&&PickTerrain(grid,full,x,y,hit)&&Same(hit,{12345,23456}),"full original cell render/pick round trip");
}
}
int main(){try{HeightContracts();PathContracts();ProjectionContracts();std::cout<<"PASS terrain navigation: PC height, bounded A*, blocked spawn escape, no corner cuts, clip depth, inverse ray picking and atomic errors\n";return 0;}catch(const std::exception& error){std::cerr<<"FAIL terrain navigation: "<<error.what()<<'\n';return 1;}}
