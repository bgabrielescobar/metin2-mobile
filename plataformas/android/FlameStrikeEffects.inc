    EffectView flameStrikeEffects;
    std::string flameStrikeError;
    static constexpr std::array<unsigned,m2::net::SkillMotionGrades> FlameStrikeLayers{6,10,11,16};
    std::array<std::array<m2::effects::BakedEffect,16>,m2::net::SkillMotionGrades> flameStrikeTracks;
    unsigned flameStrikeGrade=0;
    double flameStrikeAnimationStart=0.;
    m2::world::CameraWave flameStrikeCameraWave;
    std::optional<std::uint32_t> flameStrikeCameraFrame;
    bool flameStrikeCameraCuePlayed=false;

    bool LoadFlameStrikeEffects(){
        constexpr unsigned textureCount=8;
        const std::string root="effects/flame-strike/";
        std::vector<std::uint8_t> bytes;
        std::vector<m2::assets::DecodedTexture> textures;
        for(unsigned i=0;i<textureCount;++i){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(root+"texture"+std::to_string(i)+".dds",bytes,flameStrikeError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,flameStrikeError,2*1024*1024))return false;
            textures.push_back(std::move(image));
        }
        for(unsigned grade=0;grade<FlameStrikeLayers.size();++grade){
            for(unsigned layer=0;layer<FlameStrikeLayers[grade];++layer){
                auto& track=flameStrikeTracks[grade][layer];
                const auto path=root+"grade"+std::to_string(grade)+"-"+std::to_string(layer)+".m2effect";
                if(!AssetBytes(path,bytes,flameStrikeError,2*1024*1024)||
                   !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,flameStrikeError))return false;
                if(track.textureCount!=textureCount||track.framesPerSecond!=60){
                    flameStrikeError="Secuencia original de Golpe de Llama incompatible";
                    return false;
                }
            }
        }
        return flameStrikeEffects.Load(textures,flameStrikeError);
    }
    void BeginFlameStrikeEffects(){
        flameStrikeGrade=game.Skills().levels[m2::net::FlameStrikeSkillId].master;
        flameStrikeAnimationStart=modelSeconds;
        flameStrikeCameraCuePlayed=false;
        StartAnimationSound("hwayeom");
    }
    void ResetFlameStrikeCamera(){
        flameStrikeCameraWave.Reset();
        flameStrikeCameraFrame.reset();
    }
    std::array<float,3> SampleFlameStrikeCamera(std::uint32_t now){
        using namespace m2::world;
        const auto frameMs=std::uint32_t(now-flameStrikeCameraFrame.value_or(now));
        flameStrikeCameraFrame=now;
        const CameraWaveCue* latest=nullptr;
        double latestAge=0.;
        const auto consider=[&](const CameraWaveCue& cue,double age){
            if(!latest||age<latestAge){
                latest=&cue;
                latestAge=age;
            }
        };
        if(!flameStrikeCameraCuePlayed&&LocalFlameStrikeCasting()&&flameStrikeGrade<FlameStrikeCameraCues.size()){
            const auto& cue=FlameStrikeCameraCues[flameStrikeGrade];
            const double elapsed=modelSeconds-flameStrikeAnimationStart;
            if(cue.power&&elapsed>=cue.seconds){
                flameStrikeCameraCuePlayed=true;
                consider(cue,elapsed-cue.seconds);
            }
        }
        if(localDragonSwirl&&localDragonSwirl->grade<dragonSwirlGrades.size()&&characterView.CurrentAnimation()=="yonggwon"&&
           !game.Combat().dead&&!game.Combat().stunned){
            const auto& cue=dragonSwirlGrades[localDragonSwirl->grade].camera;
            const auto age=std::uint32_t(now-localDragonSwirl->started);
            if(CrossedCameraWaveCue(cue,age,frameMs))consider(cue,age/1000.-cue.seconds);
        }
        for(const auto& [vid,actor]:game.Actors()){
            const auto& cast=actor.meleeSkill;
            if((cast.skill!=m2::net::FlameStrikeSkillId&&cast.skill!=m2::net::DragonSwirlSkillId)||cast.grade>=FlameStrikeCameraCues.size()||
               !m2::net::IsPlayerActor(actor)||actor.dead||actor.stunned)continue;
            const auto& cue=cast.skill==m2::net::DragonSwirlSkillId?dragonSwirlGrades[cast.grade].camera:FlameStrikeCameraCues[cast.grade];
            const auto age=std::uint32_t(now-cast.startedMs);
            if(age>=1500u||!CrossedCameraWaveCue(cue,age,frameMs))continue;
            const auto sampled=m2::net::GameClient::SampleActorAt(actor,now);
            const double dx=sampled.x-GlobalX(),dy=sampled.y-GlobalY();
            if(sampled.moving||!InCameraWaveRange(cue,dx,dy,0.))continue;
            const auto& cell=terrainScene.Center();
            float height=0.f;
            if(WorldHeight(sampled.x-cell.baseX,sampled.y-cell.baseY,height)&&
               InCameraWaveRange(cue,dx,dy,height-localHeight))
                consider(cue,age/1000.-cue.seconds);
        }
        if(latest)flameStrikeCameraWave.Start(*latest,now);
        return flameStrikeCameraWave.Offset(now);
    }
    void DrawFlameStrikeEffects(unsigned grade,double elapsed,const LocalRenderPose& pose){
        if(!flameStrikeEffects.Ready()||grade>=FlameStrikeLayers.size())return;
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        for(unsigned layer=0;layer<FlameStrikeLayers[grade];++layer){
            const auto particles=m2::effects::SampleBakedEffect(flameStrikeTracks[grade][layer],elapsed);
            if(!particles.empty())
                flameStrikeEffects.Draw(particles,terrainView.WorldToClip(),pose.position,pose.heading,identity,width,height);
        }
    }
    bool LocalFlameStrikeCasting()const{
        return game.OffensiveSkill().id==m2::net::FlameStrikeSkillId&&classSkillMotionEnds&&
               characterView.CurrentAnimation()=="hwayeom"&&!game.Combat().dead&&!game.Combat().stunned;
    }
    void DrawLocalFlameStrikeEffects(const LocalRenderPose& pose){
        if(LocalFlameStrikeCasting())
            DrawFlameStrikeEffects(flameStrikeGrade,modelSeconds-flameStrikeAnimationStart,pose);
    }
    void DrawRemoteFlameStrikeEffects(const m2::net::GameActor& actor,double elapsed,const LocalRenderPose& pose){
        if(actor.meleeSkill.skill==m2::net::FlameStrikeSkillId)
            DrawFlameStrikeEffects(actor.meleeSkill.grade,elapsed,pose);
    }
