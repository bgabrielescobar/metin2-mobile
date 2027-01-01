// Original static weapon mesh transformed by the body's sampled equip bones.
    std::set<std::uint32_t> shamanWeapons,shamanFans;
    bool LoadShamanWeapons(){
        std::vector<std::uint8_t> bytes;
        std::string error;
        if(!AssetBytes("weapons/shaman.json",bytes,error,256*1024))return false;
        rapidjson::Document doc;
        doc.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(doc.HasParseError()||!doc.IsObject()||!doc.HasMember("format")||!doc["format"].IsString()||
           std::string(doc["format"].GetString())!="m2shaman-weapons-v1")return false;
        std::set<std::uint32_t> items,fans;
        for(const auto* kind:{"bells","fans"}){
            if(!doc.HasMember(kind)||!doc[kind].IsArray()||doc[kind].Empty()||doc[kind].Size()>20000)return false;
            for(const auto& entry:doc[kind].GetArray()){
                if(!entry.IsUint())return false;
                if(std::string_view(kind)=="fans")fans.insert(entry.GetUint());
                const auto weapon=weaponCatalog.find(entry.GetUint());
                if(weapon==weaponCatalog.end()||weapon->second.hands!=1||!items.insert(entry.GetUint()).second)return false;
            }
        }
        shamanWeapons=std::move(items);shamanFans=std::move(fans);
        return true;
    }
    bool LoadWeaponCatalog(){
        std::vector<std::uint8_t> bytes;std::string error;
        if(!AssetBytes("weapons/manifest.json",bytes,error,4*1024*1024))return false;
        rapidjson::Document d;d.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(d.HasParseError()||!d.IsObject()||!d.HasMember("format")||!d["format"].IsString()||std::string(d["format"].GetString())!="m2weapons-v1"||
            !d.HasMember("models")||!d["models"].IsObject()||d["models"].MemberCount()>512||!d.HasMember("items")||!d["items"].IsArray()||d["items"].Size()>20000)return false;
        weaponCatalog.clear();weaponModels.clear();shamanWeapons.clear();shamanFans.clear();
        const auto hex=[](const std::string& s){return s.size()==16&&std::all_of(s.begin(),s.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});};
        for(auto i=d["models"].MemberBegin();i!=d["models"].MemberEnd();++i){const std::string key=i->name.GetString();
            if(!hex(key)||!i->value.IsObject()||!i->value.HasMember("file")||!i->value["file"].IsString()||std::string(i->value["file"].GetString())!="models/"+key+".m2model")return false;
            weaponModels[key]=i->value["file"].GetString();}
        for(const auto& row:d["items"].GetArray()){
            if(!row.IsObject()||!row.HasMember("vnum")||!row["vnum"].IsUint()||!row["vnum"].GetUint()||!row.HasMember("model")||!row["model"].IsString()||
                !row.HasMember("hands")||!row["hands"].IsUint()||row["hands"].GetUint()<1||row["hands"].GetUint()>3)return false;
            const std::string key=row["model"].GetString();if(!weaponModels.count(key)||!weaponCatalog.emplace(row["vnum"].GetUint(),WeaponEntry{key,row["hands"].GetUint()}).second)return false;}
        if(!LoadShamanWeapons())
            __android_log_print(ANDROID_LOG_WARN,"M2Assets","Shaman weapon catalog unavailable");
        weaponManifestSha=Hash(bytes.data(),bytes.size());return true;
    }
    static bool ReadLocalWeaponTracks(AAssetManager* manager,unsigned race,const CharacterView::ClipModels& clips,
                                      WeaponTracks& tracks,std::string& error,const std::atomic_bool& cancelled){
        for(const auto& [clip,body]:clips){
            std::vector<std::uint8_t> bytes;m2::model::AttachmentPose data;
            if(!ReadAssetBytes(manager,"weapons/race"+std::to_string(race)+"/"+clip+".m2attach",
                               bytes,error,128032,&cancelled)||
               !m2::model::DecodeAttachment(bytes.data(),bytes.size(),data,error))return false;
            if(data.frames!=body.frameCount||std::abs(data.duration-body.duration)>0.00001f||std::abs(data.fps-body.fps)>0.00001f){
                error="El arma no coincide con la animación original";
                return false;
            }
            tracks.emplace(clip,std::move(data));
        }
        return true;
    }
    struct LocalWeaponResult {
        ActorView::PreparedModel model;
        std::string error;
        bool ready=false;
    };
    struct LocalWeaponJob {
        std::string key;
        std::shared_ptr<std::atomic_bool> cancelled;
        std::future<LocalWeaponResult> result;
    };
    std::optional<LocalWeaponJob> localWeaponJob;
    std::unique_ptr<ActorView::PendingUpload> localWeaponUpload;
    std::chrono::steady_clock::time_point localWeaponRetry{};
    bool localWeaponFailed=false;

    bool LocalWeaponEquipped()const{
        const auto* item=m2::net::FindInventoryItem(game.Inventory(),{1,274});
        return item&&item->vnum==weaponVnum&&weaponHands!=0;
    }
    const CharacterViewStats& LocalWeaponStats()const{
        static const CharacterViewStats empty;
        const auto* stats=weaponView.ModelStats(weaponKey);
        return stats?*stats:empty;
    }
    void ReapCancelledLocalWeapon(){
        if(localWeaponJob&&localWeaponJob->cancelled->load(std::memory_order_relaxed)&&
           localWeaponJob->result.wait_for(std::chrono::seconds(0))==std::future_status::ready)
            localWeaponJob.reset();
    }
    void CancelLocalWeaponLoad(){
        if(localWeaponJob)localWeaponJob->cancelled->store(true,std::memory_order_relaxed);
        ReapCancelledLocalWeapon();
        localWeaponUpload.reset();
    }
    void JoinLocalWeaponLoad(){
        CancelLocalWeaponLoad();
        localWeaponJob.reset();
    }
    void ResetLocalWeaponModel(){
        CancelLocalWeaponLoad();
        weaponView.Destroy();
        weaponKey.clear();
        localWeaponFailed=false;
        localWeaponRetry={};
    }
    void SyncLocalWeapon(){
        if(game.GetState()!=m2::net::GameState::World||!characterView.Ready())return;
        const auto* item=m2::net::FindInventoryItem(game.Inventory(),{1,274});
        const auto vnum=item?item->vnum:0;
        if(vnum==weaponVnum)return;
        weaponVnum=vnum;
        ++weaponChanges;
        const auto found=weaponCatalog.find(vnum);
        weaponHands=found==weaponCatalog.end()?0:found->second.hands;
        const auto next=weaponHands?WeaponModelKey(found->second):std::string{};
        if(next==weaponKey)return;
        ResetLocalWeaponModel();
        weaponError.clear();
        weaponKey=next;
    }
    void FailLocalWeapon(std::string error,bool retryable){
        weaponError=error.empty()?"No se pudo cargar el arma equipada.":std::move(error);
        if(retryable)localWeaponRetry=std::chrono::steady_clock::now()+std::chrono::seconds(2);
        else localWeaponFailed=true;
    }
    void UpdateLocalWeaponModel(){
        ReapCancelledLocalWeapon();
        if(localWeaponJob&&localWeaponJob->result.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
        if(!LocalWeaponEquipped()||localWeaponFailed||weaponView.HasModel(weaponKey))return;
        if(localWeaponUpload){
            if(DeferModelUpload(ModelUpload::LocalWeapon))return;
            const auto progress=StepStreamedModel(ModelUpload::LocalWeapon,weaponView,*localWeaponUpload,weaponError);
            if(progress==ActorView::UploadProgress::Pending)return;
            localWeaponUpload.reset();
            if(progress==ActorView::UploadProgress::Failed)FailLocalWeapon(weaponError,false);
            return;
        }
        if(localWeaponJob){
            if(DeferModelUpload(ModelUpload::LocalWeapon))return;
            auto job=std::move(*localWeaponJob);
            localWeaponJob.reset();
            if(job.key!=weaponKey||job.cancelled->load(std::memory_order_relaxed))return;
            try{
                auto result=job.result.get();
                if(!result.ready){FailLocalWeapon(std::move(result.error),false);return;}
                if(!weaponView.SetLighting(characterLight)){FailLocalWeapon("Luz Character original inválida",false);return;}
                bool retryable=false;
                if(result.model.TransferBytes()>StreamedTransferBytesPerTurn){
                    localWeaponUpload=BeginStreamedModel(ModelUpload::LocalWeapon,weaponView,weaponKey,
                        std::move(result.model),weaponError,{},&retryable);
                    if(!localWeaponUpload)FailLocalWeapon(weaponError,retryable);
                }else if(!UploadStreamedModel(ModelUpload::LocalWeapon,weaponView,weaponKey,
                           std::move(result.model),weaponError,{},&retryable))FailLocalWeapon(weaponError,retryable);
            }catch(const std::exception& cause){
                FailLocalWeapon(cause.what(),true);
            }
            return;
        }
        if(std::chrono::steady_clock::now()<localWeaponRetry)return;
        const auto entry=weaponCatalog.find(weaponVnum);
        if(entry==weaponCatalog.end())return;
        const auto file=weaponModels.find(entry->second.key);
        if(file==weaponModels.end()){FailLocalWeapon("Falta la malla del arma equipada.",false);return;}
        RequestModelPreparation(ModelUpload::LocalWeapon,[this,file=file->second]{
            try{
                LocalWeaponJob job;
                job.key=weaponKey;
                job.cancelled=std::make_shared<std::atomic_bool>(false);
                job.result=std::async(std::launch::async,
                    [manager=activity?activity->assetManager:nullptr,file,cancelled=job.cancelled]{
                        LocalWeaponResult result;
                        result.ready=PrepareWeaponModel(manager,file,ActorView::DefaultGpuBudget,*cancelled,result.model,result.error);
                        return result;
                    });
                localWeaponJob.emplace(std::move(job));
            }catch(const std::exception& cause){
                FailLocalWeapon(cause.what(),true);
            }
        });
    }
    static bool ReadWeaponMesh(AAssetManager* manager,const std::string& file,m2::model::ModelData& model,
                               std::string& error,const std::atomic_bool* cancelled){
        std::vector<std::uint8_t> bytes;
        return ReadAssetBytes(manager,"weapons/"+file,bytes,error,16*1024*1024,cancelled)&&
            m2::model::DecodeModel(bytes.data(),bytes.size(),model,error,16*1024*1024,cancelled);
    }
    static CharacterView::TextureReader WeaponTextures(AAssetManager* manager,const std::atomic_bool* cancelled){
        return [manager,cancelled](const std::string& name,std::vector<std::uint8_t>& data,std::string& error){
            if(name.rfind("textures/",0)!=0||name.find("..")!=name.npos||name.find('\\')!=name.npos||name.find(':')!=name.npos){error="Textura de arma incompatible";return false;}
            return ReadAssetBytes(manager,"weapons/"+name,data,error,ActorView::MaxTextureBytes,cancelled);};
    }
    static bool PrepareWeaponModel(AAssetManager* manager,const std::string& file,std::uint64_t budget,
        const std::atomic_bool& cancelled,ActorView::PreparedModel& model,std::string& error){
        ActorView::Clips clips;
        clips.emplace_back("idle",m2::model::ModelData{});
        return ReadWeaponMesh(manager,file,clips.front().second,error,&cancelled)&&
               ActorView::PrepareModel(std::move(clips),WeaponTextures(manager,&cancelled),model,error,0,cancelled,budget);
    }
    bool SampleWeaponAttachment(unsigned hand,const m2::model::FrameSample& frame,m2::model::Matrix4& local,
                                const CharacterView::PreparedPose* prepared=nullptr)const {
        const bool skeletal=prepared?prepared->SampleHand(hand,local):
            characterView.SampleSkeletalAttachment(modelSeconds,frame,hand,local);
        if(skeletal)return true;
        const auto clip=weaponTracks.find(characterView.CurrentAnimation());
        if(clip==weaponTracks.end()||!m2::model::SampleAttachment(clip->second,frame,hand,local))return false;
        m2::model::FrameSample previous;
        float weight=0;
        const bool blending=prepared?prepared->SampleTransition(previous,weight):
            characterView.SampleTransition(modelSeconds,previous,weight);
        if(blending){
            const auto prior=weaponTracks.find(characterView.PreviousAnimation());
            m2::model::Matrix4 start;
            if(prior!=weaponTracks.end()&&m2::model::SampleAttachment(prior->second,previous,hand,start)){
                local=m2::model::BlendAttachment(start,local,1.f-weight);
            }
        }
        return true;
    }
    LocalWeaponFrame SampleLocalWeaponFrame(const LocalRenderPose& pose,const CharacterView::PreparedPose& animation,
                                            const std::string& mountedGait={})const{
        LocalWeaponFrame frame;
        if(!weaponView.HasModel(weaponKey)||weaponTracks.size()<3||!LocalWeaponEquipped())return frame;
        const auto& sample=animation.Sample();
        frame.sampledFrame=sample.first;
        for(unsigned hand=0;hand<2;++hand)if(weaponHands&(1u<<hand)){
            m2::model::Matrix4 local;
            if(!mountedGait.empty()){
                const auto track=weaponTracks.find("ride_"+mountedGait);
                if(track==weaponTracks.end()||!m2::model::SampleAttachment(track->second,sample,hand,local))continue;
            }else if(!SampleWeaponAttachment(hand,sample,local,&animation))continue;
            frame.attachments[frame.count++]=pose.tilt?m2::model::ComposeAttachment(*pose.tilt,local):local;
        }
        return frame;
    }
    void DrawWeapon(const LocalRenderPose& pose,const LocalWeaponFrame& frame,const CharacterView::DrawPass& pass){
        if(!frame.count)return;
        weaponView.SetFog(fogEnvironment);
        for(std::size_t i=0;i<frame.count;++i){
            if(weaponView.DrawAttached(weaponKey,terrainView.WorldToClip(),pose.position,pose.heading,frame.attachments[i],
                                       width,height,actorShadowLocalTint,&pass)){
                ++weaponDraws;
                weaponFrame=frame.sampledFrame;
                CountActorTint(actorShadowLocalTint);
            }
        }
    }
    void WeaponDiagnostics(std::ostringstream& out)const {
        out<<",\"weapon_vnum\":"<<(weaponVnum==~0u?0:weaponVnum)<<",\"weapon_loaded\":"<<(weaponView.HasModel(weaponKey)?"true":"false")
           <<",\"weapon_load_pending\":"<<((localWeaponJob||localWeaponUpload)?"true":"false")<<",\"weapon_load_error\":"<<Quote(weaponError)
           <<",\"weapon_hands\":"<<weaponHands<<",\"weapon_draws\":"<<weaponDraws<<",\"weapon_changes\":"<<weaponChanges<<",\"weapon_frame\":"<<weaponFrame
           <<",\"weapon_vertices\":"<<LocalWeaponStats().vertices<<",\"weapon_gpu_bytes\":"<<weaponView.Stats().totalBytes
           <<",\"weapon_manifest_sha256\":"<<Quote(weaponManifestSha);
    }
