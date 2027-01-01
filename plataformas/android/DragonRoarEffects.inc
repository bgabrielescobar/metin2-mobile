    EffectView dragonRoarView;
    std::array<std::array<m2::effects::BakedEffect,3>,4> dragonRoarLayers;
    std::optional<FingerStrikeVisual> localDragonRoar;

    bool LoadDragonRoar(std::string& error){
        const std::string root="effects/dragon-roar/";
        std::vector<std::uint8_t> bytes;
        const auto read=[&](const std::string& name){return AssetBytes(root+name,bytes,error,2*1024*1024);};
        std::vector<m2::assets::DecodedTexture> textures;
        for(auto name:{"yongsin.dds","skin.dds","shamandust.dds","roundpattern.dds","sohwanland_splash.dds",
                       "rotation of rsotation of 3.dds","sa_za_hu_inter_pasthit6.dds","hobubottom.dds","go_fragment_3.dds"}){
            m2::assets::DecodedTexture image;
            if(!read(name)||!m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,error))return false;
            textures.push_back(std::move(image));
        }
        for(unsigned grade=0;grade<4;++grade){
            for(unsigned layer=0;layer<(grade==0?1u:grade==3?3u:2u);++layer){
                auto& fx=dragonRoarLayers[grade][layer];
                if(!read(std::to_string(grade)+"-"+std::to_string(layer)+".m2effect")||
                   !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),fx,error)||
                   fx.textureCount!=textures.size()||fx.framesPerSecond!=60)return false;
            }
        }
        return dragonRoarView.Load(textures,error);
    }

    void BeginDragonRoar(){
        using namespace m2::net;
        const unsigned grade=game.Skills().levels[DragonRoarSkillId].master;
        localDragonRoar=FingerStrikeVisual{grade,GameClient::ActorTimeMs(),0,GlobalX(),GlobalY(),localHeight,heading};
        StartAnimationSound("byeorak",DragonRoarSkillId,grade);
    }
    void DrawDragonRoar(const FingerStrikeVisual& cast,double age){
        const double elapsed=age-(cast.grade==3?.555556:.559611);
        if(elapsed<0||cast.grade>=4)return;
        const auto& cell=terrainScene.Center();
        const std::array<float,3> position{float(cast.x-cell.baseX),-float(cast.y-cell.baseY),cast.z};
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        for(unsigned i=0;i<3;++i){
            const auto& fx=dragonRoarLayers[cast.grade][i];
            if(fx.frames.empty())continue;
            const auto particles=m2::effects::SampleBakedEffect(fx,elapsed);
            if(!particles.empty())dragonRoarView.Draw(particles,terrainView.WorldToClip(),position,cast.heading,
                identity,width,height,false,i==1?ParticleSourceBlend::Color:ParticleSourceBlend::Alpha);
        }
    }
    void DrawDragonRoars(){
        using namespace m2::net;
        if(!dragonRoarView.Ready()||!terrainScene.Ready())return;
        if(localDragonRoar){
            const auto dt=std::uint32_t(frameActorTime-localDragonRoar->started);
            if((dt<0x80000000u&&dt>2850)||game.Combat().dead||game.Combat().stunned)localDragonRoar.reset();
            else if(dt<0x80000000u)DrawDragonRoar(*localDragonRoar,dt/1000.);
        }
        const auto& cell=terrainScene.Center();
        unsigned drawn=0;
        for(const auto vid:actorVisibleLast){
            const auto found=game.Actors().find(vid);
            if(found==game.Actors().end())continue;
            const auto& actor=found->second;
            const auto& cast=actor.meleeSkill;
            if(cast.skill!=DragonRoarSkillId||!IsPlayerActor(actor)||actor.dead||actor.stunned)continue;
            const auto dt=std::uint32_t(frameActorTime-cast.startedMs);
            float z=0;
            if(dt>2850||!WorldHeight(float(cast.x-cell.baseX),float(cast.y-cell.baseY),z))continue;
            DrawDragonRoar({cast.grade,cast.startedMs,actor.generation,cast.x,cast.y,z,cast.heading},dt/1000.);
            if(++drawn>=12)break;
        }
    }
