#pragma once
#include "CharacterView.h"
#include <m2/world/WorldObjects.h>
#include <m2/world/TerrainScene.h>
#include <m2/world/FogEnvironment.h>
#include <memory>
struct ObjectViewStats {
    unsigned models=0,textures=0,placements=0,visible=0,cellCulls=0,frustumCulls=0,occlusionCulls=0,occluders=0;
    std::uint64_t frames=0,draws=0,instances=0,fogDraws=0,dynamicShadowDraws=0,lightingDraws=0,geometryBytes=0,textureBytes=0,occlusionQueries=0,occlusionQueryDraws=0;
};
class ObjectView {
public:
    static constexpr std::size_t GpuBudget=48u*1024u*1024u;
    ObjectView();~ObjectView();
    bool Begin(std::string&);
    bool AddMesh(std::uint32_t,const m2::model::ModelData&,const std::vector<bool>& blend,const CharacterView::TextureReader&,std::string&);
    bool SetObjects(const std::vector<m2::world::WorldObject>&,std::string&);
    bool SetLighting(const m2::world::TerrainShadowLight&);
    void SetDynamicShadow(std::uint32_t texture,const std::array<float,16>& matrix);
    bool Draw(const std::array<float,16>&,const m2::world::TerrainScene::CellMap&,int width,int height,const m2::world::FogEnvironment&,bool transparentOnly=false);
    bool Ready()const;void Destroy();const ObjectViewStats& Stats()const;
private:struct Impl;std::unique_ptr<Impl> impl_;
};
