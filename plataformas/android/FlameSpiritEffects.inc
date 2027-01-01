    EffectView flameSpiritEffects,flameSpiritImpactEffects,flameSpiritSummonEffects;
    static constexpr std::array<unsigned,m2::net::SkillMotionGrades> FlameSpiritSummonLayers{8,8,9,9};
    static constexpr double FlameSpiritSummonDuration=2.12;
    std::array<std::array<std::array<m2::effects::BakedEffect,9>,m2::net::SkillMotionGrades>,2>
        flameSpiritSummonTracks;
    std::array<m2::model::AttachmentPose,2> flameSpiritSummonHand;
    struct LocalFlameSpiritSummon {
        double started=0.;
        unsigned grade=0;
        std::optional<LocalRenderPose> origin;
        std::array<float,2> originCell{};
    };
    std::optional<LocalFlameSpiritSummon> localFlameSpiritSummon;

    static bool FlameSpiritSummonDetached(unsigned layer){return layer>=2&&layer<=4;}

    bool LoadFlameSpiritSummon(const std::string& root,std::vector<m2::assets::DecodedTexture> textures){
        std::vector<std::uint8_t> bytes;
        for(unsigned i=unsigned(textures.size());i<7;++i){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(root+"summon-texture"+std::to_string(i)+".dds",bytes,flameSpiritError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,flameSpiritError,2*1024*1024))return false;
            textures.push_back(std::move(image));
        }
        for(unsigned race:{2u,6u}){
            auto& hand=flameSpiritSummonHand[race/4];
            if(!AssetBytes(root+"summon-race"+std::to_string(race)+".m2attach",bytes,flameSpiritError,128032)||
               !m2::model::DecodeAttachment(bytes.data(),bytes.size(),hand,flameSpiritError))return false;
            m2::model::BoneAnimation bones;
            if(!AssetBytes("sura-skills/race"+std::to_string(race)+"/muyeong.m2bones",bytes,flameSpiritError,8*1024*1024)||
               !m2::model::DecodeBoneAnimation(bytes.data(),bytes.size(),bones,flameSpiritError))return false;
            if(hand.hands!=1||hand.frames!=bones.frames||hand.fps!=bones.fps||hand.duration!=bones.duration){
                flameSpiritError="El anclaje de invocación de Espíritu de la llama no coincide con el movimiento";
                return false;
            }
            auto& grades=flameSpiritSummonTracks[race/4];
            for(unsigned grade=0;grade<grades.size();++grade)for(unsigned layer=0;layer<FlameSpiritSummonLayers[grade];++layer){
                const bool detached=FlameSpiritSummonDetached(layer);
                if(!detached&&race==6)continue;
                auto name=root+"summon"+std::to_string(grade)+"-"+std::to_string(layer);
                if(detached)name+="-race"+std::to_string(race);
                auto& track=grades[grade][layer];
                if(!AssetBytes(name+".m2effect",bytes,flameSpiritError,2*1024*1024)||
                   !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,flameSpiritError))return false;
                if(track.textureCount!=textures.size()||track.framesPerSecond!=60){
                    flameSpiritError="Capas de invocación de Espíritu de la llama incompatibles";
                    return false;
                }
            }
        }
        return flameSpiritSummonEffects.Load(textures,flameSpiritError);
    }

    void BeginFlameSpiritSummon(unsigned grade){
        localFlameSpiritSummon=LocalFlameSpiritSummon{modelSeconds,grade,{},{}};
    }

    void DrawFlameSpiritSummon(unsigned race,unsigned grade,double elapsed,const LocalRenderPose& pose,
                               const LocalRenderPose& origin,const m2::model::FrameSample* frame){
        if((race!=2&&race!=6)||grade>=FlameSpiritSummonLayers.size()||!flameSpiritSummonEffects.Ready())return;
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        m2::model::Matrix4 bone;
        const bool hasHand=frame&&m2::model::SampleAttachment(flameSpiritSummonHand[race/4],*frame,0,bone);
        if(hasHand&&pose.tilt)bone=m2::model::ComposeAttachment(*pose.tilt,bone);
        const auto& camera=terrainView.WorldToClip();
        for(unsigned layer=0;layer<FlameSpiritSummonLayers[grade];++layer){
            const bool detached=FlameSpiritSummonDetached(layer);
            if(!detached&&!hasHand)continue;
            const auto& track=flameSpiritSummonTracks[detached?race/4:0][grade][layer];
            const auto particles=m2::effects::SampleBakedEffect(track,elapsed);
            if(particles.empty())continue;
            const auto& anchor=detached?origin:pose;
            flameSpiritSummonEffects.Draw(particles,camera,anchor.position,anchor.heading,
                detached?identity:bone,width,height,layer==4);
        }
    }

    void DrawLocalFlameSpiritSummon(const LocalRenderPose& pose){
        if(!localFlameSpiritSummon)return;
        auto& cast=*localFlameSpiritSummon;
        const auto age=modelSeconds-cast.started;
        const bool casting=skillAnimating&&classSkillMotionEnds&&characterView.CurrentAnimation()=="muyeong";
        if(age<0.||age>=FlameSpiritSummonDuration||(!casting&&age<2.)||game.Combat().dead||game.Combat().stunned){
            localFlameSpiritSummon.reset();
            return;
        }
        const auto& cell=terrainScene.Center();
        if(!cast.origin){cast.origin=pose;cast.originCell={float(cell.baseX),float(cell.baseY)};}
        auto origin=*cast.origin;
        origin.position[0]+=cast.originCell[0]-float(cell.baseX);
        origin.position[1]-=cast.originCell[1]-float(cell.baseY);
        m2::model::FrameSample frame;
        const bool hasFrame=casting&&characterView.SamplePose(modelSeconds,frame);
        DrawFlameSpiritSummon(modelRace,cast.grade,age,pose,origin,hasFrame?&frame:nullptr);
    }

    void DrawRemoteFlameSpiritSummon(const m2::net::GameActor& actor,const LocalRenderPose& pose,
                                     const std::string& clip,double elapsed){
        const auto& cast=actor.buffCast;
        if(cast.skill!=m2::net::FlameSpiritSkillId||(actor.race!=2&&actor.race!=6)||actor.dead||actor.stunned)return;
        const double age=std::uint32_t(frameActorTime-cast.startedMs)/1000.;
        const bool casting=clip=="muyeong";
        if(age>=FlameSpiritSummonDuration||(!casting&&age<2.))return;
        const auto& cell=terrainScene.Center();
        LocalRenderPose origin{{float(cast.x-cell.baseX),-float(cast.y-cell.baseY),pose.position[2]},cast.heading};
        WorldHeight(origin.position[0],-origin.position[1],origin.position[2]);
        m2::model::FrameSample frame;
        const bool hasFrame=casting&&SampleRemoteHandFrame(flameSpiritSummonHand[actor.race/4],elapsed,false,frame);
        DrawFlameSpiritSummon(actor.race,cast.grade,age,pose,origin,hasFrame?&frame:nullptr);
    }

    std::array<m2::effects::BakedEffect,4> flameSpiritFlyTracks;
    std::array<m2::effects::BakedEffect,9> flameSpiritImpactTracks;
    struct FlameSpiritShot {
        m2::effects::SwordShotFlight flight;
        m2::effects::FlameSpiritProjectileAttachment attachment;
        m2::model::Matrix4 transform{};
        m2::effects::SwordShotFlight::Position goal{};
        std::uint32_t target=0,generation=0,launched=0;
        std::optional<std::uint32_t> impact;
    };
    std::deque<FlameSpiritShot> flameSpiritShots;
    std::uint64_t lastFlameSpiritShot=0;
    std::string flameSpiritError;
    std::array<m2::effects::BakedEffect,4> flameSpiritTracks;
    struct EffectActorPosition {
        std::array<float,3> position;
        float heading;
        std::uint32_t time;
    };
    void RememberEffectActorPose(std::deque<EffectActorPosition>& history,const LocalRenderPose& pose,unsigned maxAge){
        const auto now=frameActorTime;
        const auto& cell=terrainScene.Center();
        if(history.empty()||history.back().time!=now)
            history.push_back({{pose.position[0]+float(cell.baseX),pose.position[1]-float(cell.baseY),pose.position[2]},pose.heading,now});
        while(history.size()>1&&std::uint32_t(now-history[1].time)>maxAge)history.pop_front();
    }

    void PlaceDetachedEffectParticles(std::vector<m2::effects::FlatParticle>& particles,
                                      const std::deque<EffectActorPosition>& history,double elapsed,unsigned fps)const{
        const auto& cell=terrainScene.Center();
        for(auto& q:particles){
            const auto age=std::uint32_t(std::lround(std::max(0.,elapsed-double(q.birthFrame)/fps)*1000.));
            const auto found=std::find_if(history.rbegin(),history.rend(),[&](const auto& entry){
                return std::uint32_t(frameActorTime-entry.time)>=age;
            });
            const auto& birth=found==history.rend()?history.front():*found;
            const float angle=birth.heading*.01745329252f,c=std::cos(angle),s=std::sin(angle),x=q.x,y=q.y;
            q.x=x*c-y*s+(birth.position[0]-float(cell.baseX));
            q.y=x*s+y*c+(birth.position[1]+float(cell.baseY));
            q.z+=birth.position[2];
            const float dx=q.displacement[0],dy=q.displacement[1];
            q.displacement[0]=dx*c-dy*s;
            q.displacement[1]=dx*s+dy*c;
            if(q.facing==m2::effects::ParticleFacing::Ground)q.rotation-=birth.heading;
        }
    }

    struct FlameSpiritOrbit {
        std::uint32_t started,generation;
        std::deque<EffectActorPosition> history;
    };
    std::optional<FlameSpiritOrbit> localFlameSpirit;
    std::map<std::uint32_t,FlameSpiritOrbit> remoteFlameSpirits;

    bool LoadFlameSpiritEffects(){
        const std::string root="effects/flame-spirit/";
        std::vector<std::uint8_t> bytes;
        std::vector<m2::assets::DecodedTexture> textures;
        for(unsigned i=0;i<3;++i){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(root+"texture"+std::to_string(i)+".dds",bytes,flameSpiritError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,flameSpiritError,2*1024*1024))return false;
            textures.push_back(std::move(image));
        }
        for(unsigned i=0;i<flameSpiritTracks.size();++i){
            auto& track=flameSpiritTracks[i];
            if(!AssetBytes(root+"layer"+std::to_string(i)+".m2effect",bytes,flameSpiritError,2*1024*1024)||
               !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,flameSpiritError))return false;
            if(track.textureCount!=textures.size()||track.framesPerSecond!=60||track.frames.size()<335){
                flameSpiritError="Órbita original de Espíritu de la llama incompatible";
                return false;
            }
        }
        const auto loadTracks=[&](const char* phase,auto& tracks,unsigned textureCount){
            for(unsigned i=0;i<tracks.size();++i){
                auto& track=tracks[i];
                if(!AssetBytes(root+phase+std::to_string(i)+".m2effect",bytes,flameSpiritError,2*1024*1024)||
                   !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,flameSpiritError))return false;
                if(track.textureCount!=textureCount||track.framesPerSecond!=60){
                    flameSpiritError="Capas del proyectil de Espíritu de la llama incompatibles";
                    return false;
                }
            }
            return true;
        };
        if(!loadTracks("fly",flameSpiritFlyTracks,3)||!loadTracks("impact",flameSpiritImpactTracks,9)||
           !flameSpiritEffects.Load(textures,flameSpiritError)||!LoadFlameSpiritSummon(root,textures))return false;
        textures.clear();
        for(unsigned i=0;i<9;++i){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(root+"impact-texture"+std::to_string(i)+".dds",bytes,flameSpiritError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,flameSpiritError,2*1024*1024))return false;
            textures.push_back(std::move(image));
        }
        return flameSpiritImpactEffects.Load(textures,flameSpiritError);
    }
    void ResetFlameSpiritEffects(){
        localFlameSpirit.reset();
        localFlameSpiritSummon.reset();
        remoteFlameSpirits.clear();
        flameSpiritShots.clear();
    }
    static bool RemoteFlameSpiritActive(const m2::net::GameActor& actor){
        return actor.race%4==2&&!actor.dead&&m2::net::IsPlayerActor(actor)&&
               m2::net::ActorHasAffect(actor,m2::net::FlameSpiritAffectFlag);
    }
    void UpdateFlameSpiritEffects(){
        if(game.GetState()!=m2::net::GameState::World||!terrainScene.Ready()){
            ResetFlameSpiritEffects();
            return;
        }
        const auto now=m2::net::GameClient::ActorTimeMs();
        if(!game.Combat().dead&&game.SkillActiveMs(m2::net::FlameSpiritSkillId)){
            if(!localFlameSpirit)localFlameSpirit=FlameSpiritOrbit{now,0,{}};
        }else localFlameSpirit.reset();
        for(auto it=remoteFlameSpirits.begin();it!=remoteFlameSpirits.end();){
            const auto actor=game.Actors().find(it->first);
            if(actor==game.Actors().end()||actor->second.generation!=it->second.generation||
               !RemoteFlameSpiritActive(actor->second))it=remoteFlameSpirits.erase(it);
            else ++it;
        }
        for(const auto& [vid,actor]:game.Actors()){
            if(RemoteFlameSpiritActive(actor))
                remoteFlameSpirits.try_emplace(vid,FlameSpiritOrbit{now,actor.generation,{}});
        }
    }
    void DrawFlameSpiritOrbit(FlameSpiritOrbit& orbit,const LocalRenderPose& pose){
        if(!flameSpiritEffects.Ready())return;
        const auto now=frameActorTime;
        RememberEffectActorPose(orbit.history,pose,330u);
        const auto elapsed=m2::effects::FlameSpiritOrbitTime(std::uint32_t(now-orbit.started)/1000.);
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const auto& camera=terrainView.WorldToClip();
        for(unsigned layer=0;layer<flameSpiritTracks.size();++layer){
            const auto& track=flameSpiritTracks[layer];
            auto particles=m2::effects::SampleBakedEffect(track,elapsed);
            if(particles.empty())continue;
            if(layer<2){
                flameSpiritEffects.Draw(particles,camera,pose.position,pose.heading,identity,width,height);
                continue;
            }
            PlaceDetachedEffectParticles(particles,orbit.history,elapsed,track.framesPerSecond);
            flameSpiritEffects.Draw(particles,camera,{},0.f,identity,width,height);
        }
    }
    void DrawRemoteFlameSpirit(const m2::net::GameActor& actor,const LocalRenderPose& pose){
        const auto orbit=remoteFlameSpirits.find(actor.vid);
        if(orbit!=remoteFlameSpirits.end()&&orbit->second.generation==actor.generation)
            DrawFlameSpiritOrbit(orbit->second,pose);
    }

    std::optional<m2::effects::SwordShotFlight::Position> FlameSpiritTarget(
        const FlameSpiritShot& shot,const LocalRenderPose& local,const std::array<float,2>& base){
        if(shot.target==game.World().vid){
            const float center=(characterModel.minZ+characterModel.maxZ)*.5f;
            return m2::effects::SwordShotFlight::Position{local.position[0]+base[0],local.position[1]-base[1],
                    local.position[2]+center};
        }
        const auto actor=game.Actors().find(shot.target);
        if(actor==game.Actors().end()||actor->second.generation!=shot.generation)return {};
        const auto visual=FindActorVisual(actor->second);
        if(!visual.asset)return {};
        const auto pose=m2::net::GameClient::SampleActorAt(actor->second,frameActorTime);
        float ground=pose.z;
        WorldHeight(pose.x-base[0],pose.y-base[1],ground);
        const auto& bounds=*visual.asset;
        const float x=(bounds.minimum[0]+bounds.maximum[0])*.5f,y=(bounds.minimum[1]+bounds.maximum[1])*.5f;
        const float angle=pose.rotation*.01745329252f,c=std::cos(angle),s=std::sin(angle);
        return m2::effects::SwordShotFlight::Position{pose.x+x*c-y*s,-pose.y+x*s+y*c,
                ground+(bounds.minimum[2]+bounds.maximum[2])*.5f};
    }
    void DrawFlameSpiritProjectiles(const LocalRenderPose& local){
        using namespace m2::effects;
        if(game.GetState()!=m2::net::GameState::World||!flameSpiritEffects.Ready())return;
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const auto& cell=terrainScene.Center();
        const std::array<float,2> base{float(cell.baseX),float(cell.baseY)};
        const auto& camera=terrainView.WorldToClip();
        for(const auto& event:game.FlameSpiritFlights()){
            if(event.sequence<=lastFlameSpiritShot)continue;
            lastFlameSpiritShot=event.sequence;
            if(std::uint32_t(frameActorTime-event.receivedMs)>1000u)continue;
            FlameSpiritShot shot;
            shot.target=event.target;
            shot.generation=event.targetGeneration;
            shot.launched=event.receivedMs;
            const auto target=FlameSpiritTarget(shot,local,base);
            if(!target)continue;
            shot.goal=*target;
            const auto& origin=event.origin;
            SwordShotFlight::Position start{origin.x,-origin.y,origin.z};
            if(event.source==game.World().vid)start={local.position[0]+base[0],local.position[1]-base[1],local.position[2]};
            else WorldHeight(origin.x-base[0],origin.y-base[1],start[2]);
            start[2]+=FlameSpiritLaunchHeight;
            shot.flight.Start(start,shot.goal,FlameSpiritFlightProfile);
            shot.transform=shot.attachment.Update(shot.flight);
            if(flameSpiritShots.size()==32)flameSpiritShots.pop_front();
            flameSpiritShots.push_back(std::move(shot));
        }
        for(auto it=flameSpiritShots.begin();it!=flameSpiritShots.end();){
            auto& shot=*it;
            if(shot.flight.Flying()){
                if(const auto target=FlameSpiritTarget(shot,local,base))shot.goal=*target;
                shot.flight.Advance(std::uint32_t(frameActorTime-shot.launched)/1000.,shot.goal,
                    [&](const SwordShotFlight& flight){shot.transform=shot.attachment.Update(flight);});
            }
            if(shot.flight.Flying()){
                auto transform=shot.transform;
                transform[12]-=base[0];
                transform[13]+=base[1];
                for(const auto& track:flameSpiritFlyTracks)
                    flameSpiritEffects.Draw(SampleBakedEffect(track,shot.flight.Age()),camera,{},0.f,transform,width,height);
                ++it;
                continue;
            }
            if(!shot.flight.Impacted()){
                it=flameSpiritShots.erase(it);
                continue;
            }
            const auto& point=shot.flight.Location();
            const std::array<float,3> position{point[0]-base[0],point[1]+base[1],point[2]};
            if(!shot.impact){
                shot.impact=frameActorTime;
                const auto* audio=AnimationSoundCues(2,"muyeong_blow");
                if(audio&&!audio->empty()){
                    const auto mix=m2audio::Nearby(position[0]-local.position[0],local.position[1]-position[1],
                                                   terrainView.WorldToClip(),0.,2200.,1.f);
                    PlayNearbyGameSound(audio->front().second,mix);
                }
            }
            const double age=std::uint32_t(frameActorTime-*shot.impact)/1000.;
            if(age>=double(flameSpiritImpactTracks[5].frames.size())/60.){
                it=flameSpiritShots.erase(it);
                continue;
            }
            for(unsigned i=0;i<flameSpiritImpactTracks.size();++i){
                const auto source=i==3?ParticleSourceBlend::Color:ParticleSourceBlend::Alpha;
                flameSpiritImpactEffects.Draw(SampleBakedEffect(flameSpiritImpactTracks[i],age),camera,position,
                    0.f,identity,width,height,i==5,source);
            }
            ++it;
        }
    }
