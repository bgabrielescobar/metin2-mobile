    EffectView darkOrbView;
    std::string darkOrbError;
    unsigned darkOrbLocalGrade=0;
    static constexpr std::array<unsigned,4> DarkOrbChargeLayers{3,3,4,3},DarkOrbFlyLayers{4,4,4,5};
    static constexpr std::array<unsigned,4> DarkOrbImpactLayers{6,6,6,6};
    std::array<std::array<m2::effects::BakedEffect,4>,4> darkOrbCharge;
    std::array<std::array<m2::effects::BakedEffect,5>,4> darkOrbFly;
    std::array<std::array<m2::effects::BakedEffect,6>,4> darkOrbImpact;
    std::array<std::array<m2::effects::BakedEffect,4>,2> darkOrbDiscard;
    std::array<m2::model::AttachmentPose,2> darkOrbRightHand;
    m2::effects::EffectMesh darkOrbMesh;

    bool LoadDarkOrbEffects(){
        const std::string root="effects/dark-orb/";
        constexpr unsigned textureCount=9;
        std::vector<std::uint8_t> bytes;
        std::vector<m2::assets::DecodedTexture> textures;
        for(unsigned i=0;i<=textureCount;++i){
            const auto name=i==textureCount?std::string("mesh.tga"):"texture"+std::to_string(i)+".dds";
            m2::assets::DecodedTexture image;
            if(!AssetBytes(root+name,bytes,darkOrbError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,darkOrbError,2*1024*1024))return false;
            textures.push_back(std::move(image));
        }
        if(!AssetBytes(root+"orb.mde",bytes,darkOrbError,2*1024*1024)||
           !m2::effects::DecodeEffectMesh(bytes.data(),bytes.size(),darkOrbMesh,darkOrbError))return false;
        if(darkOrbMesh.frames.size()!=17){
            darkOrbError="Malla original de Orbe oscuro incompatible";
            return false;
        }
        const auto load=[&](const std::string& name,m2::effects::BakedEffect& track){
            if(!AssetBytes(root+name+".m2effect",bytes,darkOrbError,2*1024*1024)||
               !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,darkOrbError))return false;
            if(track.framesPerSecond!=60||track.textureCount!=textureCount){
                darkOrbError="Secuencia original de Orbe oscuro incompatible";
                return false;
            }
            return true;
        };
        for(unsigned race:{2u,6u}){
            const auto motion="sura-skills/race"+std::to_string(race)+"/geomhwan";
            auto& hand=darkOrbRightHand[race/4];
            m2::model::BoneAnimation bones;
            if(!AssetBytes(motion+".m2attach",bytes,darkOrbError,128032)||
               !m2::model::DecodeAttachment(bytes.data(),bytes.size(),hand,darkOrbError)||
               !AssetBytes(motion+".m2bones",bytes,darkOrbError,8*1024*1024)||
               !m2::model::DecodeBoneAnimation(bytes.data(),bytes.size(),bones,darkOrbError))return false;
            if(hand.hands!=1||hand.frames!=bones.frames||hand.duration!=bones.duration||hand.fps!=bones.fps){
                darkOrbError="El anclaje de Orbe oscuro no coincide con el movimiento original";
                return false;
            }
            for(unsigned grade=0;grade<4;++grade)
                if(!load("discard"+std::to_string(grade)+"-race"+std::to_string(race),darkOrbDiscard[race/4][grade]))return false;
        }
        const auto loadPhase=[&](const char* phase,auto& tracks,const auto& counts){
            for(unsigned grade=0;grade<counts.size();++grade)for(unsigned i=0;i<counts[grade];++i)
                if(!load(phase+std::to_string(grade)+"-"+std::to_string(i),tracks[grade][i]))return false;
            return true;
        };
        return loadPhase("charge",darkOrbCharge,DarkOrbChargeLayers)&&loadPhase("fly",darkOrbFly,DarkOrbFlyLayers)&&
               loadPhase("impact",darkOrbImpact,DarkOrbImpactLayers)&&darkOrbView.Load(textures,darkOrbError);
    }

    void DrawDarkOrbPrep(unsigned race,unsigned grade,double elapsed,const LocalRenderPose& pose,const m2::model::FrameSample& frame){
        if((race!=2&&race!=6)||grade>=DarkOrbChargeLayers.size()||!darkOrbView.Ready())return;
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        m2::model::Matrix4 hand;
        if(!m2::model::SampleAttachment(darkOrbRightHand[race/4],frame,0,hand))return;
        const auto& camera=terrainView.WorldToClip();
        for(unsigned i=0;i<DarkOrbChargeLayers[grade];++i){
            const auto particles=m2::effects::SampleBakedEffect(darkOrbCharge[grade][i],elapsed);
            if(!particles.empty())darkOrbView.Draw(particles,camera,pose.position,pose.heading,hand,width,height);
        }
        const auto dust=m2::effects::SampleBakedEffect(darkOrbDiscard[race/4][grade],elapsed);
        if(!dust.empty())darkOrbView.Draw(dust,camera,pose.position,pose.heading,identity,width,height);
    }

    void DrawLocalDarkOrbPrep(const LocalRenderPose& pose){
        if(game.OffensiveSkill().id!=m2::net::DarkOrbSkillId||!classSkillMotionEnds||
           characterView.CurrentAnimation()!="geomhwan"||game.Combat().dead||game.Combat().stunned)return;
        m2::model::FrameSample frame;
        if(characterView.SamplePose(modelSeconds,frame))
            DrawDarkOrbPrep(modelRace,darkOrbLocalGrade,modelSeconds-classSkillMotionEnds+2.,pose,frame);
    }

    void DrawRemoteDarkOrbPrep(const m2::net::GameActor& actor,double elapsed,const LocalRenderPose& pose){
        if((actor.race!=2&&actor.race!=6)||actor.classProjectile.skill!=m2::net::DarkOrbSkillId)return;
        m2::model::FrameSample frame;
        if(SampleRemoteHandFrame(darkOrbRightHand[actor.race/4],elapsed,false,frame))
            DrawDarkOrbPrep(actor.race,actor.classProjectile.grade,elapsed,pose,frame);
    }

    void DrawDarkOrbFlight(const ClassSkillFlight& shot,float baseX,float baseY){
        if(!darkOrbView.Ready()||shot.grade>=DarkOrbFlyLayers.size())return;
        const auto& camera=terrainView.WorldToClip();
        using Blend=ParticleSourceBlend;
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        if(shot.motion.Impacted()){
            const auto age=std::uint32_t(frameActorTime-shot.impactedAt)/1000.;
            const auto& point=shot.motion.Location();
            const std::array<float,3> position{point[0]-baseX,point[1]+baseY,point[2]};
            for(const auto& track:darkOrbImpact[shot.grade]){
                const auto particles=m2::effects::SampleBakedEffect(track,age);
                if(!particles.empty())darkOrbView.Draw(particles,camera,position,0.f,identity,width,height);
            }
            return;
        }
        if(!shot.motion.Flying()||shot.emitterFrames.empty())return;
        auto matrix=shot.emitterFrames.back();
        matrix[12]-=baseX;
        matrix[13]+=baseY;
        constexpr std::array<unsigned,4> detachedMasks{8,8,1,24},sourceColorMasks{0,2,10,0};
        const auto elapsed=std::uint32_t(frameActorTime-shot.launched)/1000.;
        for(unsigned i=0;i<DarkOrbFlyLayers[shot.grade];++i){
            const auto source=(sourceColorMasks[shot.grade]&(1u<<i))?Blend::Color:Blend::Alpha;
            auto particles=m2::effects::SampleBakedEffect(darkOrbFly[shot.grade][i],elapsed,source==Blend::Alpha);
            if(particles.empty())continue;
            const bool detached=detachedMasks[shot.grade]&(1u<<i);
            if(detached)PlaceFlightParticles(particles,shot.emitterFrames,baseX,baseY);
            darkOrbView.Draw(particles,camera,{},0.f,detached?identity:matrix,width,height,false,source);
        }
        constexpr std::array<std::array<float,4>,4> meshTint{{
            {1.f,1.f,1.f,1.f},{1.f,.960784f,1.f,1.f},
            {2.f,1.921568f,0.f,1.f},{.541176f,1.f,.203922f,1.f}
        }};
        const auto frame=std::size_t(elapsed/.020)%darkOrbMesh.frames.size();
        darkOrbView.DrawMeshes({{&darkOrbMesh.frames[frame],{0.f,shot.grade==3?-20.086f:-20.086315f,0.f},
                                 meshTint[shot.grade]}},9,camera,matrix,width,height,false,
                               shot.grade==2?Blend::One:Blend::Color);
    }
