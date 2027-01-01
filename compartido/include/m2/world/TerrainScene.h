#pragma once
#include <m2/world/TerrainNavigation.h>
#include <cstdint>
#include <map>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace m2::world {
// A bounded 3x3 window of original cells. Public positions are positive
// map-local coordinates (global minus map base), never relative to Center().
// Cells retain their original cell-local vertices/attributes for reuse.
class TerrainScene {
public:
    using CellKey=std::pair<unsigned,unsigned>;
    using CellMap=std::map<CellKey,TerrainData>;
    using CellRefs=std::map<CellKey,const TerrainData*>;
    // Called after CPU validation, before any live cells are moved. References
    // are borrowed for this call only. A false result prevents publication.
    using WindowCheck=std::function<bool(const CellRefs&,std::string&)>;
    struct NeighborPlan {
        std::shared_ptr<const MapTerrain::Map> source;
        TerrainData map;
        CellKey target{};
        std::vector<CellKey> missing;
        std::size_t availableBytes=0;
        std::uint64_t revision=0;
    };
    class PreparedCell {
    public:
        PreparedCell(PreparedCell&&)=default;
        PreparedCell& operator=(PreparedCell&&)=default;
        const TerrainData& Data()const{return data_;}
    private:
        friend class TerrainScene;
        PreparedCell(TerrainData&& data,const NeighborPlan& plan)
            :data_(std::move(data)),source_(plan.source),revision_(plan.revision){}
        TerrainData data_;
        std::shared_ptr<const MapTerrain::Map> source_;
        std::uint64_t revision_;
    };
    using PreparedCells=std::map<CellKey,PreparedCell>;
    using PreparedNeighborSink=std::function<bool(CellKey,PreparedCell&&)>;
    static constexpr std::size_t MaxCells=9;
    static constexpr std::size_t MaxCpuBytes=64*1024*1024;
    // Failed loads/updates preserve the complete prior scene and revision.
    bool Load(const ResourceReader&,std::int32_t worldX,std::int32_t worldY,std::string& error,
              const std::atomic_bool* cancelled=nullptr,bool towerTransfer=false);
    // Same-center calls do not read resources. Crossing a cell loads only
    // missing neighbors and evicts cells outside the new 3x3 window.
    // Update refuses a different map; Load explicitly starts a new map.
    bool Update(const ResourceReader&,std::int32_t worldX,std::int32_t worldY,std::string& error,
                const WindowCheck& check={});
    bool ContainsCenter(std::int32_t worldX,std::int32_t worldY)const;
    bool MatchesNeighbor(const NeighborPlan&,std::int32_t worldX,std::int32_t worldY)const;
    bool PlanNeighbor(std::int32_t worldX,std::int32_t worldY,NeighborPlan&)const;
    bool PlanNeighbor(CellKey target,NeighborPlan&)const;
    static bool ReadNeighbors(const ResourceReader&,const NeighborPlan&,CellMap&,std::string&,
                              const std::atomic_bool* cancelled=nullptr);
    // Restrict a copy of the plan to unread cells and account for retained CPU data.
    static bool SkipPreparedNeighbors(NeighborPlan&,const CellMap&);
    static bool SkipPreparedNeighbors(NeighborPlan&,const PreparedCells&);
    static bool ReadPreparedNeighbors(const ResourceReader&,const NeighborPlan&,const PreparedNeighborSink&,
                                      std::string&,const std::atomic_bool* cancelled=nullptr);
    using NeighborSink=std::function<bool(CellKey,TerrainData&&)>;
    static bool ReadNeighbors(const ResourceReader&,const NeighborPlan&,const NeighborSink&,std::string&,
                              const std::atomic_bool* cancelled=nullptr);
    bool UpdatePrepared(const NeighborPlan&,CellMap&&,std::int32_t worldX,std::int32_t worldY,std::string&,
                        const WindowCheck& check={},const ResourceReader& fallback={});
    bool UpdatePrepared(const NeighborPlan&,PreparedCells&&,std::int32_t worldX,std::int32_t worldY,std::string&,
                        const WindowCheck& check={},const ResourceReader& fallback={});
    const TerrainData& Center()const;
    const CellMap& Cells()const{return cells_;}
    std::uint64_t Revision()const{return revision_;}
    bool Ready()const{return !cells_.empty();}
    void Clear();
    // Exchange complete scenes while keeping each owner's revisions monotonic.
    void Swap(TerrainScene& prepared) noexcept;
    bool Height(float mapX,float mapY,float& height)const;
    bool Walkable(float mapX,float mapY)const;
    // Matrix and result use map-local coordinates; normalized screen origin
    // is top-left. Selects the nearest visible hit among all loaded cells.
    bool Pick(const std::array<float,16>& worldToClip,float normalizedX,float normalizedY,TerrainPoint& out)const;
    // A* across loaded cells, on original 100-unit attributes. No diagonal
    // corner cut; a blocked initial spawn may exit. Exact goal is preserved.
    // At most 2048 waypoints; failure clears out and supplies an error.
    bool Path(TerrainPoint start,TerrainPoint goal,std::vector<TerrainPoint>& out,std::string& error,
              const std::function<bool(TerrainPoint,TerrainPoint)>& edgeFree={})const;
private:
    bool Build(const ResourceReader&,const MapTerrain::Map&,TerrainData seed,bool reuse,std::string& error,
               const std::atomic_bool* cancelled=nullptr,CellMap* prepared=nullptr,const WindowCheck& check={},
               PreparedCells* validated=nullptr);
    const TerrainData* At(float mapX,float mapY,float& localX,float& localY)const;
    CellMap cells_;
    std::shared_ptr<const MapTerrain::Map> map_;
    CellKey center_{};
    std::uint64_t revision_=0;
};
}
