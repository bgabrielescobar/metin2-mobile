    EffectView ambushEffects;
    std::string ambushEffectError;
    struct AmbushParticleLayer {
        m2::effects::BakedEffect track;
        bool attached=false;
        ParticleSourceBlend source=ParticleSourceBlend::Alpha;
    };
    std::array<std::array<std::vector<AmbushParticleLayer>,3>,4> ambushLayers;
    std::array<m2::model::AttachmentPose,2> ambushRightHand;
    struct AmbushEffectCast {
        unsigned race=1,grade=0;
        std::uint32_t started=0,generation=0;
        unsigned stopFrame=~0u;
        std::deque<std::pair<unsigned,m2::model::Matrix4>> hands;
    };
    std::optional<AmbushEffectCast> localAmbushEffect;
    std::map<std::uint32_t,AmbushEffectCast> remoteAmbushEffects;

    bool LoadAmbushEffects(){
        constexpr std::array<std::array<unsigned,3>,4> counts{{{4,1,4},{4,1,5},{7,2,6},{7,2,6}}};
        std::vector<std::uint8_t> bytes;
        const std::string root="effects/ambush/";
        if(!AssetBytes(root+"layers.json",bytes,ambushEffectError,16*1024))return false;
        rapidjson::Document data;
        data.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(data.HasParseError()||!data.IsArray()||data.Size()!=4)return false;
        for(unsigned grade=0;grade<4;++grade){
            if(!data[grade].IsArray()||data[grade].Size()!=3)return false;
            for(unsigned phase=0;phase<3;++phase){
                const auto& rows=data[grade][phase];
                if(!rows.IsArray()||rows.Size()!=counts[grade][phase])return false;
                auto& layers=ambushLayers[grade][phase];layers.clear();
                for(unsigned i=0;i<rows.Size();++i){
                    const auto& row=rows[i];
                    if(!row.IsObject()||!row.HasMember("attached")||!row["attached"].IsBool()||
                       !row.HasMember("source")||!row["source"].IsUint()||
                       (row["source"].GetUint()!=3&&row["source"].GetUint()!=5))return false;
                    AmbushParticleLayer layer;layer.attached=row["attached"].GetBool();
                    layer.source=row["source"].GetUint()==3?ParticleSourceBlend::Color:ParticleSourceBlend::Alpha;
                    if(!AssetBytes(root+"grade"+std::to_string(grade)+"-"+std::to_string(phase)+"-"+std::to_string(i)+".m2effect",bytes,ambushEffectError,2*1024*1024)||
                       !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),layer.track,ambushEffectError)||
                       layer.track.textureCount!=5||layer.track.framesPerSecond!=60)return false;
                    layers.push_back(std::move(layer));
                }
            }
        }
        for(unsigned race:{1u,5u}){
            auto& hand=ambushRightHand[race/4];
            if(!AssetBytes(root+"race"+std::to_string(race)+".m2attach",bytes,ambushEffectError,128032)||
               !m2::model::DecodeAttachment(bytes.data(),bytes.size(),hand,ambushEffectError)||hand.hands!=1)return false;
        }
        std::vector<m2::assets::DecodedTexture> textures;
        for(unsigned i=0;i<5;++i){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(root+"texture"+std::to_string(i)+".dds",bytes,ambushEffectError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,ambushEffectError,2*1024*1024))return false;
            textures.push_back(std::move(image));
        }
        return ambushEffects.Load(textures,ambushEffectError);
    }
    void ResetAmbushEffects(){localAmbushEffect.reset();remoteAmbushEffects.clear();}
    static m2::model::Matrix4 AmbushWorldHand(const LocalRenderPose& pose,const m2::model::Matrix4& hand,
                                             std::int32_t baseX,std::int32_t baseY){
        const float angle=pose.heading*.01745329252f,c=std::cos(angle),s=std::sin(angle);
        return m2::model::ComposeAttachment({c,s,0,0,-s,c,0,0,0,0,1,0,
            pose.position[0]+baseX,pose.position[1]-baseY,pose.position[2],1},
            pose.tilt?m2::model::ComposeAttachment(*pose.tilt,hand):hand);
    }
    void BeginAmbushEffects(){
        localAmbushEffect=AmbushEffectCast{modelRace,game.Skills().levels[m2::net::AmbushSkillId].master,
            m2::net::GameClient::ActorTimeMs()};
    }
    bool DrawAmbushAt(AmbushEffectCast& cast,const LocalRenderPose& pose,const m2::model::Matrix4& currentHand,bool casting){
        const unsigned age=std::uint32_t(frameActorTime-cast.started);
        if(age>0x7fffffffu)return true;
        if(age>1000||cast.grade>=4||(cast.race!=1&&cast.race!=5))return false;
        const auto& cell=terrainScene.Center();
        const auto world=AmbushWorldHand(pose,currentHand,cell.baseX,cell.baseY);
        if(cast.hands.empty()){
            m2::model::FrameSample first;
            m2::model::Matrix4 bone=currentHand;
            const auto& track=ambushRightHand[cast.race/4];
            if(SampleRemoteHandFrame(track,0,false,first))m2::model::SampleAttachment(track,first,0,bone);
            cast.hands.emplace_back(0,AmbushWorldHand(pose,bone,cell.baseX,cell.baseY));
        }
        if(cast.hands.back().first==age)cast.hands.back().second=world;
        else cast.hands.emplace_back(age,world);
        if(cast.hands.size()>256)cast.hands.pop_front();
        if(!casting)cast.stopFrame=std::min(cast.stopFrame,age*60/1000);
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        for(const auto& phase:ambushLayers[cast.grade])for(const auto& layer:phase){
            auto particles=m2::effects::SampleBakedEffect(layer.track,age/1000.);
            particles.erase(std::remove_if(particles.begin(),particles.end(),[&](const auto& q){return q.birthFrame>cast.stopFrame;}),particles.end());
            for(auto& q:particles){
                auto bone=world;
                if(!layer.attached){
                    const unsigned birth=q.birthFrame*1000/layer.track.framesPerSecond;
                    bone=cast.hands.front().second;
                    for(std::size_t i=1;i<cast.hands.size();++i){
                        const auto& a=cast.hands[i-1];const auto& b=cast.hands[i];
                        if(birth<=b.first){
                            const float t=b.first>a.first?std::clamp(float(double(birth)-a.first)/float(b.first-a.first),0.f,1.f):0.f;
                            bone=m2::model::BlendAttachment(a.second,b.second,t);break;
                        }
                        bone=b.second;
                    }
                }
                m2::effects::AttachParticle(q,bone);
                q.x-=cell.baseX;q.y+=cell.baseY;
            }
            ambushEffects.Draw(particles,terrainView.WorldToClip(),{0,0,0},0,identity,width,height,false,layer.source);
        }
        return true;
    }
    void DrawLocalAmbushEffects(const LocalRenderPose& pose){
        if(!localAmbushEffect)return;
        m2::model::FrameSample frame;m2::model::Matrix4 hand{};
        if(!characterView.SamplePose(modelSeconds,frame)||!SampleWeaponAttachment(0,frame,hand))return;
        const bool casting=characterView.CurrentAnimation()=="amseup"&&!game.Combat().dead&&!game.Combat().stunned;
        if(!DrawAmbushAt(*localAmbushEffect,pose,hand,casting))localAmbushEffect.reset();
    }
    void DrawRemoteAmbushEffects(const m2::net::GameActor& actor,const ActorFrameMotion& motion,const LocalRenderPose& pose){
        if(actor.race!=1&&actor.race!=5)return;
        const auto& attack=actor.meleeSkill;
        auto it=remoteAmbushEffects.find(actor.vid);
        if(attack.skill==m2::net::AmbushSkillId&&(it==remoteAmbushEffects.end()||it->second.started!=attack.startedMs||it->second.generation!=actor.generation)){
            if(it==remoteAmbushEffects.end()&&remoteAmbushEffects.size()>=12)return;
            it=remoteAmbushEffects.insert_or_assign(actor.vid,AmbushEffectCast{actor.race,attack.grade,attack.startedMs,actor.generation}).first;
        }
        if(it==remoteAmbushEffects.end())return;
        const auto& skills=RemoteSkills(actor.race);
        const auto skill=skills.find(motion.clip);
        const auto locomotion=std::find(RemoteLocomotion.begin(),RemoteLocomotion.end(),motion.clip);
        const auto* track=skill!=skills.end()?&skill->second.hands:
            locomotion!=RemoteLocomotion.end()?&remoteHands[actor.race][locomotion-RemoteLocomotion.begin()]:&ambushRightHand[actor.race/4];
        m2::model::FrameSample frame;m2::model::Matrix4 hand{};
        if(!SampleRemoteHandFrame(*track,motion.elapsed,motion.loop,frame)||!m2::model::SampleAttachment(*track,frame,0,hand))return;
        const bool casting=motion.clip=="amseup"&&attack.skill==m2::net::AmbushSkillId&&!actor.dead&&!actor.stunned;
        if(it->second.generation!=actor.generation||!DrawAmbushAt(it->second,pose,hand,casting))remoteAmbushEffects.erase(it);
    }
    void PruneAmbushEffects(){
        for(auto it=remoteAmbushEffects.begin();it!=remoteAmbushEffects.end();){
            const auto actor=game.Actors().find(it->first);
            if(actor==game.Actors().end()||actor->second.generation!=it->second.generation||std::uint32_t(frameActorTime-it->second.started)>1000)
                it=remoteAmbushEffects.erase(it);
            else ++it;
        }
    }
