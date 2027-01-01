    EffectView lightningCallView;
    std::array<std::array<m2::effects::BakedEffect,2>,4> lightningCallLayers;
    struct LightningCallVisual {
        unsigned grade;
        std::uint32_t started,casterGeneration,target,generation;
        std::array<float,3> goal;
        bool fixed=false;
    };
    std::map<std::uint32_t,LightningCallVisual> lightningCalls;

    bool LoadLightningCall(std::string& error){
        const std::string root="effects/lightning-call/";
        std::vector<std::uint8_t> bytes;
        const auto read=[&](const std::string& name){return AssetBytes(root+name,bytes,error,2*1024*1024);};
        std::vector<m2::assets::DecodedTexture> textures;
        for(auto name:{"noejeon_light copy.dds","ls1_1 copy.dds","sohwanland_splash.dds","w_star.dds",
                       "shamandust.dds","chip.dds","splitlife_akkan_combat4.dds","0001.dds","0002.dds",
                       "0003.dds","0004.dds","0005.dds","0006.dds","bottom.dds"}){
            m2::assets::DecodedTexture image;
            if(!read(name)||!m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,error))return false;
            textures.push_back(std::move(image));
        }
        for(unsigned grade=0;grade<4;++grade){
            for(unsigned layer=0;layer<(grade==0?1u:2u);++layer){
                auto& fx=lightningCallLayers[grade][layer];
                if(!read(std::to_string(grade)+"-"+std::to_string(layer)+".m2effect")||
                   !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),fx,error)||
                   fx.textureCount!=textures.size()||fx.framesPerSecond!=60)return false;
            }
        }
        return lightningCallView.Load(textures,error);
    }

    void BeginLightningCall(std::uint32_t target,std::uint32_t generation,float x,float y){
        using namespace m2::net;
        const auto grade=game.Skills().levels[LightningCallSkillId].master;
        lightningCalls[game.World().vid]={grade,GameClient::ActorTimeMs(),0,target,generation,{x,-y,0}};
        StartAnimationSound("byeorak",LightningCallSkillId,grade);
    }
    void DrawLightningCalls(){
        using namespace m2::net;
        if(!lightningCallView.Ready()||!terrainScene.Ready())return;
        const auto& cell=terrainScene.Center();
        for(const auto vid:actorVisibleLast){
            if(lightningCalls.size()>=13)break;
            const auto it=game.Actors().find(vid);
            if(it==game.Actors().end())continue;
            const auto& actor=it->second;
            const auto& cast=actor.meleeSkill;
            if(cast.skill!=LightningCallSkillId||!cast.aim.valid||actor.dead||actor.stunned||
               std::uint32_t(frameActorTime-cast.startedMs)>1200)continue;
            auto& entry=lightningCalls[vid];
            if(entry.started!=cast.startedMs||entry.casterGeneration!=actor.generation)
                entry={cast.grade,cast.startedMs,actor.generation,cast.aim.target,cast.aim.targetGeneration,
                       {float(cast.aim.x),-float(cast.aim.y),0}};
        }
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        for(auto it=lightningCalls.begin();it!=lightningCalls.end();){
            auto& cast=it->second;
            const auto dt=std::uint32_t(frameActorTime-cast.started);
            if(dt>=0x80000000u){++it;continue;}
            if(dt>1200||cast.grade>=4){it=lightningCalls.erase(it);continue;}
            const double elapsed=dt/1000.-LightningCallStart(cast.grade);
            if(!cast.fixed){
                const auto caster=game.Actors().find(it->first);
                const bool interrupted=it->first==game.World().vid?
                    (!game.OffensiveSkill().active||game.OffensiveSkill().id!=LightningCallSkillId):
                    (caster==game.Actors().end()||caster->second.generation!=cast.casterGeneration||
                     caster->second.meleeSkill.startedMs!=cast.started||caster->second.meleeSkill.skill!=LightningCallSkillId);
                if(interrupted){it=lightningCalls.erase(it);continue;}
                if(elapsed<0){++it;continue;}
                // The PC effect samples the target center once and stays there.
                float ground=0;
                WorldHeight(cast.goal[0]-cell.baseX,-cast.goal[1]-cell.baseY,ground);
                cast.goal[2]=ground+60.f;
                FollowClassSkillTarget(cast,frameActorTime);
                cast.fixed=true;
            }
            const std::array<float,3> position{cast.goal[0]-cell.baseX,cast.goal[1]+cell.baseY,cast.goal[2]};
            for(unsigned i=0;i<2;++i){
                const auto& fx=lightningCallLayers[cast.grade][i];
                if(fx.frames.empty())continue;
                const auto particles=m2::effects::SampleBakedEffect(fx,elapsed);
                if(!particles.empty())lightningCallView.Draw(particles,terrainView.WorldToClip(),position,0,
                    identity,width,height,false,i?ParticleSourceBlend::Color:ParticleSourceBlend::Alpha);
            }
            ++it;
        }
    }
