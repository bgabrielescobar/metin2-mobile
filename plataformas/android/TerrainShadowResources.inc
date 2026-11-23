    bool PrepareTerrainShadows() {
        std::vector<std::uint8_t> bytes;if(!AssetBytes("terrain-shadows/manifest.json",bytes,terrainError,1024*1024))return false;
        const auto digest=Hash(bytes.data(),bytes.size());const auto name=terrainScene.Center().mapName;
        rapidjson::Document d;d.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(d.HasParseError()||!d.IsObject()||!d.HasMember("format")||!d["format"].IsString()||std::string(d["format"].GetString())!="m2terrain-shadow-v1"||!d.HasMember("maps")||!d["maps"].IsObject()||!d["maps"].HasMember(name.c_str())){terrainError="Catálogo de sombras incompatible";return false;}
        m2::world::TerrainShadowLight background,character;
        if(!AssetBytes("terrain-shadows/"+name+".m2shadow",bytes,terrainError,84)||!m2::world::DecodeTerrainShadow(bytes.data(),bytes.size(),background,terrainError)||
           !AssetBytes("terrain-shadows/"+name+".character.m2shadow",bytes,terrainError,84)||!m2::world::DecodeTerrainShadow(bytes.data(),bytes.size(),character,terrainError))return false;
        const auto reader=[this](const m2::world::TerrainData& cell,m2::assets::DecodedTexture& out,std::string& error){
            char code[16];std::snprintf(code,sizeof(code),"%03u%03u",cell.cellX,cell.cellY);std::vector<std::uint8_t> b;
            return AssetBytes("terrain-shadows/cells/"+cell.mapName+"/"+code+".dds",b,error,1024*1024)&&m2::assets::DecodeTexture(b.data(),b.size(),out,error,256*256*4);
        };
        if(!terrainView.SetShadows(terrainScene,background,reader,terrainError))return false;
        backgroundLight=background;characterLight=character;terrainShadowSha=digest;terrainShadowMap=name;return true;
    }
