#include <m2/world/MapTerrain.h>
#include <m2/assets/PackReader.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>

namespace {
using Bytes=std::vector<std::uint8_t>;
using Data=m2::world::TerrainData;
using Loader=m2::world::MapTerrain;
void Check(bool okay,const std::string& message){if(!okay)throw std::runtime_error(message);}
void Put16(Bytes& bytes,std::size_t where,std::uint16_t n){bytes.at(where)=n&255;bytes.at(where+1)=n>>8;}
void Put32(Bytes& bytes,std::size_t where,std::uint32_t n){for(unsigned i=0;i<4;++i)bytes.at(where+i)=static_cast<std::uint8_t>(n>>(i*8));}
Bytes Text(const std::string& value){return {value.begin(),value.end()};}
Bytes Image(){
    Bytes bytes(136);Put32(bytes,0,0x20534444);Put32(bytes,4,124);Put32(bytes,8,0x1007);Put32(bytes,12,4);Put32(bytes,16,4);
    Put32(bytes,76,32);Put32(bytes,80,4);Put32(bytes,84,0x31545844);Put32(bytes,108,0x1000);Put16(bytes,128,0xf800);Put16(bytes,130,0x001f);return bytes;
}
const std::string Atlas="root.pck/atlasinfo.txt",Settings="OutdoorA1.pck/metin2_map_a1/setting.txt",Cell="OutdoorA1.pck/metin2_map_a1/000000/";
struct Fixture {
    std::map<std::string,Bytes> files;
    Fixture(){
        files[Atlas]=Text("metin2_map_a1 409600 896000 1 1\n");
        files[Settings]=Text("ScriptType MapSetting\nCellScale 200\nHeightScale 0.5\nMapSize 1 1\nBasePosition 409600 896000\nTextureSet textureset\\metin2_A1.txt\n");
        auto& height=files[Cell+"height.raw"];height.resize(131*131*2);
        for(std::size_t n=0;n<131*131;++n)Put16(height,n*2,100);
        Put16(height,(131+1)*2,20);Put16(height,(131+2)*2,60);Put16(height,(2*131+1)*2,100);Put16(height,(2*131+2)*2,200);
        auto& attr=files[Cell+"attr.atr"];attr.assign(6+256*256,1);Put16(attr,0,2634);Put16(attr,2,256);Put16(attr,4,256);
        files[Cell+"tile.raw"].assign(258*258,7);files[Cell+"minimap.dds"]=Image();
    }
    bool Read(const std::string& pack,const std::string& entry,Bytes& bytes,std::string& error)const{
        const auto found=files.find(pack+"/"+entry);if(found==files.end()){bytes.clear();error="missing fixture";return false;}bytes=found->second;return true;
    }
    m2::world::ResourceReader Reader()const{return [this](const auto& pack,const auto& entry,auto& bytes,auto& error){return Read(pack,entry,bytes,error);};}
};
void Reject(const Fixture& fixture,std::int32_t x=409650,std::int32_t y=896150){
    Data output;output.mapName="old";output.vertices.resize(5);output.minimap.rgba.resize(5);std::string error;
    Check(!Loader::Load(fixture.Reader(),x,y,output,error),"Invalid terrain accepted");
    Check(!error.empty() && output.mapName.empty() && output.vertices.empty() && output.minimap.rgba.empty(),"Rejected terrain retained partial data");
}
void Contracts(){
    Fixture fixture;Data data;std::string error;
    {
        Fixture overlap;
        overlap.files[Atlas]=Text("map_n_threeway 256000 665600 6 6\nmetin2_map_deviltower1 204800 665600 3 3\n");
        auto read=[&](const std::string& pack,const std::string& entry,Bytes& bytes,std::string& message){
            if(entry=="metin2_map_deviltower1/setting.txt"){
                bytes=Text("ScriptType MapSetting\nCellScale 200\nHeightScale 0.5\nMapSize 3 3\nBasePosition 204800 665600\nTextureSet textureset\\tower.txt\n");
                return true;
            }
            return overlap.Read(pack,entry,bytes,message);
        };
        for(int y:{729400,705900,681100}){
            Check(Loader::SupportsPosition(read,263800,y,64),"valley retains default precedence");
            Check(!Loader::Resolve(read,263800,y,error),"no accidental tower load");
            Check(bool(Loader::Resolve(read,263800,y,error,nullptr,true)),"tower transfer resolves upper room");
        }
    }
    Check(Loader::Load(fixture.Reader(),409650,896150,data,error),error);
    Check(data.mapName=="metin2_map_a1" && data.packName=="OutdoorA1.pck" && data.cellPath=="metin2_map_a1/000000","Map/cell selection");
    Check(data.vertices.size()==129*129 && data.Indices().size()==128*128*6 && data.attributes.size()==256*256 && data.tiles.size()==258*258,"Terrain dimensions");
    Check(data.spawnX==50 && data.spawnY==150 && std::abs(data.spawnHeight-52.5f)<.001f,"PC left-triangle height interpolation");
    Check(data.vertices[0].z==10 && data.vertices[0].x==0 && data.vertices[129].y==-200,"Height border offset/axis convention");
    Check(data.Indices()[0]==0 && data.Indices()[1]==129 && data.Indices()[2]==130 && data.Indices()[5]==1,"PC triangle diagonal");
    Check(data.attributes[100]==1 && data.tiles[100]==7 && data.minimap.width==4 && data.minimap.rgba[0]==255,"Original attributes/tile/texture bytes");
    for(const auto& vertex:data.vertices)Check(std::isfinite(vertex.z) && std::abs(vertex.nx*vertex.nx+vertex.ny*vertex.ny+vertex.nz*vertex.nz-1)<.001f,"Finite unit normal");
    const auto firstGrid=data.grid;
    Check(Loader::Load(fixture.Reader(),409750,896050,data,error),error);
    Check(firstGrid && data.grid==firstGrid && data.customIndices.capacity()==0,
          "Regular terrain cells did not share immutable index storage");
    Check(std::abs(data.spawnHeight-42.5f)<.001f,"PC right-triangle height interpolation");
    {auto bad=fixture;bad.files[Cell+"height.raw"].pop_back();Reject(bad);}
    {auto bad=fixture;bad.files[Cell+"height.raw"].push_back(0);Reject(bad);}
    {auto bad=fixture;bad.files[Cell+"tile.raw"].pop_back();Reject(bad);}
    {auto bad=fixture;Put16(bad.files[Cell+"attr.atr"],0,0);Reject(bad);}
    {auto bad=fixture;Put16(bad.files[Cell+"attr.atr"],2,255);Reject(bad);}
    {auto bad=fixture;bad.files[Cell+"attr.atr"].pop_back();Reject(bad);}
    {auto bad=fixture;bad.files[Cell+"minimap.dds"].resize(12);Reject(bad);}
    {auto bad=fixture;bad.files[Atlas]=Text("../../evil 409600 896000 1 1\n");Reject(bad);}
    {auto valid=fixture;valid.files[Atlas]=Text("metin2_map_a1 409600 896000 1 1\nmetin2_map_a1 0 0 1 1\nseason1/map_alias 1000000 1000000 1 1\n");
        Check(Loader::Load(valid.Reader(),409650,896150,data,error),"Separate instance bases and safe relative names must be accepted: "+error);}
    {auto valid=fixture;valid.files[Atlas]=Text("metin2_map_a1 409600 896000 1 1\nmetin2_map_a1 409600 896000 1 1\n");
        Check(Loader::Load(valid.Reader(),409650,896150,data,error),"Identical atlas row must be accepted: "+error);}
    {auto bad=fixture;bad.files[Atlas]=Text("metin2_map_a1 409600 896000 1 1\nother 409600 896000 1 1\n");Reject(bad);}
    {auto bad=fixture;bad.files[Atlas]=Text("metin2_map_a1 2147483647 896000 64 1\n");Reject(bad);}
    {auto bad=fixture;bad.files[Atlas].assign(1024*1024+1,'a');Reject(bad);}
    {auto bad=fixture;bad.files[Settings].insert(bad.files[Settings].end(),{'H','e','i','g','h','t','S','c','a','l','e',' ','1','\n'});Reject(bad);}
    for(const auto& replacement:std::initializer_list<std::pair<std::string,std::string>>{
        {"HeightScale 0.5","HeightScale nan"},{"CellScale 200","CellScale 0"},
        {"MapSize 1 1","MapSize 0 1"},{"BasePosition 409600 896000","BasePosition 409601 896000"}}){
        auto bad=fixture;std::string text(bad.files[Settings].begin(),bad.files[Settings].end());
        const auto at=text.find(replacement.first);Check(at!=std::string::npos,"Setting fixture replacement");
        text.replace(at,replacement.first.size(),replacement.second);bad.files[Settings]=Text(text);Reject(bad);
    }
    Reject(fixture,-1,896150);Reject(fixture,435200,896150);
    {auto bad=fixture;bad.files[Atlas]=Text("map_n_snowm_01 409600 896000 1 1\n");Reject(bad);}
}
void Originals(const std::filesystem::path& directory){
    std::map<std::string,m2::assets::PackReader> packs;std::string error;
    for(const auto* name:{"root.pck","OutdoorA1.pck","OutdoorB1.pck","OutdoorC1.pck","OutdoorA3.pck","OutdoorB3.pck","OutdoorC3.pck"})Check(packs[name].OpenFile(directory/name,&error),error);
    auto reader=[&](const std::string& pack,const std::string& path,Bytes& bytes,std::string& cause){auto found=packs.find(pack);return found!=packs.end() && found->second.Read(path,bytes,&cause);};
    struct City{const char* name;std::int32_t x,y;};
    for(const auto& city:{City{"metin2_map_a1",409600,896000},City{"metin2_map_b1",0,102400},City{"metin2_map_c1",921600,204800}}){
        Check(Loader::SupportsPosition(reader,city.x+1234,city.y+5678),"original city accepted for transfer");
        Data data;Check(Loader::Load(reader,city.x+25600+1234,city.y+25600+5678,data,error),error);
        Check(data.mapName==city.name && data.cellX==1 && data.cellY==1 && data.spawnX==1234 && data.spawnY==5678,"Original atlas location");
        Check(data.vertices.size()==16641 && data.Indices().size()==98304 && data.minimap.width==256 && data.minimap.height==256,"Original terrain dimensions");
        Bytes bytes;Check(reader(data.packName,data.cellPath+"/height.raw",bytes,error),error);
        const float expected=(std::uint16_t(bytes[264])|(std::uint16_t(bytes[265])<<8))*data.heightScale;
        Check(data.vertices[0].z==expected && data.spawnHeight>=data.minHeight && data.spawnHeight<=data.maxHeight,"Original height endian/scale and spawn range");
        std::cout<<"Original terrain "<<data.mapName<<" cell001001 vertices="<<data.vertices.size()<<" texture="<<data.minimap.width<<"x"<<data.minimap.height<<"\n";
    }
    struct City2 {const char* name;const char* pack;int index;std::int32_t baseX,baseY,arrivalX,arrivalY;};
    constexpr City2 secondCities[]={
        {"metin2_map_a3","OutdoorA3.pck",3,307200,819200,400200,899500},
        {"metin2_map_b3","OutdoorB3.pck",23,102400,204800,111800,216100},
        {"metin2_map_c3","OutdoorC3.pck",43,819200,204800,906400,221400},
    };
    constexpr auto step=static_cast<std::int32_t>(Loader::CellSize);
    Check(!Loader::SupportsPosition(reader,270000,680000),"Unpackaged map still rejected");
    for(const auto& city:secondCities){
        Check(Loader::SupportsPosition(reader,city.arrivalX,city.arrivalY,city.index),"City 2 accepted for transfer");
        Check(!Loader::SupportsPosition(reader,city.arrivalX,city.arrivalY,city.index-2),"City 2 cannot masquerade as City 1");
        for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x){
            Data cell;
            Check(Loader::Load(reader,city.baseX+x*step+100,city.baseY+y*step+100,cell,error),error);
            Check(cell.mapName==city.name&&cell.packName==city.pack&&cell.cellX==x&&cell.cellY==y&&
                cell.mapCellsX==4&&cell.mapCellsY==4&&cell.minimap.width==256&&cell.minimap.height==256,
                "Original City 2 height, attributes, tiles and minimap for each cell");
        }
        std::cout<<"Original terrain "<<city.name<<": all 16 cells\n";
    }

}
}
int main(int argc,char** argv){try{Contracts();if(argc==2)Originals(argv[1]);else Check(argc==1,"Use optional pack directory");std::cout<<"PASS terrain: original cell layout, PC interpolation, atlas bounds, malformed binary/text rejection"<<std::endl;return 0;}catch(const std::exception& error){std::cerr<<"FAIL terrain: "<<error.what()<<std::endl;return 1;}}
