    struct TerrainLighting {
        m2::world::TerrainShadowLight background,character;
        std::string digest;
    };
    static bool ReadTerrainLighting(AAssetManager* manager,const std::string& map,TerrainLighting& out,
                                    std::string& error,const std::atomic_bool* cancelled=nullptr){
        std::vector<std::uint8_t> bytes;
        if(!ReadAssetBytes(manager,"terrain-shadows/manifest.json",bytes,error,1024*1024,cancelled))return false;
        out.digest=Hash(bytes.data(),bytes.size());
        rapidjson::Document catalog;
        catalog.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(catalog.HasParseError()||!catalog.IsObject()||!catalog.HasMember("format")||!catalog["format"].IsString()||
           std::string_view(catalog["format"].GetString())!="m2terrain-shadow-v1"||
           !catalog.HasMember("maps")||!catalog["maps"].IsObject()||!catalog["maps"].HasMember(map.c_str())){
            error="Catálogo de sombras incompatible";
            return false;
        }
        return ReadAssetBytes(manager,"terrain-shadows/"+map+".m2shadow",bytes,error,84,cancelled)&&
            m2::world::DecodeTerrainShadow(bytes.data(),bytes.size(),out.background,error)&&
            ReadAssetBytes(manager,"terrain-shadows/"+map+".character.m2shadow",bytes,error,84,cancelled)&&
            m2::world::DecodeTerrainShadow(bytes.data(),bytes.size(),out.character,error);
    }
    static TerrainView::ShadowReader TerrainShadowReader(AAssetManager* manager,const std::atomic_bool* cancelled=nullptr){
        return [manager,cancelled](const m2::world::TerrainData& cell,m2::assets::DecodedTexture& out,std::string& error){
            char code[16];std::snprintf(code,sizeof(code),"%03u%03u",cell.cellX,cell.cellY);
            std::vector<std::uint8_t> bytes;
            if(!ReadAssetBytes(manager,"terrain-shadows/cells/"+cell.mapName+"/"+code+".dds",bytes,error,1024*1024,cancelled)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),out,error,256*256*4,cancelled))return false;
            if(out.width!=256||out.height!=256){
                error="Mapa de sombra incompatible";
                return false;
            }
            return true;
        };
    }
    static bool ReadTerrainShadows(AAssetManager* manager,const m2::world::TerrainScene& scene,
                                   TerrainView::ShadowImages& images,std::string& error,const std::atomic_bool& cancelled){
        const auto read=TerrainShadowReader(manager,&cancelled);
        for(const auto& [key,cell]:scene.Cells()){
            if(!read(cell,images[key],error))return false;
        }
        return true;
    }
    void PublishTerrainLighting(TerrainLighting lighting){
        backgroundLight=lighting.background;
        characterLight=lighting.character;
        terrainShadowSha=std::move(lighting.digest);
        terrainShadowMap=terrainScene.Center().mapName;
    }
    bool PrepareTerrainShadows(){
        auto* manager=activity?activity->assetManager:nullptr;
        TerrainLighting lighting;
        if(!ReadTerrainLighting(manager,terrainScene.Center().mapName,lighting,terrainError)||
           !terrainView.SetShadows(terrainScene,lighting.background,TerrainShadowReader(manager),terrainError))return false;
        PublishTerrainLighting(std::move(lighting));
        return true;
    }
