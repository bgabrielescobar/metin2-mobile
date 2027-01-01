#include <m2/world/MapTerrain.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

namespace m2::world {
namespace {
using Bytes=std::vector<std::uint8_t>;
struct Region {std::string name;std::int32_t x=0,y=0;unsigned width=0,height=0;};
struct Settings {unsigned width=0,height=0;std::int32_t x=0,y=0;float heightScale=0;};
constexpr std::size_t MaxText=1024*1024;
void Require(bool valid,const char* message){if(!valid)throw std::runtime_error(message);}
bool Name(const std::string& text){return !text.empty() && text.size()<=128 && text.front()!='/' && text.back()!='/' && text.find("//")==std::string::npos && std::all_of(text.begin(),text.end(),[](unsigned char c){return (c>='a'&&c<='z') || (c>='A'&&c<='Z') || (c>='0'&&c<='9') || c=='_' || c=='/';});}
std::string Text(const Bytes& bytes){Require(bytes.size()<=MaxText && !bytes.empty(),"Texto del mapa vacío o demasiado grande.");Require(std::find(bytes.begin(),bytes.end(),0)==bytes.end(),"Texto del mapa con NUL.");return {bytes.begin(),bytes.end()};}
std::string Line(std::string line){auto cut=line.find('#');if(cut!=std::string::npos)line.resize(cut);return line;}
std::vector<Region> Atlas(const Bytes& bytes){
    std::istringstream input(Text(bytes));std::string line;std::vector<Region> regions;
    while(std::getline(input,line)){
        line=Line(line);std::istringstream row(line);Region region;long long x,y,w,h;std::string extra;
        if(!(row>>region.name))continue;
        Require(bool(row>>x>>y>>w>>h) && !(row>>extra),"Entrada atlas incompatible.");
        Require(Name(region.name) && x>=0 && y>=0 && x<=INT32_MAX && y<=INT32_MAX && w>0 && h>0 && w<=64 && h<=64,"Región atlas inválida.");
        Require(x+w*MapTerrain::CellSize<=INT32_MAX && y+h*MapTerrain::CellSize<=INT32_MAX,"Región atlas desbordada.");
        region.x=static_cast<std::int32_t>(x);region.y=static_cast<std::int32_t>(y);region.width=static_cast<unsigned>(w);region.height=static_cast<unsigned>(h);
        // The original atlas intentionally repeats a map name at separate
        // instance bases. Keep those regions, as the PC does. An identical row
        // is harmless; conflicting overlaps are checked for the queried point.
        if(std::any_of(regions.begin(),regions.end(),[&](const Region& previous){return previous.name==region.name && previous.x==region.x && previous.y==region.y && previous.width==region.width && previous.height==region.height;}))continue;
        regions.push_back(std::move(region));Require(regions.size()<=4096,"Demasiados mapas en atlas.");
    }
    Require(!regions.empty(),"Atlas sin mapas.");return regions;
}
Settings Setting(const Bytes& bytes){
    std::istringstream input(Text(bytes));std::unordered_map<std::string,std::vector<std::string>> fields;std::string line;
    while(std::getline(input,line)){
        std::istringstream row(Line(line));std::string key,value;if(!(row>>key))continue;
        std::transform(key.begin(),key.end(),key.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
        if(key!="scripttype" && key!="cellscale" && key!="heightscale" && key!="mapsize" && key!="baseposition")continue;
        Require(fields.find(key)==fields.end(),"Campo de mapa duplicado.");auto& items=fields[key];while(row>>value)items.push_back(value);
    }
    auto field=[&](const char* name,std::size_t count)->const std::vector<std::string>&{const auto found=fields.find(name);Require(found!=fields.end() && found->second.size()==count,"Configuración del mapa incompleta.");return found->second;};
    auto integer=[](const std::string& value)->long long{std::size_t used=0;const auto n=std::stoll(value,&used);Require(used==value.size(),"Número del mapa inválido.");return n;};
    Require(field("scripttype",1)[0]=="MapSetting","Tipo de mapa incompatible.");
    Require(integer(field("cellscale",1)[0])==MapTerrain::CellScale,"Escala de celda incompatible.");
    const auto& size=field("mapsize",2);const auto width=integer(size[0]),height=integer(size[1]);
    const auto& base=field("baseposition",2);const auto x=integer(base[0]),y=integer(base[1]);
    Require(width>0 && height>0 && width<=64 && height<=64 && x>=0 && y>=0 && x<=INT32_MAX && y<=INT32_MAX &&
            x+width*MapTerrain::CellSize<=INT32_MAX && y+height*MapTerrain::CellSize<=INT32_MAX,"Dimensiones del mapa inválidas.");
    std::size_t used=0;const auto& scale=field("heightscale",1)[0];const float heightScale=std::stof(scale,&used);
    Require(used==scale.size() && std::isfinite(heightScale) && heightScale>0 && heightScale<=100,"Escala de altura inválida.");
    return {static_cast<unsigned>(width),static_cast<unsigned>(height),static_cast<std::int32_t>(x),static_cast<std::int32_t>(y),heightScale};
}
std::uint16_t U16(const Bytes& data,std::size_t offset){return std::uint16_t(data[offset])|(std::uint16_t(data[offset+1])<<8);}
struct SupportedMap {int index;const char* name;const char* pack;};
const SupportedMap& MapResources(const std::string& name){
    static constexpr SupportedMap maps[]={
        {1,"metin2_map_a1","OutdoorA1.pck"},{3,"metin2_map_a3","OutdoorA3.pck"},
        {21,"metin2_map_b1","OutdoorB1.pck"},{23,"metin2_map_b3","OutdoorB3.pck"},
        {41,"metin2_map_c1","OutdoorC1.pck"},{43,"metin2_map_c3","OutdoorC3.pck"},
#include "MapRegions.inc"
    };
    for(const auto& map:maps)if(name==map.name)return map;
    throw std::runtime_error("Este mapa todavía no está incluido en la base Android.");
}
std::vector<Region> ReadAtlas(const ResourceReader& reader){
    Bytes bytes;
    std::string error;
    Require(reader && reader("root.pck","atlasinfo.txt",bytes,error),"No se pudo leer el atlas del mundo.");
    return Atlas(bytes);
}
std::int64_t EndX(const Region& r){return r.x+std::int64_t(r.width)*MapTerrain::CellSize;}
std::int64_t EndY(const Region& r){return r.y+std::int64_t(r.height)*MapTerrain::CellSize;}
bool Contains(const Region& r,std::int32_t x,std::int32_t y){
    return x>=r.x&&y>=r.y&&x<EndX(r)&&y<EndY(r);
}
// The original atlas places the valley before the tower (PC uses find_if).
// This exact overlap is legal. Neighbor cells stay in the already resolved map.
bool ValleyTower(const Region& a,const Region& b){
    return a.name=="map_n_threeway"&&a.x==256000&&a.y==665600&&a.width==6&&a.height==6&&
           b.name=="metin2_map_deviltower1"&&b.x==204800&&b.y==665600&&b.width==3&&b.height==3;
}
const Region& FindRegion(const std::vector<Region>& regions,std::int32_t worldX,std::int32_t worldY,bool towerTransfer=false){
    const Region* found=nullptr;
    for(const auto& region:regions){
        if(!Contains(region,worldX,worldY))continue;
        if(found&&ValleyTower(*found,region)){if(towerTransfer)found=&region;continue;}
        Require(!found,"Coordenadas ambiguas en atlas.");
        found=&region;
    }
    Require(found,"La posición del personaje no pertenece al atlas.");
    return *found;
}
void CheckCancellation(const std::atomic_bool* cancelled){
    Require(!cancelled||!cancelled->load(std::memory_order_relaxed),"Carga de terreno cancelada.");
}
Bytes ReadResource(const ResourceReader& reader,const std::string& pack,const std::string& entry,
                   std::size_t maximum,const std::atomic_bool* cancelled){
    CheckCancellation(cancelled);
    Bytes bytes;std::string cause;
    Require(reader&&reader(pack,entry,bytes,cause),"No se pudo leer un recurso del mapa.");
    Require(bytes.size()<=maximum,"Recurso de mapa demasiado grande.");
    return bytes;
}
}

struct MapTerrain::Map {
    Region region;
    std::vector<Region> overlaps;
    const SupportedMap* resources=nullptr;
    Settings settings;
};

bool MapTerrain::SupportsPosition(const ResourceReader& reader,std::int32_t worldX,std::int32_t worldY,int expectedMapIndex){
    try{
        const auto atlas=ReadAtlas(reader);
        const auto& map=MapResources(FindRegion(atlas,worldX,worldY).name);
        return !expectedMapIndex||expectedMapIndex==map.index;
    }
    catch(const std::exception&){return false;}
}
std::shared_ptr<const MapTerrain::Map> MapTerrain::Resolve(const ResourceReader& reader,std::int32_t worldX,
    std::int32_t worldY,std::string& error,const std::atomic_bool* cancelled,bool towerTransfer){
    error.clear();
    try{
        CheckCancellation(cancelled);
        auto map=std::make_shared<Map>();
        const auto atlas=ReadAtlas(reader);
        const auto& region=FindRegion(atlas,worldX,worldY,towerTransfer);
        map->region=region;
        map->resources=&MapResources(region.name);
        map->settings=Setting(ReadResource(reader,map->resources->pack,region.name+"/setting.txt",MaxText,cancelled));
        const auto& settings=map->settings;
        Require(settings.x==region.x&&settings.y==region.y&&settings.width==region.width&&settings.height==region.height,
                "Atlas y configuración del mapa no coinciden.");
        // Preserve ambiguous-position checks for neighbor cells using only
        // regions that can overlap the selected map.
        for(const auto& other:atlas){
            if(ValleyTower(region,other)||ValleyTower(other,region))continue;
            if(&other!=&region&&other.x<EndX(region)&&region.x<EndX(other)&&
               other.y<EndY(region)&&region.y<EndY(other))map->overlaps.push_back(other);
        }
        CheckCancellation(cancelled);
        return map;
    }catch(const std::exception& exception){error=exception.what();return {};}
}
bool MapTerrain::Load(const ResourceReader& reader,std::int32_t worldX,std::int32_t worldY,TerrainData& output,std::string& error,
                     const std::atomic_bool* cancelled){
    const auto map=Resolve(reader,worldX,worldY,error,cancelled);
    if(!map){output={};return false;}
    return LoadCell(reader,*map,worldX,worldY,output,error,cancelled);
}
bool MapTerrain::LoadCell(const ResourceReader& reader,const Map& map,std::int32_t worldX,std::int32_t worldY,
                          TerrainData& output,std::string& error,const std::atomic_bool* cancelled){
    output={};error.clear();
    try{
        Require(bool(reader),"No hay lector de recursos del mapa.");
        CheckCancellation(cancelled);
        const auto& region=map.region;
        Require(Contains(region,worldX,worldY),"La celda pertenece a otro mapa.");
        Require(std::none_of(map.overlaps.begin(),map.overlaps.end(),[&](const Region& other){
            return Contains(other,worldX,worldY);
        }),"Coordenadas ambiguas en atlas.");
        TerrainData data;data.mapName=region.name;data.packName=map.resources->pack;
        const auto& settings=map.settings;
        const auto read=[&](const std::string& filename,std::size_t maximum){
            return ReadResource(reader,data.packName,data.cellPath+"/"+filename,maximum,cancelled);
        };
        data.baseX=settings.x;data.baseY=settings.y;data.mapCellsX=settings.width;data.mapCellsY=settings.height;data.heightScale=settings.heightScale;
        const auto localX=worldX-settings.x,localY=worldY-settings.y;data.cellX=localX/CellSize;data.cellY=localY/CellSize;
        data.spawnX=static_cast<float>(localX%CellSize);data.spawnY=static_cast<float>(localY%CellSize);
        char cell[16];std::snprintf(cell,sizeof(cell),"%06u",data.cellX*1000+data.cellY);data.cellPath=data.mapName+"/"+cell;
        auto height=read("height.raw",RawHeights*RawHeights*2);
        Require(height.size()==RawHeights*RawHeights*2,"Tamaño de height.raw incompatible.");
        auto attributes=read("attr.atr",6+Attributes*Attributes);
        Require(attributes.size()==6+Attributes*Attributes && U16(attributes,0)==2634 && U16(attributes,2)==Attributes && U16(attributes,4)==Attributes,"Cabecera attr.atr incompatible.");
        data.attributes.assign(attributes.begin()+6,attributes.end());
        data.tiles=read("tile.raw",RawTiles*RawTiles);
        Require(data.tiles.size()==RawTiles*RawTiles,"Tamaño de tile.raw incompatible.");
        auto image=read("minimap.dds",4*1024*1024);
        Require(m2::assets::DecodeTexture(image.data(),image.size(),data.minimap,error,4*1024*1024,cancelled),"No se pudo decodificar el minimapa original.");
        Require(data.minimap.width>0 && data.minimap.height>0 && data.minimap.width<=1024 && data.minimap.height<=1024,"Dimensiones de minimapa incompatibles.");
        const auto sample=[&](unsigned x,unsigned y){return U16(height,((y+1)*RawHeights+x+1)*2)*settings.heightScale;};
        data.minHeight=std::numeric_limits<float>::max();data.maxHeight=std::numeric_limits<float>::lowest();data.vertices.reserve((Quads+1)*(Quads+1));
        for(unsigned y=0;y<=Quads;++y)for(unsigned x=0;x<=Quads;++x){
            if(x==0)CheckCancellation(cancelled);
            const float z=sample(x,y);
            const float dx=(U16(height,((y+1)*RawHeights+x+2)*2)-float(U16(height,((y+1)*RawHeights+x)*2)))*settings.heightScale/(2*CellScale);
            const float dy=(U16(height,((y+2)*RawHeights+x+1)*2)-float(U16(height,(y*RawHeights+x+1)*2)))*settings.heightScale/(2*CellScale);
            const float inverse=1/std::sqrt(dx*dx+dy*dy+1);
            data.vertices.push_back({float(x*CellScale),-float(y*CellScale),z,float(x)/Quads,float(y)/Quads,-dx*inverse,dy*inverse,inverse});
            data.minHeight=std::min(data.minHeight,z);data.maxHeight=std::max(data.maxHeight,z);
        }
        CheckCancellation(cancelled);
        static const auto topology=[] {
            std::vector<std::uint16_t> indices;
            indices.reserve(Quads*Quads*6);
            for(unsigned y=0;y<Quads;++y)for(unsigned x=0;x<Quads;++x){
                const auto top=static_cast<std::uint16_t>(y*(Quads+1)+x),bottom=static_cast<std::uint16_t>(top+Quads+1);
                for(auto index:{top,bottom,std::uint16_t(bottom+1),top,std::uint16_t(bottom+1),std::uint16_t(top+1)})
                    indices.push_back(index);
            }
            return std::make_shared<const std::vector<std::uint16_t>>(std::move(indices));
        }();
        data.grid=topology;
        CheckCancellation(cancelled);
        // Same top-left -> bottom-right diagonal interpolation as PC GetHeight.
        const auto sx=static_cast<unsigned>(data.spawnX/CellScale),sy=static_cast<unsigned>(data.spawnY/CellScale);
        const float fx=std::fmod(data.spawnX,float(CellScale))/CellScale,fy=std::fmod(data.spawnY,float(CellScale))/CellScale;
        const float h00=sample(sx,sy),h11=sample(sx+1,sy+1);
        if(fx<=fy){const float h01=sample(sx,sy+1);data.spawnHeight=h00+(h11-h01)*fx+(h01-h00)*fy;}
        else{const float h10=sample(sx+1,sy);data.spawnHeight=h00+(h10-h00)*fx+(h11-h10)*fy;}
        CheckCancellation(cancelled);
        output=std::move(data);error.clear();return true;
    }catch(const std::exception& exception){output={};error=exception.what();return false;}
}
}
