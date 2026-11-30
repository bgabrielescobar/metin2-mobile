    ActorView darkSummonView;
    std::array<bool,2> failedDarkSummonModels{};
    std::array<std::optional<ActorAsset>,2> darkSummonActors;

    struct DarkSummonModelResult {
        ActorView::PreparedModel model;
        ActorAsset asset;
        std::string error;
        bool ready=false;
    };
    struct DarkSummonModelJob {
        unsigned index;
        std::shared_ptr<std::atomic_bool> cancelled;
        std::future<DarkSummonModelResult> result;
    };
    struct DarkSummonModelUpload {
        unsigned index;
        std::unique_ptr<ActorView::PendingUpload> model;
        ActorAsset asset;
    };
    std::optional<DarkSummonModelJob> darkSummonModelJob;
    std::optional<DarkSummonModelUpload> darkSummonModelUpload;
    std::array<std::chrono::steady_clock::time_point,2> darkSummonRetry{};
    std::string darkSummonModelError;

    static std::string DarkSummonModelKey(unsigned index){
        return "summon_"+std::to_string(m2::net::DarkSummonMaleRace+index);
    }
    void ReapCancelledDarkSummonLoad(){
        if(darkSummonModelJob&&darkSummonModelJob->cancelled->load(std::memory_order_relaxed)&&
           darkSummonModelJob->result.wait_for(std::chrono::seconds(0))==std::future_status::ready)
            darkSummonModelJob.reset();
    }
    void JoinDarkSummonLoad(){
        darkSummonModelUpload.reset();
        if(!darkSummonModelJob)return;
        darkSummonModelJob->cancelled->store(true,std::memory_order_relaxed);
        darkSummonModelJob.reset();
    }
    void ResetDarkSummonModels(){
        if(darkSummonModelJob)darkSummonModelJob->cancelled->store(true,std::memory_order_relaxed);
        ReapCancelledDarkSummonLoad();
        darkSummonModelUpload.reset();
        darkSummonView.Destroy();
        darkSummonActors={};
        failedDarkSummonModels={};
        darkSummonRetry={};
        darkSummonModelError.clear();
        darkSummonView.SetLighting(characterLight);
    }

    static DarkSummonModelResult PrepareDarkSummonModel(AAssetManager* manager,unsigned index,
        std::uint64_t budget,const std::atomic_bool& cancelled){
        using namespace m2::model;
        DarkSummonModelResult result;
        const auto race=std::to_string(m2::net::DarkSummonMaleRace+index);
        const auto reader=[manager,&cancelled](const std::string& entry,std::vector<std::uint8_t>& bytes,std::string& error){
            if(entry.rfind("ymir work/monster/dark_sura/",0)!=0&&entry.rfind("ymir work/monster/dark_sura_w/",0)!=0){
                error="Textura fuera del catálogo de Invocación oscura";
                return false;
            }
            return ReadAssetBytes(manager,"dark-summon/textures/"+entry,bytes,error,ActorView::MaxTextureBytes,&cancelled);
        };
        constexpr std::array clips{ActorMotion::Idle,ActorMotion::Walk,ActorMotion::Run,ActorMotion::Attack,
                                   ActorMotion::Attack2,ActorMotion::Damage,ActorMotion::Dead};
        auto& asset=result.asset;
        ActorView::Clips animations;
        std::uint64_t poseBytes=0;
        for(auto motion:clips){
            const std::string name=ActorMotionName(motion);
            std::vector<std::uint8_t> bytes;
            ModelData clip;
            if(!ReadAssetBytes(manager,"dark-summon/"+race+"/"+name+".m2model",bytes,result.error,16*1024*1024,&cancelled)||
               !DecodeModel(bytes.data(),bytes.size(),clip,result.error,DefaultModelByteLimit,&cancelled))return result;
            const auto clipBytes=clip.poses.size()*sizeof(PoseVertex);
            if(clipBytes>budget-poseBytes){
                result.error="Las poses de la invocación exceden el presupuesto";
                return result;
            }
            poseBytes+=clipBytes;
            const std::array<float,3> low{clip.minX,clip.minY,clip.minZ},high{clip.maxX,clip.maxY,clip.maxZ};
            for(unsigned axis=0;axis<3;++axis){
                asset.minimum[axis]=animations.empty()?low[axis]:std::min(asset.minimum[axis],low[axis]);
                asset.maximum[axis]=animations.empty()?high[axis]:std::max(asset.maximum[axis],high[axis]);
            }
            asset.durations[unsigned(motion)]=clip.duration;
            animations.emplace_back(name,std::move(clip));
        }
        result.ready=ActorView::PrepareModel(std::move(animations),reader,result.model,result.error,0,cancelled,budget);
        return result;
    }
    void FailDarkSummonModel(unsigned index,const std::string& error,bool retryable){
        darkSummonModelError=DarkSummonModelKey(index)+": "+(error.empty()?"No se pudo cargar la invocación.":error);
        if(retryable)darkSummonRetry[index]=std::chrono::steady_clock::now()+std::chrono::seconds(2);
        else failedDarkSummonModels[index]=true;
    }
    void UpdateDarkSummonModels(){
        const auto& wanted=frameDarkSummonRaces;
        if(darkSummonModelUpload){
            auto& upload=*darkSummonModelUpload;
            if(!wanted[upload.index]){
                darkSummonModelUpload.reset();
                return;
            }
            if(DeferModelUpload(ModelUpload::Summon))return;
            std::string error;
            const auto progress=StepStreamedModel(ModelUpload::Summon,darkSummonView,*upload.model,error);
            if(progress==ActorView::UploadProgress::Pending)return;
            if(progress==ActorView::UploadProgress::Complete)darkSummonActors[upload.index]=std::move(upload.asset);
            else FailDarkSummonModel(upload.index,error,false);
            darkSummonModelUpload.reset();
            return;
        }
        if(darkSummonModelJob){
            if(!wanted[darkSummonModelJob->index])
                CancelUnneededPreparation(ModelUpload::Summon,*darkSummonModelJob->cancelled);
            ReapCancelledDarkSummonLoad();
            if(darkSummonModelJob&&(darkSummonModelJob->result.wait_for(std::chrono::seconds(0))!=std::future_status::ready||
                                   DeferModelUpload(ModelUpload::Summon)))return;
        }
        std::set<std::string> keep;
        for(unsigned index=0;index<darkSummonActors.size();++index){
            if(darkSummonActors[index])keep.insert(DarkSummonModelKey(index));
        }
        if(darkSummonModelJob){
            auto job=std::move(*darkSummonModelJob);
            darkSummonModelJob.reset();
            if(job.cancelled->load(std::memory_order_relaxed))return;
            const auto key=DarkSummonModelKey(job.index);
            try{
                auto result=job.result.get();
                bool retryable=false;
                if(result.ready&&result.model.TransferBytes()>StreamedTransferBytesPerTurn){
                    auto pending=BeginStreamedModel(ModelUpload::Summon,darkSummonView,key,std::move(result.model),
                        result.error,keep,&retryable);
                    if(pending)darkSummonModelUpload.emplace(DarkSummonModelUpload{job.index,std::move(pending),std::move(result.asset)});
                    else FailDarkSummonModel(job.index,result.error,retryable);
                }else if(result.ready&&UploadStreamedModel(ModelUpload::Summon,darkSummonView,key,std::move(result.model),
                                                           result.error,keep,&retryable)){
                    darkSummonActors[job.index]=std::move(result.asset);
                }else FailDarkSummonModel(job.index,result.error,retryable);
            }catch(const std::exception& cause){
                FailDarkSummonModel(job.index,cause.what(),true);
            }
            return;
        }
        const auto now=std::chrono::steady_clock::now();
        for(unsigned index=0;index<wanted.size();++index){
            if(!wanted[index]||darkSummonActors[index]||failedDarkSummonModels[index]||now<darkSummonRetry[index])continue;
            const auto budget=darkSummonView.AvailableModelBytes(keep);
            if(!budget)return;
            RequestModelPreparation(ModelUpload::Summon,[this,index,budget]{StartDarkSummonPreparation(index,budget);});
            return;
        }
    }
    void StartDarkSummonPreparation(unsigned index,std::uint64_t budget){
        try{
            DarkSummonModelJob job{index,std::make_shared<std::atomic_bool>(false),{}};
            job.result=std::async(std::launch::async,
                [manager=activity?activity->assetManager:nullptr,index,budget,cancelled=job.cancelled]{
                    return PrepareDarkSummonModel(manager,index,budget,*cancelled);
                });
            darkSummonModelJob.emplace(std::move(job));
        }catch(const std::exception& cause){
            FailDarkSummonModel(index,cause.what(),true);
        }
    }

    static LocalRenderPose ScaleSummonActor(const m2::net::GameActor& actor,LocalRenderPose pose){
        if(actor.renderScale==1.f)return pose;
        const auto s=actor.renderScale;
        const m2::model::Matrix4 scale{s,0,0,0,0,s,0,0,0,0,s,0,0,0,0,1};
        pose.tilt=pose.tilt?m2::model::ComposeAttachment(*pose.tilt,scale):scale;
        return pose;
    }

    struct DarkSummonCast {
        std::uint32_t started=0,generation=0;
        std::array<bool,2> triggered{};
        std::deque<EffectActorPosition> history;
    };
    static constexpr std::array<double,2> DarkSummonEvents{.7,1.45};
    static constexpr double DarkSummonVisualDuration=1.45+m2::effects::DarkProtectionCastDuration-m2::effects::DarkProtectionCastEvent;
    std::optional<DarkSummonCast> localDarkSummonCast;
    std::map<std::uint32_t,DarkSummonCast> remoteDarkSummonCasts;

    void BeginDarkSummonCast(){
        localDarkSummonCast=DarkSummonCast{m2::net::GameClient::ActorTimeMs(),0,{},{}};
    }

    void ResetDarkSummonCasts(){
        localDarkSummonCast.reset();
        remoteDarkSummonCasts.clear();
    }

    void DrawDarkSummonCast(DarkSummonCast& cast,const LocalRenderPose& pose,bool casting){
        if(!darkProtectionView.Ready())return;
        RememberEffectActorPose(cast.history,pose,660u);
        const double age=std::uint32_t(frameActorTime-cast.started)/1000.;
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const auto& camera=terrainView.WorldToClip();
        for(unsigned i=0;i<DarkSummonEvents.size();++i){
            if(casting&&age>=DarkSummonEvents[i])cast.triggered[i]=true;
            if(!cast.triggered[i])continue;
            const double sample=age-DarkSummonEvents[i]+m2::effects::DarkProtectionCastEvent;
            for(unsigned layer=0;layer<DarkProtectionCastLayers[0];++layer){
                const auto& track=darkProtectionCast[0][layer];
                auto particles=m2::effects::SampleBakedEffect(track,sample);
                if(particles.empty())continue;
                if(DarkProtectionCastDetached[0][layer]){
                    PlaceDetachedEffectParticles(particles,cast.history,sample,track.framesPerSecond);
                    darkProtectionView.Draw(particles,camera,{},0.f,identity,width,height,true);
                }else darkProtectionView.Draw(particles,camera,pose.position,pose.heading,identity,width,height,true);
            }
        }
    }

    void DrawLocalDarkSummonCast(const LocalRenderPose& pose){
        if(!localDarkSummonCast)return;
        auto& cast=*localDarkSummonCast;
        if(game.Combat().dead||std::uint32_t(frameActorTime-cast.started)/1000.>=DarkSummonVisualDuration){
            localDarkSummonCast.reset();
            return;
        }
        DrawDarkSummonCast(cast,pose,skillAnimating&&characterView.CurrentAnimation()=="dark_summon"&&!game.Combat().stunned);
    }

    void DrawRemoteDarkSummonCast(const m2::net::GameActor& actor,const LocalRenderPose& pose,const std::string& clip){
        auto found=remoteDarkSummonCasts.find(actor.vid);
        if(found!=remoteDarkSummonCasts.end()&&
           (found->second.generation!=actor.generation||actor.dead||
            std::uint32_t(frameActorTime-found->second.started)/1000.>=DarkSummonVisualDuration)){
            remoteDarkSummonCasts.erase(found);
            found=remoteDarkSummonCasts.end();
        }
        const auto& motion=actor.buffCast;
        const bool casting=motion.skill==m2::net::DarkSummonSkillId&&clip=="dark_summon"&&!actor.stunned&&!actor.dead;
        if(casting&&(found==remoteDarkSummonCasts.end()||found->second.started!=motion.startedMs))
            found=remoteDarkSummonCasts.insert_or_assign(actor.vid,DarkSummonCast{motion.startedMs,actor.generation,{},{}}).first;
        if(found!=remoteDarkSummonCasts.end())DrawDarkSummonCast(found->second,pose,casting);
    }

    void PruneDarkSummonCasts(){
        for(auto it=remoteDarkSummonCasts.begin();it!=remoteDarkSummonCasts.end();){
            const auto actor=game.Actors().find(it->first);
            if(actor==game.Actors().end()||actor->second.generation!=it->second.generation||
               std::uint32_t(frameActorTime-it->second.started)/1000.>=DarkSummonVisualDuration)
                it=remoteDarkSummonCasts.erase(it);
            else ++it;
        }
    }
