#include <m2/world/TerrainScene.h>
#include <m2/assets/PackReader.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
namespace {
using Bytes=std::vector<std::uint8_t>;using Scene=m2::world::TerrainScene;using Point=m2::world::TerrainPoint;
constexpr int BX=409600,BY=896000,S=25600;
void Check(bool okay,const std::string& error){if(!okay)throw std::runtime_error(error);}
void Put16(Bytes& b,std::size_t i,unsigned n){b.at(i)=n&255;b.at(i+1)=n>>8;}
void Put32(Bytes& b,std::size_t i,unsigned n){for(unsigned k=0;k<4;++k)b.at(i+k)=(n>>(8*k))&255;}
Bytes Text(const std::string& text){return {text.begin(),text.end()};}
Bytes Image(){Bytes b(136);Put32(b,0,0x20534444);Put32(b,4,124);Put32(b,8,0x1007);Put32(b,12,4);Put32(b,16,4);Put32(b,76,32);Put32(b,80,4);Put32(b,84,0x31545844);Put32(b,108,0x1000);Put16(b,128,0xf800);return b;}
std::string Prefix(unsigned x,unsigned y){char code[16];std::snprintf(code,sizeof(code),"%06u",x*1000+y);return std::string("OutdoorA1.pck/metin2_map_a1/")+code+"/";}
struct Fixture {
    std::map<std::string,Bytes> files;std::multiset<std::string> reads;
    Fixture(){
        files["root.pck/atlasinfo.txt"]=Text("metin2_map_a1 409600 896000 4 5\n");
        files["OutdoorA1.pck/metin2_map_a1/setting.txt"]=Text("ScriptType MapSetting\nCellScale 200\nHeightScale 0.5\nMapSize 4 5\nBasePosition 409600 896000\n");
        for(unsigned y=0;y<5;++y)for(unsigned x=0;x<4;++x){
            const auto prefix=Prefix(x,y);auto& h=files[prefix+"height.raw"];h.resize(131*131*2);
            for(unsigned n=0;n<131*131;++n)Put16(h,n*2,100);
            auto& a=files[prefix+"attr.atr"];a.resize(6+256*256);Put16(a,0,2634);Put16(a,2,256);Put16(a,4,256);
            files[prefix+"tile.raw"].resize(258*258);files[prefix+"minimap.dds"]=Image();
        }
    }
    m2::world::ResourceReader Reader(){return [this](const auto& pack,const auto& entry,auto& out,auto& error){reads.insert(pack+"/"+entry);const auto it=files.find(pack+"/"+entry);if(it==files.end()){error="missing";return false;}out=it->second;return true;};}
    void Block(unsigned cellX,unsigned cellY,unsigned x,unsigned y){files.at(Prefix(cellX,cellY)+"attr.atr").at(6+y*256+x)=1;}
};
void Contracts(){
    Fixture f;Scene scene;std::string error;
    Check(!scene.Ready()&&scene.Cells().empty(),"empty scene");
    Check(scene.Load(f.Reader(),BX+S+200,BY+2*S+500,error),error);
    Check(scene.Cells().size()==9&&scene.Center().cellX==1&&scene.Center().cellY==2,"3x3 window");
    const auto revision=scene.Revision();const auto reads=f.reads;const auto* retained=scene.Cells().at({1,2}).vertices.data();
    Check(scene.Update(f.Reader(),BX+S+300,BY+2*S+600,error)&&f.reads==reads&&scene.Revision()==revision,"same-cell update reread resources");
    float height=0;Check(scene.Height(2*S-1.f,2*S+500,height)&&height==50,"left seam height");
    Check(scene.Height(2*S+1.f,2*S+500,height)&&height==50,"right seam height");
    std::vector<Point> path;const Point start{2*S-150.f,2*S+550.f},goal{2*S+150.f,2*S+550.f};
    Check(scene.Path(start,goal,path,error)&&path.size()>=3&&path.back().x==goal.x,error);
    for(const auto& p:path)Check(scene.Walkable(p.x,p.y),"cross-cell path stepped on blocked terrain");
    // A thin obstacle between grid centers must force a detour, including
    // exact endpoints in the same cell; testing node occupancy alone misses it.
    const auto edge=[&](Point a,Point b){return !((a.x-2*S)*(b.x-2*S)<=0&&a.y<2*S+800&&b.y<2*S+800);};
    Check(scene.Path(start,goal,path,error,edge)&&path.size()>3,"Object wall did not force a route detour");
    Point edgePrevious=start;for(auto p:path){Check(edge(edgePrevious,p),"A* edge crossed an object wall");edgePrevious=p;}
    Check(!scene.Path({2*S+10.f,2*S+550.f},{2*S+20.f,2*S+550.f},path,error,[](Point,Point){return false;}),"Exact short path skipped object collision");
    f.reads.clear();
    Check(scene.Update(f.Reader(),BX+2*S+20,BY+2*S+500,error),error);
    // The atlas and map settings stay cached while only the east column enters the window.
    std::multiset<std::string> expected;
    for(unsigned y=1;y<=3;++y)
        for(auto file:{"height.raw","attr.atr","tile.raw","minimap.dds"})expected.insert(Prefix(3,y)+file);
    Check(f.reads==expected&&scene.Cells().size()==9&&scene.Center().cellX==2,"update should read only the three new cells");
    Check(scene.Cells().at({1,2}).vertices.data()==retained&&scene.Cells().find({0,2})==scene.Cells().end(),"retained buffer copied or old cell not evicted");
    const auto second=scene.Revision();const auto* central=scene.Center().vertices.data();
    f.files.erase(Prefix(1,4)+"height.raw");
    Check(!scene.Update(f.Reader(),BX+2*S+20,BY+3*S+500,error)&&!error.empty(),"missing neighbor accepted");
    Check(scene.Revision()==second&&scene.Center().vertices.data()==central&&scene.Cells().size()==9,"failed update changed prior scene");
    Check(!scene.Update(f.Reader(),-1,BY,error)&&scene.Revision()==second,"other map accepted");
    Check(!scene.Load({},BX,BY,error)&&scene.Revision()==second,"failed explicit load changed scene");
    Check(scene.Update(f.Reader(),BX+3*S+100,BY+S+100,error),error);
    Check(scene.Cells().size()==6&&scene.Center().cellX==3,"window at right map edge");
    Check(!scene.Height(4*S,2*S,height)&&!scene.Walkable(std::numeric_limits<float>::quiet_NaN(),2*S),"map bounds/nonfinite accepted");
    path.push_back({1,1});Check(!scene.Path({-1,0},goal,path,error)&&path.empty()&&!error.empty(),"path failure retained output");
    scene.Clear();Check(!scene.Ready()&&scene.Cells().empty()&&scene.Revision()>second,"clear monotonic revision");
    // Corner blocking across a seam must force a detour, not a diagonal cut.
    Fixture corner;corner.Block(2,2,0,0);corner.Block(1,2,255,1);
    Check(scene.Load(corner.Reader(),BX+2*S-50,BY+2*S+50,error),error);
    Check(scene.Path({2*S-50.f,2*S+50.f},{2*S+50.f,2*S+150.f},path,error)&&path.size()>1,"diagonal corner cut across seam");
    Fixture blocked;blocked.Block(1,2,255,0);
    Check(scene.Load(blocked.Reader(),BX+2*S-50,BY+2*S+50,error),error);
    Check(scene.Path({2*S-50.f,2*S+50.f},{2*S+150.f,2*S+50.f},path,error),"blocked spawn should be able to leave");
    Check(!scene.Path({2*S+150.f,2*S+50.f},{2*S-50.f,2*S+50.f},path,error),"blocked goal accepted");
    std::array<float,16> matrix{};matrix[0]=2.f/(4*S);matrix[5]=2.f/(5*S);matrix[10]=.01f;matrix[12]=-1;matrix[13]=1;matrix[15]=1;
    float sx=0,sy=0;Point picked{99,99};
    Check(m2::world::ProjectTerrain(matrix,2*S+250,-float(2*S+650),50,sx,sy),"project map-local point");
    Check(scene.Pick(matrix,sx,sy,picked)&&std::hypot(picked.x-(2*S+250),picked.y-(2*S+650))<1,"map-local picking wrong cell/translation");
    const auto previous=picked;matrix[0]=std::numeric_limits<float>::quiet_NaN();
    Check(!scene.Pick(matrix,sx,sy,picked)&&picked.x==previous.x&&picked.y==previous.y,"invalid pick changed output");
}
void Originals(const std::filesystem::path& directory){
    std::map<std::string,m2::assets::PackReader> packs;std::string error;
    for(const auto* name:{"root.pck","OutdoorA1.pck","OutdoorB1.pck","OutdoorC1.pck","OutdoorA3.pck","OutdoorB3.pck","OutdoorC3.pck"})Check(packs[name].OpenFile(directory/name,&error),error);
    auto read=[&](const auto& pack,const auto& entry,auto& bytes,auto& cause){const auto found=packs.find(pack);return found!=packs.end()&&found->second.Read(entry,bytes,&cause);};
    for(const auto& base:std::vector<std::pair<int,int>>{{409600,896000},{0,102400},{921600,204800}}){
        Scene scene;Check(scene.Load(read,base.first+S+200,base.second+2*S+500,error),error);
        Check(scene.Cells().size()==9,"original window incomplete");
        bool found=false;std::vector<Point> path;
        for(unsigned y=2*S+50;y<3*S&&!found;y+=100){
            const Point a{2*S-150.f,float(y)},b{2*S+150.f,float(y)};
            if(!scene.Walkable(a.x,a.y)||!scene.Walkable(float(2*S-50),float(y))||!scene.Walkable(float(2*S+50),float(y))||!scene.Walkable(b.x,b.y))continue;
            found=scene.Path(a,b,path,error);if(found)Check(path.size()>=3,"original cross-cell route incomplete");
        }
        Check(found,"No free original cell boundary found");
        Check(scene.Update(read,base.first+2*S+200,base.second+2*S+500,error)&&scene.Cells().size()==9,error);
        Check(scene.Update(read,base.first+3*S+200,base.second+4*S+500,error)&&scene.Cells().size()==4,error);
        std::cout<<"PASS original scene "<<scene.Center().mapName<<": cross-cell path, cache update, edge4\n";
    }
    struct Arrival {const char* cell;int baseX,baseY,x,y;};
    constexpr Arrival arrivals[]={
        {"metin2_map_a3/003003",307200,819200,400200,899500},
        {"metin2_map_b3/000000",102400,204800,111800,216100},
        {"metin2_map_c3/003000",819200,204800,906400,221400},
    };
    for(const auto& arrival:arrivals){
        Scene scene;
        Check(scene.Load(read,arrival.x,arrival.y,error),error);
        Check(scene.Center().cellPath==arrival.cell&&scene.Cells().size()==4,"City 2 arrival window at the map edge");
        float height=0;
        Check(scene.Height(arrival.x-arrival.baseX,arrival.y-arrival.baseY,height)&&std::isfinite(height),"Height at the original portal destination");
        Check(scene.Walkable(arrival.x-arrival.baseX,arrival.y-arrival.baseY),"Portal destination is walkable");
        Check(scene.Update(read,arrival.baseX+2*S+100,arrival.baseY+2*S+100,error),error);
        Check(scene.Cells().size()==9&&scene.Center().cellX==2&&scene.Center().cellY==2,"City 2 streams adjacent cells");
        std::cout<<"PASS original scene "<<scene.Center().mapName<<": portal arrival and adjacent cells\n";
    }

}
}
int main(int argc,char** argv){try{Contracts();if(argc==2)Originals(argv[1]);else Check(argc==1,"optional pack directory");std::cout<<"PASS scene: bounded original cells, map-local height/pick/path, cache reuse and atomic failures\n";return 0;}catch(const std::exception& e){std::cerr<<"FAIL scene: "<<e.what()<<'\n';return 1;}}
