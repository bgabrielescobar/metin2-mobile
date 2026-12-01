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
    std::size_t neighborPeakTransferBytes=0;
    std::uint64_t neighborPartialReusedBytes=0;
    std::uint64_t neighborLoads=0,neighborRouteLoads=0,neighborHits=0,neighborGpuHits=0,neighborRejectedWindows=0;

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
        for(const auto& key:result.plan.missing){
            const auto& cell=result.cells.at(key);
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
        const auto started=BeginModelUpload(ModelUpload::Neighbor);
        m2mapgl::TransferBudget budget{StreamedTransferBytesPerTurn,8};
        constexpr unsigned MaxCellsPerTurn=3;
        for(unsigned count=0;count<MaxCellsPerTurn&&prepared.uploaded<prepared.plan.missing.size()&&
                             budget.bytes&&budget.operations;++count){
            const auto& key=prepared.plan.missing[prepared.uploaded];
            const auto& cell=prepared.cells.at(key);
            std::string error;
            const auto terrain=terrainView.StepNeighbor(cell,prepared.shadows.at(key),budget,error);
            auto water=m2mapgl::Progress::Pending;
            if(terrain==TerrainView::LoadProgress::Complete&&budget.bytes&&budget.operations)
                water=waterView.StepNeighbor(cell,prepared.water.at(key),budget,error);
            if(terrain==TerrainView::LoadProgress::Failed||water==m2mapgl::Progress::Failed){
                terrainView.CancelNeighbors();
                waterView.CancelNeighbors();
                prepared.uploaded=0;
                prepared.uploadFailed=true;
                break;
            }
            if(water!=m2mapgl::Progress::Complete)break;
            ++prepared.uploaded;
        }
        neighborPeakTransferBytes=std::max(neighborPeakTransferBytes,StreamedTransferBytesPerTurn-budget.bytes);
        FinishModelUpload(ModelUpload::Neighbor,started);
    }
    struct NeighborPrediction {
        m2::world::TerrainScene::CellKey target;
        m2::world::TerrainPoint entry;
    };
    std::optional<NeighborPrediction> PredictNeighbor(bool followingRoute)const{
        constexpr float LookAhead=3000.f;
        constexpr float CellSize=m2::world::MapTerrain::CellSize;
        const auto& center=terrainScene.Center();
        // Movement rounds the map-local position before selecting a cell.
        const float left=center.cellX*CellSize-.5f,top=center.cellY*CellSize-.5f;
        const float right=left+CellSize,bottom=top+CellSize;
        const auto inside=[&](m2::world::TerrainPoint point){
            return point.x>=left&&point.x<right&&point.y>=top&&point.y<bottom;
        };
        if(!inside(localPosition))return std::nullopt;
        const auto firstExit=[&](m2::world::TerrainPoint from,m2::world::TerrainPoint to)
            ->std::optional<NeighborPrediction>{
            const int x=to.x<left?-1:(to.x>=right?1:0);
            const int y=to.y<top?-1:(to.y>=bottom?1:0);
            const float tx=x?((x<0?left:right)-from.x)/(to.x-from.x):2.f;
            const float ty=y?((y<0?top:bottom)-from.y)/(to.y-from.y):2.f;
            const int nextX=int(center.cellX)+(tx<=ty?x:0);
            const int nextY=int(center.cellY)+(ty<=tx?y:0);
            if(nextX<0||nextY<0||unsigned(nextX)>=center.mapCellsX||unsigned(nextY)>=center.mapCellsY)
                return std::nullopt;
            const auto fraction=std::clamp(std::min(tx,ty),0.f,1.f);
            return NeighborPrediction{{unsigned(nextX),unsigned(nextY)},
                {from.x+(to.x-from.x)*fraction,from.y+(to.y-from.y)*fraction}};
        };
        if(!followingRoute){
            const auto radians=heading*(3.141592654f/180.f);
            const m2::world::TerrainPoint ahead{localPosition.x+LookAhead*std::sin(radians),
                                                 localPosition.y+LookAhead*std::cos(radians)};
            return inside(ahead)?std::nullopt:firstExit(localPosition,ahead);
        }
        auto from=localPosition;
        float remaining=LookAhead;
        for(auto i=routeIndex;i<route.size()&&remaining>0.f;++i){
            const auto next=route[i];
            const float dx=next.x-from.x,dy=next.y-from.y;
            const float length=std::hypot(dx,dy);
            const float fraction=length>remaining?remaining/length:1.f;
            const auto to=fraction<1.f?m2::world::TerrainPoint{from.x+dx*fraction,from.y+dy*fraction}:next;
            if(!inside(to))return firstExit(from,to);
            remaining-=length;
            from=next;
        }
        return std::nullopt;
    }
    static void PrioritizeNeighborCells(m2::world::TerrainScene::NeighborPlan& plan,
                                        m2::world::TerrainPoint entry){
        const auto distance=[entry](const auto& cell){
            constexpr float size=m2::world::MapTerrain::CellSize;
            const float x=cell.first*size,y=cell.second*size;
            const auto dx=entry.x-std::clamp(entry.x,x,x+size);
            const auto dy=entry.y-std::clamp(entry.y,y,y+size);
            return dx*dx+dy*dy;
        };
        std::stable_sort(plan.missing.begin(),plan.missing.end(),[&](const auto& a,const auto& b){
            return distance(a)<distance(b);
        });
    }
    void AdvanceNeighborLoad(){
        if(page!=4||game.GetState()!=m2::net::GameState::World||!terrainView.Ready()||
           entryPhase==EntryPhase::Loading||WorldTransferView()||streamingPaused.load(std::memory_order_relaxed)){
            CancelNeighborLoad();
            return;
        }
        PollNeighborLoad();
        if(!moving||!movementCellValid||!characterView.Ready()||
           terrainView.Stats().revision!=terrainScene.Revision()||waterView.Stats().revision!=terrainScene.Revision())return;
        const bool followingRoute=!manualDriving&&routeIndex<route.size();
        const auto predicted=PredictNeighbor(followingRoute);
        if(!predicted){
            CancelNeighborLoad();
            return;
        }
        const auto revision=terrainScene.Revision();
        if(preparedNeighbors&&preparedNeighbors->plan.revision==revision&&preparedNeighbors->plan.target==predicted->target)return;
        if(neighborJob){
            if(neighborJob->revision!=revision||neighborJob->target!=predicted->target)CancelNeighborLoad();
            return;
        }
        CancelNeighborLoad();
        m2::world::TerrainScene::NeighborPlan plan;
        if(!terrainScene.PlanNeighbor(predicted->target,plan))return;
        PrioritizeNeighborCells(plan,predicted->entry);
        RequestModelPreparation(ModelUpload::Neighbor,[this,plan=std::move(plan),followingRoute]() mutable {
            StartNeighborLoad(std::move(plan),followingRoute);
        });
    }
    void StartNeighborLoad(m2::world::TerrainScene::NeighborPlan plan,bool followingRoute){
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
            if(followingRoute)++neighborRouteLoads;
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
        std::size_t reusedBytes=0;
        const auto check=[&](const m2::world::TerrainScene::CellRefs& window,std::string& error){
            checkedWindow=true;
            return PrepareActorShadowWindow(window,nextTints,cached?&cached->actorTints:nullptr,error)&&
                terrainView.PrepareWindow(window,error,cached?&cached->shadows:nullptr,reusedBytes)&&
                waterView.PrepareWindow(window,water,error,cached.has_value(),reusedBytes);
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
            neighborPartialReusedBytes+=reusedBytes;
            if(cached->uploaded==cached->plan.missing.size())++neighborGpuHits;
        }
        ++sceneCellChanges;
        worldWalkTest={};worldSeamTest={};seamSearchAttempted=walkSearchAttempted=false;
        Report();WorldReport();
        return true;
    }
