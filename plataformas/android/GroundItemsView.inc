// Server-owned ground items rendered with their original static drop models.
    static constexpr unsigned MaxGroundDraws=64;
    struct GroundLoadResult {
        ActorView::PreparedModel model;
        std::string error;
        bool ready=false;
    };
    struct GroundLoadJob {
        std::string key;
        std::shared_ptr<std::atomic_bool> cancelled;
        std::future<GroundLoadResult> result;
    };
    struct GroundCandidate {
        const m2::net::GroundItem* item;
        const std::string* modelKey;
        float x,y,z,distance;
    };
    std::optional<GroundLoadJob> groundLoadJob;
    std::unique_ptr<ActorView::PendingUpload> groundUpload;
    std::uint64_t groundLoads=0,groundLoadDiscarded=0;
    std::uint64_t groundUploadSliced=0;

    void ReapCancelledGroundLoad(){
        if(groundLoadJob&&groundLoadJob->cancelled->load(std::memory_order_relaxed)&&
           groundLoadJob->result.wait_for(std::chrono::seconds(0))==std::future_status::ready)
            groundLoadJob.reset();
    }
    void JoinGroundLoad(){
        groundUpload.reset();
        if(!groundLoadJob)return;
        groundLoadJob->cancelled->store(true,std::memory_order_relaxed);
        groundLoadJob.reset();
    }
    void ResetGroundModels(){
        if(groundLoadJob)groundLoadJob->cancelled->store(true,std::memory_order_relaxed);
        ReapCancelledGroundLoad();
        groundUpload.reset();
        groundView.Destroy();groundUnavailable.clear();groundRetry.clear();groundError.clear();
        groundVisible=groundCulled=groundUnsupported=groundBudgetCulls=groundLoadFailures=0;
        groundLoads=groundLoadDiscarded=groundUploadSliced=0;
    }
    void ClearGroundView(){
        ResetGroundModels();
        groundModels.clear();groundCatalog.clear();groundFallback.clear();groundManifestSha.clear();
    }
    static bool ReadGroundCatalog(AAssetManager* manager,PreparedGroundCatalog& prepared,
                                  std::string& failure,const std::atomic_bool& cancelled){
        std::vector<std::uint8_t> bytes;
        if(!ReadAssetBytes(manager,"drops/manifest.json",bytes,failure,4*1024*1024,&cancelled))return false;
        rapidjson::Document data;data.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        const auto fail=[&](){failure="Catálogo de drops inválido";return false;};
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
            if(!prepared.models.emplace(key,asset).second)return fail();
        }
        prepared.fallback=data["fallback"].GetString();if(!prepared.models.count(prepared.fallback))return fail();
        for(const auto& row:data["items"].GetArray()){
            if(cancelled.load(std::memory_order_relaxed))return false;
            if(!row.IsObject()||!row.HasMember("vnum")||!row["vnum"].IsUint()||!row["vnum"].GetUint()||!row.HasMember("model")||!row["model"].IsString())return fail();
            const std::string key=row["model"].GetString();if(!prepared.models.count(key)||!prepared.items.emplace(row["vnum"].GetUint(),key).second)return fail();
        }
        if(!prepared.items.count(1)){failure="Falta el modelo de Yang en el catálogo de drops";return false;}
        prepared.manifestSha=Hash(bytes.data(),bytes.size());return true;
    }
    bool InstallGroundCatalog(PreparedGroundCatalog&& prepared){
        ClearGroundView();
        if(!groundView.SetLighting(characterLight)){
            groundError="Luz original de drops inválida";
            return false;
        }
        groundModels=std::move(prepared.models);
        groundCatalog=std::move(prepared.items);
        groundFallback=std::move(prepared.fallback);
        groundManifestSha=std::move(prepared.manifestSha);
        return true;
    }
    static GroundLoadResult PrepareGroundModel(AAssetManager* manager,const GroundAsset& asset,const std::atomic_bool& cancelled){
        GroundLoadResult result;
        constexpr std::size_t MeshLimit=16u*1024u*1024u;
        ActorView::Clips clips;
        clips.emplace_back("idle",m2::model::ModelData{});
        {
            std::vector<std::uint8_t> bytes;
            if(!ReadAssetBytes(manager,asset.package+"/"+asset.file,bytes,result.error,MeshLimit,&cancelled)||
               !m2::model::DecodeModel(bytes.data(),bytes.size(),clips.front().second,result.error,MeshLimit,&cancelled))return result;
        }
        const auto textures=[manager,&asset,&cancelled](const std::string& name,std::vector<std::uint8_t>& data,std::string& error){
            if(name.rfind("textures/",0)!=0||name.find("..")!=name.npos||name.find('\\')!=name.npos||name.find(':')!=name.npos){
                error="Textura de drop incompatible";
                return false;
            }
            return ReadAssetBytes(manager,asset.package+"/"+name,data,error,ActorView::MaxTextureBytes,&cancelled);
        };
        result.ready=ActorView::PrepareModel(std::move(clips),textures,result.model,result.error,0,cancelled);
        return result;
    }
    void FailGroundLoad(const std::string& key,const std::string& error,bool retryable){
        ++groundLoadFailures;
        groundError=key+": "+(error.empty()?"No se pudo cargar el modelo del objeto.":error);
        if(retryable)groundRetry[key]=std::chrono::steady_clock::now()+std::chrono::seconds(2);
        else groundUnavailable.insert(key);
    }
    void PublishGroundModel(const std::string& key){
        ++groundLoads;
        groundRetry.erase(key);
    }
    void UpdateGroundLoads(const std::vector<GroundCandidate>& candidates,const m2fxgl::State& worldEntry){
        if(groundLoadJob&&groundLoadJob->result.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
        ReapCancelledGroundLoad();
        if((groundLoadJob||groundUpload)&&DeferModelUpload(ModelUpload::Ground))return;
        std::set<std::string> keep;
        unsigned residentDraws=0;
        const auto now=std::chrono::steady_clock::now();
        for(const auto& candidate:candidates){
            const auto& key=*candidate.modelKey;
            auto viewKey="drop_"+key;
            if(groundView.HasModel(viewKey)){
                groundView.MarkNeeded(viewKey);
                keep.insert(std::move(viewKey));
                if(++residentDraws==MaxGroundDraws)break;
                continue;
            }
            if(groundUpload){
                if(groundUpload->Key()!=viewKey)continue;
                std::string error;
                const auto progress=StepStreamedModel(ModelUpload::Ground,groundView,*groundUpload,error,&worldEntry);
                if(progress!=ActorView::UploadProgress::Pending){
                    groundUpload.reset();
                    if(progress==ActorView::UploadProgress::Complete)PublishGroundModel(key);
                    else FailGroundLoad(key,error,false);
                }
                return;
            }
            if(groundLoadJob){
                if(groundLoadJob->key!=key)continue;
                auto job=std::move(*groundLoadJob);
                groundLoadJob.reset();
                try{
                    auto result=job.result.get();
                    bool retryable=false;
                    if(result.ready&&result.model.TransferBytes()>StreamedTransferBytesPerTurn){
                        groundUpload=BeginStreamedModel(ModelUpload::Ground,groundView,viewKey,std::move(result.model),
                            result.error,keep,&retryable);
                        if(groundUpload)++groundUploadSliced;
                        else FailGroundLoad(key,result.error,retryable);
                    }else if(result.ready&&UploadStreamedModel(ModelUpload::Ground,groundView,viewKey,
                                                               std::move(result.model),result.error,keep,&retryable)){
                        PublishGroundModel(key);
                    }else FailGroundLoad(key,result.error,retryable);
                }catch(const std::exception& cause){
                    FailGroundLoad(key,cause.what(),true);
                }
                return;
            }
            if(groundUnavailable.count(key))continue;
            const auto retry=groundRetry.find(key);
            if(retry!=groundRetry.end()&&now<retry->second)continue;
            RequestModelPreparation(ModelUpload::Ground,[this,key]{StartGroundPreparation(key);});
            return;
        }
        if(groundLoadJob||groundUpload){
            groundLoadJob.reset();
            groundUpload.reset();
            ++groundLoadDiscarded;
        }
    }
    void StartGroundPreparation(const std::string& key){
        try{
            GroundLoadJob job;
            job.key=key;
            job.cancelled=std::make_shared<std::atomic_bool>(false);
            job.result=std::async(std::launch::async,
                [manager=activity?activity->assetManager:nullptr,asset=groundModels.at(key),cancelled=job.cancelled]{
                    return PrepareGroundModel(manager,asset,*cancelled);
                });
            groundLoadJob.emplace(std::move(job));
        }catch(const std::exception& cause){
            FailGroundLoad(key,cause.what(),true);
        }
    }
    std::vector<GroundCandidate> CollectGroundItems(){
        groundVisible=groundCulled=groundUnsupported=groundBudgetCulls=0;
        std::vector<GroundCandidate> candidates;
        if(game.GetState()!=m2::net::GameState::World||!terrainScene.Ready())return candidates;
        const auto& terrain=terrainScene.Center();
        bool loadWanted=!groundLoadJob||groundLoadJob->cancelled->load(std::memory_order_relaxed);
        for(const auto& row:game.GroundItems().items){
            const auto& item=row.second;const auto found=groundCatalog.find(item.vnum);
            const auto& key=found==groundCatalog.end()?groundFallback:found->second;
            if(!loadWanted)loadWanted=key==groundLoadJob->key;
            const auto asset=groundModels.find(key);if(asset==groundModels.end()){++groundUnsupported;continue;}
            const float x=float(item.x-terrain.baseX),y=float(item.y-terrain.baseY),distance=std::hypot(x-localPosition.x,y-localPosition.y);float z=0;
            if(distance>5500||!WorldHeight(x,y,z)){++groundCulled;continue;}z+=10;
            const m2::world::ActorPickCandidate bounds{item.vid,{x,-y,z},asset->second.minimum,asset->second.maximum,0,true};
            if(!m2::world::ActorIntersectsFrustum(terrainView.WorldToClip(),bounds)){++groundCulled;continue;}
            candidates.push_back({&item,&key,x,y,z,distance});
        }
        if(!loadWanted)CancelUnneededPreparation(ModelUpload::Ground,*groundLoadJob->cancelled);
        std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){return a.distance==b.distance?a.item->vid<b.item->vid:a.distance<b.distance;});
        return candidates;
    }
    void DrawGroundItems(const std::vector<GroundCandidate>& candidates,const m2fxgl::State& worldEntry){
        struct DrawModel {
            std::string key;
            std::optional<CharacterView::PreparedPose> pose;
        };
        std::map<std::string_view,DrawModel> models;
        std::optional<CharacterView::DrawPass> pass;
        for(const auto& candidate:candidates){
            if(groundVisible>=MaxGroundDraws){++groundBudgetCulls;continue;}
            const auto [entry,inserted]=models.try_emplace(std::string_view(*candidate.modelKey));
            auto& model=entry->second;
            if(inserted){
                model.key="drop_"+*candidate.modelKey;
                model.pose=groundView.PrepareAnimation(model.key,"idle",0,false,nullptr);
            }
            if(!model.pose)continue;
            if(!pass)pass.emplace(width,height,&worldEntry);
            const auto tint=ActorTint(candidate.x,candidate.y);
            if(groundView.DrawPrepared(model.key,*model.pose,terrainView.WorldToClip(),{candidate.x,-candidate.y,candidate.z},
                                       0,width,height,tint,nullptr,&*pass)){
                CountActorTint(tint);
                ++groundVisible;
            }
        }
    }
    void GroundItemDiagnostics(std::ostringstream& out)const{
        out<<",\"ground_models_loaded\":"<<groundView.Stats().models<<",\"ground_visible\":"<<groundVisible<<",\"ground_draws\":"<<groundView.Stats().draws
           <<",\"ground_culled\":"<<groundCulled<<",\"ground_budget_culls\":"<<groundBudgetCulls<<",\"ground_unsupported\":"<<groundUnsupported
           <<",\"ground_load_failures\":"<<groundLoadFailures<<",\"ground_gpu_bytes\":"<<groundView.Stats().totalBytes
           <<",\"ground_load_pending\":"<<(groundLoadJob&&!groundLoadJob->cancelled->load(std::memory_order_relaxed)?"true":"false")
           <<",\"ground_upload_pending\":"<<(groundUpload?"true":"false")<<",\"ground_upload_sliced\":"<<groundUploadSliced
           <<",\"ground_loads\":"<<groundLoads<<",\"ground_load_discarded\":"<<groundLoadDiscarded
           <<",\"ground_model_evictions\":"<<groundView.Stats().evictions
           <<",\"ground_catalog_models\":"<<groundModels.size()<<",\"ground_catalog_items\":"<<groundCatalog.size()<<",\"ground_manifest_sha256\":"<<Quote(groundManifestSha)
           <<",\"ground_render_error\":"<<Quote(groundError);
    }
