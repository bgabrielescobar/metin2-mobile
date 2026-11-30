    struct PreparedNeighbors {
        m2::world::TerrainScene::NeighborPlan plan;
        m2::world::TerrainScene::CellMap cells;
        TerrainView::ShadowImages shadows;
        ActorShadowCells actorTints;
        std::map<m2::world::TerrainScene::CellKey,m2::world::WaterCell> water;
        std::map<std::string,std::string> resources;
        std::size_t uploaded=0;
        bool uploadFailed=false;
        bool ready=false;
    };
    struct NeighborJob {
        m2::world::TerrainScene::CellKey target;
        std::uint64_t revision;
        std::shared_ptr<std::atomic_bool> cancelled;
        std::future<PreparedNeighbors> result;
    };
    std::optional<NeighborJob> neighborJob;
    std::optional<PreparedNeighbors> preparedNeighbors;
    std::uint64_t neighborLoads=0,neighborHits=0,neighborGpuHits=0,neighborRejectedWindows=0;

    void PollNeighborLoad(){
        if(!neighborJob||neighborJob->result.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
        auto job=std::move(*neighborJob);
        neighborJob.reset();
        if(job.cancelled->load(std::memory_order_relaxed)||job.revision!=terrainScene.Revision())return;
        try{
            preparedNeighbors=job.result.get();
        }catch(const std::exception&){
            // Suppress further speculation for this target until it changes.
            auto& failed=preparedNeighbors.emplace();
            failed.plan.target=job.target;
            failed.plan.revision=job.revision;
        }
    }
    void CancelNeighborLoad(){
        terrainView.CancelNeighbors();
        waterView.CancelNeighbors();
        preparedNeighbors.reset();
        if(neighborJob)neighborJob->cancelled->store(true,std::memory_order_relaxed);
        PollNeighborLoad();
    }
    void JoinNeighborLoad(){
        CancelNeighborLoad();
        neighborJob.reset();
    }
    static PreparedNeighbors ReadNeighborLoad(AAssetManager* manager,const TerrainPacks& packs,
        m2::world::TerrainScene::NeighborPlan plan,const std::atomic_bool& cancelled){
        PreparedNeighbors result;
        std::string error;
        const auto read=TerrainReader(packs,result.resources,&cancelled);
        const auto shadow=TerrainShadowReader(manager,&cancelled);
        const auto water=WaterReader(manager,&cancelled);
        result.plan=std::move(plan);
        if(!m2::world::TerrainScene::ReadNeighbors(read,result.plan,result.cells,error,&cancelled))return result;
        for(const auto& [key,cell]:result.cells){
            if(!shadow(cell,result.shadows[key],error)||
               !ReadActorShadowCell(manager,cell,result.actorTints[key],error,&cancelled)||
               !water(cell,result.water[key],error)){
                result.cells.clear();result.shadows.clear();result.actorTints.clear();result.water.clear();result.resources.clear();
                return result;
            }
        }
        result.ready=true;
        return result;
    }
    void AdvanceNeighborUpload(){
        if(!preparedNeighbors||!preparedNeighbors->ready||preparedNeighbors->uploadFailed||
           preparedNeighbors->plan.revision!=terrainScene.Revision())return;
        auto& prepared=*preparedNeighbors;
        if(prepared.uploaded>=prepared.plan.missing.size()||DeferModelUpload(ModelUpload::Neighbor))return;
        const auto key=prepared.plan.missing[prepared.uploaded];
        const auto started=BeginModelUpload(ModelUpload::Neighbor);
        std::string error;
        const auto& cell=prepared.cells.at(key);
        if(terrainView.StageNeighbor(cell,prepared.shadows.at(key),error)&&
           waterView.StageNeighbor(cell,prepared.water.at(key),error)){
            ++prepared.uploaded;
        }else{
            terrainView.CancelNeighbors();
            waterView.CancelNeighbors();
            prepared.uploaded=0;
            prepared.uploadFailed=true;
        }
        FinishModelUpload(ModelUpload::Neighbor,started);
    }
    void AdvanceNeighborLoad(){
        if(page!=4||game.GetState()!=m2::net::GameState::World||!terrainView.Ready()||
           streamingPaused.load(std::memory_order_relaxed)){
            CancelNeighborLoad();
            return;
        }
        PollNeighborLoad();
        if(!moving||!movementCellValid||!characterView.Ready()||
           terrainView.Stats().revision!=terrainScene.Revision()||waterView.Stats().revision!=terrainScene.Revision())return;
        constexpr float LookAhead=3000.f;
        const auto radians=heading*(3.141592654f/180.f);
        const auto x=std::int64_t(GlobalX())+std::lround(LookAhead*std::sin(radians));
        const auto y=std::int64_t(GlobalY())+std::lround(LookAhead*std::cos(radians));
        if(x<0||y<0||x>INT32_MAX||y>INT32_MAX)return;
        m2::world::TerrainScene::NeighborPlan plan;
        if(!terrainScene.PlanNeighbor(static_cast<std::int32_t>(x),static_cast<std::int32_t>(y),plan))return;
        if(preparedNeighbors&&preparedNeighbors->plan.revision==plan.revision&&preparedNeighbors->plan.target==plan.target)return;
        if(neighborJob){
            if(neighborJob->revision!=plan.revision||neighborJob->target!=plan.target)CancelNeighborLoad();
            return;
        }
        if(OutstandingModelPreparations()>=MaxOutstandingModelPreparations)return;
        CancelNeighborLoad();
        const auto target=plan.target;
        const auto revision=plan.revision;
        try{
            auto cancelled=std::make_shared<std::atomic_bool>(false);
            auto result=std::async(std::launch::async,
                [manager=activity?activity->assetManager:nullptr,packs=MapPacks(),plan=std::move(plan),cancelled]() mutable {
                    return ReadNeighborLoad(manager,packs,std::move(plan),*cancelled);
                });
            neighborJob.emplace(NeighborJob{target,revision,std::move(cancelled),std::move(result)});
            ++neighborLoads;
        }catch(const std::exception&){
            auto& failed=preparedNeighbors.emplace();
            failed.plan.target=target;
            failed.plan.revision=revision;
        }
    }
    bool EnsureScene(std::int32_t worldX,std::int32_t worldY){
        const auto revision=terrainScene.Revision();
        PollNeighborLoad();
        std::optional<PreparedNeighbors> cached;
        if(preparedNeighbors&&preparedNeighbors->ready){
            m2::world::TerrainScene::NeighborPlan target;
            if(terrainScene.PlanNeighbor(worldX,worldY,target)&&target.revision==preparedNeighbors->plan.revision&&
               target.target==preparedNeighbors->plan.target){
                cached=std::move(preparedNeighbors);
                preparedNeighbors.reset();
            }
        }
        if(!cached){
            const auto& center=terrainScene.Center();
            const auto x=std::int64_t(worldX)-center.baseX;
            const auto y=std::int64_t(worldY)-center.baseY;
            const auto size=m2::world::MapTerrain::CellSize;
            if(x<0||y<0||x/size!=center.cellX||y/size!=center.cellY)CancelNeighborLoad();
        }
        auto water=WaterReader();
        if(cached){
            water=[&cached](const m2::world::TerrainData& cell,m2::world::WaterCell& out,std::string& error){
                auto node=cached->water.extract({cell.cellX,cell.cellY});
                if(node.empty()){error="Falta el agua de una celda precargada";return false;}
                out=std::move(node.mapped());
                return true;
            };
        }
        ActorShadowCells nextTints;
        bool checkedWindow=false;
        const auto check=[&](const m2::world::TerrainScene::CellRefs& window,std::string& error){
            checkedWindow=true;
            return PrepareActorShadowWindow(window,nextTints,cached?&cached->actorTints:nullptr,error)&&
                terrainView.PrepareWindow(window,error,cached?&cached->shadows:nullptr)&&
                waterView.PrepareWindow(window,water,error);
        };
        const bool updated=cached?
            terrainScene.UpdatePrepared(cached->plan,std::move(cached->cells),worldX,worldY,terrainError,check):
            terrainScene.Update(TerrainReader(),worldX,worldY,terrainError,check);
        if(!updated){
            CancelNeighborLoad();
            if(checkedWindow)++neighborRejectedWindows;
            return false;
        }
        if(terrainScene.Revision()==revision)return true;
        terrainView.PublishWindow(terrainScene);
        waterView.PublishWindow(terrainScene);
        PublishActorShadowWindow(nextTints);
        CancelNeighborLoad();
        if(cached){
            records.merge(cached->resources);
            ++neighborHits;
            if(cached->uploaded==cached->plan.missing.size())++neighborGpuHits;
        }
        ++sceneCellChanges;
        worldWalkTest={};worldSeamTest={};seamSearchAttempted=walkSearchAttempted=false;
        Report();WorldReport();
        return true;
    }
