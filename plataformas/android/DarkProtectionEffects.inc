    EffectView darkProtectionView;
    std::string darkProtectionError;
    std::array<m2::effects::BakedEffect,5> darkProtectionAura;
    std::array<std::array<m2::effects::BakedEffect,9>,2> darkProtectionCast;
    std::vector<m2::effects::EffectMesh> darkProtectionMesh;
    static constexpr std::array<unsigned,2> DarkProtectionCastLayers{7,9};
    static constexpr std::array<std::array<bool,9>,2> DarkProtectionCastDetached{{
        {true,false,true,false,true,false,true,false,false},
        {true,false,true,false,false,true,true,false,false}
    }};

    struct DarkProtectionPresentation {
        std::uint32_t generation=0;
        std::optional<std::uint32_t> auraStart,castStart;
        unsigned grade=0;
        std::deque<EffectActorPosition> history;
    };
    DarkProtectionPresentation localDarkProtection;
    std::map<std::uint32_t,DarkProtectionPresentation> remoteDarkProtection;

    bool LoadDarkProtectionEffects(){
        const std::string root="effects/dark-protection/";
        std::vector<std::uint8_t> bytes;
        std::vector<m2::assets::DecodedTexture> textures;
        for(unsigned i=0;i<8;++i){
            const auto name=i==7?std::string("mesh.tga"):"texture"+std::to_string(i)+".dds";
            m2::assets::DecodedTexture image;
            if(!AssetBytes(root+name,bytes,darkProtectionError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,darkProtectionError,2*1024*1024))return false;
            textures.push_back(std::move(image));
        }
        if(!AssetBytes(root+"aura.mde",bytes,darkProtectionError,2*1024*1024)||
           !m2::effects::DecodeEffectMeshParts(bytes.data(),bytes.size(),darkProtectionMesh,darkProtectionError))return false;
        if(darkProtectionMesh.size()!=4||std::any_of(darkProtectionMesh.begin(),darkProtectionMesh.end(),
           [](const auto& mesh){return mesh.frames.size()!=101;})){
            darkProtectionError="Malla original de Protección oscura incompatible";
            return false;
        }
        const auto load=[&](const std::string& name,m2::effects::BakedEffect& track){
            if(!AssetBytes(root+name+".m2effect",bytes,darkProtectionError,2*1024*1024)||
               !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,darkProtectionError))return false;
            if(track.framesPerSecond!=60||track.textureCount!=7){
                darkProtectionError="Secuencia original de Protección oscura incompatible";
                return false;
            }
            return true;
        };
        for(unsigned i=0;i<darkProtectionAura.size();++i)
            if(!load("aura"+std::to_string(i),darkProtectionAura[i]))return false;
        for(unsigned variant=0;variant<darkProtectionCast.size();++variant)
            for(unsigned i=0;i<DarkProtectionCastLayers[variant];++i)
                if(!load("cast"+std::to_string(variant)+"-"+std::to_string(i),darkProtectionCast[variant][i]))return false;
        return darkProtectionView.Load(textures,darkProtectionError);
    }

    void ResetDarkProtectionEffects(){
        localDarkProtection={};
        remoteDarkProtection.clear();
    }

    void BeginDarkProtectionCast(unsigned grade){
        localDarkProtection.castStart=m2::net::GameClient::ActorTimeMs();
        localDarkProtection.grade=grade;
    }

    static void UpdateDarkProtectionAura(DarkProtectionPresentation& state,bool active,std::uint32_t now){
        if(active){
            if(!state.auraStart)state.auraStart=now;
        }else state.auraStart.reset();
        if(state.castStart&&std::uint32_t(now-*state.castStart)/1000.>=m2::effects::DarkProtectionCastDuration)
            state.castStart.reset();
        if(!state.castStart&&!state.auraStart)state.history.clear();
    }

    void UpdateDarkProtectionEffects(){
        using namespace m2::net;
        if(game.GetState()!=GameState::World||!terrainScene.Ready()){
            ResetDarkProtectionEffects();
            return;
        }
        const auto now=GameClient::ActorTimeMs();
        const auto canCast=!game.Combat().dead&&!game.Combat().stunned;
        if(!canCast&&localDarkProtection.castStart&&
           std::uint32_t(now-*localDarkProtection.castStart)/1000.<m2::effects::DarkProtectionCastEvent)
            localDarkProtection.castStart.reset();
        UpdateDarkProtectionAura(localDarkProtection,!game.Combat().dead&&game.SkillActiveMs(DarkProtectionSkillId),now);
        for(auto it=remoteDarkProtection.begin();it!=remoteDarkProtection.end();){
            const auto actor=game.Actors().find(it->first);
            if(actor==game.Actors().end()||actor->second.generation!=it->second.generation||
               actor->second.dead||!IsPlayerActor(actor->second))
                it=remoteDarkProtection.erase(it);
            else ++it;
        }
        for(const auto& [vid,actor]:game.Actors()){
            if(actor.race%4!=2||actor.dead||!IsPlayerActor(actor))continue;
            const bool active=ActorHasAffect(actor,DarkProtectionAffectFlag);
            const auto& cast=actor.buffCast;
            const bool casting=cast.skill==DarkProtectionSkillId&&
                std::uint32_t(now-cast.startedMs)/1000.<m2::effects::DarkProtectionCastDuration;
            auto found=remoteDarkProtection.find(vid);
            if(found==remoteDarkProtection.end()){
                if(!active&&!casting)continue;
                found=remoteDarkProtection.try_emplace(vid).first;
                found->second.generation=actor.generation;
            }
            auto& state=found->second;
            if(casting){
                state.castStart=cast.startedMs;
                state.grade=cast.grade;
            }else if(state.castStart&&std::uint32_t(now-*state.castStart)/1000.<m2::effects::DarkProtectionCastEvent)
                state.castStart.reset();
            UpdateDarkProtectionAura(state,active,now);
            if(!state.castStart&&!state.auraStart)remoteDarkProtection.erase(found);
        }
    }

    void DrawDarkProtection(DarkProtectionPresentation& state,const LocalRenderPose& pose){
        using namespace m2::effects;
        if(!darkProtectionView.Ready()||(!state.auraStart&&!state.castStart))return;
        RememberEffectActorPose(state.history,pose,660u);
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const auto& camera=terrainView.WorldToClip();
        const auto draw=[&](const BakedEffect& track,double elapsed,bool detached,ParticleSourceBlend source){
            auto particles=SampleBakedEffect(track,elapsed);
            if(particles.empty())return;
            if(detached){
                PlaceDetachedEffectParticles(particles,state.history,elapsed,track.framesPerSecond);
                darkProtectionView.Draw(particles,camera,{},0.f,identity,width,height,true,source);
            }else darkProtectionView.Draw(particles,camera,pose.position,pose.heading,identity,width,height,true,source);
        };
        if(state.castStart){
            const double elapsed=std::uint32_t(frameActorTime-*state.castStart)/1000.;
            const unsigned variant=state.grade==3;
            for(unsigned i=0;i<DarkProtectionCastLayers[variant];++i)
                draw(darkProtectionCast[variant][i],elapsed,DarkProtectionCastDetached[variant][i],ParticleSourceBlend::Alpha);
        }
        if(!state.auraStart)return;
        const double elapsed=std::uint32_t(frameActorTime-*state.auraStart)/1000.;
        for(unsigned i=0;i<darkProtectionAura.size();++i)
            draw(darkProtectionAura[i],DarkProtectionAuraTime(i,elapsed),i==1||i==2,
                 i==1?ParticleSourceBlend::One:ParticleSourceBlend::Alpha);
        std::vector<EffectMeshInstance> instances;
        const auto frame=std::size_t(elapsed/DarkProtectionMeshDelay)%darkProtectionMesh.front().frames.size();
        for(const auto& mesh:darkProtectionMesh)
            instances.push_back({&mesh.frames[frame],DarkProtectionMeshOffset,DarkProtectionMeshTint});
        const float angle=pose.heading*.01745329252f,c=std::cos(angle),s=std::sin(angle);
        const m2::model::Matrix4 world{c,s,0,0,-s,c,0,0,0,0,1,0,pose.position[0],pose.position[1],pose.position[2],1};
        darkProtectionView.DrawMeshes(instances,7,camera,world,width,height,false,ParticleSourceBlend::One);
    }

    void DrawRemoteDarkProtection(const m2::net::GameActor& actor,const LocalRenderPose& pose){
        const auto found=remoteDarkProtection.find(actor.vid);
        if(found!=remoteDarkProtection.end())DrawDarkProtection(found->second,pose);
    }
