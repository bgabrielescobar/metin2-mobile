#include <m2/world/TreeGeometry.h>
#include <m2/world/WorldCollision.h>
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
void Check(bool v,const char* e){if(!v)throw std::runtime_error(e);}
struct Fixture {
    std::vector<unsigned char> b;unsigned vertex=0,index=0,table=0,lods=0;bool wind=false;
    void U(unsigned u){for(unsigned j=0;j<4;++j)b.push_back((u>>(j*8))&255);}
    void F(float f){unsigned u;std::memcpy(&u,&f,4);U(u);}
    void Text(const std::string& s){U(unsigned(s.size()));b.insert(b.end(),s.begin(),s.end());}
    void Put(unsigned at,unsigned u){for(unsigned j=0;j<4;++j)b.at(at+j)=(u>>(j*8))&255;}
    Fixture(bool multi=false,bool withWind=false):wind(withWind){
        b=wind?std::vector<unsigned char>{'M','2','T','R','E','E','0','3'}:multi?std::vector<unsigned char>{'M','2','T','R','E','E','0','2'}:std::vector<unsigned char>{'M','2','T','R','E','E','0','1'};U(multi||wind?6:3);U(multi||wind?6:3);U(multi||wind?2:1);if(multi||wind)U(2);U(16);U(181);F(.5f);F(2);
        for(float v:{0.f,0.f,0.f,1.f,1.f,1.f})F(v);Text("ymir work/tree/bark.dds");Text("");Text("");
        if(multi||wind){lods=unsigned(b.size());U(0);U(1);F(100);F(2);U(1);U(1);F(1000);F(3);U(0);U(3);U(0);U(0);U(84);U(3);U(3);U(0);U(0);U(84);}else{U(0);U(3);U(0);U(0);U(84);}vertex=unsigned(b.size());
        for(unsigned i=0;i<(multi||wind?6:3);++i){for(unsigned j=0;j<7;++j)F(0);U(0xffffffff);U(0xffffffff);if(wind){U(i%4);F(i%2?.75f:0);}}
        index=unsigned(b.size());U(0);U(1);U(2);if(multi||wind){U(3);U(4);U(5);}table=unsigned(b.size());
        for(unsigned p=0;p<181;++p)for(unsigned corner=0;corner<4;++corner){F(1+p*.5f);F(2);F(3);F(0);}
    }
};
int main(int argc,char** argv){try{
    Fixture f;TreeGeometry d;std::string error;Check(DecodeTree(f.b.data(),f.b.size(),d,error),error.c_str());std::vector<std::array<float,4>> offsets;
    Check(TreeLeafOffsets(d,{0,1,0},offsets)&&offsets.size()==4&&offsets[0]==std::array<float,4>{2,4,6,0},"Canonical SDK offsets/scalar changed");
    Check(TreeLeafOffsets(d,{1,0,0},offsets)&&std::abs(offsets[0][0]-4)<.0001f&&std::abs(offsets[0][1]+2)<.0001f,"Leaf yaw covariance failed");
    const double a=.25*3.141592653589793/180;
    Check(TreeLeafOffsets(d,{0,float(std::cos(a)),float(-std::sin(a))},offsets)&&std::abs(offsets[0][0]-2.5f)<.0001f,"Subsample pitch interpolation failed");
    Check(TreeLeafOffsets(d,{0,0,-1},offsets)&&std::abs(offsets[0][0]-182)<.0001f,"Vertical camera endpoint failed");
    Check(!TreeLeafOffsets(d,{0,0,0},offsets)&&offsets.empty(),"Zero camera accepted");
    Check(!TreeLeafOffsets(d,{0,1,1},offsets),"Unsupported inverted camera accepted");
    Check(!TreeLeafOffsets(d,{std::numeric_limits<float>::infinity(),1,0},offsets),"Nonfinite camera accepted");
    for(unsigned n=0;n<80;++n)Check(!DecodeTree(f.b.data(),n,d,error)&&d.vertices.empty(),"Truncated tree header accepted");
    for(unsigned n:{f.vertex-1,f.vertex+1,f.index-1,f.table-1,unsigned(f.b.size()-1)})Check(!DecodeTree(f.b.data(),n,d,error),"Truncated tree payload accepted");
    for(unsigned at:{8u,12u,16u,20u,24u,f.vertex+32,f.index}){auto bad=f;bad.Put(at,0x7fffffffu);Check(!DecodeTree(bad.b.data(),bad.b.size(),d,error)&&d.vertices.empty(),"Unbounded tree field accepted");}
    {auto bad=f;bad.Put(f.vertex,0x7f800000u);Check(!DecodeTree(bad.b.data(),bad.b.size(),d,error),"Nonfinite tree vertex accepted");}
    {auto bad=f;bad.Put(f.table+12,1);Check(!DecodeTree(bad.b.data(),bad.b.size(),d,error),"Nonzero leaf table W accepted");}
    f.b.push_back(0);Check(!DecodeTree(f.b.data(),f.b.size(),d,error),"Trailing tree bytes accepted");
    Fixture multi(true);Check(DecodeTree(multi.b.data(),multi.b.size(),d,error)&&d.levels.size()==2,error.c_str());unsigned level=99;
    Check(TreeLodLevel(d,{0,0,0},{0,0,0},level)&&level==0,"LOD0 near selection failed");
    Check(TreeLodLevel(d,{99.99f,0,0},{0,0,0},level)&&level==0,"LOD0 distance limit failed");
    Check(TreeLodLevel(d,{100,0,0},{0,0,0},level)&&level==1,"LOD1 boundary selection failed");
    Check(TreeLodLevel(d,{5000,0,0},{0,0,0},level)&&level==1,"Final LOD fallback failed");
    Check(TreeLeafOffsets(d,{0,1,0},offsets,1)&&offsets[0]==std::array<float,4>{3,6,9,0},"Per-level leaf scalar failed");
    Check(!TreeLeafOffsets(d,{0,1,0},offsets,2)&&offsets.empty(),"Missing LOD accepted");
    Check(!TreeLodLevel(d,{std::numeric_limits<float>::infinity(),0,0},{0,0,0},level),"Nonfinite LOD eye accepted");
    Check(!TreeLodLevel(d,{0,0,0},{std::numeric_limits<float>::quiet_NaN(),0,0},level),"Nonfinite LOD translation accepted");
    for(unsigned n=0;n<96;++n)Check(!DecodeTree(multi.b.data(),n,d,error)&&d.levels.empty(),"Truncated M2TREE02 header accepted");
    for(unsigned n:{multi.lods-1,multi.vertex-1,multi.index-1,multi.table-1,unsigned(multi.b.size()-1)})Check(!DecodeTree(multi.b.data(),n,d,error),"Truncated M2TREE02 payload accepted");
    {auto bad=multi;bad.Put(20,0);Check(!DecodeTree(bad.b.data(),bad.b.size(),d,error),"Empty LOD list accepted");}
    {auto bad=multi;bad.Put(multi.lods+4,0);Check(!DecodeTree(bad.b.data(),bad.b.size(),d,error),"Empty LOD parts accepted");}
    {auto bad=multi;bad.Put(multi.lods+8,0);Check(!DecodeTree(bad.b.data(),bad.b.size(),d,error),"Zero LOD distance accepted");}
    {auto bad=multi;bad.Put(multi.lods+24,0x42c80000u);Check(!DecodeTree(bad.b.data(),bad.b.size(),d,error),"Nonmonotonic LOD distances accepted");}
    {auto bad=multi;bad.Put(multi.lods+28,0x7f800000u);Check(!DecodeTree(bad.b.data(),bad.b.size(),d,error),"Nonfinite LOD scalar accepted");}
    multi.b.push_back(0);Check(!DecodeTree(multi.b.data(),multi.b.size(),d,error),"Trailing M2TREE02 bytes accepted");
    Fixture windy(false,true);Check(DecodeTree(windy.b.data(),windy.b.size(),d,error)&&d.vertices.size()==6&&d.vertices[0].windWeight==0&&d.vertices[1].windWeight==.75f&&d.vertices[1].windMatrix==1,error.c_str());
    Check(d.vertices[2].leaf==-1&&d.levels.size()==2,"M2TREE03 changed leaf or LOD decoding");
    {auto bad=windy;bad.Put(windy.vertex+36,4);Check(!DecodeTree(bad.b.data(),bad.b.size(),d,error)&&d.vertices.empty(),"Wind matrix outside 0..3 accepted");}
    {auto bad=windy;bad.Put(windy.vertex+40,0x3fc00000u);Check(!DecodeTree(bad.b.data(),bad.b.size(),d,error),"Wind weight above one accepted");}
    {auto bad=windy;bad.Put(windy.vertex+40,0xbf800000u);Check(!DecodeTree(bad.b.data(),bad.b.size(),d,error),"Negative wind weight accepted");}
    {auto bad=windy;bad.Put(windy.vertex+40,0x7f800000u);Check(!DecodeTree(bad.b.data(),bad.b.size(),d,error),"Nonfinite wind weight accepted");}
    windy.b.push_back(0);Check(!DecodeTree(windy.b.data(),windy.b.size(),d,error),"Trailing M2TREE03 bytes accepted");
    unsigned fixtures=0,scenes=0,lodEquivalences=0;
    if(argc==2||argc==3){
        const std::filesystem::path root=argv[1];const auto read=[](const auto& p){std::ifstream file(p,std::ios::binary);return std::vector<unsigned char>((std::istreambuf_iterator<char>(file)),{});};
        std::map<std::uint32_t,AttributeData> attributes;
        for(const auto& entry:std::filesystem::directory_iterator(root/"models")){
            if(entry.path().extension()!=".m2tree")continue;const auto b=read(entry.path());Check(DecodeTree(b.data(),b.size(),d,error),error.c_str());
            Check(d.parts.size()>=2&&d.tableFloats>0&&d.levels.size()==6,"Original LOD crown or trunk is missing");
            std::uint32_t previousIndices=600001;float previousDistance=0;
            for(unsigned lod=0;lod<d.levels.size();++lod){
                const auto& range=d.levels[lod];std::uint32_t count=0;for(unsigned p=range.firstPart;p<range.firstPart+range.partCount;++p)count+=d.parts[p].count;Check(count<=previousIndices,"LOD indices increase");previousIndices=count;
                const float distance=lod==0?0:(previousDistance+std::min(range.maxDistance,previousDistance+1000))*.5f;Check(TreeLodLevel(d,{0,-distance,0},{0,0,0},level)&&level==lod,"Real SDK LOD distance selection failed");previousDistance=range.maxDistance;
                for(const auto& direction:{std::array<float,3>{0,1,0},std::array<float,3>{.2f,-.7f,-.3f},std::array<float,3>{-.8f,.1f,-.9f}}){
                    Check(TreeLeafOffsets(d,direction,offsets,lod),"Original billboard sampling failed");
                    for(unsigned p=range.firstPart;p<range.firstPart+range.partCount;++p)for(unsigned i=d.parts[p].first;i<d.parts[p].first+d.parts[p].count;++i){const auto& v=d.vertices[d.indices[i]];if(v.leaf>=0)for(unsigned j=0;j<3;++j){const auto x=v.position[j]+offsets[v.leaf][j];Check(x>=d.minimum[j]-.01f&&x<=d.maximum[j]+.01f,"Camera-dependent crown escaped culling bounds");}}
                }
            }
            if(argc==3&&std::filesystem::is_regular_file(std::filesystem::path(argv[2])/"models"/entry.path().filename())){
                const auto oldBytes=read(std::filesystem::path(argv[2])/"models"/entry.path().filename());TreeGeometry old;Check(DecodeTree(oldBytes.data(),oldBytes.size(),old,error),error.c_str());const bool oldMulti=old.levels.size()>1;
                Check(d.levels[0].firstPart==0&&(oldMulti||d.levels[0].partCount==old.parts.size())&&d.levels[0].leafScalar==old.leafScalar&&d.leafScalar==old.leafScalar&&d.tableFloats==old.tableFloats&&d.pitchSamples==old.pitchSamples&&d.pitchStep==old.pitchStep&&d.leafTables==old.leafTables&&d.textures==old.textures,"Static tree metadata differs from previous format");for(unsigned i=0;i<3;++i)Check(d.minimum[i]<=old.minimum[i]&&d.maximum[i]>=old.maximum[i],"Wind bounds do not contain static bounds");
                if(oldMulti){Check(d.levels.size()==old.levels.size(),"SDK LOD count changed");for(unsigned i=0;i<old.levels.size();++i)Check(std::memcmp(&d.levels[i],&old.levels[i],sizeof(TreeLod))==0,"SDK LOD threshold or scalar changed");}
                Check(d.vertices.size()>=old.vertices.size()&&d.indices.size()>=old.indices.size()&&(!oldMulti||(d.vertices.size()==old.vertices.size()&&d.indices.size()==old.indices.size())),"Static tree storage was truncated");for(unsigned i=0;i<old.indices.size();++i)Check(d.indices[i]==old.indices[i],"Static tree index differs");for(unsigned i=0;i<old.parts.size();++i)Check(std::memcmp(&d.parts[i],&old.parts[i],sizeof(TreePart))==0,"Static tree material differs");
                for(unsigned i=0;i<old.vertices.size();++i){const auto& a=d.vertices[i];const auto& b=old.vertices[i];Check(a.position==b.position&&a.uv==b.uv&&a.shadowUv==b.shadowUv&&a.color==b.color&&a.leaf==b.leaf,"Static tree vertex differs");if(oldMulti)Check(a.windWeight>=0&&a.windWeight<=1&&a.windMatrix<4,"Original wind weight missing");}
                const auto oldAttribute=read(std::filesystem::path(argv[2])/"models"/entry.path().filename().replace_extension(".mdatr"));const auto newAttribute=read(std::filesystem::path(root)/"models"/entry.path().filename().replace_extension(".mdatr"));Check(oldAttribute==newAttribute,"Tree collision bytes changed");++lodEquivalences;
            }
            const auto id=std::stoul(entry.path().stem().string());auto path=entry.path();path.replace_extension(".mdatr");const auto attr=read(path);AttributeData data;Check(DecodeAttribute(attr.data(),attr.size(),data,error),error.c_str());attributes.emplace(id,std::move(data));++fixtures;
        }
        Check(fixtures==32,"Original tree types incomplete");
        for(const auto* map:{"metin2_map_a1","metin2_map_b1","metin2_map_c1","metin2_map_a3","metin2_map_b3","metin2_map_c3"}){const auto b=read(root/(std::string(map)+".m2objects"));std::vector<WorldObject> objects;WorldCollision collision;
            Check(DecodeWorldObjects(b.data(),b.size(),objects,error),error.c_str());for(const auto& o:objects)Check(o.rotation==std::array<float,3>{},"Tree rotation differs from original Area::SetTree");
            Check(collision.Build(objects,attributes,error)&&collision.Shapes()>0,"Original tree collisions missing");std::cout<<map<<" trees="<<objects.size()<<" shapes="<<collision.Shapes()<<" index="<<collision.IndexEntries()<<"\n";++scenes;
        }
    }
    Check(argc!=3||lodEquivalences==16,"LOD0 equivalence fixtures incomplete");std::cout<<"PASS original tree LOD geometry, safe parser, camera leaves and bounds fixtures="<<fixtures<<" scenes="<<scenes<<" lod0_equivalences="<<lodEquivalences<<"\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
