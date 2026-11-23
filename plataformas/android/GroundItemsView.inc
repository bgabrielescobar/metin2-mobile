// Server-owned ground items rendered with their original static drop models.
    void ClearGroundView(){
        groundView.Destroy();groundModels.clear();groundCatalog.clear();groundAttempted.clear();groundFallback.clear();groundError.clear();groundManifestSha.clear();
        groundVisible=groundCulled=groundUnsupported=groundBudgetCulls=groundLoadFailures=0;
    }
    bool LoadGroundCatalog(){
        ClearGroundView();std::vector<std::uint8_t> bytes;
        if(!AssetBytes("drops/manifest.json",bytes,groundError,4*1024*1024))return false;
        rapidjson::Document data;data.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        const auto fail=[this](){groundError="Catálogo de drops inválido";groundModels.clear();groundCatalog.clear();groundFallback.clear();return false;};
        const auto hex=[](const std::string& value){return value.size()==16&&std::all_of(value.begin(),value.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});};
        if(data.HasParseError()||!data.IsObject()||!data.HasMember("format")||!data["format"].IsString()||std::string(data["format"].GetString())!="m2ground-items-v1"||
           !data.HasMember("models")||!data["models"].IsObject()||data["models"].MemberCount()<2||data["models"].MemberCount()>256||
           !data.HasMember("items")||!data["items"].IsArray()||data["items"].Size()<2||data["items"].Size()>20000||
           !data.HasMember("fallback")||!data["fallback"].IsString())return fail();
        for(auto entry=data["models"].MemberBegin();entry!=data["models"].MemberEnd();++entry){
            const std::string key=entry->name.GetString();const auto& row=entry->value;
            if(!hex(key)||!row.IsObject()||!row.HasMember("package")||!row["package"].IsString()||!row.HasMember("file")||!row["file"].IsString()||
               !row.HasMember("minimum")||!row["minimum"].IsArray()||row["minimum"].Size()!=3||!row.HasMember("maximum")||!row["maximum"].IsArray()||row["maximum"].Size()!=3)return fail();
            const std::string package=row["package"].GetString(),file=row["file"].GetString();
            if((package!="drops"&&package!="weapons")||file!="models/"+key+".m2model")return fail();
            GroundAsset asset;asset.package=package;asset.file=file;
            for(unsigned axis=0;axis<3;++axis){
                if(!row["minimum"][axis].IsNumber()||!row["maximum"][axis].IsNumber())return fail();
                asset.minimum[axis]=row["minimum"][axis].GetFloat();asset.maximum[axis]=row["maximum"][axis].GetFloat();
                if(!std::isfinite(asset.minimum[axis])||!std::isfinite(asset.maximum[axis])||asset.minimum[axis]>asset.maximum[axis])return fail();
            }
            if(!groundModels.emplace(key,asset).second)return fail();
        }
        groundFallback=data["fallback"].GetString();if(!groundModels.count(groundFallback))return fail();
        for(const auto& row:data["items"].GetArray()){
            if(!row.IsObject()||!row.HasMember("vnum")||!row["vnum"].IsUint()||!row["vnum"].GetUint()||!row.HasMember("model")||!row["model"].IsString())return fail();
            const std::string key=row["model"].GetString();if(!groundModels.count(key)||!groundCatalog.emplace(row["vnum"].GetUint(),key).second)return fail();
        }
        if(!groundCatalog.count(1)||!groundView.SetLighting(characterLight)){groundError="Recursos o luz original de drops inválidos";return false;}
        groundManifestSha=Hash(bytes.data(),bytes.size());return true;
    }
    bool LoadGroundModel(const std::string& key){
        if(groundView.HasModel("drop_"+key))return true;
        if(!groundAttempted.insert(key).second)return false;
        const auto found=groundModels.find(key);if(found==groundModels.end())return false;
        const auto& asset=found->second;std::vector<std::uint8_t> bytes;m2::model::ModelData model;
        if(!AssetBytes(asset.package+"/"+asset.file,bytes,groundError,16*1024*1024)||!m2::model::DecodeModel(bytes.data(),bytes.size(),model,groundError,16*1024*1024)){
            ++groundLoadFailures;return false;
        }
        ActorView::Clips clips;clips.emplace_back("idle",std::move(model));const std::string root=asset.package;
        const auto textures=[this,root](const std::string& name,std::vector<std::uint8_t>& data,std::string& error){
            if(name.rfind("textures/",0)!=0||name.find("..")!=name.npos||name.find('\\')!=name.npos||name.find(':')!=name.npos){error="Textura de drop incompatible";return false;}
            return AssetBytes(root+"/"+name,data,error,16*1024*1024);
        };
        if(!groundView.AddModel("drop_"+key,clips,textures,groundError)){++groundLoadFailures;return false;}
        return true;
    }
    void DrawGroundItems(){
        groundVisible=groundCulled=groundUnsupported=groundBudgetCulls=0;const auto& terrain=terrainScene.Center();
        struct Candidate{const m2::net::GroundItem* item;const GroundAsset* asset;std::string key;float x,y,z,distance;};
        std::vector<Candidate> candidates;
        for(const auto& row:game.GroundItems().items){
            const auto& item=row.second;const auto found=groundCatalog.find(item.vnum);const std::string key=found==groundCatalog.end()?groundFallback:found->second;
            const auto asset=groundModels.find(key);if(asset==groundModels.end()){++groundUnsupported;continue;}
            const float x=float(item.x-terrain.baseX),y=float(item.y-terrain.baseY),distance=std::hypot(x-localPosition.x,y-localPosition.y);float z=0;
            if(distance>5500||!WorldHeight(x,y,z)){++groundCulled;continue;}z+=10;
            const m2::world::ActorPickCandidate bounds{item.vid,{x,-y,z},asset->second.minimum,asset->second.maximum,0,true};
            if(!m2::world::ActorIntersectsFrustum(terrainView.WorldToClip(),bounds)){++groundCulled;continue;}
            candidates.push_back({&item,&asset->second,key,x,y,z,distance});
        }
        std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){return a.distance==b.distance?a.item->vid<b.item->vid:a.distance<b.distance;});
        for(const auto& candidate:candidates){
            if(groundVisible>=64){++groundBudgetCulls;continue;}
            if(!LoadGroundModel(candidate.key))continue;const auto tint=ActorTint(candidate.x,candidate.y);
            if(groundView.Draw("drop_"+candidate.key,"idle",terrainView.WorldToClip(),{candidate.x,-candidate.y,candidate.z},0,0,width,height,false,tint)){CountActorTint(tint);++groundVisible;}
        }
    }
    void GroundItemDiagnostics(std::ostringstream& out)const{
        out<<",\"ground_models_loaded\":"<<groundView.Stats().models<<",\"ground_visible\":"<<groundVisible<<",\"ground_draws\":"<<groundView.Stats().draws
           <<",\"ground_culled\":"<<groundCulled<<",\"ground_budget_culls\":"<<groundBudgetCulls<<",\"ground_unsupported\":"<<groundUnsupported
           <<",\"ground_load_failures\":"<<groundLoadFailures<<",\"ground_gpu_bytes\":"<<groundView.Stats().totalBytes
           <<",\"ground_catalog_models\":"<<groundModels.size()<<",\"ground_catalog_items\":"<<groundCatalog.size()<<",\"ground_manifest_sha256\":"<<Quote(groundManifestSha)
           <<",\"ground_render_error\":"<<Quote(groundError);
    }
