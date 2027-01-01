#pragma once
#include <m2/assets/TextureDecoder.h>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace m2::world {
using ResourceReader=std::function<bool(const std::string& pack,const std::string& entry,
                                      std::vector<std::uint8_t>& bytes,std::string& error)>;
struct TerrainVertex { float x=0,y=0,z=0,u=0,v=0,nx=0,ny=0,nz=1; };
struct TerrainData {
    std::string mapName,packName,cellPath;
    std::int32_t baseX=0,baseY=0;
    unsigned mapCellsX=0,mapCellsY=0,cellX=0,cellY=0;
    float heightScale=0,spawnX=0,spawnY=0,spawnHeight=0,minHeight=0,maxHeight=0;
    // Render coordinates match PC terrain: +X, -Y, +height, relative to cell.
    std::vector<TerrainVertex> vertices;
    // Regular cells share one immutable PC grid. Synthetic meshes own their topology.
    std::vector<std::uint16_t> customIndices;
    std::shared_ptr<const std::vector<std::uint16_t>> grid;
    const std::vector<std::uint16_t>& Indices() const noexcept {
        return grid ? *grid : customIndices;
    }
    std::vector<std::uint8_t> attributes,tiles;
    m2::assets::DecodedTexture minimap;
};
class MapTerrain {
public:
    // Immutable atlas region and validated settings for one map. Shared by the
    // active scene and any background reads of its neighboring cells.
    struct Map;
    static std::shared_ptr<const Map> Resolve(const ResourceReader&,std::int32_t worldX,std::int32_t worldY,
                                              std::string& error,const std::atomic_bool* cancelled=nullptr,bool towerTransfer=false);
    static bool LoadCell(const ResourceReader&,const Map&,std::int32_t worldX,std::int32_t worldY,
                         TerrainData&,std::string& error,const std::atomic_bool* cancelled=nullptr);
    // Android supplies the normalized atlas derived from server coordinates
    // and PC map aliases. City cells still come directly from the original packs.
    // Every failed load leaves output empty. Reader must enforce resource limits.
    static bool Load(const ResourceReader&,std::int32_t worldX,std::int32_t worldY,
                     TerrainData& output,std::string& error,const std::atomic_bool* cancelled=nullptr);
    static bool SupportsPosition(const ResourceReader&,std::int32_t worldX,std::int32_t worldY,int expectedMapIndex=0);
    static constexpr unsigned Quads=128,RawHeights=131,Attributes=256,RawTiles=258;
    static constexpr unsigned CellScale=200,CellSize=Quads*CellScale;
};
}
