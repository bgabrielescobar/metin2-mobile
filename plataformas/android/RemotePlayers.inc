    std::string PlayerModelKey(unsigned race)const{return "player_"+std::to_string(race);}
    struct RemotePlayerResult {
        ActorView::PreparedModel model;
        ActorAsset asset;
        RemoteHandTracks hands;
        std::shared_ptr<const RemoteSkillCatalog> skills;
        std::map<std::string,std::string> records;
        std::string error;
        bool ready=false;
    };
    struct RemotePlayerJob {
        unsigned race;
        std::shared_ptr<std::atomic_bool> cancelled;
        std::future<RemotePlayerResult> result;
    };
    std::optional<RemotePlayerJob> remotePlayerJob;
    struct RemotePlayerUpload {
        unsigned race;
        std::unique_ptr<ActorView::PendingUpload> model;
        ActorAsset asset;
        RemoteHandTracks hands;
        std::shared_ptr<const RemoteSkillCatalog> skills;
    };
    std::optional<RemotePlayerUpload> remotePlayerUpload;
    std::array<std::chrono::steady_clock::time_point,8> remotePlayerRetry{};
    std::uint64_t remotePlayerLoads=0,remotePlayerFailures=0,remotePlayerDiscarded=0;
    std::uint64_t remotePlayerSliced=0;
    std::string remotePlayerError;
    void ReapCancelledPlayerModel(){
        if(remotePlayerJob&&remotePlayerJob->cancelled->load(std::memory_order_relaxed)&&
           remotePlayerJob->result.wait_for(std::chrono::seconds(0))==std::future_status::ready)
            remotePlayerJob.reset();
    }
    void JoinRemotePlayer(){
        remotePlayerUpload.reset();
        if(!remotePlayerJob)return;
        remotePlayerJob->cancelled->store(true,std::memory_order_relaxed);
        remotePlayerJob.reset();
    }
    void ResetPlayerModels(){
        if(remotePlayerJob)remotePlayerJob->cancelled->store(true,std::memory_order_relaxed);
        ReapCancelledPlayerModel();
        remotePlayerUpload.reset();
        remotePlayerLoads=remotePlayerFailures=remotePlayerDiscarded=0;
        remotePlayerSliced=0;
        remotePlayerRetry={};
        remotePlayerError.clear();
        playerView.Destroy();playerAssets={};failedPlayerAssets={};ResetRemoteEquipment();
    }
    struct RemoteWarriorCast {
        const m2::net::OffensiveRule* rule;
        std::uint32_t startedMs,serial;
        std::int32_t x,y;
        float heading;
        double elapsed;
    };
    static std::optional<RemoteWarriorCast> ActiveRemoteWarriorCast(const m2::net::GameActor& actor,std::uint32_t now){
        if(!m2::net::IsPlayerActor(actor)||actor.race%4||actor.dead||actor.stunned)return std::nullopt;
        const auto& shot=actor.swordCast;
        const auto& melee=actor.meleeSkill;
        const auto* rule=m2::net::OffensiveSkillRule(shot.active?m2::net::SwordShotSkillId:melee.skill);
        if(!rule||rule->job||!rule->clip)return std::nullopt;
        const auto started=shot.active?shot.startedMs:melee.startedMs;
        const auto age=std::uint32_t(now-started);
        if(age>=rule->recoveryMs)return std::nullopt;
        return RemoteWarriorCast{rule,started,shot.active?shot.serial:0u,
            shot.active?shot.x:melee.x,shot.active?shot.y:melee.y,shot.active?shot.heading:melee.heading,age/1000.};
    }
    bool RemoteWarriorOrigin(const RemoteWarriorCast& cast,std::array<float,3>& origin)const{
        const auto& cell=terrainScene.Center();
        const float x=cast.x-cell.baseX,y=cast.y-cell.baseY;
        float z=0;
        if(!WorldHeight(x,y,z))return false;
        origin={x,-y,z};
        return true;
    }
    static RemotePlayerResult PrepareRemotePlayer(AAssetManager* manager,const PackReader& pc,const PackReader& pc2,
                                                   unsigned race,std::uint64_t budget,const std::atomic_bool& cancelled){
        RemotePlayerResult result;
        ActorView::Clips clips;
        std::uint64_t poseBytes=0;
        for(const auto* clip:RemoteLocomotion){
            std::vector<std::uint8_t> bytes;
            m2::model::ModelData data;
            const auto path="models/race"+std::to_string(race)+"/"+clip+".m2model";
            if(!ReadAssetBytes(manager,path,bytes,result.error,ActorDecodeLimit,&cancelled)||
               !m2::model::DecodeModel(bytes.data(),bytes.size(),data,result.error,ActorDecodeLimit,&cancelled))return result;
            const auto clipBytes=data.poses.size()*sizeof(m2::model::PoseVertex);
            if(clipBytes>budget-poseBytes){
                result.error="Las poses del jugador exceden el presupuesto";
                return result;
            }
            poseBytes+=clipBytes;
            auto& asset=result.asset;
            const std::array<float,3> minimum{data.minX,data.minY,data.minZ},maximum{data.maxX,data.maxY,data.maxZ};
            for(unsigned axis=0;axis<3;++axis){
                asset.minimum[axis]=clips.empty()?minimum[axis]:std::min(asset.minimum[axis],minimum[axis]);
                asset.maximum[axis]=clips.empty()?maximum[axis]:std::max(asset.maximum[axis],maximum[axis]);
            }
            asset.durations[clips.size()]=data.duration;
            asset.locomotion[clips.size()]={data.frameCount,data.fps,data.duration};
            clips.emplace_back(clip,std::move(data));
        }
        for(const std::string gait:RemoteLocomotion){
            std::vector<std::uint8_t> bytes;
            m2::model::ModelData data;
            const auto path="riders/race"+std::to_string(race)+"/"+gait+".m2model";
            if(!ReadAssetBytes(manager,path,bytes,result.error,ActorDecodeLimit,&cancelled)||
               !m2::model::DecodeModel(bytes.data(),bytes.size(),data,result.error,ActorDecodeLimit,&cancelled))return result;
            const auto clipBytes=data.poses.size()*sizeof(m2::model::PoseVertex);
            if(clipBytes>budget-poseBytes){clips.resize(RemoteLocomotion.size());break;}
            poseBytes+=clipBytes;
            clips.emplace_back("ride_"+gait,std::move(data));
        }
        const auto textures=CharacterTextures(manager,pc,pc2,result.records,&cancelled);
        if(!ActorView::PrepareModel(std::move(clips),textures,result.model,result.error,0,cancelled,budget))return result;
        ReadRemoteHands(manager,race,result.asset,result.hands,cancelled);
        result.skills=ReadRemoteSkillClips(manager,race,cancelled);
        result.ready=!cancelled.load(std::memory_order_relaxed);
        return result;
    }
    void FailRemotePlayer(unsigned race,const std::string& error,bool retryable=false){
        if(retryable)remotePlayerRetry[race]=std::chrono::steady_clock::now()+std::chrono::seconds(2);
        else failedPlayerAssets[race]=true;
        ++remotePlayerFailures;
        remotePlayerError=PlayerModelKey(race)+": "+(error.empty()?"No se pudo preparar el modelo.":error);
    }
    void PublishRemotePlayer(unsigned race,ActorAsset&& asset,RemoteHandTracks&& hands,
                             std::shared_ptr<const RemoteSkillCatalog>&& skills){
        remoteHands[race]=std::move(hands);
        remoteSkillClips[race]=std::move(skills);
        playerAssets[race]=std::move(asset);
        remotePlayerRetry[race]={};
        ++remotePlayerLoads;
    }
    void AdvanceRemotePlayerUpload(bool wanted){
        if(!wanted){
            ++remotePlayerDiscarded;
            remotePlayerUpload.reset();
            return;
        }
        auto& upload=*remotePlayerUpload;
        std::string error;
        const auto progress=StepStreamedModel(ModelUpload::Player,playerView,*upload.model,error);
        if(progress==ActorView::UploadProgress::Pending)return;
        if(progress==ActorView::UploadProgress::Complete)
            PublishRemotePlayer(upload.race,std::move(upload.asset),std::move(upload.hands),std::move(upload.skills));
        else FailRemotePlayer(upload.race,error);
        remotePlayerUpload.reset();
    }
    void LoadVisiblePlayerModel(){
        if(game.GetState()!=m2::net::GameState::World||!terrainScene.Ready())return;
        if(remotePlayerJob&&remotePlayerJob->result.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
        ReapCancelledPlayerModel();
        if((remotePlayerJob||remotePlayerUpload)&&DeferModelUpload(ModelUpload::Player))return;
        // A remote base model and remote equipment share the CPU preparation slot.
        if(!remotePlayerJob&&!remotePlayerUpload&&remoteEquipmentJob)return;
        const auto pendingRace=remotePlayerUpload?std::optional<unsigned>{remotePlayerUpload->race}:
                               remotePlayerJob?std::optional<unsigned>{remotePlayerJob->race}:std::nullopt;
        unsigned candidate=playerAssets.size();
        float best=5500.f;
        bool wanted=false;
        const auto selectedVid=game.Target().requestedVid;
        const auto now=std::chrono::steady_clock::now();
        for(auto& item:frameActors){
            const auto& actor=*item.actor;
            if(!m2::net::IsPlayerActor(actor)||actor.dead||playerAssets[actor.race]||failedPlayerAssets[actor.race])continue;
            if(now<remotePlayerRetry[actor.race])continue;
            const auto& [pose,x,y,distance]=ActorFramePlacement(item);
            if(distance>=5500.f)continue;
            const bool pending=pendingRace&&*pendingRace==actor.race;
            const float priority=actor.vid==selectedVid?-1.f:distance;
            if(!pending&&(pendingRace||priority>=best))continue;
            const auto& ground=ActorFrameGround(item);
            if(!ground)continue;
            const m2::world::ActorPickCandidate bounds{actor.vid,{x,-y,*ground},{-90,-90,-15},{90,90,250},pose.rotation,true};
            if(!m2::world::ActorIntersectsFrustum(terrainView.WorldToClip(),bounds))continue;
            if(pending){wanted=true;break;}
            best=priority;
            candidate=actor.race;
        }
        if(remotePlayerUpload){
            AdvanceRemotePlayerUpload(wanted);
            return;
        }
        if(!remotePlayerJob&&candidate==playerAssets.size())return;
        std::set<std::string> keep;
        for(unsigned race=0;race<playerAssets.size();++race){
            if(playerAssets[race])keep.insert(PlayerModelKey(race));
        }
        if(remotePlayerJob){
            auto job=std::move(*remotePlayerJob);
            remotePlayerJob.reset();
            if(!wanted){++remotePlayerDiscarded;return;}
            try{
                auto result=job.result.get();
                for(auto& [key,record]:result.records)records.insert_or_assign(key,std::move(record));
                bool retryable=false;
                if(result.ready&&result.model.TransferBytes()>StreamedTransferBytesPerTurn){
                    auto pending=BeginStreamedModel(ModelUpload::Player,playerView,PlayerModelKey(job.race),
                        std::move(result.model),result.error,keep,&retryable);
                    if(pending){
                        remotePlayerUpload.emplace(RemotePlayerUpload{job.race,std::move(pending),std::move(result.asset),
                            std::move(result.hands),std::move(result.skills)});
                        ++remotePlayerSliced;
                    }else FailRemotePlayer(job.race,result.error,retryable);
                    return;
                }
                if(!result.ready||!UploadStreamedModel(ModelUpload::Player,playerView,PlayerModelKey(job.race),
                                                      std::move(result.model),result.error,keep,&retryable)){
                    FailRemotePlayer(job.race,result.error,retryable);
                    return;
                }
                PublishRemotePlayer(job.race,std::move(result.asset),std::move(result.hands),std::move(result.skills));
            }catch(const std::exception& cause){
                FailRemotePlayer(job.race,cause.what());
            }
            return;
        }

        const auto budget=playerView.AvailableModelBytes(keep);
        if(!budget)return;
        RequestModelPreparation(ModelUpload::Player,[this,candidate,budget]{
            StartRemotePlayerPreparation(candidate,budget);
        });
    }
    void StartRemotePlayerPreparation(unsigned candidate,std::uint64_t budget){
        try{
            RemotePlayerJob job;
            job.race=candidate;
            job.cancelled=std::make_shared<std::atomic_bool>(false);
            job.result=std::async(std::launch::async,
                [manager=activity?activity->assetManager:nullptr,pc=&playerPc,pc2=&playerPc2,
                 race=candidate,budget,cancelled=job.cancelled]{
                    return PrepareRemotePlayer(manager,*pc,*pc2,race,budget,*cancelled);
                });
            remotePlayerJob.emplace(std::move(job));
        }catch(const std::exception& cause){
            FailRemotePlayer(candidate,cause.what(),true);
        }
    }
    struct ActorVisual {ActorView* view=nullptr;const ActorAsset* asset=nullptr;std::string key;};
    ActorVisual FindActorVisual(const m2::net::GameActor& actor){
        if(m2::net::IsDarkSummonRace(actor.race)){
            const auto index=actor.race-m2::net::DarkSummonMaleRace;
            const auto& asset=darkSummonActors[index];
            return asset?ActorVisual{&darkSummonView,&*asset,DarkSummonModelKey(index)}:ActorVisual{};
        }
        if(m2::net::IsPlayerActor(actor)){
            const auto armor=RemoteArmor(actor);
            if(armor!=armorAppearances.end()){
                const auto key=RemoteArmorKey(armor->first,bool(m2::net::VisibleHorse(actor)));
                const auto found=remoteArmorAssets.find(key);
                if(found!=remoteArmorAssets.end()&&remoteGearView.HasModel(key)&&
                   (!m2::net::VisibleHorse(actor)||remoteGearView.HasAnimation(key,"ride_idle")))
                    return {&remoteGearView,&found->second,key};
            }
            const auto& asset=playerAssets[actor.race];
            return asset?ActorVisual{&playerView,&*asset,PlayerModelKey(actor.race)}:ActorVisual{};
        }
        if(!m2::net::IsSelectableActorType(actor.type))return {};
        const auto race=actorRaces.find(actor.race);
        return race!=actorRaces.end()?ActorVisual{&actorView,&actorAssets.at(race->second),race->second}:ActorVisual{};
    }
