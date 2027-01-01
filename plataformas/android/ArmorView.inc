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
    struct LocalBodyResult {
        // Idle is first and owns the geometry shared by all clips.
        CharacterView::ClipModels clips;
        m2::model::AnimationSet animations;
        CharacterView::DecodedTextures images;
        std::optional<CharacterView::PreparedBowSkeleton> bowSkeleton;
        std::vector<bool> cutouts;
        BattleBones battle;
        WeaponTracks tracks;
        std::map<std::string,std::string> textureRecords;
        std::string digest,error,weaponError;
        float walkSpeed=0,runSpeed=0;
        std::uint64_t boneBytes=0,meshBytes=0,elapsedUs=0,transferBytes=0;
        bool ready=false;
    };
    struct LocalBodyJob {
        std::shared_ptr<std::atomic_bool> cancelled;
        std::future<LocalBodyResult> result;
    };
    struct LocalBodyUpload {
        explicit LocalBodyUpload(LocalBodyResult&& prepared):result(std::move(prepared)),batch(result.transferBytes){}
        LocalBodyResult result;
        CharacterView::UploadBatch batch;
        CharacterView candidate;
    };
    static constexpr std::array<const char*,3> LocalLocomotion{"idle","walk","run"};
    std::optional<unsigned> requestedArmorShape;
    std::optional<LocalBodyJob> localBodyJob;
    std::optional<LocalBodyUpload> localBodyUpload;
    enum class LocalBodyMode { Equipment, EnterWorld, RecoverBase, RecoverArmor };
    LocalBodyMode localBodyMode=LocalBodyMode::Equipment;
    unsigned localArmorRestores=0;

    bool RecoveringLocalBody()const{
        return localBodyMode==LocalBodyMode::RecoverBase||localBodyMode==LocalBodyMode::RecoverArmor;
    }
    void ReapCancelledLocalBody(){
        if(localBodyJob&&localBodyJob->cancelled->load(std::memory_order_relaxed)&&
           localBodyJob->result.wait_for(std::chrono::seconds(0))==std::future_status::ready)
            localBodyJob.reset();
    }
    void CancelLocalBodyLoad(){
        if(localBodyJob)CancelUnneededPreparation(ModelUpload::LocalBody,*localBodyJob->cancelled);
        ReapCancelledLocalBody();
        localBodyUpload.reset();
    }
    void JoinLocalBodyLoad(){
        CancelLocalBodyLoad();
        localBodyJob.reset();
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
        if(shape!=requestedArmorShape)CancelLocalBodyLoad();
        requestedArmorShape=shape;
        armorError=shape?"":"Falta la apariencia base";
    }
    static bool PrepareLocalArmor(AAssetManager* manager,unsigned race,const ArmorAppearance& appearance,
                                  const std::array<m2::model::AnimationClip,3>& timing,const BattleBones& battle,
                                  LocalBodyResult& result,const std::atomic_bool& cancelled){
        auto& error=result.error;
        m2::model::SkinMesh mesh;
        if(!ReadArmorMesh(manager,appearance,mesh,error,&cancelled,&result.digest,&result.meshBytes))return false;
        for(std::size_t i=0;i<LocalLocomotion.size();++i){
            const std::string clip=LocalLocomotion[i];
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
        if(appearance.cutouts.size()!=result.clips.front().second.materials.size()){
            error="Opacidad de material incompatible.";
            return false;
        }
        result.cutouts=appearance.cutouts;
        const auto textures=[manager,&cancelled](const std::string& name,std::vector<std::uint8_t>& bytes,std::string& failure){
            return ReadAssetBytes(manager,"armors/"+name,bytes,failure,ActorView::MaxTextureBytes,&cancelled);
        };
        if(!PrepareLocalBodyTextures(textures,result,cancelled))return false;
        if(race%4==1){
            CharacterView::BowClips clips;
            if(!ReadLocalBowSkeleton(manager,race,clips,error,&cancelled)||
               !CharacterView::PrepareBowSkeleton(mesh,std::move(clips),result.animations,
                                                  result.bowSkeleton.emplace(),error,&cancelled))return false;
        }
        return !cancelled.load(std::memory_order_relaxed);
    }
    static bool PrepareLocalBodyTextures(const CharacterView::TextureReader& read,LocalBodyResult& result,
                                         const std::atomic_bool& cancelled){
        for(auto clip=result.clips.begin()+1;clip!=result.clips.end();++clip){
            auto& data=clip->second;
            std::vector<m2::model::TexCoord>{}.swap(data.texCoords);
            std::vector<std::uint32_t>{}.swap(data.indices);
            std::vector<m2::model::MaterialRange>{}.swap(data.materials);
        }
        const auto& idle=result.clips.front().second;
        std::size_t remaining=m2::assets::kDefaultTextureByteLimit;
        for(const auto& material:idle.materials){
            if(cancelled.load(std::memory_order_relaxed))return false;
            if(result.images.count(material.texture))continue;
            std::vector<std::uint8_t> bytes;
            auto& image=result.images[material.texture];
            if(material.texture.empty())image={1,1,{255,255,255,255}};
            else if(!read(material.texture,bytes,result.error)||
                    !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,result.error,
                                              std::min(ActorView::MaxTextureBytes,remaining),&cancelled))return false;
            if(image.rgba.size()>remaining){
                result.error="Las texturas del personaje exceden el presupuesto.";
                return false;
            }
            remaining-=image.rgba.size();
        }
        result.transferBytes=result.animations.PoseBytes()+idle.texCoords.size()*sizeof(m2::model::TexCoord)+
            idle.indices.size()*sizeof(std::uint32_t)+(m2::assets::kDefaultTextureByteLimit-remaining);
        return true;
    }
    static bool PrepareLocalBase(AAssetManager* manager,const PackReader& pc,const PackReader& pc2,
                                unsigned race,bool entering,const std::array<double,2>& bowDurations,
                                LocalBodyResult& result,const std::atomic_bool& cancelled){
        if(race>7){
            result.error="Esta clase todavía no tiene modelo portable";
            return false;
        }
        for(const std::string clip:LocalLocomotion){
            const auto path="models/race"+std::to_string(race)+"/"+clip+".m2model";
            std::vector<std::uint8_t> bytes;
            auto& data=result.clips.emplace_back(clip,m2::model::ModelData{}).second;
            if(!ReadAssetBytes(manager,path,bytes,result.error,m2::model::DefaultModelByteLimit,&cancelled)||
               !m2::model::DecodeModel(bytes.data(),bytes.size(),data,result.error,m2::model::DefaultModelByteLimit,&cancelled))return false;
            if(clip=="idle"){
                result.digest=Hash(bytes.data(),bytes.size());
                if(!result.animations.Reset(data,result.error,&cancelled))return false;
            }else if(!result.animations.Add(clip,data,result.error,&cancelled)||
                     !ReadMotionSpeed(manager,path,clip=="walk"?result.walkSpeed:result.runSpeed,result.error,cancelled)){
                if(result.error.empty())result.error="Metadatos originales de movimiento inválidos";
                return false;
            }
        }
        if(entering){
            ReadLocalWeaponTracks(manager,race,result.clips,result.tracks,result.weaponError,cancelled);
            if(!ReadLocalBattleClips(manager,race,bowDurations,result.battle,result.tracks,result.error,cancelled)){
                if(result.error.empty())result.error="Metadatos originales de combate inválidos";
                return false;
            }
        }
        const auto folder="riders/race"+std::to_string(race)+"/";
        for(const std::string clip:LocalLocomotion){
            std::vector<std::uint8_t> bytes;
            const auto key="ride_"+clip;
            auto& data=result.clips.emplace_back(key,m2::model::ModelData{}).second;
            if(!ReadAssetBytes(manager,folder+clip+".m2model",bytes,result.error,m2::model::DefaultModelByteLimit,&cancelled)||
               !m2::model::DecodeModel(bytes.data(),bytes.size(),data,result.error,m2::model::DefaultModelByteLimit,&cancelled)||
               !result.animations.Add(key,data,result.error,&cancelled))return false;
            if(entering){
                m2::model::BoneAnimation poses;
                m2::model::AttachmentPose hands;
                if(!ReadBattleClip(manager,race,"skin-"+clip,"riders",data.duration,poses,hands,result.error,&cancelled)||
                   poses.frames!=data.frameCount||std::abs(poses.fps-data.fps)>.00001f)return false;
                result.tracks.emplace(key,std::move(hands));
                result.battle.emplace(key,std::make_shared<const m2::model::BoneAnimation>(std::move(poses)));
            }
        }
        const auto textures=CharacterTextures(manager,pc,pc2,result.textureRecords,&cancelled);
        return PrepareLocalBodyTextures(textures,result,cancelled)&&!cancelled.load(std::memory_order_relaxed);
    }
    void InstallLocalBody(LocalBodyUpload& upload,unsigned shape,const ArmorAppearance* appearance,std::string& failure){
        auto& result=upload.result;
        auto& candidate=upload.candidate;
        const auto mode=localBodyMode;
        if(mode==LocalBodyMode::Equipment&&!candidate.InheritPlayback(characterView,failure))return;
        if(!candidate.SetLighting(characterLight)){
            failure="Luz Character original inválida";
            return;
        }
        if(result.bowSkeleton&&!candidate.InstallBowSkeleton(std::move(*result.bowSkeleton),failure))return;
        bool restoredDeathPose=false;
        if(RecoveringLocalBody()){
            if(game.Combat().dead||game.World().points[5]<=0)
                restoredDeathPose=candidate.SetAnimation("dead",modelSeconds);
            else candidate.SetAnimation(moving?(runMode?"run":"walk"):"idle",modelSeconds);
        }
        // Once uploaded, retain only bounds and locomotion timings. The
        // original assets can rebuild the body after an EGL context loss.
        auto key=appearance?appearance->key:std::string{};
        std::vector<m2::model::MaterialRange>{}.swap(result.clips.front().second.materials);
        for(std::size_t i=0;i<LocalLocomotion.size();++i){
            const auto& data=result.clips[i].second;
            localBodyTiming[i]={data.frameCount,data.fps,data.duration};
        }
        characterView.Swap(candidate);
        characterModel=std::move(result.clips.front().second);
        modelSha=std::move(result.digest);
        if(appearance){
            armorShape=shape;
            armorKey=std::move(key);
            armorBoneBytes=result.boneBytes;
            armorMeshBytes=result.meshBytes;
            armorRebuiltClips=static_cast<unsigned>(LocalLocomotion.size());
            armorRebuildUs=result.elapsedUs;
        }else{
            walkSpeed=result.walkSpeed;
            runSpeed=result.runSpeed;
            records.merge(result.textureRecords);
        }
        if(RecoveringLocalBody()){
            localBodyMode=LocalBodyMode::Equipment;
            if(mode==LocalBodyMode::RecoverArmor)++localArmorRestores;
            deathPose=restoredDeathPose;
            if(deathPose)deathStarted=modelSeconds;
        }else if(mode==LocalBodyMode::EnterWorld){
            battleBones=std::move(result.battle);
            weaponTracks=std::move(result.tracks);
            weaponError=std::move(result.weaponError);
        }else ++armorLoads;
    }
    void StepLocalBodyUpload(unsigned shape,const ArmorAppearance* appearance,std::string& failure){
        if(DeferModelUpload(ModelUpload::LocalBody))return;
        const auto started=BeginModelUpload(ModelUpload::LocalBody);
        auto& upload=*localBodyUpload;
        auto progress=CharacterView::UploadProgress::Failed;
        try{
            auto& result=upload.result;
            progress=upload.batch.Step(upload.candidate,result.clips,0,result.images,result.cutouts,
                                       StreamedTransferBytesPerTurn,failure);
            if(progress==CharacterView::UploadProgress::Complete)InstallLocalBody(upload,shape,appearance,failure);
        }catch(const std::exception& cause){
            failure=cause.what();
        }
        if(progress!=CharacterView::UploadProgress::Pending)localBodyUpload.reset();
        FinishModelUpload(ModelUpload::LocalBody,started);
    }
    void UpdateLocalBody(){
        ReapCancelledLocalBody();
        const auto mode=localBodyMode;
        auto& failure=mode==LocalBodyMode::Equipment?armorError:modelError;
        if(!failure.empty())return;
        if(mode==LocalBodyMode::Equipment&&(!requestedArmorShape||!characterView.Ready()||!game.Inventory().ready))return;
        unsigned shape=0;
        const ArmorAppearance* appearance=nullptr;
        if(mode==LocalBodyMode::Equipment||mode==LocalBodyMode::RecoverArmor){
            shape=mode==LocalBodyMode::RecoverArmor?armorShape:*requestedArmorShape;
            const auto found=armorAppearances.find({modelRace,shape});
            if(found==armorAppearances.end()||(mode==LocalBodyMode::RecoverArmor&&found->second.key!=armorKey)){
                failure="La apariencia del personaje ya no está disponible.";
                return;
            }
            appearance=&found->second;
            if(mode==LocalBodyMode::Equipment&&armorShape==shape&&armorKey==appearance->key)return;
        }
        if(localBodyUpload){
            StepLocalBodyUpload(shape,appearance,failure);
            return;
        }
        if(localBodyJob){
            if(localBodyJob->result.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
            if(localBodyJob->cancelled->load(std::memory_order_relaxed)){
                localBodyJob.reset();
                return;
            }
            if(DeferModelUpload(ModelUpload::LocalBody))return;
            auto job=std::move(*localBodyJob);
            localBodyJob.reset();
            std::optional<std::chrono::steady_clock::time_point> uploadStarted;
            try{
                auto result=job.result.get();
                if(!result.ready){
                    failure=result.error.empty()?"No se pudo preparar el personaje.":std::move(result.error);
                    return;
                }
                uploadStarted=BeginModelUpload(ModelUpload::LocalBody);
                auto& upload=localBodyUpload.emplace(std::move(result));
                if(!upload.candidate.BeginPreparedUpload(upload.result.clips.front().second,
                        std::move(upload.result.animations),upload.result.cutouts,characterView,failure))
                    localBodyUpload.reset();
            }catch(const std::exception& cause){
                failure=cause.what();
                localBodyUpload.reset();
            }
            if(uploadStarted)FinishModelUpload(ModelUpload::LocalBody,*uploadStarted);
            return;
        }
        std::array<double,2> bowDurations{};
        if(mode==LocalBodyMode::EnterWorld&&modelRace<8&&modelRace%4==1){
            const auto& root=bowRootMotion[modelRace/4];
            bowDurations={root[0].duration,root[1].duration};
        }
        RequestModelPreparation(ModelUpload::LocalBody,[this,appearance,mode,bowDurations]{
            try{
                LocalBodyJob job;
                job.cancelled=std::make_shared<std::atomic_bool>(false);
                job.result=std::async(std::launch::async,
                    [manager=activity?activity->assetManager:nullptr,race=modelRace,
                     appearance=appearance?std::optional<ArmorAppearance>(*appearance):std::nullopt,
                     timing=localBodyTiming,battle=appearance?battleBones:BattleBones{},cancelled=job.cancelled,
                     pc=&playerPc,pc2=&playerPc2,bowDurations,entering=mode==LocalBodyMode::EnterWorld]{
                        const auto started=std::chrono::steady_clock::now();
                        LocalBodyResult result;
                        result.ready=appearance?PrepareLocalArmor(manager,race,*appearance,timing,battle,result,*cancelled):
                            PrepareLocalBase(manager,*pc,*pc2,race,entering,bowDurations,result,*cancelled);
                        result.elapsedUs=std::chrono::duration_cast<std::chrono::microseconds>(
                            std::chrono::steady_clock::now()-started).count();
                        return result;
                    });
                localBodyJob.emplace(std::move(job));
            }catch(const std::exception& cause){
                (mode==LocalBodyMode::Equipment?armorError:modelError)=cause.what();
            }
        });
    }
    void ArmorDiagnostics(std::ostringstream& out)const{
        const bool loaded=requestedArmorShape&&*requestedArmorShape==armorShape&&!armorKey.empty()&&characterView.Ready();
        const bool restoringArmor=localBodyMode==LocalBodyMode::RecoverArmor;
        const bool pending=restoringArmor?modelError.empty():(requestedArmorShape&&!loaded&&armorError.empty());
        const bool uploadingArmor=localBodyUpload&&(restoringArmor||localBodyMode==LocalBodyMode::Equipment);
        out<<",\"armor_vnum\":"<<(armorVnum==~0u?0:armorVnum)<<",\"armor_shape\":"<<armorShape<<",\"armor_loaded\":"<<(loaded?"true":"false")
           <<",\"armor_pending\":"<<(pending?"true":"false")
           <<",\"armor_restoring\":"<<(restoringArmor&&modelError.empty()?"true":"false")
           <<",\"armor_restores\":"<<localArmorRestores
           <<",\"local_body_entry_pending\":"<<(localBodyMode==LocalBodyMode::EnterWorld?"true":"false")
           <<",\"local_body_recovering\":"<<(RecoveringLocalBody()&&modelError.empty()?"true":"false")
           <<",\"local_body_upload_remaining_bytes\":"<<(localBodyUpload?localBodyUpload->batch.RemainingBytes():0)
           <<",\"armor_upload_active\":"<<(uploadingArmor?"true":"false")
           <<",\"armor_upload_remaining_bytes\":"<<(uploadingArmor?localBodyUpload->batch.RemainingBytes():0)
           <<",\"armor_supported\":"<<(armorSupported?"true":"false")<<",\"armor_changes\":"<<armorChanges<<",\"armor_loads\":"<<armorLoads
           <<",\"armor_model\":"<<Quote(armorKey)<<",\"armor_error\":"<<Quote(armorError)<<",\"armor_manifest_sha256\":"<<Quote(armorManifestSha)
           <<",\"armor_storage\":\"shared_skeleton_v1\",\"armor_bone_bytes\":"<<armorBoneBytes<<",\"armor_mesh_bytes\":"<<armorMeshBytes
           <<",\"armor_reconstructed_clips\":"<<armorRebuiltClips<<",\"armor_rebuild_us\":"<<armorRebuildUs;
    }
