#pragma once
namespace m2fxgl {struct State;}
#include "MapGpuUpload.h"
#include <m2/world/WaterGeometry.h>
#include <m2/world/TerrainScene.h>
#include <m2/world/FogEnvironment.h>
#include <functional>
#include <memory>
struct WaterViewStats {
    unsigned cells=0,patches=0,vertices=0,visible=0,culled=0,frame=0,frameMask=0;
    std::uint64_t frames=0,draws=0,nearDraws=0,farDraws=0,fogDraws=0,frameChanges=0,uploads=0,evictions=0,geometryBytes=0,textureBytes=0,revision=0;
    float anisotropy=1;
};
class WaterView {
public:
    static constexpr unsigned FrameCount=30,FrameSize=256;
    static constexpr std::size_t FrameBytes=FrameSize*FrameSize*4u;
    static constexpr std::size_t TextureBytes=FrameCount*(4u*(FrameBytes-1u)/3u);
    using Frames=std::array<m2::assets::DecodedTexture,FrameCount>;
    // Supplies geometry with vertex colors already in GPU byte order.
    using CellReader=std::function<bool(const m2::world::TerrainData&,m2::world::WaterCell&,std::string&)>;
    static constexpr std::size_t GpuBudget=32u*1024u*1024u,StagingBudget=48u*1024u*1024u;
    WaterView();~WaterView();
    bool Begin(std::string&);
    bool UploadFrames(Frames&,unsigned count,std::string&);
    bool FinishFrames(std::string&);
    m2mapgl::Progress StepInitialCell(m2::world::TerrainScene::CellKey,m2::world::WaterCell&,
                                       m2mapgl::TransferBudget&,std::string&);
    bool PublishInitial(const m2::world::TerrainScene&,std::string&);
    m2mapgl::Progress StepNeighbor(const m2::world::TerrainData&,const m2::world::WaterCell&,
                                   m2mapgl::TransferBudget&,std::string&,const m2fxgl::State* entry=nullptr);
    void RetainNeighbors(const m2::world::TerrainScene::PreparedCells&);
    void CancelNeighbors();
    // As with terrain, staged cells stay separate until the scene commits.
    bool PrepareWindow(const m2::world::TerrainScene::CellRefs&,const CellReader&,std::string&,
                       bool fromPrefetch,std::size_t& reusedBytes);
    void PublishWindow(const m2::world::TerrainScene&);
    bool Draw(const std::array<float,16>& camera,std::array<float,3> eye,int width,int height,const m2::world::FogEnvironment&,float fogSplit,m2::world::WaterPose,const m2fxgl::State* entry=nullptr);
    bool Ready()const;void Destroy();const WaterViewStats& Stats()const;
private:struct Impl;std::unique_ptr<Impl> impl_;
};
