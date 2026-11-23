#pragma once
#include "CharacterView.h"
#include <m2/world/TreeGeometry.h>
#include <m2/world/WorldObjects.h>
#include <m2/world/TerrainScene.h>
#include <m2/world/FogEnvironment.h>
#include <memory>
struct TreeViewStats {
    static constexpr unsigned MaxLods=8;
    unsigned models=0,textures=0,placements=0,visible=0,cellCulls=0,frustumCulls=0;
    std::uint64_t frames=0,draws=0,instances=0,leafDraws=0,shadowDraws=0,fogDraws=0,poseChanges=0,lodChanges=0;
    std::uint64_t geometryBytes=0,textureBytes=0,leafTableBytes=0,drawnIndices=0,windUpdates=0,windChanges=0,windVertices=0,windWeightedVertices=0;
    float windStrength=.2f,windTime=0,windProbeWeight=0;std::uint32_t windProbeMatrix=0;
    std::array<float,3> windProbeRest{},windProbeCurrent{};
    std::array<std::array<float,16>,4> windMatrices{};
    std::array<std::uint64_t,MaxLods> lodInstances{},lodIndices{},lodInstanceTotals{};
};
class TreeView {
public:
    static constexpr std::size_t GpuBudget=32u*1024u*1024u;
    TreeView();~TreeView();
    bool Begin(std::string&);
    bool AddMesh(std::uint32_t,const m2::world::TreeGeometry&,const CharacterView::TextureReader&,std::string&);
    bool SetObjects(const std::vector<m2::world::WorldObject>&,std::string&);
    bool Draw(const std::array<float,16>&,const m2::world::TerrainScene::CellMap&,int,int,const m2::world::FogEnvironment&,const std::array<float,3>& eye,float time);
    bool Ready()const;void Destroy();const TreeViewStats& Stats()const;
private:struct Impl;std::unique_ptr<Impl> impl_;
};
