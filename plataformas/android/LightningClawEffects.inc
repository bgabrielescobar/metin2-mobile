    std::array<EffectView,3> lightningClawViews;
    using ClawLayers=std::array<m2::effects::BakedEffect,4>;
    std::array<std::array<ClawLayers,3>,4> lightningClawTracks;
    std::deque<ClassSkillFlight> lightningJumpVisuals;
    std::uint64_t lastLightningJump=0;

    bool LoadLightningClaw(std::string& error){
        const std::string root="effects/lightning-claw/";
        constexpr unsigned counts[]={14,7,10};
        std::vector<std::uint8_t> bytes;
        const auto read=[&](const std::string& name){return AssetBytes(root+name,bytes,error,2*1024*1024);};
        for(unsigned phase=0;phase<3;++phase){
            const auto part=std::to_string(phase)+"-";
            std::vector<m2::assets::DecodedTexture> images;
            for(unsigned i=0;i<counts[phase];++i){
                m2::assets::DecodedTexture image;
                if(!read(part+std::to_string(i)+".dds")||
                   !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,error))return false;
                images.push_back(std::move(image));
            }
            if(!lightningClawViews[phase].Load(images,error))return false;
            for(unsigned grade=0;grade<4;++grade){
                const unsigned first=phase==1?1:0,last=phase==1?std::max(1u,grade):1;
                for(unsigned mode=first;mode<=last;++mode){
                    auto& fx=lightningClawTracks[grade][phase][mode];
                    if(!read(std::to_string(grade)+"-"+part+std::to_string(mode)+".m2effect")||
                       !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),fx,error)||
                       fx.framesPerSecond!=60||fx.textureCount!=counts[phase])return false;
                }
            }
        }
        return true;
    }
    void DrawClawLayers(unsigned grade,unsigned phase,double age,const std::array<float,3>& position,
                        float heading,const m2::model::Matrix4& transform){
        if(age<0||grade>=4)return;
        constexpr ParticleSourceBlend sources[]={ParticleSourceBlend::Alpha,ParticleSourceBlend::Color,
                                                ParticleSourceBlend::One,ParticleSourceBlend::Color};
        for(unsigned mode=0;mode<4;++mode){
            const auto& fx=lightningClawTracks[grade][phase][mode];
            if(fx.frames.empty())continue;
            const auto particles=m2::effects::SampleBakedEffect(fx,age,mode==0);
            if(!particles.empty())lightningClawViews[phase].Draw(particles,terrainView.WorldToClip(),position,
                heading,transform,width,height,false,sources[mode],1.f,false,mode>=2);
        }
    }
    void DrawLightningClawPrep(unsigned race,unsigned grade,double elapsed,const LocalRenderPose& pose){
        if((race!=3&&race!=7)||elapsed<.310219||elapsed>=1.5)return;
        m2::model::Matrix4 hand;
        if(SampleSwordShotHand(dragonHands[race/4],elapsed,hand))
            DrawClawLayers(grade,0,elapsed-.310219,pose.position,pose.heading,hand);
    }
    void DrawLocalLightningClawPrep(const LocalRenderPose& pose){
        using namespace m2::net;
        if(game.OffensiveSkill().id!=LightningClawSkillId||!classSkillMotionEnds||
           characterView.CurrentAnimation()!="shoot"||game.Combat().dead||game.Combat().stunned)return;
        DrawLightningClawPrep(modelRace,game.Skills().levels[LightningClawSkillId].master,
                              modelSeconds-classSkillMotionEnds+1.5,pose);
    }
    void DrawLightningClawFlight(const ClassSkillFlight& shot,float baseX,float baseY){
        if(shot.motion.Impacted()){
            constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
            const auto& p=shot.motion.Location();
            DrawClawLayers(shot.grade,2,std::uint32_t(frameActorTime-shot.impactedAt)/1000.,
                           {p[0]-baseX,p[1]+baseY,p[2]},0,identity);
        }else if(shot.motion.Flying()&&!shot.emitterFrames.empty()){
            auto matrix=shot.emitterFrames.back();
            matrix[12]-=baseX;matrix[13]+=baseY;
            if(shot.grade>=lightningClawTracks.size())return;
            const auto age=(shot.emitterFrames.size()-1)*m2::effects::SwordShotFlight::Step;
            const auto visible=m2::flight::ClawEmitterAge(lightningClawTracks[shot.grade][1][1],age,shot.skillBit!=0);
            DrawClawLayers(shot.grade,1,visible,{},0,matrix);
        }
    }
    void UpdateLightningJumps(std::uint32_t now){
        const auto& cell=terrainScene.Center();
        const auto center=[&](std::uint32_t vid,const m2::net::GameActorPose& pose){
            if(vid==game.World().vid)return std::array<float,3>{float(GlobalX()),-float(GlobalY()),localHeight+80.f};
            float z=pose.z;
            WorldHeight(pose.x-cell.baseX,pose.y-cell.baseY,z);
            return std::array<float,3>{pose.x,-pose.y,z+80.f};
        };
        for(const auto& event:game.LightningJumps()){
            if(event.sequence<=lastLightningJump)continue;
            lastLightningJump=event.sequence;
            if(std::uint32_t(now-event.receivedMs)>1000u)continue;
            if(lightningJumpVisuals.size()>=32)lightningJumpVisuals.pop_front();
            auto& shot=lightningJumpVisuals.emplace_back();
            // The indexed PC chain event always uses the base pokroe.msf.
            shot.skill=m2::net::LightningClawSkillId;
            shot.launched=event.receivedMs;shot.target=event.target;shot.generation=event.targetGeneration;
            shot.goal=center(event.target,event.destination);
            FollowClassSkillTarget(shot,now);
            shot.motion.Start(center(event.source,event.origin),shot.goal,m2::effects::LightningClawProfile);
            shot.emitterFrames={shot.SampleEmitter()};
        }
        while(!lightningJumpVisuals.empty()&&std::uint32_t(now-lightningJumpVisuals.front().launched)>5600)
            lightningJumpVisuals.pop_front();
        for(auto& shot:lightningJumpVisuals)AdvanceClassSkillFlight(shot,now);
    }
