    struct PreparedNeighbors {
        m2::world::TerrainScene::NeighborPlan plan;
        m2::world::TerrainScene::CellMap cells;
        TerrainView::ShadowImages shadows;
        ActorShadowCells actorTints;
        std::map<m2::world::TerrainScene::CellKey,m2::world::WaterCell> water;
        std::map<m2::world::TerrainScene::CellKey,std::map<std::string,std::string>> resources;
        std::vector<m2::world::TerrainScene::CellKey> uploadOrder;
        std::size_t uploaded=0;
        bool uploadFailed=false;
        bool needsRead=true;
    };
    struct PreparedNeighborCell {
        m2::world::TerrainScene::CellKey key;
        m2::world::TerrainData terrain;
        m2::assets::DecodedTexture shadow;
        std::vector<std::uint8_t> tint;
        m2::world::WaterCell water;
        std::map<std::string,std::string> resources;
    };
    struct NeighborInbox {
        std::mutex mutex;
        std::vector<PreparedNeighborCell> cells;
    };
    struct NeighborJob {
        std::uint64_t revision;
        std::shared_ptr<std::atomic_bool> cancelled;
        std::shared_ptr<NeighborInbox> inbox;
        std::future<void> result;
    };
    std::optional<NeighborJob> neighborJob;
    std::optional<PreparedNeighbors> preparedNeighbors;
    std::size_t neighborPeakTransferBytes=0;
    float neighborPlanLookAhead=0;
    std::uint64_t neighborPartialReusedBytes=0,neighborPartialCpuHits=0,neighborRetargetReusedCells=0;
    std::uint64_t neighborRetargetGpuCells=0;
    std::uint64_t neighborLoads=0,neighborRouteLoads=0,neighborHits=0,neighborGpuHits=0,neighborRejectedWindows=0;

    void PollNeighborLoad(){
        if(!neighborJob)return;
        auto& job=*neighborJob;
        const bool finished=job.result.wait_for(std::chrono::seconds(0))==std::future_status::ready;
        if(preparedNeighbors&&!job.cancelled->load(std::memory_order_relaxed)&&job.revision==terrainScene.Revision()){
            std::vector<PreparedNeighborCell> cells;
            {
                std::lock_guard<std::mutex> lock(job.inbox->mutex);
                cells.swap(job.inbox->cells);
            }
            auto& prepared=*preparedNeighbors;
            for(auto& cell:cells){
                prepared.shadows.emplace(cell.key,std::move(cell.shadow));
                prepared.actorTints.emplace(cell.key,std::move(cell.tint));
                prepared.water.emplace(cell.key,std::move(cell.water));
                prepared.resources.emplace(cell.key,std::move(cell.resources));
                prepared.cells.emplace(cell.key,std::move(cell.terrain));
                prepared.uploadOrder.push_back(cell.key);
            }
        }
        if(finished)neighborJob.reset();
    }
    void CancelNeighborLoad(){
        terrainView.CancelNeighbors();
        waterView.CancelNeighbors();
        preparedNeighbors.reset();
        neighborPlanLookAhead=0;
        if(neighborJob)neighborJob->cancelled->store(true,std::memory_order_relaxed);
        PollNeighborLoad();
    }
    void JoinNeighborLoad(){
        CancelNeighborLoad();
        neighborJob.reset();
    }
    static void ReadNeighborLoad(AAssetManager* manager,const TerrainPacks& packs,
                                 const m2::world::TerrainScene::NeighborPlan& plan,
                                 NeighborInbox& inbox,const std::atomic_bool& cancelled){
        std::map<std::string,std::string> resources;
        std::string error;
        const auto read=TerrainReader(packs,resources,&cancelled);
        const auto shadow=TerrainShadowReader(manager,&cancelled);
        const auto water=WaterReader(manager,&cancelled);
        const auto receive=[&](auto key,m2::world::TerrainData&& terrain){
            PreparedNeighborCell cell;
            cell.key=key;
            cell.terrain=std::move(terrain);
            if(!shadow(cell.terrain,cell.shadow,error)||
               !ReadActorShadowCell(manager,cell.terrain,cell.tint,error,&cancelled)||
               !water(cell.terrain,cell.water,error)||cancelled.load(std::memory_order_relaxed))return false;
            cell.resources.swap(resources);
            std::lock_guard<std::mutex> lock(inbox.mutex);
            inbox.cells.push_back(std::move(cell));
            return true;
        };
        m2::world::TerrainScene::ReadNeighbors(read,plan,receive,error,&cancelled);
    }
    void AdvanceNeighborUpload(){
        if(!preparedNeighbors||preparedNeighbors->uploadFailed||
           preparedNeighbors->plan.revision!=terrainScene.Revision())return;
        auto& prepared=*preparedNeighbors;
        if(prepared.uploaded>=prepared.uploadOrder.size()||DeferModelUpload(ModelUpload::Neighbor))return;
        const auto started=BeginModelUpload(ModelUpload::Neighbor);
        m2mapgl::TransferBudget budget{StreamedTransferBytesPerTurn,8};
        constexpr unsigned MaxCellsPerTurn=3;
        for(unsigned count=0;count<MaxCellsPerTurn&&prepared.uploaded<prepared.uploadOrder.size()&&
                             budget.bytes&&budget.operations;++count){
            const auto& key=prepared.uploadOrder[prepared.uploaded];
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
    float NeighborLookAhead()const{
        constexpr float BaseDistance=3000.f,MaxDistance=8000.f,SpeedLeadSeconds=4.f;
        const float speedFactor=std::clamp(game.World().points[19]/100.f,0.f,3.f);
        const float baseSpeed=LocalMovementSpeed();
        if(!std::isfinite(baseSpeed)||baseSpeed<=0.f)return BaseDistance;
        const auto axis=touchControls.Axis();
        const float strength=manualDriving?std::min(1.f,std::hypot(axis[0],axis[1])):1.f;
        return std::min(MaxDistance,BaseDistance+baseSpeed*speedFactor*strength*SpeedLeadSeconds);
    }
    std::optional<NeighborPrediction> PredictNeighbor(bool followingRoute,float lookAhead)const{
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
            const m2::world::TerrainPoint ahead{localPosition.x+lookAhead*std::sin(radians),
                                                 localPosition.y+lookAhead*std::cos(radians)};
            return inside(ahead)?std::nullopt:firstExit(localPosition,ahead);
        }
        auto from=localPosition;
        float remaining=lookAhead;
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
        const auto lookAhead=NeighborLookAhead();
        auto predicted=PredictNeighbor(followingRoute,lookAhead);
        if(!predicted&&preparedNeighbors&&neighborPlanLookAhead>lookAhead){
            // Keep work in flight when slowing down still leads to the same crossing.
            auto retained=PredictNeighbor(followingRoute,neighborPlanLookAhead);
            if(retained&&retained->target==preparedNeighbors->plan.target)predicted=retained;
        }
        if(!predicted){
            CancelNeighborLoad();
            return;
        }
        const auto revision=terrainScene.Revision();
        if(!preparedNeighbors||preparedNeighbors->plan.revision!=revision||preparedNeighbors->plan.target!=predicted->target){
            m2::world::TerrainScene::NeighborPlan plan;
            if(!terrainScene.PlanNeighbor(predicted->target,plan)){
                CancelNeighborLoad();
                return;
            }
            PrioritizeNeighborCells(plan,predicted->entry);
            RetargetNeighborLoad(std::move(plan),lookAhead);
        }
        if(neighborJob||!preparedNeighbors->needsRead)return;
        RequestModelPreparation(ModelUpload::Neighbor,[this,followingRoute]{
            StartNeighborLoad(followingRoute);
        });
    }
    void RetargetNeighborLoad(m2::world::TerrainScene::NeighborPlan plan,float lookAhead){
        if(neighborJob)neighborJob->cancelled->store(true,std::memory_order_relaxed);

        PreparedNeighbors next;
        next.plan=std::move(plan);
        next.uploadOrder.reserve(next.plan.missing.size());
        if(preparedNeighbors&&preparedNeighbors->plan.revision==next.plan.revision&&
           preparedNeighbors->plan.source==next.plan.source){
            auto& previous=*preparedNeighbors;
            for(const auto& key:next.plan.missing){
                auto cell=previous.cells.extract(key);
                if(cell.empty())continue;
                next.cells.insert(std::move(cell));
                next.shadows.insert(previous.shadows.extract(key));
                next.actorTints.insert(previous.actorTints.extract(key));
                next.water.insert(previous.water.extract(key));
                next.resources.insert(previous.resources.extract(key));
            }
            for(std::size_t i=0;i<previous.uploaded;++i){
                const auto key=previous.uploadOrder[i];
                if(next.cells.count(key))next.uploadOrder.push_back(key);
            }
            next.uploaded=next.uploadOrder.size();
            // Finish the retained cell in progress before starting another reservation.
            if(!previous.uploadFailed&&previous.uploaded<previous.uploadOrder.size()){
                const auto key=previous.uploadOrder[previous.uploaded];
                if(next.cells.count(key))next.uploadOrder.push_back(key);
            }
            for(const auto& key:next.plan.missing){
                if(next.cells.count(key)&&std::find(next.uploadOrder.begin(),next.uploadOrder.end(),key)==next.uploadOrder.end())
                    next.uploadOrder.push_back(key);
            }
            neighborRetargetReusedCells+=next.cells.size();
            neighborRetargetGpuCells+=next.uploaded;
        }
        terrainView.RetainNeighbors(next.cells);
        waterView.RetainNeighbors(next.cells);
        preparedNeighbors=std::move(next);
        neighborPlanLookAhead=lookAhead;
    }
    void StartNeighborLoad(bool followingRoute){
        if(neighborJob||!preparedNeighbors||!preparedNeighbors->needsRead)return;
        auto& prepared=*preparedNeighbors;
        prepared.needsRead=false;
        try{
            auto plan=prepared.plan;
            if(!m2::world::TerrainScene::SkipPreparedNeighbors(plan,prepared.cells)||plan.missing.empty())return;
            const auto revision=plan.revision;
            auto cancelled=std::make_shared<std::atomic_bool>(false);
            auto inbox=std::make_shared<NeighborInbox>();
            auto result=std::async(std::launch::async,
                [manager=activity?activity->assetManager:nullptr,packs=MapPacks(),plan=std::move(plan),inbox,cancelled]{
                    ReadNeighborLoad(manager,packs,plan,*inbox,*cancelled);
                });
            neighborJob.emplace(NeighborJob{revision,std::move(cancelled),std::move(inbox),std::move(result)});
            ++neighborLoads;
            if(followingRoute)++neighborRouteLoads;
        }catch(const std::exception&){
            // The completed cells remain available for a crossing.
        }
    }
    bool EnsureScene(std::int32_t worldX,std::int32_t worldY){
        const auto revision=terrainScene.Revision();
        PollNeighborLoad();
        std::optional<PreparedNeighbors> cached;
        if(preparedNeighbors&&!preparedNeighbors->cells.empty()){
            m2::world::TerrainScene::NeighborPlan target;
            if(terrainScene.PlanNeighbor(worldX,worldY,target)&&target.revision==preparedNeighbors->plan.revision&&
               target.target==preparedNeighbors->plan.target){
                cached=std::move(preparedNeighbors);
                preparedNeighbors.reset();
                if(neighborJob)neighborJob->cancelled->store(true,std::memory_order_relaxed);
            }
        }
        if(!cached){
            const auto& center=terrainScene.Center();
            const auto x=std::int64_t(worldX)-center.baseX;
            const auto y=std::int64_t(worldY)-center.baseY;
            const auto size=m2::world::MapTerrain::CellSize;
            if(x<0||y<0||x/size!=center.cellX||y/size!=center.cellY)CancelNeighborLoad();
        }
        const auto read=TerrainReader();
        const auto readWater=WaterReader();
        auto water=readWater;
        if(cached){
            water=[&cached,&readWater](const m2::world::TerrainData& cell,m2::world::WaterCell& out,std::string& error){
                auto node=cached->water.extract({cell.cellX,cell.cellY});
                if(node.empty())return readWater(cell,out,error);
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
        const bool partial=cached&&cached->cells.size()<cached->plan.missing.size();
        const bool updated=cached?
            terrainScene.UpdatePrepared(cached->plan,std::move(cached->cells),worldX,worldY,terrainError,check,read):
            terrainScene.Update(read,worldX,worldY,terrainError,check);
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
            for(auto& entry:cached->resources)records.merge(entry.second);
            ++neighborHits;
            if(partial)++neighborPartialCpuHits;
            neighborPartialReusedBytes+=reusedBytes;
            if(cached->uploaded==cached->plan.missing.size())++neighborGpuHits;
        }
        ++sceneCellChanges;
        worldWalkTest={};worldSeamTest={};seamSearchAttempted=walkSearchAttempted=false;
        Report();WorldReport();
        return true;
    }
