    using ActorShadowCells=std::map<m2::world::TerrainScene::CellKey,std::vector<std::uint8_t>>;
    struct PreparedActorShadows {
        ActorShadowCells cells;
        std::string digest;
    };
    static bool ReadActorShadowCell(AAssetManager* manager,const m2::world::TerrainData& cell,
                                    std::vector<std::uint8_t>& bytes,std::string& error,
                                    const std::atomic_bool* cancelled=nullptr){
        char code[16];std::snprintf(code,sizeof(code),"%03u%03u",cell.cellX,cell.cellY);
        return ReadAssetBytes(manager,"actor-shadows/cells/"+cell.mapName+"/"+code+".raw",
                              bytes,error,m2::world::ActorShadowMapBytes,cancelled)&&
            m2::world::DecodeActorShadowMap(bytes.data(),bytes.size(),error);
    }
    bool PrepareActorShadowWindow(const m2::world::TerrainScene::CellRefs& window,ActorShadowCells& next,
                                  ActorShadowCells* prepared,std::string& error){
        auto* manager=activity?activity->assetManager:nullptr;
        for(const auto& [key,cell]:window){
            if(actorShadowMap==cell->mapName&&actorShadowCells.count(key))continue;
            if(prepared){
                auto node=prepared->extract(key);
                if(node.empty()){error="Falta el tinte de una celda precargada";return false;}
                next.insert(std::move(node));
            }else if(!ReadActorShadowCell(manager,*cell,next[key],error))return false;
        }
        return true;
    }
    void PublishActorShadowWindow(ActorShadowCells& next){
        for(const auto& [key,cell]:terrainScene.Cells()){
            if(!next.count(key))next.insert(actorShadowCells.extract(key));
        }
        actorShadowCells.swap(next);
    }
    static bool ReadActorShadows(AAssetManager* manager,const m2::world::TerrainScene& scene,
                                 PreparedActorShadows& prepared,std::string& error,
                                 const std::atomic_bool* cancelled=nullptr){
        std::vector<std::uint8_t> bytes;
        if(!ReadAssetBytes(manager,"actor-shadows/manifest.json",bytes,error,256*1024,cancelled))return false;
        prepared.digest=Hash(bytes.data(),bytes.size());
        const auto& map=scene.Center().mapName;
        rapidjson::Document catalog;
        catalog.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(catalog.HasParseError()||!catalog.IsObject()||!catalog.HasMember("format")||!catalog["format"].IsString()||
           std::string_view(catalog["format"].GetString())!="m2actor-shadow-v1"||
           !catalog.HasMember("maps")||!catalog["maps"].IsObject()||!catalog["maps"].HasMember(map.c_str())){
            error="Catálogo de sombras de actores incompatible";
            return false;
        }
        for(const auto& [key,cell]:scene.Cells()){
            if(!ReadActorShadowCell(manager,cell,prepared.cells[key],error,cancelled))return false;
        }
        return true;
    }
    void PublishActorShadows(PreparedActorShadows prepared){
        actorShadowCells=std::move(prepared.cells);
        actorShadowSha=std::move(prepared.digest);
        actorShadowMap=terrainScene.Center().mapName;
        actorShadowLocalTint={1,1,1};actorShadowTintedDraws=0;
    }
    bool PrepareActorShadows(){
        PreparedActorShadows prepared;
        if(!ReadActorShadows(activity?activity->assetManager:nullptr,terrainScene,prepared,terrainError))return false;
        PublishActorShadows(std::move(prepared));
        return true;
    }
    std::array<float,3> ActorTint(float mapX,float mapY)const{
        unsigned cellX=0,cellY=0;float localX=0,localY=0;
        if(!m2::world::ActorShadowCell(mapX,mapY,cellX,cellY,localX,localY))return {1,1,1};
        const auto found=actorShadowCells.find({cellX,cellY});if(found==actorShadowCells.end())return {1,1,1};
        return m2::world::ActorShadowTint(found->second.data(),found->second.size(),localX,localY);
    }
    void CountActorTint(const std::array<float,3>& tint){
        if(std::any_of(tint.begin(),tint.end(),[](float channel){return channel<.9999f;}))++actorShadowTintedDraws;
    }
    std::string ActorShadowReport()const{
        std::ostringstream out;out<<",\"actor_shadow_ready\":"<<(!actorShadowSha.empty()&&actorShadowCells.size()==terrainScene.Cells().size()?"true":"false")
           <<",\"actor_shadow_manifest\":"<<Quote(actorShadowSha)<<",\"actor_shadow_map\":"<<Quote(actorShadowMap)
           <<",\"actor_shadow_cells\":"<<actorShadowCells.size()<<",\"actor_shadow_cpu_bytes\":"<<actorShadowCells.size()*m2::world::ActorShadowMapBytes
           <<",\"actor_shadow_tinted_draws\":"<<actorShadowTintedDraws<<",\"actor_shadow_local_tint\":["<<actorShadowLocalTint[0]<<','<<actorShadowLocalTint[1]<<','<<actorShadowLocalTint[2]<<']';return out.str();
    }
