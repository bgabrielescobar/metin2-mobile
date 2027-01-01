    struct PoisonCloudCast {
        unsigned model,grade,skill;
        std::uint32_t started,generation;
        LocalRenderPose pose;
        double stopped=std::numeric_limits<double>::infinity();
    };
    EffectView poisonCloudView,poisonArrowView;
    std::array<std::array<m2::effects::BakedEffect,4>,2> poisonCloudTracks,poisonArrowTracks;
    std::optional<PoisonCloudCast> localPoisonCloud;
    std::map<std::uint32_t,PoisonCloudCast> remotePoisonClouds;
    double poisonCloudLifetime=0;

    bool LoadPoisonCloudEffects(std::string& error){
        poisonCloudLifetime=0;
        return LoadPoisonCast(false,error)&&LoadPoisonCast(true,error)&&LoadPoisonFlight(error);
    }
    bool LoadPoisonCast(bool arrow,std::string& error){
        const std::string root=arrow?"effects/poison-arrow/":"effects/poison-cloud/";
        auto& tracks=arrow?poisonArrowTracks:poisonCloudTracks;
        std::vector<std::uint8_t> bytes;
        std::vector<m2::assets::DecodedTexture> textures(arrow?5:2);
        for(unsigned i=0;i<textures.size();++i){
            if(!AssetBytes(root+std::to_string(i)+".dds",bytes,error,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),textures[i],error,2*1024*1024))return false;
        }
        for(unsigned model=0;model<2;++model)for(unsigned grade=0;grade<4;++grade){
            auto& track=tracks[model][grade];
            if(!AssetBytes(root+std::to_string(model)+"-"+std::to_string(grade)+".m2effect",bytes,error,2*1024*1024)||
               !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,error)||
               track.textureCount!=textures.size()||track.framesPerSecond!=60)return false;
            poisonCloudLifetime=std::max(poisonCloudLifetime,track.frames.size()/60.);
        }
        return (arrow?poisonArrowView:poisonCloudView).Load(textures,error);
    }
    void BeginPoisonCast(const char* clip,unsigned skill){
        const auto grade=game.Skills().levels[skill].master;
        localPoisonCloud=PoisonCloudCast{modelRace/4u,grade,skill,m2::net::GameClient::ActorTimeMs(),0,{ActorPosition(),heading}};
        BeginClassSkillFlight(skill);
        StartAnimationSound(clip,skill,grade);
    }
    void DrawPoisonCloudCast(PoisonCloudCast& cast,double age,bool casting){
        if(cast.grade>=4||cast.model>=2)return;
        if(!casting)cast.stopped=std::min(cast.stopped,age);
        const bool arrow=cast.skill==m2::net::PoisonArrowSkillId;
        const auto& tracks=arrow?poisonArrowTracks:poisonCloudTracks;
        auto particles=m2::effects::SampleBakedEffect(tracks[cast.model][cast.grade],age);
        particles.erase(std::remove_if(particles.begin(),particles.end(),[&](const auto& q){
            return q.birthFrame/60.>cast.stopped;
        }),particles.end());
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        if(!particles.empty())(arrow?poisonArrowView:poisonCloudView).Draw(particles,terrainView.WorldToClip(),cast.pose.position,
            cast.pose.heading,identity,width,height);
    }
    void DrawPoisonCloudEffects(){
        using namespace m2::net;
        if(localPoisonCloud){
            const auto dt=std::uint32_t(frameActorTime-localPoisonCloud->started);
            if(dt<0x80000000u){
                const double age=dt/1000.;
                if(age>=poisonCloudLifetime)localPoisonCloud.reset();
                else DrawPoisonCloudCast(*localPoisonCloud,age,game.OffensiveSkill().active&&
                    game.OffensiveSkill().id==localPoisonCloud->skill);
            }
        }
        for(auto it=remotePoisonClouds.begin();it!=remotePoisonClouds.end();){
            const auto found=game.Actors().find(it->first);
            if(found==game.Actors().end()||found->second.generation!=it->second.generation||
               std::uint32_t(frameActorTime-it->second.started)/1000.>=poisonCloudLifetime)it=remotePoisonClouds.erase(it);
            else ++it;
        }
        const auto& cell=terrainScene.Center();
        for(auto vid:actorVisibleLast){
            const auto found=game.Actors().find(vid);
            if(found==game.Actors().end())continue;
            const auto& actor=found->second;
            if(!IsPlayerActor(actor)||(actor.race!=1&&actor.race!=5))continue;
            const auto& shot=actor.classProjectile;
            const bool casting=(shot.skill==PoisonCloudSkillId||shot.skill==PoisonArrowSkillId)&&!shot.poseInterrupted&&!actor.dead&&!actor.stunned;
            auto it=remotePoisonClouds.find(vid);
            if(casting&&(it==remotePoisonClouds.end()||it->second.started!=shot.startedMs)){
                if(std::uint32_t(frameActorTime-shot.startedMs)/1000.>=poisonCloudLifetime)continue;
                const float x=shot.x-cell.baseX,y=shot.y-cell.baseY;
                float z=0;
                if(!WorldHeight(x,y,z))continue;
                PoisonCloudCast cast{actor.race/4u,shot.grade,shot.skill,shot.startedMs,actor.generation,{{x,-y,z},shot.heading}};
                it=remotePoisonClouds.insert_or_assign(vid,cast).first;
            }
            if(it!=remotePoisonClouds.end())
                DrawPoisonCloudCast(it->second,std::uint32_t(frameActorTime-it->second.started)/1000.,casting);
        }
    }

    EffectView poisonBeamView;
    using PoisonLaunchPoints=std::array<std::array<std::array<float,3>,4>,2>;
    PoisonLaunchPoints poisonLaunch,poisonArrowLaunch;
    std::array<std::array<m2::effects::BakedEffect,3>,4> poisonBeamTracks;
    std::array<std::array<float,4>,4> poisonTailColors;
    bool LoadPoisonLaunch(const std::string& root,PoisonLaunchPoints& points,std::string& error){
        std::vector<std::uint8_t> bytes;
        if(!AssetBytes(root+"launch.json",bytes,error,4096))return false;
        rapidjson::Document launch;launch.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(!launch.IsArray()||launch.Size()!=2)return false;
        for(unsigned model=0;model<2;++model){
            if(!launch[model].IsArray()||launch[model].Size()!=4)return false;
            for(unsigned grade=0;grade<4;++grade){
                const auto& point=launch[model][grade];
                if(!point.IsArray()||point.Size()!=3)return false;
                for(unsigned i=0;i<3;++i){
                    if(!point[i].IsNumber()||!std::isfinite(point[i].GetFloat()))return false;
                    points[model][grade][i]=point[i].GetFloat();
                }
            }
        }
        return true;
    }
    bool LoadPoisonFlight(std::string& error){
        const std::string root="effects/poison-cloud/";
        if(!LoadPoisonLaunch(root,poisonLaunch,error)||
           !LoadPoisonLaunch("effects/poison-arrow/",poisonArrowLaunch,error))return false;
        std::vector<std::uint8_t> bytes;
        if(!AssetBytes(root+"beam.json",bytes,error,4096))return false;
        rapidjson::Document beam;beam.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(!beam.IsObject()||!beam.HasMember("colors")||!beam["colors"].IsArray()||beam["colors"].Size()!=4||
           !beam.HasMember("textures")||!beam["textures"].IsUint()||beam["textures"].GetUint()!=9)return false;
        std::vector<m2::assets::DecodedTexture> textures(9);
        for(unsigned i=0;i<textures.size();++i){
            if(!AssetBytes(root+"beam-"+std::to_string(i)+".dds",bytes,error,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),textures[i],error,2*1024*1024))return false;
        }
        for(unsigned grade=0;grade<4;++grade){
            if(!beam["colors"][grade].IsUint())return false;
            const auto rgb=beam["colors"][grade].GetUint();
            poisonTailColors[grade]={((rgb>>16)&255)/255.f,((rgb>>8)&255)/255.f,(rgb&255)/255.f,(rgb>>24)/255.f};
            for(unsigned channel=0;channel<3;++channel){
                auto& track=poisonBeamTracks[grade][channel];
                if(!AssetBytes(root+"beam-"+std::to_string(grade)+"-"+std::to_string(channel)+".m2effect",bytes,error,2*1024*1024)||
                   !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,error)||
                   track.textureCount>textures.size()||track.framesPerSecond!=60)return false;
            }
        }
        return poisonBeamView.Load(textures,error);
    }
