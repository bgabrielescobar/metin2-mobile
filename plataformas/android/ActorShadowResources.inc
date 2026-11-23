    bool SyncActorShadows(){
        if(!terrainScene.Ready()){terrainError="No hay terreno para las sombras de actores";return false;}
        const auto& map=terrainScene.Center().mapName;std::map<std::pair<unsigned,unsigned>,std::vector<std::uint8_t>> next;
        for(const auto& [key,cell]:terrainScene.Cells()){
            if(const auto found=actorShadowCells.find(key);actorShadowMap==map&&found!=actorShadowCells.end()){next.emplace(key,found->second);continue;}
            char code[16];std::snprintf(code,sizeof(code),"%03u%03u",cell.cellX,cell.cellY);std::vector<std::uint8_t> bytes;
            if(!AssetBytes("actor-shadows/cells/"+map+"/"+code+".raw",bytes,terrainError,m2::world::ActorShadowMapBytes)||
               !m2::world::DecodeActorShadowMap(bytes.data(),bytes.size(),terrainError))return false;
            next.emplace(key,std::move(bytes));
        }
        actorShadowCells=std::move(next);actorShadowMap=map;return true;
    }
    bool PrepareActorShadows(){
        std::vector<std::uint8_t> bytes;if(!AssetBytes("actor-shadows/manifest.json",bytes,terrainError,256*1024))return false;
        const auto digest=Hash(bytes.data(),bytes.size());const auto& map=terrainScene.Center().mapName;
        rapidjson::Document d;d.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(d.HasParseError()||!d.IsObject()||!d.HasMember("format")||!d["format"].IsString()||std::string(d["format"].GetString())!="m2actor-shadow-v1"||
           !d.HasMember("maps")||!d["maps"].IsObject()||!d["maps"].HasMember(map.c_str())){terrainError="Catálogo de sombras de actores incompatible";return false;}
        actorShadowCells.clear();actorShadowMap.clear();actorShadowSha.clear();actorShadowLocalTint={1,1,1};actorShadowTintedDraws=0;
        if(!SyncActorShadows())return false;actorShadowSha=digest;return true;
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
