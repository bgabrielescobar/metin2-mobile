    WaterView::CellReader WaterReader() {
        return [this](const m2::world::TerrainData& cell,m2::world::WaterCell& out,std::string& error){
            char code[16];std::snprintf(code,sizeof(code),"%03u%03u",cell.cellX,cell.cellY);const auto prefix="world-water/cells/"+cell.mapName+"/"+code;
            std::vector<std::uint8_t> water,height;m2::world::WaterMap data;
            return AssetBytes(prefix+".wtr",water,error,17411)&&AssetBytes(prefix+".height",height,error,131*131*2)&&m2::world::DecodeWaterMap(water.data(),water.size(),data,error)&&m2::world::BuildWaterCell(data,height.data(),height.size(),cell.cellX,cell.cellY,cell.heightScale,out,error);
        };
    }
    bool PrepareWater() {
        std::vector<std::uint8_t> bytes;if(!AssetBytes("world-water/manifest.json",bytes,terrainError,2*1024*1024))return false;
        const auto digest=Hash(bytes.data(),bytes.size());rapidjson::Document d;d.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());const auto& map=terrainScene.Center().mapName;
        if(d.HasParseError()||!d.IsObject()||!d.HasMember("format")||!d["format"].IsString()||std::string(d["format"].GetString())!="m2water-v1"||!d.HasMember("maps")||!d["maps"].IsObject()||!d["maps"].HasMember(map.c_str())){terrainError="Catálogo de agua incompatible";return false;}
        const auto& row=d["maps"][map.c_str()];if(!row.IsObject()||!row.HasMember("fog_split")||!row["fog_split"].IsNumber()){terrainError="Distancia de agua incompatible";return false;}
        const float split=row["fog_split"].GetFloat();if(!std::isfinite(split)||split<=0||split>100000){terrainError="Distancia de agua inválida";return false;}
        const auto read=[this](const std::string& n,std::vector<std::uint8_t>& out,std::string& error){return AssetBytes("world-water/"+n,out,error,1024*1024);};
        if(!waterView.Begin(read,terrainError)||!waterView.Sync(terrainScene,WaterReader(),terrainError))return false;
        waterSha=digest;waterMap=map;waterFogSplit=split;return true;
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
