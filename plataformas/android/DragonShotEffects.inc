    EffectView dragonShotView;
    std::array<m2::model::AttachmentPose,2> dragonHands;
    std::array<std::vector<m2::effects::EffectMesh>,2> dragonMeshes;
    std::array<std::array<m2::effects::BakedEffect,2>,4> dragonParticles;
    std::optional<FingerStrikeVisual> localDragonShot;
    std::map<std::uint32_t,FingerStrikeDefender> dragonDefenders;
    unsigned dragonShotSerial=0;

    bool LoadDragonShot(std::string& error){
        const std::string root="effects/dragon-shot/";
        std::vector<std::uint8_t> bytes;
        const auto read=[&](const std::string& name){return AssetBytes(root+name,bytes,error,2*1024*1024);};
        std::vector<m2::assets::DecodedTexture> textures;
        for(auto name:{"dhead.dds","wind.dds","bottom.dds","shamandust.dds","gatein.dds"}){
            m2::assets::DecodedTexture image;
            if(!read(name)||!m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,error))return false;
            textures.push_back(std::move(image));
        }
        for(unsigned model=0;model<2;++model){
            auto& hand=dragonHands[model];
            if(!read(model?"7.m2attach":"3.m2attach")||
               !m2::model::DecodeAttachment(bytes.data(),bytes.size(),hand,error)||hand.hands!=1||
               std::abs(hand.duration-1.5f)>.00001f)return false;
        }
        for(unsigned phase=0;phase<2;++phase){
            if(!read(phase?"dhead.mde":"dheads.mde")||
               !m2::effects::DecodeEffectMeshParts(bytes.data(),bytes.size(),dragonMeshes[phase],error)||
               dragonMeshes[phase].size()!=1)return false;
            for(unsigned grade=0;grade<4;++grade){
                auto& fx=dragonParticles[grade][phase];
                if(!read(std::to_string(grade)+"-"+std::to_string(phase)+".m2effect")||
                   !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),fx,error)||
                   fx.textureCount!=textures.size()||fx.framesPerSecond!=60)return false;
            }
        }
        return dragonShotView.Load(textures,error);
    }

    void BeginDragonShot(){
        using namespace m2::net;
        const unsigned grade=game.Skills().levels[DragonShotSkillId].master;
        localDragonShot=FingerStrikeVisual{grade,GameClient::ActorTimeMs(),0,GlobalX(),GlobalY(),localHeight,heading};
        dragonDefenders.clear();
        dragonShotSerial=game.OffensiveSkill().shotsQueued;
        StartAnimationSound("shoot",DragonShotSkillId,grade);
    }
    void UpdateDragonShotContacts(const m2::net::OffensiveRule& rule){
        if(!localDragonShot)return;
        const auto age=game.OffensiveElapsed();
        for(unsigned event=0;event<2;++event){
            const auto& area=rule.areas[event];
            if(age<=area.End()){
                UpdateSkillSphereContact(*localDragonShot,{0.,-area.forward,150.},dragonDefenders,area.radius,event);
                break;
            }
        }
    }

    static std::array<float,3> DragonOffset(unsigned grade,unsigned index,float age){
        const float roll=(index==0?50.f:index==1?-50.f:100.f)*3.14159265f/180.f;
        const float swing=grade?(index<2?50.f:100.f)*std::sin(age*12.5663706f):0.f;
        const float distance=age*((grade<2?1800.f:2000.f)+(grade?100.f*age:0.f));
        return {-std::sin(roll)*swing,-distance,-std::cos(roll)*swing};
    }
    void DrawDragonCast(const FingerStrikeVisual& cast,unsigned race,double age,bool released){
        using namespace m2::net;
        if((race!=3&&race!=7)||cast.grade>=4||age<.441606||age>2.15)return;
        const bool flight=age>=DragonShotRelease;
        if(flight&&!released)return;
        const unsigned grade=cast.grade;
        const auto elapsed=age-(flight?DragonShotRelease:.441606);
        const auto& cell=terrainScene.Center();
        const float angle=cast.heading*3.14159265f/180.f,c=std::cos(angle),s=std::sin(angle);
        m2::model::Matrix4 world{c,s,0,0,-s,c,0,0,0,0,1,0,float(cast.x-cell.baseX),-float(cast.y-cell.baseY),cast.z,1};
        m2::model::Matrix4 hand;
        if(!SampleSwordShotHand(dragonHands[race/4],std::min(age,DragonShotRelease),hand))return;
        const auto attached=m2::model::ComposeAttachment(world,hand);
        if(flight){
            for(unsigned i=12;i<15;++i)world[i]=attached[i];
            if(-DragonOffset(grade,0,float(elapsed))[1]>(grade==0?1250.f:grade==1?1850.f:2050.f))return;
        }else world=attached;
        constexpr std::array<std::array<float,4>,4> prepTint{{
            {.482353f,.482353f,0,1},{.486275f,.486275f,.694118f,1},{.694118f,.486275f,.486275f,1},{.258824f,.654902f,.384314f,1}}};
        constexpr std::array<std::array<float,4>,4> flightTint{{
            {.494118f,.494118f,0,1},{.498039f,.498039f,.749020f,1},{1,.419608f,.419608f,1},{.729412f,1,.419608f,1}}};
        const auto& frames=dragonMeshes[flight].front().frames;
        const auto& frame=frames[std::size_t(elapsed/(flight?.02:.05))%frames.size()];
        const auto particles=m2::effects::SampleBakedEffect(dragonParticles[grade][flight],elapsed);
        const unsigned count=flight?std::min(grade+1,3u):1u;
        std::vector<m2::effects::EffectMeshInstance> meshes;
        for(unsigned i=0;i<count;++i){
            auto offset=flight?DragonOffset(grade,i,float(elapsed)):std::array<float,3>{};
            if(flight&&grade!=1)offset[0]+=10.362f;
            offset[1]-=flight?80.f:28.987f;
            meshes.push_back({&frame,offset,flight?flightTint[grade]:prepTint[grade]});
            auto trail=particles;
            if(flight)for(auto& particle:trail){
                const auto birth=DragonOffset(grade,i,particle.birthFrame/60.f);
                particle.x+=birth[0];particle.y+=birth[1];particle.z+=birth[2];
            }
            if(!trail.empty())dragonShotView.Draw(trail,terrainView.WorldToClip(),{},0,world,width,height);
        }
        dragonShotView.DrawMeshes(meshes,0,terrainView.WorldToClip(),world,width,height);
    }
    void DrawDragonShots(){
        using namespace m2::net;
        if(!dragonShotView.Ready()||!terrainScene.Ready())return;
        if(localDragonShot){
            const auto& attack=game.OffensiveSkill();
            auto& cast=*localDragonShot;
            const auto dt=std::uint32_t(frameActorTime-cast.started);
            if(attack.id==DragonShotSkillId&&attack.shotsQueued!=dragonShotSerial)cast.emitted=true;
            if((!cast.emitted&&(!attack.active||attack.id!=DragonShotSkillId))||(dt<0x80000000u&&dt>2150))
                localDragonShot.reset();
            else if(dt<0x80000000u)DrawDragonCast(cast,modelRace,dt/1000.,cast.emitted);
        }
        const auto& cell=terrainScene.Center();
        unsigned drawn=0;
        for(const auto vid:actorVisibleLast){
            const auto found=game.Actors().find(vid);
            if(found==game.Actors().end())continue;
            const auto& actor=found->second;
            const auto& cast=actor.meleeSkill;
            if(cast.skill!=DragonShotSkillId||!IsPlayerActor(actor)||actor.dead||actor.stunned)continue;
            const auto dt=std::uint32_t(frameActorTime-cast.startedMs);
            float z=0;
            if(dt>2150||!WorldHeight(float(cast.x-cell.baseX),float(cast.y-cell.baseY),z))continue;
            DrawDragonCast({cast.grade,cast.startedMs,actor.generation,cast.x,cast.y,z,cast.heading},actor.race,dt/1000.,true);
            if(++drawn>=12)break;
        }
    }
