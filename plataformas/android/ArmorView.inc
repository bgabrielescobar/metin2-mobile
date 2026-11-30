// Armor changes are committed only after every clip and texture loaded.
    bool LoadArmorCatalog(){
        std::vector<std::uint8_t> bytes;std::string failure;
        if(!AssetBytes("armors/manifest.json",bytes,failure,4*1024*1024))return false;
        rapidjson::Document d;d.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(d.HasParseError()||!d.IsObject()||!d.HasMember("format")||!d["format"].IsString()||std::string(d["format"].GetString())!="m2armors-v2"||
           !d.HasMember("models")||!d["models"].IsObject()||d["models"].MemberCount()>256||!d.HasMember("items")||!d["items"].IsArray()||d["items"].Size()>20000||
           !d.HasMember("appearances")||!d["appearances"].IsArray()||d["appearances"].Size()>512)return false;
        armorItems.clear();armorAppearances.clear();
        const auto hex=[](const std::string& s,unsigned n){return s.size()==n&&std::all_of(s.begin(),s.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});};
        for(const auto& row:d["items"].GetArray()){
            if(!row.IsObject()||!row.HasMember("vnum")||!row["vnum"].IsUint()||!row["vnum"].GetUint()||!row.HasMember("shape")||!row["shape"].IsUint()||row["shape"].GetUint()>65535||
               !armorItems.emplace(row["vnum"].GetUint(),row["shape"].GetUint()).second)return false;}
        for(const auto& row:d["appearances"].GetArray()){
            if(!row.IsObject()||!row.HasMember("race")||!row["race"].IsUint()||row["race"].GetUint()>7||!row.HasMember("shape")||!row["shape"].IsUint()||row["shape"].GetUint()>65535||
               !row.HasMember("model")||!row["model"].IsString()||!row.HasMember("skins")||!row["skins"].IsObject()||!row["skins"].MemberCount()||row["skins"].MemberCount()>128)return false;
            ArmorAppearance a;a.key=row["model"].GetString();if(!hex(a.key,16)||!d["models"].HasMember(a.key.c_str()))return false;
            const auto& model=d["models"][a.key.c_str()];
            if(!model.IsObject()||!model.HasMember("race")||!model["race"].IsUint()||model["race"].GetUint()!=row["race"].GetUint()||!model.HasMember("clips")||!model["clips"].IsObject())return false;
            if(!model.HasMember("file")||!model["file"].IsString()||std::string(model["file"].GetString())!="models/"+a.key+".m2skin")return false;
            if(!model.HasMember("materials")||!model["materials"].IsArray()||!model.HasMember("cutouts")||!model["cutouts"].IsArray()||model["cutouts"].Size()!=model["materials"].Size()||!model["cutouts"].Size()||model["cutouts"].Size()>128)return false;
            for(const auto& flag:model["cutouts"].GetArray()){if(!flag.IsBool())return false;a.cutouts.push_back(flag.GetBool());}
            for(const auto* clip:{"idle","walk","run"})if(!model["clips"].HasMember(clip)||!model["clips"][clip].IsString()||std::string(model["clips"][clip].GetString())!="race"+std::to_string(row["race"].GetUint())+"/"+clip+".m2bones")return false;
            for(auto it=row["skins"].MemberBegin();it!=row["skins"].MemberEnd();++it){
                const std::string name=it->name.GetString();if(!it->value.IsString()||name.rfind("ymir work/",0)||name.find("..")!=name.npos||name.find(':')!=name.npos||name.find('\\')!=name.npos)return false;
                const std::string target=it->value.GetString();const auto dot=target.rfind('.');
                if(target.rfind("textures/",0)||dot!=73||!hex(target.substr(9,64),64)||(target.substr(dot)!=".dds"&&target.substr(dot)!=".tga"&&target.substr(dot)!=".png")||!a.skins.emplace(name,target).second)return false;}
            if(!armorAppearances.emplace(std::make_pair(row["race"].GetUint(),row["shape"].GetUint()),std::move(a)).second)return false;
        }
        for(unsigned race=0;race<8;++race)if(!armorAppearances.count({race,0}))return false;
        armorManifestSha=Hash(bytes.data(),bytes.size());return true;
    }
    static bool ReadArmorMesh(AAssetManager* manager,const ArmorAppearance& appearance,m2::model::SkinMesh& mesh,
                              std::string& error,const std::atomic_bool* cancelled,std::string* digest=nullptr,
                              std::uint64_t* size=nullptr){
        std::vector<std::uint8_t> bytes;
        if(!ReadAssetBytes(manager,"armors/models/"+appearance.key+".m2skin",bytes,error,8*1024*1024,cancelled)||
           !m2::model::DecodeSkinMesh(bytes.data(),bytes.size(),mesh,error))return false;
        if(digest)*digest=Hash(bytes.data(),bytes.size());
        if(size)*size=bytes.size();
        return true;
    }
    static bool BakeArmorClip(const ArmorAppearance& appearance,const m2::model::SkinMesh& mesh,
                      const m2::model::BoneAnimation& bones,m2::model::ModelData& data,std::string& error,
                      const std::atomic_bool* cancelled=nullptr){
        if(!m2::model::BakeSkinAnimation(mesh,bones,data,error,cancelled))return false;
        for(auto& material:data.materials){
            const auto skin=appearance.skins.find(material.texture);
            if(skin==appearance.skins.end()){error="Falta un material original de armadura";return false;}
            material.texture=skin->second;
        }
        return true;
    }
    static bool ReadLocalBowSkeleton(AAssetManager* manager,unsigned race,CharacterView::BowClips& clips,
                                     std::string& error,const std::atomic_bool* cancelled=nullptr){
        for(const auto* name:m2::model::BowSkeletonClips){
            std::vector<std::uint8_t> bytes;
            if(!ReadAssetBytes(manager,"ninja-bow/race"+std::to_string(race)+"/"+name+".m2local",
                               bytes,error,8*1024*1024,cancelled)||
               !m2::model::DecodeLocalPose(bytes.data(),bytes.size(),clips[name],error))return false;
        }
        return true;
    }
    struct LocalArmorResult {
        // Idle is first and owns the geometry shared by all clips.
        CharacterView::ClipModels clips;
        m2::model::AnimationSet animations;
        CharacterView::DecodedTextures images;
        std::optional<CharacterView::PreparedBowSkeleton> bowSkeleton;
        std::string digest,error;
        std::uint64_t boneBytes=0,meshBytes=0,elapsedUs=0,transferBytes=0;
        bool ready=false;
    };
    struct LocalArmorJob {
        std::shared_ptr<std::atomic_bool> cancelled;
        std::future<LocalArmorResult> result;
    };
    struct LocalArmorUpload {
        explicit LocalArmorUpload(LocalArmorResult&& prepared):result(std::move(prepared)),batch(result.transferBytes){}
        LocalArmorResult result;
        CharacterView::UploadBatch batch;
        CharacterView candidate;
    };
    static constexpr std::array<const char*,3> ArmorLocomotion{"idle","walk","run"};
    std::optional<unsigned> requestedArmorShape;
    std::optional<LocalArmorJob> localArmorJob;
    std::optional<LocalArmorUpload> localArmorUpload;
    bool restoringLocalArmor=false;
    unsigned localArmorRestores=0;

    void ReapCancelledLocalArmor(){
        if(localArmorJob&&localArmorJob->cancelled->load(std::memory_order_relaxed)&&
           localArmorJob->result.wait_for(std::chrono::seconds(0))==std::future_status::ready)
            localArmorJob.reset();
    }
    void CancelLocalArmorLoad(){
        if(localArmorJob)CancelUnneededPreparation(ModelUpload::LocalArmor,*localArmorJob->cancelled);
        ReapCancelledLocalArmor();
        localArmorUpload.reset();
    }
    void JoinLocalArmorLoad(){
        CancelLocalArmorLoad();
        localArmorJob.reset();
    }
    void SyncLocalArmor(){
        if(game.GetState()!=m2::net::GameState::World||!characterView.Ready()||!game.Inventory().ready)return;
        const auto* item=m2::net::FindInventoryItem(game.Inventory(),{1,270});
        const auto vnum=item?item->vnum:0;
        if(vnum==armorVnum)return;
        CancelCombat();
        armorVnum=vnum;
        ++armorChanges;
        const auto itemShape=armorItems.find(vnum);
        const auto requested=itemShape==armorItems.end()?0:itemShape->second;
        auto found=armorAppearances.find({modelRace,requested});
        armorSupported=!vnum||(itemShape!=armorItems.end()&&found!=armorAppearances.end());
        if(found==armorAppearances.end())found=armorAppearances.find({modelRace,0});
        const auto shape=found==armorAppearances.end()?std::optional<unsigned>{}:std::optional<unsigned>{found->first.second};
        if(shape!=requestedArmorShape)CancelLocalArmorLoad();
        requestedArmorShape=shape;
        armorError=shape?"":"Falta la apariencia base";
    }
    static bool PrepareLocalArmor(AAssetManager* manager,unsigned race,const ArmorAppearance& appearance,
                                  const std::array<m2::model::AnimationClip,3>& timing,const BattleBones& battle,
                                  LocalArmorResult& result,const std::atomic_bool& cancelled){
        auto& error=result.error;
        m2::model::SkinMesh mesh;
        if(!ReadArmorMesh(manager,appearance,mesh,error,&cancelled,&result.digest,&result.meshBytes))return false;
        for(std::size_t i=0;i<ArmorLocomotion.size();++i){
            const std::string clip=ArmorLocomotion[i];
            std::vector<std::uint8_t> bytes;
            m2::model::BoneAnimation poses;
            if(!ReadAssetBytes(manager,"armors/race"+std::to_string(race)+"/"+clip+".m2bones",
                               bytes,error,32*1024*1024,&cancelled)||
               !m2::model::DecodeBoneAnimation(bytes.data(),bytes.size(),poses,error,&cancelled))return false;
            const auto& reference=timing[i];
            if(poses.frames!=reference.frames||std::abs(poses.fps-reference.fps)>.00001f||
               std::abs(poses.duration-reference.duration)>.00001f){
                error="Esqueleto y animación original no coinciden";
                return false;
            }
            result.boneBytes+=poses.matrices.size()*sizeof(poses.matrices[0]);
            auto& data=result.clips.emplace_back(clip,m2::model::ModelData{}).second;
            if(!BakeArmorClip(appearance,mesh,poses,data,error,&cancelled))return false;
            if(i==0){
                if(!result.animations.Reset(data,error,&cancelled))return false;
            }else if(!result.animations.Add(clip,data,error,&cancelled))return false;
        }
        for(const auto& [clip,poses]:battle){
            auto& data=result.clips.emplace_back(clip,m2::model::ModelData{}).second;
            if(!BakeArmorClip(appearance,mesh,*poses,data,error,&cancelled)||
               !result.animations.Add(clip,data,error,&cancelled))return false;
        }
        for(auto clip=result.clips.begin()+1;clip!=result.clips.end();++clip){
            auto& data=clip->second;
            std::vector<m2::model::TexCoord>{}.swap(data.texCoords);
            std::vector<std::uint32_t>{}.swap(data.indices);
            std::vector<m2::model::MaterialRange>{}.swap(data.materials);
        }
        const auto& idle=result.clips.front().second;
        if(appearance.cutouts.size()!=idle.materials.size()){
            error="Opacidad de material incompatible.";
            return false;
        }
        std::size_t remaining=m2::assets::kDefaultTextureByteLimit;
        for(const auto& material:idle.materials){
            if(result.images.count(material.texture))continue;
            std::vector<std::uint8_t> bytes;
            auto& image=result.images[material.texture];
            if(!ReadAssetBytes(manager,"armors/"+material.texture,bytes,error,ActorView::MaxTextureBytes,&cancelled)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,error,
                                         std::min(ActorView::MaxTextureBytes,remaining),&cancelled))return false;
            remaining-=image.rgba.size();
        }
        result.transferBytes=result.animations.PoseBytes()+idle.texCoords.size()*sizeof(m2::model::TexCoord)+
            idle.indices.size()*sizeof(std::uint32_t)+(m2::assets::kDefaultTextureByteLimit-remaining);
        if(race%4==1){
            CharacterView::BowClips clips;
            if(!ReadLocalBowSkeleton(manager,race,clips,error,&cancelled)||
               !CharacterView::PrepareBowSkeleton(mesh,std::move(clips),result.animations,
                                                  result.bowSkeleton.emplace(),error,&cancelled))return false;
        }
        return true;
    }
    void InstallLocalArmor(LocalArmorUpload& upload,unsigned shape,const ArmorAppearance& appearance,std::string& failure){
        auto& result=upload.result;
        auto& candidate=upload.candidate;
        if(!restoringLocalArmor&&!candidate.InheritPlayback(characterView,failure))return;
        if(!candidate.SetLighting(characterLight)){
            failure="Luz Character original inválida";
            return;
        }
        if(result.bowSkeleton&&!candidate.InstallBowSkeleton(std::move(*result.bowSkeleton),failure))return;
        bool restoredDeathPose=false;
        if(restoringLocalArmor){
            if(game.Combat().dead||game.World().points[5]<=0)
                restoredDeathPose=candidate.SetAnimation("dead",modelSeconds);
            else candidate.SetAnimation(moving?(runMode?"run":"walk"):"idle",modelSeconds);
        }
        // Once uploaded, retain only bounds and locomotion timings. The
        // original assets can rebuild the body after an EGL context loss.
        std::map<std::string,m2::model::ModelData> clips(
            std::make_move_iterator(result.clips.begin()+1),
            std::make_move_iterator(result.clips.begin()+ArmorLocomotion.size()));
        auto key=appearance.key;
        std::vector<m2::model::MaterialRange>{}.swap(result.clips.front().second.materials);
        characterView.Swap(candidate);
        characterModel=std::move(result.clips.front().second);
        motionModels=std::move(clips);
        modelSha=std::move(result.digest);
        armorShape=shape;
        armorKey=std::move(key);
        armorBoneBytes=result.boneBytes;
        armorMeshBytes=result.meshBytes;
        armorRebuiltClips=static_cast<unsigned>(ArmorLocomotion.size());
        armorRebuildUs=result.elapsedUs;
        if(restoringLocalArmor){
            restoringLocalArmor=false;
            ++localArmorRestores;
            deathPose=restoredDeathPose;
            if(deathPose)deathStarted=modelSeconds;
        }else ++armorLoads;
    }
    void StepLocalArmorUpload(unsigned shape,const ArmorAppearance& appearance){
        if(DeferModelUpload(ModelUpload::LocalArmor))return;
        const auto started=BeginModelUpload(ModelUpload::LocalArmor);
        auto& upload=*localArmorUpload;
        auto& failure=restoringLocalArmor?modelError:armorError;
        auto progress=CharacterView::UploadProgress::Failed;
        try{
            auto& result=upload.result;
            progress=upload.batch.Step(upload.candidate,result.clips,0,result.images,appearance.cutouts,
                                       StreamedTransferBytesPerTurn,failure);
            if(progress==CharacterView::UploadProgress::Complete)InstallLocalArmor(upload,shape,appearance,failure);
        }catch(const std::exception& cause){
            failure=cause.what();
        }
        if(progress!=CharacterView::UploadProgress::Pending)localArmorUpload.reset();
        FinishModelUpload(ModelUpload::LocalArmor,started);
    }
    void UpdateLocalArmorModel(){
        ReapCancelledLocalArmor();
        auto& failure=restoringLocalArmor?modelError:armorError;
        if(!failure.empty())return;
        if(!restoringLocalArmor&&(!requestedArmorShape||!characterView.Ready()||!game.Inventory().ready))return;
        const auto shape=restoringLocalArmor?armorShape:*requestedArmorShape;
        const auto found=armorAppearances.find({modelRace,shape});
        if(found==armorAppearances.end()||(restoringLocalArmor&&found->second.key!=armorKey)){
            failure="La apariencia del personaje ya no está disponible.";
            return;
        }
        const auto& appearance=found->second;
        if(!restoringLocalArmor&&armorShape==shape&&armorKey==appearance.key)return;
        if(localArmorUpload){
            StepLocalArmorUpload(shape,appearance);
            return;
        }
        if(localArmorJob){
            if(localArmorJob->result.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
            if(localArmorJob->cancelled->load(std::memory_order_relaxed)){
                localArmorJob.reset();
                return;
            }
            if(DeferModelUpload(ModelUpload::LocalArmor))return;
            auto job=std::move(*localArmorJob);
            localArmorJob.reset();
            std::optional<std::chrono::steady_clock::time_point> uploadStarted;
            try{
                auto result=job.result.get();
                if(!result.ready){
                    failure=result.error.empty()?"No se pudo preparar la armadura equipada.":std::move(result.error);
                    return;
                }
                uploadStarted=BeginModelUpload(ModelUpload::LocalArmor);
                auto& upload=localArmorUpload.emplace(std::move(result));
                if(!upload.candidate.BeginPreparedUpload(upload.result.clips.front().second,
                        std::move(upload.result.animations),appearance.cutouts,characterView,failure))
                    localArmorUpload.reset();
            }catch(const std::exception& cause){
                failure=cause.what();
                localArmorUpload.reset();
            }
            if(uploadStarted)FinishModelUpload(ModelUpload::LocalArmor,*uploadStarted);
            return;
        }
        std::array<m2::model::AnimationClip,3> timing{};
        for(std::size_t i=0;i<ArmorLocomotion.size();++i){
            const auto& data=i==0?characterModel:motionModels.at(ArmorLocomotion[i]);
            timing[i]={data.frameCount,data.fps,data.duration};
        }
        RequestModelPreparation(ModelUpload::LocalArmor,[this,shape,timing]{
            try{
                LocalArmorJob job;
                job.cancelled=std::make_shared<std::atomic_bool>(false);
                job.result=std::async(std::launch::async,
                    [manager=activity?activity->assetManager:nullptr,race=modelRace,
                     appearance=armorAppearances.at({modelRace,shape}),timing,battle=battleBones,cancelled=job.cancelled]{
                        const auto started=std::chrono::steady_clock::now();
                        LocalArmorResult result;
                        result.ready=PrepareLocalArmor(manager,race,appearance,timing,battle,result,*cancelled);
                        result.elapsedUs=std::chrono::duration_cast<std::chrono::microseconds>(
                            std::chrono::steady_clock::now()-started).count();
                        return result;
                    });
                localArmorJob.emplace(std::move(job));
            }catch(const std::exception& cause){
                (restoringLocalArmor?modelError:armorError)=cause.what();
            }
        });
    }
    void ArmorDiagnostics(std::ostringstream& out)const{
        const bool loaded=requestedArmorShape&&*requestedArmorShape==armorShape&&!armorKey.empty()&&characterView.Ready();
        const bool pending=restoringLocalArmor?modelError.empty():(requestedArmorShape&&!loaded&&armorError.empty());
        out<<",\"armor_vnum\":"<<(armorVnum==~0u?0:armorVnum)<<",\"armor_shape\":"<<armorShape<<",\"armor_loaded\":"<<(loaded?"true":"false")
           <<",\"armor_pending\":"<<(pending?"true":"false")
           <<",\"armor_restoring\":"<<(restoringLocalArmor&&modelError.empty()?"true":"false")
           <<",\"armor_restores\":"<<localArmorRestores
           <<",\"armor_upload_active\":"<<(localArmorUpload?"true":"false")
           <<",\"armor_upload_remaining_bytes\":"<<(localArmorUpload?localArmorUpload->batch.RemainingBytes():0)
           <<",\"armor_supported\":"<<(armorSupported?"true":"false")<<",\"armor_changes\":"<<armorChanges<<",\"armor_loads\":"<<armorLoads
           <<",\"armor_model\":"<<Quote(armorKey)<<",\"armor_error\":"<<Quote(armorError)<<",\"armor_manifest_sha256\":"<<Quote(armorManifestSha)
           <<",\"armor_storage\":\"shared_skeleton_v1\",\"armor_bone_bytes\":"<<armorBoneBytes<<",\"armor_mesh_bytes\":"<<armorMeshBytes
           <<",\"armor_reconstructed_clips\":"<<armorRebuiltClips<<",\"armor_rebuild_us\":"<<armorRebuildUs;
    }
