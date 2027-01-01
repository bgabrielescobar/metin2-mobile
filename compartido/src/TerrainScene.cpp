#include <m2/world/TerrainScene.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace m2::world {
namespace {
constexpr unsigned Side=MapTerrain::Attributes,Extent=MapTerrain::CellSize;
constexpr float Step=float(Extent)/Side;
constexpr std::size_t MaxPath=2048;
void Need(bool okay,const char* message){if(!okay)throw std::runtime_error(message);}
std::size_t Bytes(const TerrainData& data){
    return sizeof(data)+data.mapName.capacity()+data.packName.capacity()+data.cellPath.capacity()+
        data.vertices.capacity()*sizeof(TerrainVertex)+data.Indices().capacity()*sizeof(std::uint16_t)+
        data.attributes.capacity()+data.tiles.capacity()+data.minimap.rgba.capacity();
}
std::size_t Bytes(const TerrainScene::CellMap& cells){std::size_t bytes=0;for(const auto& item:cells)bytes+=Bytes(item.second);return bytes;}
bool SameMap(const TerrainData& a,const TerrainData& b){
    return a.mapName==b.mapName&&a.packName==b.packName&&a.baseX==b.baseX&&a.baseY==b.baseY&&
        a.mapCellsX==b.mapCellsX&&a.mapCellsY==b.mapCellsY&&a.heightScale==b.heightScale;
}
bool Position(const TerrainData& map,std::int32_t worldX,std::int32_t worldY,unsigned& cellX,unsigned& cellY){
    const std::int64_t x=std::int64_t(worldX)-map.baseX,y=std::int64_t(worldY)-map.baseY;
    if(x<0||y<0||x>=std::int64_t(map.mapCellsX)*Extent||y>=std::int64_t(map.mapCellsY)*Extent)return false;
    cellX=static_cast<unsigned>(x/Extent);cellY=static_cast<unsigned>(y/Extent);return true;
}
TerrainData Metadata(const TerrainData& data){
    TerrainData out;out.mapName=data.mapName;out.packName=data.packName;out.baseX=data.baseX;out.baseY=data.baseY;
    out.mapCellsX=data.mapCellsX;out.mapCellsY=data.mapCellsY;out.heightScale=data.heightScale;return out;
}
void Validate(const TerrainData& data,const TerrainData& info,TerrainScene::CellKey key){
    Need(SameMap(data,info)&&data.cellX==key.first&&data.cellY==key.second,"Celda incompatible con el mapa cargado");
    Need(data.vertices.size()==129*129&&data.Indices().size()==128*128*6&&data.attributes.size()==Side*Side&&
        data.tiles.size()==MapTerrain::RawTiles*MapTerrain::RawTiles,"Geometría de celda incompleta");
    Need(data.minimap.width>0&&data.minimap.height>0&&data.minimap.width<=1024&&data.minimap.height<=1024&&
        data.minimap.rgba.size()==std::size_t(data.minimap.width)*data.minimap.height*4,"Textura de celda incompleta");
    Need(std::all_of(data.vertices.begin(),data.vertices.end(),[](const TerrainVertex& v){
        return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z)&&std::isfinite(v.nx)&&std::isfinite(v.ny)&&std::isfinite(v.nz);
    }),"Geometría de celda no finita");
    Need(std::all_of(data.Indices().begin(),data.Indices().end(),[&](std::uint16_t i){return i<data.vertices.size();}),"Índice de celda inválido");
}
bool ReadCell(const ResourceReader& reader,const MapTerrain::Map& source,const TerrainData& map,TerrainScene::CellKey key,
              TerrainData& data,std::string& error,const std::atomic_bool* cancelled){
    const auto x=std::int64_t(map.baseX)+std::int64_t(key.first)*Extent+Extent/2;
    const auto y=std::int64_t(map.baseY)+std::int64_t(key.second)*Extent+Extent/2;
    Need(x<=INT32_MAX&&y<=INT32_MAX,"Centro de celda desbordado");
    return MapTerrain::LoadCell(reader,source,static_cast<std::int32_t>(x),static_cast<std::int32_t>(y),data,error,cancelled);
}
TerrainData UpdateSeed(const TerrainData& current,unsigned x,unsigned y,std::int32_t worldX,std::int32_t worldY){
    auto seed=Metadata(current);
    seed.cellX=x;seed.cellY=y;
    seed.spawnX=float(std::int64_t(worldX)-current.baseX-std::int64_t(x)*Extent);
    seed.spawnY=float(std::int64_t(worldY)-current.baseY-std::int64_t(y)*Extent);
    return seed;
}
}
const TerrainData& TerrainScene::Center()const{
    const auto found=cells_.find(center_);if(found!=cells_.end())return found->second;
    static const TerrainData empty;return empty;
}
void TerrainScene::Clear(){cells_.clear();map_.reset();center_={};++revision_;}
void TerrainScene::Swap(TerrainScene& prepared) noexcept{
    if(this==&prepared)return;
    cells_.swap(prepared.cells_);
    map_.swap(prepared.map_);
    std::swap(center_,prepared.center_);
    ++revision_;
    ++prepared.revision_;
}
bool TerrainScene::Load(const ResourceReader& reader,std::int32_t worldX,std::int32_t worldY,std::string& error,
                        const std::atomic_bool* cancelled,bool towerTransfer){
    auto map=MapTerrain::Resolve(reader,worldX,worldY,error,cancelled,towerTransfer);
    TerrainData seed;
    if(!map||!MapTerrain::LoadCell(reader,*map,worldX,worldY,seed,error,cancelled)||
       !Build(reader,*map,std::move(seed),false,error,cancelled))return false;
    map_=std::move(map);
    return true;
}
bool TerrainScene::Update(const ResourceReader& reader,std::int32_t worldX,std::int32_t worldY,std::string& error,
                         const WindowCheck& check){
    error.clear();if(!Ready()||!map_){error="No hay un mapa cargado";return false;}
    const auto& current=Center();unsigned x=0,y=0;
    if(!Position(current,worldX,worldY,x,y)){error="La posición requiere cargar otro mapa";return false;}
    if(CellKey{x,y}==center_)return true;
    return Build(reader,*map_,UpdateSeed(current,x,y,worldX,worldY),true,error,nullptr,nullptr,check);
}
bool TerrainScene::ContainsCenter(std::int32_t worldX,std::int32_t worldY)const{
    unsigned x=0,y=0;
    return Ready()&&Position(Center(),worldX,worldY,x,y)&&center_==CellKey{x,y};
}
bool TerrainScene::MatchesNeighbor(const NeighborPlan& plan,std::int32_t worldX,std::int32_t worldY)const{
    unsigned x=0,y=0;
    return Ready()&&map_&&plan.source==map_&&plan.revision==revision_&&SameMap(plan.map,Center())&&
        Position(Center(),worldX,worldY,x,y)&&plan.target==CellKey{x,y}&&plan.target!=center_;
}
bool TerrainScene::PlanNeighbor(std::int32_t worldX,std::int32_t worldY,NeighborPlan& plan)const{
    unsigned x=0,y=0;
    return Ready()&&Position(Center(),worldX,worldY,x,y)&&PlanNeighbor({x,y},plan);
}
bool TerrainScene::PlanNeighbor(CellKey target,NeighborPlan& plan)const{
    if(!map_||target==center_||!cells_.count(target))return false;
    const auto [x,y]=target;
    const auto residentBytes=Bytes(cells_);
    if(residentBytes>=MaxCpuBytes)return false;
    plan={map_,Metadata(Center()),target,{},MaxCpuBytes-residentBytes,revision_};
    for(unsigned ny=y?y-1:0;ny<=std::min(y+1,plan.map.mapCellsY-1);++ny){
        for(unsigned nx=x?x-1:0;nx<=std::min(x+1,plan.map.mapCellsX-1);++nx){
            if(!cells_.count({nx,ny}))plan.missing.emplace_back(nx,ny);
        }
    }
    return !plan.missing.empty();
}
namespace {
template<class Cells,class Data>
bool AccountPrepared(TerrainScene::NeighborPlan& plan,const Cells& prepared,Data data){
    auto remaining=plan.availableBytes;
    for(const auto& key:plan.missing){
        const auto cell=prepared.find(key);
        if(cell==prepared.end())continue;
        const auto bytes=Bytes(data(cell->second));
        if(bytes>remaining)return false;
        remaining-=bytes;
    }
    plan.availableBytes=remaining;
    plan.missing.erase(std::remove_if(plan.missing.begin(),plan.missing.end(),[&](const auto& key){
        return prepared.count(key)!=0;
    }),plan.missing.end());
    return true;
}
}
bool TerrainScene::SkipPreparedNeighbors(NeighborPlan& plan,const CellMap& prepared){
    return AccountPrepared(plan,prepared,[](const TerrainData& data)->const TerrainData&{return data;});
}
bool TerrainScene::SkipPreparedNeighbors(NeighborPlan& plan,const PreparedCells& prepared){
    return AccountPrepared(plan,prepared,[](const PreparedCell& cell)->const TerrainData&{return cell.Data();});
}
bool TerrainScene::ReadNeighbors(const ResourceReader& reader,const NeighborPlan& plan,CellMap& output,
                                 std::string& error,const std::atomic_bool* cancelled){
    CellMap pending;
    const NeighborSink store=[&](CellKey key,TerrainData&& data){
        pending.emplace(key,std::move(data));
        return true;
    };
    if(!ReadNeighbors(reader,plan,store,error,cancelled))return false;
    output=std::move(pending);
    return true;
}
bool TerrainScene::ReadNeighbors(const ResourceReader& reader,const NeighborPlan& plan,const NeighborSink& receive,
                                 std::string& error,const std::atomic_bool* cancelled){
    const PreparedNeighborSink unseal=[&](CellKey key,PreparedCell&& cell){
        return receive&&receive(key,std::move(cell.data_));
    };
    return ReadPreparedNeighbors(reader,plan,unseal,error,cancelled);
}
bool TerrainScene::ReadPreparedNeighbors(const ResourceReader& reader,const NeighborPlan& plan,const PreparedNeighborSink& receive,
                                         std::string& error,const std::atomic_bool* cancelled){
    error.clear();
    try{
        Need(bool(plan.source)&&bool(receive),"Falta el mapa validado o el receptor de celdas vecinas");
        std::size_t remaining=plan.availableBytes;
        for(const auto& key:plan.missing){
            Need(!cancelled||!cancelled->load(std::memory_order_relaxed),"Precarga de terreno cancelada");
            TerrainData data;
            if(!ReadCell(reader,*plan.source,plan.map,key,data,error,cancelled))return false;
            Validate(data,plan.map,key);
            const auto bytes=Bytes(data);
            Need(bytes<=remaining,"La precarga del terreno excede el presupuesto CPU de 64 MiB");
            remaining-=bytes;
            if(!receive(key,PreparedCell(std::move(data),plan)))return false;
        }
        return true;
    }catch(const std::exception& cause){error=cause.what();return false;}
}
bool TerrainScene::UpdatePrepared(const NeighborPlan& plan,CellMap&& cells,std::int32_t worldX,std::int32_t worldY,
                                  std::string& error,const WindowCheck& check,const ResourceReader& fallback){
    if(!MatchesNeighbor(plan,worldX,worldY)){
        error="La precarga no corresponde a la ventana actual del terreno";
        return false;
    }
    return Build(fallback,*map_,UpdateSeed(Center(),plan.target.first,plan.target.second,worldX,worldY),
                 true,error,nullptr,&cells,check);
}
bool TerrainScene::UpdatePrepared(const NeighborPlan& plan,PreparedCells&& cells,std::int32_t worldX,std::int32_t worldY,
                                  std::string& error,const WindowCheck& check,const ResourceReader& fallback){
    if(!MatchesNeighbor(plan,worldX,worldY)){
        error="La precarga no corresponde a la ventana actual del terreno";
        return false;
    }
    return Build(fallback,*map_,UpdateSeed(Center(),plan.target.first,plan.target.second,worldX,worldY),
                 true,error,nullptr,nullptr,check,&cells);
}
bool TerrainScene::Build(const ResourceReader& reader,const MapTerrain::Map& source,TerrainData seed,bool reuse,std::string& error,
                         const std::atomic_bool* cancelled,CellMap* prepared,const WindowCheck& check,PreparedCells* validated){
    error.clear();
    try{
        Need(bool(reader)||prepared||validated,"No hay lector de recursos del mapa");
        Need(seed.mapCellsX>0&&seed.mapCellsY>0&&seed.mapCellsX<=64&&seed.mapCellsY<=64&&
             seed.cellX<seed.mapCellsX&&seed.cellY<seed.mapCellsY,"Centro de mapa inválido");
        const auto info=Metadata(seed);const CellKey nextCenter{seed.cellX,seed.cellY};
        const float spawnX=seed.spawnX,spawnY=seed.spawnY;
        const unsigned minX=seed.cellX?seed.cellX-1:0,minY=seed.cellY?seed.cellY-1:0;
        const unsigned maxX=std::min(seed.mapCellsX-1,seed.cellX+1),maxY=std::min(seed.mapCellsY-1,seed.cellY+1);
        CellMap pending;std::vector<CellKey> retained;
        std::size_t retainedBytes=0,pendingBytes=0;
        const auto residentBytes=Bytes(cells_);
        for(unsigned y=minY;y<=maxY;++y)for(unsigned x=minX;x<=maxX;++x){
            Need(!cancelled||!cancelled->load(std::memory_order_relaxed),"Carga de terreno cancelada");
            const CellKey key{x,y};const auto previous=cells_.find(key);
            if(reuse&&previous!=cells_.end()){
                retained.push_back(key);retainedBytes+=Bytes(previous->second);continue;
            }
            TerrainData data;
            bool checked=false;
            if(validated&&validated->count(key)){
                auto node=validated->extract(key);
                auto& cell=node.mapped();
                Need(cell.source_==map_&&cell.revision_==revision_&&SameMap(cell.data_,info)&&
                     cell.data_.cellX==key.first&&cell.data_.cellY==key.second,"Celda validada fuera de su ventana");
                data=std::move(cell.data_);
                checked=true;
            }else if(key==nextCenter&&!seed.vertices.empty())data=std::move(seed);
            else if(prepared&&prepared->count(key)){
                auto node=prepared->extract(key);
                data=std::move(node.mapped());
            }else{
                Need(bool(reader),"Falta una celda de terreno precargada");
                std::string cause;
                if(!ReadCell(reader,source,info,key,data,cause,cancelled))
                    throw std::runtime_error("No se pudo cargar la celda vecina: "+cause);
            }
            if(!checked)Validate(data,info,key);
            pendingBytes+=Bytes(data);
            Need(retainedBytes+pendingBytes<=MaxCpuBytes,"El terreno excede el presupuesto CPU de 64 MiB");
            // Account for currently resident cells while the transaction loads
            // new cells. Existing buffers are transferred by map node handle.
            Need(residentBytes+pendingBytes<=MaxCpuBytes,"La recarga del terreno excede el presupuesto CPU de 64 MiB");
            pending.emplace(key,std::move(data));
        }
        Need(pending.size()+retained.size()<=MaxCells,"Demasiadas celdas de terreno");
        Need(retainedBytes+pendingBytes<=MaxCpuBytes,"El terreno excede el presupuesto CPU de 64 MiB");
        const auto& centerData=pending.find(nextCenter)!=pending.end()?pending.at(nextCenter):cells_.at(nextCenter);
        float spawnHeight=0;Need(TerrainHeight(centerData,spawnX,spawnY,spawnHeight),"Posición del centro de celda inválida");
        Need(!cancelled||!cancelled->load(std::memory_order_relaxed),"Carga de terreno cancelada");
        if(check){
            CellRefs window;
            for(const auto& [key,data]:pending)window.emplace(key,&data);
            for(const auto& key:retained)window.emplace(key,&cells_.at(key));
            if(!check(window,error))return false;
        }
        // All I/O, validation and allocating work completes before these
        // non-allocating node transfers. Failure therefore preserves cells_.
        for(const auto& key:retained)pending.insert(cells_.extract(key));
        auto& target=pending.at(nextCenter);target.spawnX=spawnX;target.spawnY=spawnY;target.spawnHeight=spawnHeight;
        cells_=std::move(pending);center_=nextCenter;++revision_;return true;
    }catch(const std::exception& exception){error=exception.what();return false;}
}
const TerrainData* TerrainScene::At(float mapX,float mapY,float& localX,float& localY)const{
    if(!Ready()||!std::isfinite(mapX)||!std::isfinite(mapY)||mapX<0||mapY<0||
       double(mapX)>=double(Center().mapCellsX)*Extent||double(mapY)>=double(Center().mapCellsY)*Extent)return nullptr;
    const unsigned x=unsigned(mapX/Extent),y=unsigned(mapY/Extent);const auto found=cells_.find({x,y});
    if(found==cells_.end())return nullptr;localX=mapX-float(x*Extent);localY=mapY-float(y*Extent);return &found->second;
}
bool TerrainScene::Height(float mapX,float mapY,float& height)const{
    float x=0,y=0;const auto* data=At(mapX,mapY,x,y);return data&&TerrainHeight(*data,x,y,height);
}
bool TerrainScene::Walkable(float mapX,float mapY)const{
    float x=0,y=0;const auto* data=At(mapX,mapY,x,y);return data&&TerrainWalkable(*data,x,y);
}
bool TerrainScene::Pick(const std::array<float,16>& matrix,float screenX,float screenY,TerrainPoint& out)const{
    if(!Ready())return false;
    bool hit=false;double nearest=std::numeric_limits<double>::infinity();TerrainPoint best;
    for(const auto& item:cells_){
        const float xOffset=float(item.first.first*Extent),yOffset=-float(item.first.second*Extent);
        auto transform=matrix;for(unsigned row=0;row<4;++row)transform[12+row]+=matrix[row]*xOffset+matrix[4+row]*yOffset;
        TerrainPoint point;if(!PickTerrain(item.second,transform,screenX,screenY,point))continue;
        float height=0;if(!TerrainHeight(item.second,point.x,point.y,height))continue;
        const double x=point.x,y=-point.y,z=height;
        const double clipZ=double(transform[2])*x+double(transform[6])*y+double(transform[10])*z+transform[14];
        const double clipW=double(transform[3])*x+double(transform[7])*y+double(transform[11])*z+transform[15];
        if(clipW<=0||!std::isfinite(clipW)||!std::isfinite(clipZ))continue;
        const double depth=clipZ/clipW;if(depth< -1.00001||depth>1.00001||depth>=nearest)continue;
        nearest=depth;best={point.x+xOffset,point.y-yOffset};hit=true;
    }
    if(hit)out=best;return hit;
}
bool TerrainScene::Path(TerrainPoint start,TerrainPoint goal,std::vector<TerrainPoint>& out,std::string& error,const std::function<bool(TerrainPoint,TerrainPoint)>& edgeFree)const{
    out.clear();error.clear();
    try{
        float localX=0,localY=0;
        Need(At(start.x,start.y,localX,localY)&&Walkable(goal.x,goal.y),"Destino bloqueado o fuera del terreno cargado");
        unsigned minX=64,minY=64,maxX=0,maxY=0;
        for(const auto& item:cells_){minX=std::min(minX,item.first.first);minY=std::min(minY,item.first.second);maxX=std::max(maxX,item.first.first);maxY=std::max(maxY,item.first.second);}
        const unsigned width=(maxX-minX+1)*Side,height=(maxY-minY+1)*Side,count=width*height;
        Need(width<=3*Side&&height<=3*Side&&count<=MaxCells*Side*Side,"Ventana de navegación inválida");
        Need(Bytes(cells_)+std::size_t(count)*20<=MaxCpuBytes,"La ruta excede el presupuesto CPU de 64 MiB");
        const unsigned originX=minX*Side,originY=minY*Side;
        const auto grid=[&](TerrainPoint p){return (unsigned(p.y/Step)-originY)*width+unsigned(p.x/Step)-originX;};
        const unsigned first=grid(start),last=grid(goal);
        if(first==last){Need(!edgeFree||edgeFree(start,goal),"El destino cruza una estructura");out.push_back(goal);return true;}
        const auto point=[&](unsigned id){return id==first?start:id==last?goal:TerrainPoint{(originX+id%width+.5f)*Step,(originY+id/width+.5f)*Step};};
        const auto free=[&](int x,int y){
            if(x<0||y<0||x>=int(width)||y>=int(height))return false;
            const unsigned gx=unsigned(x)+originX,gy=unsigned(y)+originY;const auto found=cells_.find({gx/Side,gy/Side});
            return found!=cells_.end()&&(found->second.attributes[(gy%Side)*Side+gx%Side]&1u)==0;
        };
        const auto estimate=[&](unsigned id){return std::hypot(float(int(id%width)-int(last%width)),float(int(id/width)-int(last/width)));};
        std::vector<float> cost(count,std::numeric_limits<float>::infinity()),estimated=cost;
        std::vector<int> parent(count,-1),position(count,-1);std::vector<unsigned> heap;heap.reserve(count);
        const auto less=[&](unsigned a,unsigned b){return estimated[a]<estimated[b]||(estimated[a]==estimated[b]&&a<b);};
        const auto swap=[&](unsigned a,unsigned b){std::swap(heap[a],heap[b]);position[heap[a]]=int(a);position[heap[b]]=int(b);};
        const auto raise=[&](unsigned at){while(at){const unsigned up=(at-1)/2;if(!less(heap[at],heap[up]))break;swap(at,up);at=up;}};
        cost[first]=0;estimated[first]=estimate(first);heap.push_back(first);position[first]=0;bool found=false;
        while(!heap.empty()){
            const unsigned id=heap.front();swap(0,unsigned(heap.size()-1));heap.pop_back();position[id]=-2;
            if(!heap.empty()){
                unsigned at=0;while(true){unsigned next=at,left=at*2+1,right=left+1;
                    if(left<heap.size()&&less(heap[left],heap[next]))next=left;
                    if(right<heap.size()&&less(heap[right],heap[next]))next=right;
                    if(next==at)break;swap(at,next);at=next;}
            }
            if(id==last){found=true;break;}
            const int x=int(id%width),y=int(id/width);
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                if((!dx&&!dy)||!free(x+dx,y+dy)||(dx&&dy&&(!free(x+dx,y)||!free(x,y+dy))))continue;
                const unsigned next=unsigned(y+dy)*width+unsigned(x+dx);if(position[next]==-2)continue;
                if(edgeFree&&!edgeFree(point(id),point(next)))continue;
                const float candidate=cost[id]+(dx&&dy?1.41421356f:1.f);
                if(candidate>=cost[next])continue;cost[next]=candidate;estimated[next]=candidate+estimate(next);parent[next]=int(id);
                if(position[next]<0){position[next]=int(heap.size());heap.push_back(next);}raise(unsigned(position[next]));
            }
        }
        Need(found,"No hay una ruta libre en el terreno cargado");
        std::vector<TerrainPoint> reverse;for(unsigned id=last;id!=first;id=unsigned(parent[id])){
            Need(parent[id]>=0&&reverse.size()<MaxPath,"Ruta demasiado larga");
            reverse.push_back({(originX+id%width+.5f)*Step,(originY+id/width+.5f)*Step});
        }
        out.assign(reverse.rbegin(),reverse.rend());out.back()=goal;return true;
    }catch(const std::exception& exception){out.clear();error=exception.what();return false;}
}
}
