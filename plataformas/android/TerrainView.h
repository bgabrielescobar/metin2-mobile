#pragma once
namespace m2fxgl {struct State;}
#include <m2/world/MapTerrain.h>
#include <m2/world/TerrainScene.h>
#include <array>
#include <m2/world/FogEnvironment.h>
#include <m2/world/TerrainShadow.h>
#include <functional>
#include <memory>
#include <string>

struct TerrainViewStats {
    std::uint32_t cells=0,vertices=0,indices=0;
    std::uint32_t materialLayers=0;float anisotropy=1;
    std::uint64_t frames=0,draws=0,fogDraws=0,uploads=0,evictions=0,textureBytes=0,geometryBytes=0,revision=0;
    std::uint32_t shadowCells=0;
    std::uint64_t shadowBytes=0,shadowDraws=0;
    std::uint64_t dynamicShadowDraws=0;
    std::uint64_t indicesConsidered=0,indicesSubmitted=0,cellsCulled=0;
};
struct TerrainMaterial {m2::assets::DecodedTexture image;std::array<float,4> uv{};};
// Original cells share one camera and retain original cell textures.
namespace m2mapgl { struct TransferBudget; }
class TerrainView {
public:
    TerrainView();
    ~TerrainView();
    TerrainView(const TerrainView&)=delete;
    TerrainView& operator=(const TerrainView&)=delete;
    bool Load(const m2::world::TerrainData&,std::string& error);
    bool Load(const m2::world::TerrainScene&,std::string& error);
    using ShadowImages=std::map<m2::world::TerrainScene::CellKey,m2::assets::DecodedTexture>;
    // Prepare against a candidate window. Publish after the scene commits,
    // or call CancelNeighbors to release all staged cells on failure.
    bool PrepareWindow(const m2::world::TerrainScene::CellRefs&,std::string& error,
                       const ShadowImages* prepared,std::size_t& reusedBytes);
    void PublishWindow(const m2::world::TerrainScene&);
    enum class LoadProgress { Pending, Complete, Failed };
    LoadProgress StepNeighbor(const m2::world::TerrainData&,const m2::assets::DecodedTexture&,
                              m2mapgl::TransferBudget&,std::string&,const m2fxgl::State* entry=nullptr);
    void RetainNeighbors(const m2::world::TerrainScene::PreparedCells&);
    void CancelNeighbors();
    using ShadowReader=std::function<bool(const m2::world::TerrainData&,m2::assets::DecodedTexture&,std::string&)>;
    // Keep the same CPU scene until committing or cancelling this upload.
    LoadProgress StepLoad(const m2::world::TerrainScene&,ShadowImages&,m2mapgl::TransferBudget&,std::string& error);
    bool CommitLoad(std::uint64_t revision,const m2::world::TerrainShadowLight&,ShadowReader,std::string& error);
    std::size_t StagedCells()const;
    void CancelLoad();
    static constexpr std::size_t MaterialLayerBytes=256u*256u*4u;
    // Keep the same material list through publication. Completed layers
    // release their decoded pixels after upload.
    LoadProgress StepMaterials(std::vector<TerrainMaterial>&,unsigned layersPerTurn,std::string& error);
    unsigned StagedMaterialLayers()const;
    bool SetShadows(const m2::world::TerrainScene&,const m2::world::TerrainShadowLight&,const ShadowReader&,std::string&);
    const TerrainViewStats& Stats()const;
    void Draw(int width,int height,const m2fxgl::State* entry=nullptr,bool navigationOnly=false);
    bool PrepareCamera(int width,int height);
    void SetDynamicShadow(std::uint32_t texture,const std::array<float,16>&);
    void SetFog(const m2::world::FogEnvironment&);
    void Destroy();
    bool Ready() const;
    const std::array<float,16>& WorldToClip() const;
    std::array<float,3> SpawnPosition() const;
    void SetFocusPosition(const std::array<float,3>&);
    void SetEyeOffset(const std::array<float,3>&);
    // Normalized window coordinates, top-left origin, for a 2D marker using
    // the existing game art. Available after Draw. Does not draw a fake model.
    bool ProjectSpawn(float& x,float& y) const;
private:
    struct Impl;
    struct StagedLoad;
    std::unique_ptr<Impl> impl_;
    std::unique_ptr<StagedLoad> staged_;
};
