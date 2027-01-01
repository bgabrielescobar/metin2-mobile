    EffectView flyingTalismanEffects;
    std::string flyingTalismanError;
    static constexpr std::array<unsigned,4> FlyingTalismanLayers{4,4,6,7};
    std::array<std::array<m2::effects::BakedEffect,7>,m2::net::SkillMotionGrades> flyingTalismanPrep;
    std::array<m2::model::AttachmentPose,2> shamanRightFinger;
    struct FlyingTalismanCast {
        std::uint32_t started;
        unsigned race,grade;
        std::int32_t x,y;
        float z,heading;
    };
    std::optional<FlyingTalismanCast> localFlyingTalisman;

    bool LoadFlyingTalismanEffects(){
        const std::string root="effects/flying-talisman/";
        std::vector<std::uint8_t> bytes;
        std::vector<m2::assets::DecodedTexture> images;
        for(unsigned i=0;i<4;++i){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(root+"texture"+std::to_string(i)+".dds",bytes,flyingTalismanError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,flyingTalismanError,2*1024*1024))return false;
            images.push_back(std::move(image));
        }
        for(unsigned race:{3u,7u}){
            auto& finger=shamanRightFinger[race/4];
            const auto model="ninja-shaman-skills/race"+std::to_string(race)+"/shoot.m2bones";
            m2::model::BoneAnimation body;
            if(!AssetBytes(root+"race"+std::to_string(race)+".m2attach",bytes,flyingTalismanError,128032)||
               !m2::model::DecodeAttachment(bytes.data(),bytes.size(),finger,flyingTalismanError)||
               !AssetBytes(model,bytes,flyingTalismanError,8*1024*1024)||
               !m2::model::DecodeBoneAnimation(bytes.data(),bytes.size(),body,flyingTalismanError))return false;
            if(finger.hands!=1||finger.frames!=body.frames||finger.fps!=body.fps||finger.duration!=body.duration){
                flyingTalismanError="El anclaje de Talismán volador no coincide con la pose original";
                return false;
            }
        }
        for(unsigned grade=0;grade<FlyingTalismanLayers.size();++grade){
            for(unsigned layer=0;layer<FlyingTalismanLayers[grade];++layer){
                auto& effect=flyingTalismanPrep[grade][layer];
                const auto path=root+"grade"+std::to_string(grade)+"-"+std::to_string(layer)+".m2effect";
                if(!AssetBytes(path,bytes,flyingTalismanError,2*1024*1024)||
                   !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),effect,flyingTalismanError))return false;
                if(effect.textureCount!=images.size()||effect.framesPerSecond!=60){
                    flyingTalismanError="Secuencia de Talismán volador incompatible";
                    return false;
                }
            }
        }
        return flyingTalismanEffects.Load(images,flyingTalismanError);
    }
    bool SampleShamanProjectileLaunch(unsigned skill,unsigned race,unsigned grade,m2::model::Matrix4& hand)const{
        if((race!=3&&race!=7)||grade>=FlyingTalismanLayers.size())return false;
        if(skill==m2::net::FlyingTalismanSkillId)
            return SampleSwordShotHand(shamanRightFinger[race/4],m2::net::FlyingTalismanRelease[grade],hand);
        if(skill==m2::net::LightningShotSkillId)
            return SampleSwordShotHand(shamanRightFinger[race/4],m2::net::LightningShotRelease[grade],hand);
        return false;
    }
    void BeginFlyingTalismanPrep(){
        localFlyingTalisman=FlyingTalismanCast{m2::net::GameClient::ActorTimeMs(),modelRace,
            game.Skills().levels[m2::net::FlyingTalismanSkillId].master,GlobalX(),GlobalY(),localHeight,heading};
    }
    void DrawFlyingTalismanPrep(const FlyingTalismanCast& cast){
        if(!flyingTalismanEffects.Ready()||(cast.race!=3&&cast.race!=7)||cast.grade>=FlyingTalismanLayers.size())return;
        using Blend=ParticleSourceBlend;
        constexpr std::array<std::array<Blend,7>,4> blend{{
            {Blend::Alpha,Blend::Alpha,Blend::Alpha,Blend::Alpha},
            {Blend::One,Blend::Alpha,Blend::Alpha,Blend::Color},
            {Blend::Alpha,Blend::Alpha,Blend::Alpha,Blend::Alpha,Blend::Zero,Blend::One},
            {Blend::Alpha,Blend::Alpha,Blend::Alpha,Blend::Alpha,Blend::Alpha,Blend::Alpha,Blend::Color}}};
        const double elapsed=std::uint32_t(frameActorTime-cast.started)/1000.;
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const auto& cell=terrainScene.Center();
        const std::array<float,3> origin{float(cast.x-cell.baseX),-float(cast.y-cell.baseY),cast.z};
        for(unsigned layer=0;layer<FlyingTalismanLayers[cast.grade];++layer){
            const auto& effect=flyingTalismanPrep[cast.grade][layer];
            const auto source=blend[cast.grade][layer];
            auto particles=m2::effects::SampleBakedEffect(effect,elapsed,source==Blend::Alpha);
            // AttachEnable is off in every MSE layer. The finger supplies the birth pose.
            for(auto& q:particles){
                m2::model::Matrix4 hand=identity;
                SampleSwordShotHand(shamanRightFinger[cast.race/4],double(q.birthFrame)/effect.framesPerSecond,hand);
                const auto x=q.x,y=q.y,z=q.z;
                q.x=hand[0]*x+hand[4]*y+hand[8]*z+hand[12];
                q.y=hand[1]*x+hand[5]*y+hand[9]*z+hand[13];
                q.z=hand[2]*x+hand[6]*y+hand[10]*z+hand[14];
            }
            flyingTalismanEffects.Draw(particles,terrainView.WorldToClip(),origin,cast.heading,identity,width,height,false,source);
        }
    }
    void DrawLocalFlyingTalismanPrep(){
        if(!localFlyingTalisman)return;
        const auto& cast=*localFlyingTalisman;
        if(std::uint32_t(frameActorTime-cast.started)>1750u||game.Combat().dead||game.Combat().stunned||
           modelRace!=cast.race){
            localFlyingTalisman.reset();
            return;
        }
        DrawFlyingTalismanPrep(cast);
    }
    void DrawRemoteFlyingTalismanPrep(const m2::net::GameActor& actor){
        const auto& cast=actor.classProjectile;
        if(cast.skill!=m2::net::FlyingTalismanSkillId||std::uint32_t(frameActorTime-cast.startedMs)>1750u||
           actor.dead||actor.stunned)return;
        const auto& cell=terrainScene.Center();
        float ground=0.f;
        if(WorldHeight(float(cast.x-cell.baseX),float(cast.y-cell.baseY),ground))
            DrawFlyingTalismanPrep({cast.startedMs,actor.race,cast.grade,cast.x,cast.y,ground,cast.heading});
    }

    EffectView flyingTalismanFlightView,flyingTalismanImpactView;
    static constexpr std::array<unsigned,4> TalismanFlyLayers{4,4,6,6},TalismanImpactLayers{5,5,5,7};
    std::array<std::array<m2::effects::BakedEffect,6>,4> talismanFlyTracks;
    std::array<std::array<m2::effects::BakedEffect,7>,4> talismanImpactTracks;

    bool LoadFlyingTalismanFlight(){
        const std::string root="effects/flying-talisman/flight/";
        const auto load=[&](const std::string& phase,EffectView& view,auto& tracks,const auto& layers){
            std::vector<std::uint8_t> bytes;
            std::vector<m2::assets::DecodedTexture> images;
            for(unsigned i=0;i<5;++i){
                m2::assets::DecodedTexture image;
                if(!AssetBytes(root+phase+"-texture"+std::to_string(i)+".dds",bytes,flyingTalismanError,2*1024*1024)||
                   !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,flyingTalismanError,2*1024*1024))return false;
                images.push_back(std::move(image));
            }
            for(unsigned grade=0;grade<layers.size();++grade){
                for(unsigned layer=0;layer<layers[grade];++layer){
                    auto& track=tracks[grade][layer];
                    const auto path=root+phase+std::to_string(grade)+"-"+std::to_string(layer)+".m2effect";
                    if(!AssetBytes(path,bytes,flyingTalismanError,2*1024*1024)||
                       !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,flyingTalismanError))return false;
                    if(track.textureCount!=images.size()||track.framesPerSecond!=60){
                        flyingTalismanError="Secuencia de vuelo o impacto de Talismán volador incompatible";
                        return false;
                    }
                }
            }
            return view.Load(images,flyingTalismanError);
        };
        return load("fly",flyingTalismanFlightView,talismanFlyTracks,TalismanFlyLayers)&&
               load("impact",flyingTalismanImpactView,talismanImpactTracks,TalismanImpactLayers);
    }
    void DrawFlyingTalismanFlight(const ClassSkillFlight& shot,float baseX,float baseY){
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const auto& camera=terrainView.WorldToClip();
        if(shot.motion.Impacted()){
            const auto& p=shot.motion.Location();
            const double elapsed=std::uint32_t(frameActorTime-shot.impactedAt)/1000.;
            for(unsigned layer=0;layer<TalismanImpactLayers[shot.grade];++layer){
                const auto particles=m2::effects::SampleBakedEffect(talismanImpactTracks[shot.grade][layer],elapsed);
                flyingTalismanImpactView.Draw(particles,camera,{p[0]-baseX,p[1]+baseY,p[2]},0.f,identity,width,height);
            }
            return;
        }
        if(!shot.motion.Flying()||shot.emitterFrames.empty())return;
        auto local=shot.emitterFrames.back();
        local[12]-=baseX;local[13]+=baseY;
        const double elapsed=(shot.emitterFrames.size()-1)*m2::effects::SwordShotFlight::Step;
        for(unsigned layer=0;layer<TalismanFlyLayers[shot.grade];++layer){
            using Blend=ParticleSourceBlend;
            const auto source=shot.grade==0&&layer==1?Blend::One:shot.grade==2&&layer==2?Blend::Color:Blend::Alpha;
            auto particles=m2::effects::SampleBakedEffect(talismanFlyTracks[shot.grade][layer],elapsed,source==Blend::Alpha);
            const bool attached=layer!=2;
            if(!attached)PlaceFlightParticles(particles,shot.emitterFrames,baseX,baseY);
            flyingTalismanFlightView.Draw(particles,camera,{},0.f,attached?local:identity,width,height,false,source);
        }
    }
