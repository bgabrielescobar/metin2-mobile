    ActorView darkSummonView;
    std::array<bool,2> darkSummonLoadAttempted{};
    std::array<ActorAsset,2> darkSummonActors;

    void ResetDarkSummonModels(){
        darkSummonView.Destroy();
        darkSummonActors={};
        darkSummonLoadAttempted={};
        darkSummonView.SetLighting(characterLight);
    }

    bool EnsureDarkSummonModel(unsigned race){
        using namespace m2::model;
        const auto i=race-m2::net::DarkSummonMaleRace;
        const auto key=std::to_string(race);
        if(darkSummonLoadAttempted[i])return darkSummonView.HasModel(key);
        darkSummonLoadAttempted[i]=true;
        const auto reader=[this](const std::string& entry,std::vector<std::uint8_t>& bytes,std::string& error){
            if(entry.rfind("ymir work/monster/dark_sura/",0)!=0&&entry.rfind("ymir work/monster/dark_sura_w/",0)!=0){
                error="Textura fuera del catálogo de Invocación oscura";
                return false;
            }
            return AssetBytes("dark-summon/textures/"+entry,bytes,error,16*1024*1024);
        };
        constexpr std::array clips{ActorMotion::Idle,ActorMotion::Walk,ActorMotion::Run,ActorMotion::Attack,
                                   ActorMotion::Attack2,ActorMotion::Damage,ActorMotion::Dead};
        auto& asset=darkSummonActors[i];
        ActorView::Clips animations;
        for(auto motion:clips){
            const std::string name=ActorMotionName(motion);
            std::vector<std::uint8_t> bytes;
            ModelData clip;
            if(!AssetBytes("dark-summon/"+key+"/"+name+".m2model",bytes,actorError,16*1024*1024)||
               !DecodeModel(bytes.data(),bytes.size(),clip,actorError))return false;
            const std::array<float,3> low{clip.minX,clip.minY,clip.minZ},high{clip.maxX,clip.maxY,clip.maxZ};
            for(unsigned axis=0;axis<3;++axis){
                asset.minimum[axis]=animations.empty()?low[axis]:std::min(asset.minimum[axis],low[axis]);
                asset.maximum[axis]=animations.empty()?high[axis]:std::max(asset.maximum[axis],high[axis]);
            }
            asset.durations[unsigned(motion)]=clip.duration;
            animations.emplace_back(name,std::move(clip));
        }
        return darkSummonView.AddModel(key,animations,reader,actorError);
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
