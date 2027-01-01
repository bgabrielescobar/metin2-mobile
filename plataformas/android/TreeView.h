#pragma once
namespace m2fxgl {struct State;}
#include "CharacterView.h"
#include "MapGpuUpload.h"
#include <m2/world/TreeGeometry.h>
#include <m2/world/WorldObjects.h>
#include <m2/world/TerrainScene.h>
#include <m2/world/FogEnvironment.h>
#include <memory>
struct TreeViewStats {
    static constexpr unsigned MaxLods=8;
    std::uint64_t visibilityBuilds=0,visibilityHits=0,instanceUploads=0,instanceBatches=0;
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
    struct PreparedMesh {
        struct Vertex {float position[3],uv[2],shadow[2];std::uint32_t color;float leaf,windIndex,windWeight;};
        std::uint32_t id=0;
        m2::world::TreeGeometry data;
        std::vector<Vertex> vertices;
        std::vector<bool> leaves;
        std::uint64_t weightedVertices=0;
        float probeScore=-1;
        m2::world::TreeVertex probe;
    };
    struct PreparationBudget {
        PreparationBudget();
        std::size_t gpuBytes;
        std::size_t leafBytes=0;
    };
    TreeView();~TreeView();
    bool Begin(std::string&);
    static bool PrepareMesh(std::uint32_t,m2::world::TreeGeometry&&,const CharacterView::TextureReader&,
                            CharacterView::DecodedTextures&,PreparationBudget&,PreparedMesh&,std::string&,
                            const std::atomic_bool* cancelled);
    m2mapgl::Progress StepTextures(CharacterView::DecodedTextures&,m2mapgl::TransferBudget&,std::string&);
    m2mapgl::Progress StepMesh(PreparedMesh&,m2mapgl::TransferBudget&,std::string&);
    struct Placement {
        m2::world::WorldObject object;
        std::array<float,3> minimum{},maximum{};
        unsigned lod=0;
        bool hasLod=false;
    };
    static bool PreparePlacements(const std::vector<m2::world::WorldObject>&,const std::vector<PreparedMesh>&,
                                  std::vector<Placement>&,std::string&,const std::atomic_bool*);
    bool PublishPlacements(std::vector<Placement>&&,std::string&);
    bool Draw(const std::array<float,16>&,const m2::world::TerrainScene::CellMap&,int,int,const m2::world::FogEnvironment&,const std::array<float,3>& eye,float time,const m2fxgl::State* entry=nullptr);
    bool Ready()const;void Destroy();const TreeViewStats& Stats()const;
private:struct Impl;std::unique_ptr<Impl> impl_;
};
