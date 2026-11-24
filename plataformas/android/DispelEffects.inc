    EffectView dispelView;
    std::string dispelError;
    unsigned dispelLocalGrade=0;
    std::array<m2::model::AttachmentPose,2> dispelFinger,dispelHand;
    static constexpr std::array<unsigned,4> DispelChargeLayers{5,6,6,6},DispelImpactLayers{6,6,6,7};
    std::array<std::array<m2::effects::BakedEffect,6>,4> dispelCharge;
    std::array<std::array<m2::effects::BakedEffect,4>,2> dispelDetachedCharge;
    std::array<std::array<m2::effects::BakedEffect,8>,4> dispelFlight;
    std::array<std::array<m2::effects::BakedEffect,7>,4> dispelImpact;

    bool LoadDispelEffects(){
        constexpr unsigned textureCount=10;
        const std::string root="effects/dispel/";
        std::vector<std::uint8_t> bytes;
        std::vector<m2::assets::DecodedTexture> textures;
        for(unsigned i=0;i<textureCount;++i){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(root+"texture"+std::to_string(i)+".dds",bytes,dispelError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,dispelError,2*1024*1024))return false;
            textures.push_back(std::move(image));
        }
        const auto load=[&](const std::string& name,m2::effects::BakedEffect& effect){
            if(!AssetBytes(root+name+".m2effect",bytes,dispelError,2*1024*1024)||
               !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),effect,dispelError))return false;
            if(effect.framesPerSecond==60&&effect.textureCount==textureCount)return true;
            dispelError="Secuencia original de Anular magia incompatible";
            return false;
        };
        for(unsigned race:{2u,6u}){
            const auto prefix="sura-skills/race"+std::to_string(race)+"/pabeop";
            m2::model::BoneAnimation motion;
            if(!AssetBytes(prefix+".m2bones",bytes,dispelError,8*1024*1024)||
               !m2::model::DecodeBoneAnimation(bytes.data(),bytes.size(),motion,dispelError))return false;
            const auto loadBone=[&](const char* name,m2::model::AttachmentPose& track){
                if(!AssetBytes(prefix+name+".m2attach",bytes,dispelError,128032)||
                   !m2::model::DecodeAttachment(bytes.data(),bytes.size(),track,dispelError))return false;
                if(track.hands==1&&track.frames==motion.frames&&track.fps==motion.fps&&
                   track.duration==motion.duration&&track.duration==m2::net::DispelDuration)return true;
                dispelError="Anclaje de Anular magia incompatible";
                return false;
            };
            if(!loadBone("-charge",dispelFinger[race/4])||!loadBone("-launch",dispelHand[race/4]))return false;
        }
        for(unsigned grade=0;grade<DispelChargeLayers.size();++grade){
            const auto number=std::to_string(grade)+"-";
            for(unsigned i=0;i<DispelChargeLayers[grade];++i){
                const auto name="charge"+number+std::to_string(i);
                if(i==2){
                    for(unsigned race:{2u,6u})
                        if(!load(name+"-race"+std::to_string(race),dispelDetachedCharge[race/4][grade]))return false;
                }else if(!load(name,dispelCharge[grade][i]))return false;
            }
            for(unsigned i=0;i<dispelFlight[grade].size();++i)
                if(!load("flight"+number+std::to_string(i),dispelFlight[grade][i]))return false;
            for(unsigned i=0;i<DispelImpactLayers[grade];++i)
                if(!load("impact"+number+std::to_string(i),dispelImpact[grade][i]))return false;
        }
        return dispelView.Load(textures,dispelError);
    }

    void DrawDispelPrep(unsigned race,unsigned grade,double elapsed,const LocalRenderPose& pose,
                        const m2::model::FrameSample& frame){
        if((race!=2&&race!=6)||grade>=DispelChargeLayers.size()||!dispelView.Ready())return;
        m2::model::Matrix4 finger;
        if(!m2::model::SampleAttachment(dispelFinger[race/4],frame,0,finger))return;
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        for(unsigned i=0;i<DispelChargeLayers[grade];++i){
            const bool detached=i==2;
            const auto& effect=detached?dispelDetachedCharge[race/4][grade]:dispelCharge[grade][i];
            const auto particles=m2::effects::SampleBakedEffect(effect,elapsed);
            if(!particles.empty())dispelView.Draw(particles,terrainView.WorldToClip(),pose.position,
                pose.heading,detached?identity:finger,width,height,i==0||detached);
        }
    }

    void DrawRemoteDispelPrep(const m2::net::GameActor& actor,double elapsed,const LocalRenderPose& pose){
        if((actor.race!=2&&actor.race!=6)||actor.classProjectile.skill!=m2::net::DispelSkillId)return;
        m2::model::FrameSample frame;
        if(SampleRemoteHandFrame(dispelFinger[actor.race/4],elapsed,false,frame))
            DrawDispelPrep(actor.race,actor.classProjectile.grade,elapsed,pose,frame);
    }

    void DrawLocalDispelPrep(const LocalRenderPose& pose){
        if(game.OffensiveSkill().id!=m2::net::DispelSkillId||!classSkillMotionEnds||
           characterView.CurrentAnimation()!="pabeop"||game.Combat().dead||game.Combat().stunned)return;
        m2::model::FrameSample frame;
        if(characterView.SamplePose(modelSeconds,frame))
            DrawDispelPrep(modelRace,dispelLocalGrade,modelSeconds-classSkillMotionEnds+m2::net::DispelDuration,pose,frame);
    }

    void DrawDispelFlight(const ClassSkillFlight& shot,float baseX,float baseY){
        if(!dispelView.Ready()||shot.grade>=DispelImpactLayers.size())return;
        const auto& camera=terrainView.WorldToClip();
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        if(shot.motion.Impacted()){
            const auto& point=shot.motion.Location();
            const double elapsed=std::uint32_t(frameActorTime-shot.impactedAt)/1000.;
            const std::array<float,3> position{point[0]-baseX,point[1]+baseY,point[2]};
            for(unsigned i=0;i<DispelImpactLayers[shot.grade];++i){
                const auto particles=m2::effects::SampleBakedEffect(dispelImpact[shot.grade][i],elapsed);
                if(!particles.empty())dispelView.Draw(particles,camera,position,0.f,identity,width,height,i<2||i==4||i==5);
            }
            return;
        }
        if(!shot.motion.Flying()||shot.emitterFrames.empty())return;
        auto emitter=shot.emitterFrames.back();
        emitter[12]-=baseX;emitter[13]+=baseY;
        for(unsigned i=0;i<dispelFlight[shot.grade].size();++i){
            const auto particles=m2::effects::SampleBakedEffect(dispelFlight[shot.grade][i],shot.motion.Age());
            if(!particles.empty())dispelView.Draw(particles,camera,{},0.f,emitter,width,height,i>=2&&i<=4);
        }
    }
