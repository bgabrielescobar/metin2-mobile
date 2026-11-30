    EffectView dispelView;
    std::string dispelError;
    unsigned dispelLocalGrade=0;
    std::array<m2::model::AttachmentPose,2> dispelFinger,dispelHand;
    static constexpr std::array<unsigned,4> DispelChargeLayers{5,6,6,6},DispelImpactLayers{6,6,6,7};
    std::array<std::array<m2::effects::BakedEffect,6>,4> dispelCharge;
    std::array<std::array<m2::effects::BakedEffect,4>,2> dispelDetachedCharge;
    std::array<std::array<m2::effects::BakedEffect,8>,4> dispelFlight;
    std::array<std::array<m2::effects::BakedEffect,7>,4> dispelImpact;
    std::array<m2::effects::BakedEffect,2> dispelAffect;
    struct DispelHead {
        unsigned index=0,bones=0;
        m2::model::Matrix4 bind{};
        std::array<m2::model::AttachmentPose,3> locomotion;
    };
    std::array<DispelHead,8> dispelHeads;
    struct DispelAuraHistory {
        std::uint32_t started=0,generation=0;
        std::deque<std::pair<std::uint32_t,m2::model::Matrix4>> poses;
    };
    DispelAuraHistory localDispelAura;
    std::map<std::uint32_t,DispelAuraHistory> remoteDispelAuras;
    std::map<std::string,std::map<std::string,m2::model::AttachmentPose>> dispelActorHeads;

    bool LoadDispelActorHeads(){
        std::vector<std::uint8_t> bytes;
        if(!AssetBytes("effects/dispel/manifest.json",bytes,dispelError,256*1024))return false;
        rapidjson::Document doc;
        doc.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(doc.HasParseError()||!doc.IsObject()||!doc.HasMember("actor_heads")||!doc["actor_heads"].IsObject()||
           doc["actor_heads"].MemberCount()>64)return false;
        dispelActorHeads.clear();
        for(const auto& model:doc["actor_heads"].GetObject()){
            const std::string key=model.name.GetString();
            if(key.empty()||key.size()>32||key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")!=std::string::npos||
               !model.value.IsObject()||model.value.MemberCount()>8)return false;
            auto& tracks=dispelActorHeads[key];
            for(const auto& clip:model.value.GetObject()){
                const std::string name=clip.name.GetString();
                if(name!="idle"&&name!="walk"&&name!="run"&&name!="attack"&&name!="attack2"&&
                   name!="attack3"&&name!="damage"&&name!="dead")return false;
                if(!clip.value.IsString()||std::string(clip.value.GetString())!="actor-"+key+"-"+name+".m2attach")return false;
                m2::model::AttachmentPose track;
                if(!AssetBytes("effects/dispel/"+std::string(clip.value.GetString()),bytes,dispelError,128032)||
                   !m2::model::DecodeAttachment(bytes.data(),bytes.size(),track,dispelError)||track.hands!=1)return false;
                tracks.emplace(name,std::move(track));
            }
        }
        return true;
    }

    bool LoadDispelHeads(){
        std::vector<std::uint8_t> bytes;
        if(!AssetBytes("effects/dispel/heads.json",bytes,dispelError,16*1024))return false;
        rapidjson::Document doc;
        doc.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(doc.HasParseError()||!doc.IsArray()||doc.Size()!=dispelHeads.size())return false;
        for(unsigned race=0;race<dispelHeads.size();++race){
            const auto& row=doc[race];
            auto& head=dispelHeads[race];
            if(!row.IsObject()||!row.HasMember("index")||!row["index"].IsUint()||
               !row.HasMember("bones")||!row["bones"].IsUint()||
               !row.HasMember("bind")||!row["bind"].IsArray()||row["bind"].Size()!=head.bind.size())return false;
            head.index=row["index"].GetUint();head.bones=row["bones"].GetUint();
            if(!head.bones||head.bones>513||head.index>=head.bones-1)return false;
            for(unsigned i=0;i<head.bind.size();++i){
                const auto& component=row["bind"][i];
                if(!component.IsNumber()||!std::isfinite(component.GetFloat())||std::abs(component.GetFloat())>10000.f)
                    return false;
                head.bind[i]=component.GetFloat();
            }
            for(unsigned i=0;i<RemoteLocomotion.size();++i){
                const auto path="armors/race"+std::to_string(race)+"/"+RemoteLocomotion[i]+".m2bones";
                m2::model::BoneAnimation motion;
                if(!AssetBytes(path,bytes,dispelError,32*1024*1024)||
                   !m2::model::DecodeBoneAnimation(bytes.data(),bytes.size(),motion,dispelError)||
                   motion.bones!=head.bones)return false;
                auto& track=head.locomotion[i];
                track={};track.hands=1;track.frames=motion.frames;track.fps=motion.fps;track.duration=motion.duration;
                track.matrices.reserve(motion.frames);
                for(unsigned frame=0;frame<motion.frames;++frame)
                    track.matrices.push_back(m2::model::ComposeAttachment(motion.matrices[frame*head.bones+head.index],head.bind));
            }
        }
        return true;
    }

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
        for(unsigned i=0;i<dispelAffect.size();++i)
            if(!load("affect"+std::to_string(i),dispelAffect[i]))return false;
        if(!LoadDispelHeads()||!LoadDispelActorHeads()){
            if(dispelError.empty())dispelError="Esqueleto de Anular magia incompatible";
            return false;
        }
        return dispelView.Load(textures,dispelError);
    }

    bool SampleDispelHead(unsigned race,const std::string& clip,const m2::model::BoneAnimation* motion,
                          const m2::model::FrameSample& frame,m2::model::Matrix4& matrix)const{
        const auto& head=dispelHeads[race];
        if(motion){
            if(motion->bones!=head.bones||frame.second>=motion->frames||frame.first>=motion->frames)return false;
            const auto& a=motion->matrices[frame.first*head.bones+head.index];
            const auto& b=motion->matrices[frame.second*head.bones+head.index];
            m2::model::Matrix4 composite;
            for(unsigned i=0;i<composite.size();++i)composite[i]=a[i]+(b[i]-a[i])*frame.alpha;
            matrix=m2::model::ComposeAttachment(composite,head.bind);
            return true;
        }
        for(unsigned i=0;i<RemoteLocomotion.size();++i)
            if(clip==RemoteLocomotion[i])return m2::model::SampleAttachment(head.locomotion[i],frame,0,matrix);
        return false;
    }

    void DrawDispelAura(DispelAuraHistory& state,std::uint32_t started,std::uint32_t generation,
                        const LocalRenderPose& pose,const m2::model::Matrix4& head){
        if(!dispelView.Ready())return;
        if(state.started!=started||state.generation!=generation){
            state={};state.started=started;state.generation=generation;
        }
        const auto& cell=terrainScene.Center();
        const float radians=pose.heading*.01745329252f,c=std::cos(radians),s=std::sin(radians);
        const m2::model::Matrix4 actor{c,s,0,0,-s,c,0,0,0,0,1,0,
            pose.position[0]+cell.baseX,pose.position[1]-cell.baseY,pose.position[2],1};
        const auto joint=pose.tilt?m2::model::ComposeAttachment(*pose.tilt,head):head;
        const auto world=m2::model::ComposeAttachment(actor,joint);
        auto& history=state.poses;
        if(!history.empty()&&history.back().first==frameActorTime)history.back().second=world;
        else history.emplace_back(frameActorTime,world);
        while(history.size()>2&&std::uint32_t(frameActorTime-history[1].first)>300u)history.pop_front();
        const double elapsed=std::uint32_t(frameActorTime-started)/1000.;
        // Both original emitters repeat every half second after the initial warmup.
        const double phase=elapsed<2.?elapsed:1.5+std::fmod(elapsed-1.5,.5);
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        for(unsigned layer=0;layer<dispelAffect.size();++layer){
            auto particles=m2::effects::SampleBakedEffect(dispelAffect[layer],phase);
            for(auto& q:particles){
                const auto age=unsigned(std::max(0.,phase-double(q.birthFrame)/60.)*1000.+.5);
                const auto sample=std::find_if(history.rbegin(),history.rend(),[&](const auto& item){
                    return std::uint32_t(frameActorTime-item.first)>=age;
                });
                const auto& birth=sample==history.rend()?history.front().second:sample->second;
                const auto transform=[&](float x,float y,float z){
                    return std::array<float,3>{birth[0]*x+birth[4]*y+birth[8]*z,
                                               birth[1]*x+birth[5]*y+birth[9]*z,
                                               birth[2]*x+birth[6]*y+birth[10]*z};
                };
                const auto offset=transform(q.x,q.y,q.z);
                q.x=offset[0]+birth[12]-cell.baseX;
                q.y=offset[1]+birth[13]+cell.baseY;
                q.z=offset[2]+birth[14];
                q.displacement=transform(q.displacement[0],q.displacement[1],q.displacement[2]);
            }
            if(!particles.empty())dispelView.Draw(particles,terrainView.WorldToClip(),{},0.f,identity,width,height,layer==0);
        }
    }

    void DrawLocalDispelAura(const LocalRenderPose& pose){
        if(game.Combat().dead||!game.SkillActiveMs(m2::net::DispelSkillId)){localDispelAura={};return;}
        if(modelRace>=dispelHeads.size())return;
        const auto& clip=characterView.CurrentAnimation();
        const auto sample=[&](const std::string& name,const m2::model::FrameSample& frame,m2::model::Matrix4& head){
            const auto skill=battleBones.find(name);
            return SampleDispelHead(modelRace,name,skill==battleBones.end()?nullptr:skill->second.get(),frame,head);
        };
        m2::model::FrameSample frame;
        m2::model::Matrix4 matrix;
        if(!characterView.SamplePose(modelSeconds,frame)||!sample(clip,frame,matrix))return;
        float weight=0;
        m2::model::Matrix4 previous;
        if(characterView.SampleTransition(modelSeconds,frame,weight)&&
           sample(characterView.PreviousAnimation(),frame,previous))
            for(unsigned i=0;i<matrix.size();++i)matrix[i]+=(previous[i]-matrix[i])*weight;
        DrawDispelAura(localDispelAura,game.Skills().dispelStartedMs,0,pose,matrix);
    }

    void DrawRemoteDispelAura(const m2::net::GameActor& actor,const ActorFrameMotion& motion,const LocalRenderPose& pose){
        if(actor.dead||!m2::net::ActorHasAffect(actor,m2::net::DispelAffectFlag))return;
        if(m2::net::IsCombatTargetType(actor.type)){
            const auto model=actorRaces.find(actor.race);
            if(model==actorRaces.end())return;
            const auto head=dispelActorHeads.find(model->second);
            if(head==dispelActorHeads.end())return;
            m2::model::Matrix4 matrix{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
            if(!head->second.empty()){
                const auto track=head->second.find(motion.clip);
                m2::model::FrameSample frame;
                if(track==head->second.end()||!SampleRemoteHandFrame(track->second,motion.elapsed,motion.loop,frame)||
                   !m2::model::SampleAttachment(track->second,frame,0,matrix))return;
            }
            DrawDispelAura(remoteDispelAuras[actor.vid],actor.dispelStartedMs,actor.generation,pose,matrix);
            return;
        }
        if(!m2::net::IsPlayerActor(actor))return;
        const auto& skills=RemoteSkills(actor.race);
        const auto skill=skills.find(motion.clip);
        m2::model::FrameSample frame;
        m2::model::Matrix4 matrix;
        if(skill!=skills.end()){
            const auto& bones=skill->second.bones;
            m2::model::AttachmentPose timing;
            timing.frames=bones.frames;timing.duration=bones.duration;
            if(!SampleRemoteHandFrame(timing,motion.elapsed,motion.loop,frame)||
               !SampleDispelHead(actor.race,motion.clip,&bones,frame,matrix))return;
        }else{
            const auto clip=std::find(RemoteLocomotion.begin(),RemoteLocomotion.end(),motion.clip);
            if(clip==RemoteLocomotion.end())return;
            const auto& track=dispelHeads[actor.race].locomotion[clip-RemoteLocomotion.begin()];
            if(!SampleRemoteHandFrame(track,motion.elapsed,motion.loop,frame)||
               !m2::model::SampleAttachment(track,frame,0,matrix))return;
        }
        DrawDispelAura(remoteDispelAuras[actor.vid],actor.dispelStartedMs,actor.generation,pose,matrix);
    }

    void ResetDispelAuras(){localDispelAura={};remoteDispelAuras.clear();}
    void PruneDispelAuras(){
        for(auto it=remoteDispelAuras.begin();it!=remoteDispelAuras.end();){
            const auto actor=game.Actors().find(it->first);
            if(actor==game.Actors().end()||actor->second.dead||actor->second.generation!=it->second.generation||
               !m2::net::ActorHasAffect(actor->second,m2::net::DispelAffectFlag))
                it=remoteDispelAuras.erase(it);
            else ++it;
        }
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
