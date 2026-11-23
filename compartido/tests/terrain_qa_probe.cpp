// Read-only geometry guard for fixed disposable-character QA positions.
#include <m2/world/TerrainScene.h>
#include <m2/assets/PackReader.h>
#include <filesystem>
#include <iostream>
#include <map>
#include <stdexcept>
int main(int argc,char** argv){
    if(argc!=4)return 2;
    try{
        const auto number=[](const std::string& s){std::size_t used=0;const auto n=std::stoll(s,&used);if(used!=s.size()||n<0||n>INT32_MAX)throw std::runtime_error("coordinate");return std::int32_t(n);};
        const auto x=number(argv[2]),y=number(argv[3]);std::map<std::string,m2::assets::PackReader> packs;std::string error;
        const auto directory=std::filesystem::path(argv[1]);
        for(const auto* name:{"root.pck","OutdoorA1.pck","OutdoorB1.pck","OutdoorC1.pck","OutdoorA3.pck","OutdoorB3.pck","OutdoorC3.pck"})if(!packs[name].OpenFile(directory/name,&error))return 1;
        const auto read=[&](const auto& pack,const auto& entry,auto& bytes,auto& failure){const auto it=packs.find(pack);return it!=packs.end()&&it->second.Read(entry,bytes,&failure);};
        m2::world::TerrainData cell;if(!m2::world::MapTerrain::Load(read,x,y,cell,error))return 1;
        const bool free=m2::world::TerrainWalkable(cell,cell.spawnX,cell.spawnY);
        std::cout<<"{\"success\":true,\"map_name\":\""<<cell.mapName<<"\",\"cell_x\":"<<cell.cellX<<",\"cell_y\":"<<cell.cellY
            <<",\"x\":"<<x<<",\"y\":"<<y<<",\"height\":"<<cell.spawnHeight<<",\"walkable\":"<<(free?"true":"false")<<"}\n";
        return free?0:1;
    }catch(...){return 1;}
}
