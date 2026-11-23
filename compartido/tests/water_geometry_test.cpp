#include <m2/world/WaterGeometry.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
using namespace m2::world;
void Check(bool b,const char* e){if(!b)throw std::runtime_error(e);}
void U16(std::vector<unsigned char>& b,unsigned at,unsigned u){b.at(at)=u&255;b.at(at+1)=u>>8;}
void U32(std::vector<unsigned char>& b,unsigned at,unsigned u){for(unsigned j=0;j<4;++j)b.at(at+j)=(u>>(8*j))&255;}
int main(int argc,char** argv){try{
    std::vector<unsigned char> w(7+16384+4,255),h(131*131*2,0);U16(w,0,5426);U16(w,2,128);U16(w,4,128);w[6]=1;w[7]=0;U32(w,16391,400);
    WaterMap map;WaterCell cell;std::string error;Check(DecodeWaterMap(w.data(),w.size(),map,error),error.c_str());
    Check(BuildWaterCell(map,h.data(),h.size(),2,3,.5f,cell,error),error.c_str());Check(cell.vertices.size()==6&&cell.patches.size()==1&&cell.wetQuads==1&&!cell.dryQuads,"Original water quad missing");
    const auto& v=cell.vertices;Check(v[0].x==51200&&v[0].y==-76800&&v[0].z==200&&v[1].y==-77000&&v[2].x==51400,"Water axis, scale or placement changed");
    Check(v[0].color==0xcb0000ff&&v[1].color==0xcbffffff&&v[3].x==v[2].x&&v[4].y==v[1].y,"Native water triangle/color layout changed");
    Check(cell.patches[0].minimum[2]==185&&cell.patches[0].maximum[2]==200,"Wave culling bounds missing");
    for(unsigned i=0;i<131*131;++i)U16(h,i*2,400);Check(BuildWaterCell(map,h.data(),h.size(),0,0,.5f,cell,error)&&cell.vertices.empty()&&cell.dryQuads==1,"Dry shoreline was not omitted");
    Check(WaterAlpha(400,401)==0&&WaterAlpha(400,400)==0&&WaterAlpha(400,0)==203,"Depth alpha bounds changed");
    Check(WaterAlpha(400,0,0)==0&&WaterAlpha(400,0,std::numeric_limits<float>::denorm_min())==0,"Invalid depth accepted");
    const auto uv=WaterUv(800,-1600);Check(uv[0]==1&&uv[1]==2,"Camera-independent water UV changed");
    Check(WaterFrame(0)==0&&WaterFrame(69)==0&&WaterFrame(70)==1&&WaterFrame(2099)==29&&WaterFrame(2100)==0,"Original 30x70ms animation changed");
    WaterAnimation animation(7),same(7);float previous=0;std::uint64_t transitions=0;
    for(unsigned ms=0;ms<20000;ms+=17){const auto p=animation.Update(ms),q=same.Update(ms);Check(p.height>=-15&&p.height<=0&&p.height==q.height&&p.frame==q.frame,"Water clock is unbounded or nondeterministic");Check(std::abs(p.height-previous)<1,"Wave transition jumped");previous=p.height;transitions=p.transitions;}
    Check(transitions>=6,"Water did not bob");Check(animation.Update(1).height==0&&animation.Pose().transitions==0,"Clock rollback did not reset wave");animation.Reset();Check(animation.Pose().frame==0&&animation.Pose().height==0,"Water clock retained state");
    for(unsigned n:{0u,6u,16390u,16394u})Check(!DecodeWaterMap(w.data(),n,map,error)&&map.layers.empty(),"Truncated WTR accepted");
    {auto b=w;b.push_back(0);Check(!DecodeWaterMap(b.data(),b.size(),map,error),"Trailing WTR accepted");}
    {auto b=w;b[7]=1;Check(!DecodeWaterMap(b.data(),b.size(),map,error),"Missing water layer accepted");}
    {auto b=w;U32(b,16391,0xfffffffe);Check(!DecodeWaterMap(b.data(),b.size(),map,error),"Invalid water height accepted");}
    {auto b=w;b.resize(16393);U16(b,16391,1234);Check(DecodeWaterMap(b.data(),b.size(),map,error)&&map.heights[0]==1234,"Legacy 16-bit WTR rejected");}
    unsigned fixtures=0;
    if(argc==2){const std::filesystem::path root=argv[1];const auto read=[](const auto& p){std::ifstream f(p,std::ios::binary);return std::vector<unsigned char>((std::istreambuf_iterator<char>(f)),{});};
        for(const auto& entry:std::filesystem::recursive_directory_iterator(root/"cells")){
            if(entry.path().extension()!=".wtr")continue;const auto b=read(entry.path());auto heightPath=entry.path();heightPath.replace_extension(".height");const auto heights=read(heightPath);const auto code=entry.path().stem().string();
            Check(DecodeWaterMap(b.data(),b.size(),map,error),error.c_str());Check(BuildWaterCell(map,heights.data(),heights.size(),std::stoul(code.substr(0,3)),std::stoul(code.substr(3,3)),.5f,cell,error),error.c_str());
            Check(cell.vertices.size()%6==0&&cell.patches.size()<=64,"Original water patch invalid");
            for(const auto& p:cell.patches)Check(p.count%6==0&&p.first+p.count<=cell.vertices.size(),"Original patch range invalid");
            std::cout<<entry.path().parent_path().filename().string()<<"/"<<code<<" vertices="<<cell.vertices.size()<<" patches="<<cell.patches.size()<<" wet_quads="<<cell.wetQuads<<" dry_quads="<<cell.dryQuads<<"\n";++fixtures;
        }Check(fixtures==108,"Original water cells incomplete");
    }
    std::cout<<"PASS original water parser, shores, geometry, clock and UV fixtures="<<fixtures<<"\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
