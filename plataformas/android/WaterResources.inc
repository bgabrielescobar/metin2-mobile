    static WaterView::CellReader WaterReader(AAssetManager* manager,const std::atomic_bool* cancelled=nullptr){
        return [manager,cancelled](const m2::world::TerrainData& cell,m2::world::WaterCell& out,std::string& error){
            char code[16];std::snprintf(code,sizeof(code),"%03u%03u",cell.cellX,cell.cellY);
            const auto prefix="world-water/cells/"+cell.mapName+"/"+code;
            std::vector<std::uint8_t> water,height;
            m2::world::WaterMap data;
            if(!ReadAssetBytes(manager,prefix+".wtr",water,error,17411,cancelled)||
               !ReadAssetBytes(manager,prefix+".height",height,error,131*131*2,cancelled)||
               !m2::world::DecodeWaterMap(water.data(),water.size(),data,error)||
               !m2::world::BuildWaterCell(data,height.data(),height.size(),cell.cellX,cell.cellY,cell.heightScale,out,error))return false;
            for(auto& vertex:out.vertices){
                const auto color=vertex.color;
                vertex.color=((color>>16)&255)|(color&0xff00)|((color&255)<<16)|(color&0xff000000);
            }
            return !cancelled||!cancelled->load(std::memory_order_relaxed);
        };
    }
    WaterView::CellReader WaterReader(){return WaterReader(activity?activity->assetManager:nullptr);}
    struct PreparedWater {
        WaterView::Frames frames;
        std::map<m2::world::TerrainScene::CellKey,m2::world::WaterCell> cells;
        std::string digest;
        float fogSplit=0;
        unsigned uploadedFrames=0;
        bool started=false,framesReady=false;
    };
    static bool ReadWater(AAssetManager* manager,const std::string& map,
                          const m2::world::TerrainScene::CellMap& cells,PreparedWater& prepared,
                          std::string& failure,const std::atomic_bool* cancelled=nullptr){
        std::vector<std::uint8_t> bytes;
        if(!ReadAssetBytes(manager,MapCatalog(map,"world-water"),bytes,failure,2*1024*1024,cancelled))return false;
        prepared.digest=Hash(bytes.data(),bytes.size());
        rapidjson::Document catalog;
        catalog.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(catalog.HasParseError()||!catalog.IsObject()||!catalog.HasMember("format")||!catalog["format"].IsString()||
           std::string_view(catalog["format"].GetString())!="m2water-v1"||
           !catalog.HasMember("maps")||!catalog["maps"].IsObject()||!catalog["maps"].HasMember(map.c_str())){
            failure="Catálogo de agua incompatible";
            return false;
        }
        const auto& row=catalog["maps"][map.c_str()];
        if(!row.IsObject()||!row.HasMember("fog_split")||!row["fog_split"].IsNumber()){
            failure="Distancia de agua incompatible";
            return false;
        }
        prepared.fogSplit=row["fog_split"].GetFloat();
        if(!std::isfinite(prepared.fogSplit)||prepared.fogSplit<=0||prepared.fogSplit>100000){
            failure="Distancia de agua inválida";
            return false;
        }
        constexpr auto size=WaterView::FrameSize;
        for(unsigned i=0;i<prepared.frames.size();++i){
            char name[48];std::snprintf(name,sizeof(name),"world-water/frames/%02u.dds",i+1);
            auto& frame=prepared.frames[i];
            if(!ReadAssetBytes(manager,name,bytes,failure,1024*1024,cancelled)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),frame,failure,WaterView::FrameBytes,cancelled))return false;
            if(frame.width!=size||frame.height!=size){
                failure="Fotograma original de agua incompatible";
                return false;
            }
        }
        const auto read=WaterReader(manager,cancelled);
        std::size_t bytesUsed=WaterView::TextureBytes;
        for(const auto& [key,cell]:cells){
            auto& mesh=prepared.cells[key];
            if(!read(cell,mesh,failure))return false;
            bytesUsed+=mesh.vertices.size()*sizeof(m2::world::WaterVertex);
            if(bytesUsed>WaterView::GpuBudget){
                failure="Ventana de agua fuera del presupuesto GPU";
                return false;
            }
        }
        return true;
    }
    MapInstallProgress StepWater(PreparedWater& prepared){
        if(!prepared.started){
            if(!waterView.Begin(terrainError))return MapInstallProgress::Failed;
            prepared.started=true;
            return MapInstallProgress::Pending;
        }
        if(prepared.uploadedFrames<WaterView::FrameCount){
            constexpr unsigned MaxFramesPerTurn=StreamedTransferBytesPerTurn/WaterView::FrameBytes;
            const auto count=std::min(MaxFramesPerTurn,WaterView::FrameCount-prepared.uploadedFrames);
            if(!waterView.UploadFrames(prepared.frames,count,terrainError))return MapInstallProgress::Failed;
            prepared.uploadedFrames+=count;
            waterPeakTransferBytes=std::max(waterPeakTransferBytes,count*WaterView::FrameBytes);
            return MapInstallProgress::Pending;
        }
        if(!prepared.framesReady){
            if(!waterView.FinishFrames(terrainError))return MapInstallProgress::Failed;
            prepared.framesReady=true;
            return MapInstallProgress::Pending;
        }
        if(!prepared.cells.empty()){
            const auto next=prepared.cells.begin();
            m2mapgl::TransferBudget budget{StreamedTransferBytesPerTurn,8};
            const auto progress=waterView.StepInitialCell(next->first,next->second,budget,terrainError);
            waterPeakTransferBytes=std::max(waterPeakTransferBytes,StreamedTransferBytesPerTurn-budget.bytes);
            if(progress==m2mapgl::Progress::Failed)return MapInstallProgress::Failed;
            if(progress==m2mapgl::Progress::Complete)prepared.cells.erase(next);
            return MapInstallProgress::Pending;
        }
        if(!waterView.PublishInitial(terrainScene,terrainError))return MapInstallProgress::Failed;
        waterSha=std::move(prepared.digest);
        waterMap=terrainScene.Center().mapName;
        waterFogSplit=prepared.fogSplit;
        return MapInstallProgress::Complete;
    }
    std::string WaterReport()const {
        std::ostringstream out;const auto& s=waterView.Stats();
        out<<",\"water_ready\":"<<(waterView.Ready()?"true":"false")<<",\"water_map\":"<<Quote(waterMap)<<",\"water_manifest_sha256\":"<<Quote(waterSha)
            <<",\"water_cells\":"<<s.cells<<",\"water_patches\":"<<s.patches<<",\"water_vertices\":"<<s.vertices<<",\"water_visible\":"<<s.visible<<",\"water_culled\":"<<s.culled
            <<",\"water_frames\":"<<s.frames<<",\"water_draws\":"<<s.draws<<",\"water_near_draws\":"<<s.nearDraws<<",\"water_far_draws\":"<<s.farDraws<<",\"water_fog_draws\":"<<s.fogDraws
            <<",\"water_frame\":"<<s.frame<<",\"water_frame_mask\":"<<s.frameMask<<",\"water_frame_changes\":"<<s.frameChanges<<",\"water_wave_height\":"<<waterAnimation.Pose().height<<",\"water_wave_transitions\":"<<waterAnimation.Pose().transitions
            <<",\"water_geometry_bytes\":"<<s.geometryBytes<<",\"water_texture_bytes\":"<<s.textureBytes<<",\"water_uploads\":"<<s.uploads<<",\"water_evictions\":"<<s.evictions<<",\"water_revision\":"<<s.revision<<",\"water_anisotropy\":"<<s.anisotropy;
        return out.str();
    }
