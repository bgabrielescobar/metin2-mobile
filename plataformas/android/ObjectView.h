#pragma once
namespace m2fxgl {struct State;}
#include "CharacterView.h"
#include "MapGpuUpload.h"
#include <m2/world/WorldObjects.h>
#include <m2/world/TerrainScene.h>
#include <m2/world/FogEnvironment.h>
#include <memory>
struct ObjectViewStats {
    std::uint64_t visibilityBuilds=0,visibilityHits=0;
    std::uint64_t instanceUploads=0,instanceBatches=0,batchBuilds=0,queryScans=0;
    unsigned models=0,textures=0,placements=0,visible=0,cellCulls=0,frustumCulls=0,occlusionCulls=0,occluders=0;
    std::uint64_t frames=0,draws=0,instances=0,fogDraws=0,dynamicShadowDraws=0,lightingDraws=0,geometryBytes=0,textureBytes=0,occlusionQueries=0,occlusionQueryDraws=0;
};
class ObjectView {
public:
    static constexpr std::size_t GpuBudget=48u*1024u*1024u;
    struct PreparedMesh {
        struct Vertex {float x,y,z,nx,ny,nz,u,v;};
        std::uint32_t property=0;
        std::array<float,3> minimum{},maximum{};
        std::vector<Vertex> vertices;
        std::vector<std::uint32_t> indices;
        std::vector<m2::model::MaterialRange> materials;
        std::vector<bool> blend;
        std::size_t GeometryBytes()const;
    };
    ObjectView();~ObjectView();
    static bool PrepareMesh(std::uint32_t,m2::model::ModelData&&,std::vector<bool>&& blend,
                            const CharacterView::TextureReader&,CharacterView::DecodedTextures&,std::size_t& gpuBytes,
                            PreparedMesh&,std::string&,const std::atomic_bool* cancelled);
    bool Begin(std::string&);
    m2mapgl::Progress StepTextures(CharacterView::DecodedTextures&,m2mapgl::TransferBudget&,std::string&);
    m2mapgl::Progress StepMesh(const PreparedMesh&,m2mapgl::TransferBudget&,std::string&);
    struct Placement {
        m2::world::WorldObject object;
        m2::world::ObjectMatrix matrix;
        std::array<float,3> minimum{},maximum{};
        unsigned query=0;
    };
    static bool PreparePlacements(const std::vector<m2::world::WorldObject>&,const std::vector<PreparedMesh>&,
                                  std::vector<Placement>&,std::string&,const std::atomic_bool*);
    bool PublishPlacements(std::vector<Placement>&&,std::string&);
    bool SetLighting(const m2::world::TerrainShadowLight&);
    void SetDynamicShadow(std::uint32_t texture,const std::array<float,16>& matrix);
    bool Draw(const std::array<float,16>&,const m2::world::TerrainScene::CellMap&,int width,int height,const m2::world::FogEnvironment&,bool transparentOnly=false,const m2fxgl::State* entry=nullptr);
    bool Ready()const;void Destroy();const ObjectViewStats& Stats()const;
private:struct Impl;std::unique_ptr<Impl> impl_;
};
