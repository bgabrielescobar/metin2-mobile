    EffectView spiritStrikeView;
    std::string spiritStrikeError;
    unsigned spiritStrikeLocalGrade=0;
    static constexpr std::array<unsigned,4> SpiritStrikePrepLayers{3,3,4,4},SpiritStrikeFlyLayers{3,5,4,4};
    static constexpr std::array<unsigned,2> SpiritStrikeImpactLayers{4,5};
    std::array<std::array<m2::effects::BakedEffect,4>,4> spiritStrikePrep;
    std::array<std::array<m2::effects::BakedEffect,5>,4> spiritStrikeFly;
    std::array<std::array<m2::effects::BakedEffect,5>,2> spiritStrikeImpact;

    bool LoadSpiritStrikeEffects(){
        const std::string root="effects/spirit-strike/";
        constexpr unsigned textureCount=6;
        std::vector<std::uint8_t> bytes;
        std::vector<m2::assets::DecodedTexture> textures;
        for(unsigned i=0;i<textureCount;++i){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(root+"texture"+std::to_string(i)+".dds",bytes,spiritStrikeError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,spiritStrikeError,2*1024*1024))return false;
            textures.push_back(std::move(image));
        }
        const auto load=[&](const char* phase,auto& tracks,const auto& counts){
            for(unsigned grade=0;grade<counts.size();++grade)for(unsigned i=0;i<counts[grade];++i){
                const auto name=root+phase+std::to_string(grade)+"-"+std::to_string(i)+".m2effect";
                auto& track=tracks[grade][i];
                if(!AssetBytes(name,bytes,spiritStrikeError,2*1024*1024)||
                   !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,spiritStrikeError))return false;
                if(track.framesPerSecond!=60||track.textureCount!=textureCount){
                    spiritStrikeError="Secuencia original de Golpe espiritual incompatible";
                    return false;
                }
            }
            return true;
        };
        return load("prep",spiritStrikePrep,SpiritStrikePrepLayers)&&
               load("fly",spiritStrikeFly,SpiritStrikeFlyLayers)&&
               load("impact",spiritStrikeImpact,SpiritStrikeImpactLayers)&&
               spiritStrikeView.Load(textures,spiritStrikeError);
    }

    void DrawSpiritStrikePrep(unsigned race,unsigned grade,double elapsed,const LocalRenderPose& pose,
                              const m2::model::FrameSample& frame){
        if((race!=2&&race!=6)||grade>=SpiritStrikePrepLayers.size()||!spiritStrikeView.Ready())return;
        m2::model::Matrix4 finger;
        // Both original motions use maryeong.GR2 and the same Finger22 socket.
        if(!m2::model::SampleAttachment(darkStrikeFinger[race/4],frame,0,finger))return;
        finger[13]-=10.f;
        finger[14]+=10.f;
        for(unsigned i=0;i<SpiritStrikePrepLayers[grade];++i){
            const auto particles=m2::effects::SampleBakedEffect(spiritStrikePrep[grade][i],elapsed);
            if(!particles.empty())
                spiritStrikeView.Draw(particles,terrainView.WorldToClip(),pose.position,pose.heading,finger,
                                      width,height,i==0,ParticleSourceBlend::Alpha,grade==0&&i==1?4.f:1.f);
        }
    }

    void DrawLocalSpiritStrikePrep(const LocalRenderPose& pose){
        if(game.OffensiveSkill().id!=m2::net::SpiritStrikeSkillId||
           !classSkillMotionEnds||characterView.CurrentAnimation()!="maryeong"||
           game.Combat().dead||game.Combat().stunned)return;
        m2::model::FrameSample frame;
        if(characterView.SamplePose(modelSeconds,frame))
            DrawSpiritStrikePrep(modelRace,spiritStrikeLocalGrade,
                                 modelSeconds-classSkillMotionEnds+m2::net::DarkStrikeDuration,pose,frame);
    }

    void DrawRemoteSpiritStrikePrep(const m2::net::GameActor& actor,double elapsed,const LocalRenderPose& pose){
        if((actor.race!=2&&actor.race!=6)||actor.classProjectile.skill!=m2::net::SpiritStrikeSkillId)return;
        m2::model::FrameSample frame;
        if(SampleRemoteHandFrame(darkStrikeFinger[actor.race/4],elapsed,false,frame))
            DrawSpiritStrikePrep(actor.race,actor.classProjectile.grade,elapsed,pose,frame);
    }

    void DrawSpiritStrikeFlight(const ClassSkillFlight& shot,float baseX,float baseY){
        if(!spiritStrikeView.Ready()||shot.grade>=SpiritStrikeFlyLayers.size())return;
        const auto& camera=terrainView.WorldToClip();
        if(shot.motion.Impacted()){
            constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
            const auto elapsed=std::uint32_t(frameActorTime-shot.impactedAt)/1000.;
            const unsigned variant=shot.grade==3;
            const auto& point=shot.motion.Location();
            const std::array<float,3> position{point[0]-baseX,point[1]+baseY,point[2]};
            for(unsigned i=0;i<SpiritStrikeImpactLayers[variant];++i){
                const auto particles=m2::effects::SampleBakedEffect(spiritStrikeImpact[variant][i],elapsed);
                if(!particles.empty())spiritStrikeView.Draw(particles,camera,position,0.f,identity,width,height,i==0);
            }
            return;
        }
        if(!shot.motion.Flying()||shot.emitterFrames.empty())return;
        auto matrix=shot.emitterFrames.back();
        matrix[12]-=baseX;
        matrix[13]+=baseY;
        const auto elapsed=std::uint32_t(frameActorTime-shot.launched)/1000.;
        for(unsigned i=0;i<SpiritStrikeFlyLayers[shot.grade];++i){
            const auto particles=m2::effects::SampleBakedEffect(spiritStrikeFly[shot.grade][i],elapsed);
            if(!particles.empty())
                spiritStrikeView.Draw(particles,camera,{},0.f,matrix,width,height,i==0,
                                      ParticleSourceBlend::Alpha,shot.grade==0&&i==1?4.f:1.f);
        }
    }
