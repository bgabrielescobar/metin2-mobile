    EffectView darkStrikeEffects;
    std::array<std::array<m2::effects::BakedEffect,6>,m2::net::SkillMotionGrades> darkStrikePrep;
    std::array<m2::model::AttachmentPose,2> darkStrikeFinger;
    std::string darkStrikeError;
    unsigned darkStrikeLocalGrade=0;
    static constexpr std::array<unsigned,4> DarkStrikeLayers{3,4,5,6};

    bool LoadDarkStrikeEffects(){
        std::vector<std::uint8_t> bytes;
        std::vector<m2::assets::DecodedTexture> images;
        const std::string root="effects/dark-strike/";
        for(unsigned i=0;i<3;++i){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(root+"texture"+std::to_string(i)+".dds",bytes,darkStrikeError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,darkStrikeError,2*1024*1024))return false;
            images.push_back(std::move(image));
        }
        for(unsigned race:{2u,6u}){
            const auto name=root+"race"+std::to_string(race)+".m2attach";
            auto& track=darkStrikeFinger[race/4];
            if(!AssetBytes(name,bytes,darkStrikeError,128032)||
               !m2::model::DecodeAttachment(bytes.data(),bytes.size(),track,darkStrikeError))return false;
            const auto motion="sura-skills/race"+std::to_string(race)+"/maryeong.m2bones";
            m2::model::BoneAnimation bones;
            if(!AssetBytes(motion,bytes,darkStrikeError,8*1024*1024)||
               !m2::model::DecodeBoneAnimation(bytes.data(),bytes.size(),bones,darkStrikeError))return false;
            if(track.hands!=1||track.frames!=bones.frames||track.duration!=bones.duration||track.fps!=bones.fps){
                darkStrikeError="La mano de Golpe oscuro no coincide con la pose original";
                return false;
            }
        }
        for(unsigned grade=0;grade<DarkStrikeLayers.size();++grade){
            for(unsigned layer=0;layer<DarkStrikeLayers[grade];++layer){
                const auto name=root+"grade"+std::to_string(grade)+"-"+std::to_string(layer)+".m2effect";
                auto& track=darkStrikePrep[grade][layer];
                if(!AssetBytes(name,bytes,darkStrikeError,2*1024*1024)||
                   !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,darkStrikeError))return false;
                if(track.textureCount!=images.size()){
                    darkStrikeError="Texturas originales de Golpe oscuro incompatibles";
                    return false;
                }
            }
        }
        return darkStrikeEffects.Load(images,darkStrikeError)&&LoadDarkStrikeFlight(root);
    }
    void DrawDarkStrikePrep(unsigned race,unsigned grade,double elapsed,const LocalRenderPose& pose,
                            const m2::model::FrameSample& frame){
        if((race!=2&&race!=6)||grade>=DarkStrikeLayers.size()||!darkStrikeEffects.Ready())return;
        m2::model::Matrix4 bone;
        if(!m2::model::SampleAttachment(darkStrikeFinger[race/4],frame,0,bone))return;
        // ActorInstanceAttach applies the MSA offset after the bone transform.
        bone[13]-=10.f;bone[14]+=10.f;
        for(unsigned layer=0;layer<DarkStrikeLayers[grade];++layer){
            const auto particles=m2::effects::SampleBakedEffect(darkStrikePrep[grade][layer],elapsed);
            if(!particles.empty()){
                const bool alphaBlend=layer<2||(grade>=2&&layer%2==1);
                darkStrikeEffects.Draw(particles,terrainView.WorldToClip(),pose.position,pose.heading,bone,width,height,alphaBlend);
            }
        }
    }
    void DrawLocalDarkStrikePrep(const LocalRenderPose& pose){
        if(modelRace%4!=2||game.OffensiveSkill().id!=m2::net::DarkStrikeSkillId||
           !classSkillMotionEnds||characterView.CurrentAnimation()!="maryeong"||
           game.Combat().dead||game.Combat().stunned)return;
        m2::model::FrameSample frame;
        if(characterView.SamplePose(modelSeconds,frame))
            DrawDarkStrikePrep(modelRace,darkStrikeLocalGrade,
                modelSeconds-classSkillMotionEnds+darkStrikeFinger[modelRace/4].duration,pose,frame);
    }
    void DrawRemoteDarkStrikePrep(const m2::net::GameActor& actor,double elapsed,const LocalRenderPose& pose){
        if((actor.race!=2&&actor.race!=6)||actor.classProjectile.skill!=m2::net::DarkStrikeSkillId)return;
        m2::model::FrameSample frame;
        if(SampleRemoteHandFrame(darkStrikeFinger[actor.race/4],elapsed,false,frame))
            DrawDarkStrikePrep(actor.race,actor.classProjectile.grade,elapsed,pose,frame);
    }
    EffectView darkStrikeFlightView;
    EffectView darkStrikeParticleView;
    m2::effects::EffectMesh darkStrikeFlightMesh;
    std::array<m2::model::AttachmentPose,2> darkStrikeLaunchHand;
    static constexpr std::array<unsigned,4> DarkStrikeFlyLayers{3,4,4,4};
    static constexpr unsigned DarkStrikeImpactLayers=5,DarkStrikeParticleTextures=7;
    std::array<std::array<m2::effects::BakedEffect,4>,m2::net::SkillMotionGrades> darkStrikeFlyParticles;
    std::array<std::array<m2::effects::BakedEffect,DarkStrikeImpactLayers>,m2::net::SkillMotionGrades> darkStrikeImpactParticles;
    struct ClassSkillFlight {
        m2::effects::SwordShotFlight motion;
        m2::effects::ShamanProjectileAttachment shamanAttachment;
        m2::effects::ProjectileAttachmentFrame straightAttachment{{1,0,0},{0,0,1}};
        std::vector<m2::model::Matrix4> emitterFrames;
        m2::world::CollisionVec goal{};
        std::uint32_t launched=0,target=0,generation=0,impactedAt=0;
        unsigned skill=0,grade=0;
        bool arrivalSoundPlayed=false;
        m2::model::Matrix4 SampleEmitter(){
            if(skill==m2::net::SpiritStrikeSkillId||skill==m2::net::DarkOrbSkillId||
               (skill==m2::net::DispelSkillId||skill==m2::net::PoisonCloudSkillId))return straightAttachment.Update(motion);
            return skill==m2::net::DarkStrikeSkillId?motion.Transform():shamanAttachment.Update(motion);
        }
    };
    static constexpr std::array<unsigned,7> OriginalClassFlightSkills{
        m2::net::DarkStrikeSkillId,m2::net::SpiritStrikeSkillId,m2::net::DarkOrbSkillId,
        m2::net::FlyingTalismanSkillId,m2::net::LightningShotSkillId,m2::net::DispelSkillId,m2::net::PoisonCloudSkillId};
    std::array<ClassSkillFlight,OriginalClassFlightSkills.size()> localClassSkillFlights;
    unsigned expectedClassSkillShot=0,expectedClassSkill=0;
    std::map<std::tuple<std::uint32_t,std::uint32_t,std::uint32_t>,ClassSkillFlight> remoteClassSkillFlights;

    bool LoadDarkStrikeFlight(const std::string& root){
        const auto folder=root+"flight/";
        std::vector<std::uint8_t> bytes;
        m2::assets::DecodedTexture texture;
        if(!AssetBytes(folder+"ball.mde",bytes,darkStrikeError,2*1024*1024)||
           !m2::effects::DecodeEffectMesh(bytes.data(),bytes.size(),darkStrikeFlightMesh,darkStrikeError)||
           !AssetBytes(folder+"black_ball copy.tga",bytes,darkStrikeError,2*1024*1024)||
           !m2::assets::DecodeTexture(bytes.data(),bytes.size(),texture,darkStrikeError,2*1024*1024))return false;
        for(unsigned race:{2u,6u}){
            auto& hand=darkStrikeLaunchHand[race/4];
            const auto& finger=darkStrikeFinger[race/4];
            if(!AssetBytes(folder+"race"+std::to_string(race)+".m2attach",bytes,darkStrikeError,128032)||
               !m2::model::DecodeAttachment(bytes.data(),bytes.size(),hand,darkStrikeError))return false;
            if(hand.hands!=1||hand.frames!=finger.frames||hand.fps!=finger.fps||hand.duration!=finger.duration){
                darkStrikeError="El anclaje del proyectil de Golpe oscuro es incompatible";
                return false;
            }
        }
        std::vector<m2::assets::DecodedTexture> images;
        for(unsigned i=0;i<DarkStrikeParticleTextures;++i){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(folder+"particle"+std::to_string(i)+".dds",bytes,darkStrikeError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,darkStrikeError,2*1024*1024))return false;
            images.push_back(std::move(image));
        }
        const auto load=[&](auto& grades,const char* phase,const auto& layers){
            for(unsigned grade=0;grade<grades.size();++grade){
                for(unsigned layer=0;layer<layers[grade];++layer){
                    auto& effect=grades[grade][layer];
                    const auto name=folder+phase+std::to_string(grade)+"-"+std::to_string(layer)+".m2effect";
                    if(!AssetBytes(name,bytes,darkStrikeError,2*1024*1024)||
                       !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),effect,darkStrikeError))return false;
                    if(effect.textureCount!=images.size()||effect.framesPerSecond!=60){
                        darkStrikeError="Secuencia original de proyectil incompatible";
                        return false;
                    }
                }
            }
            return true;
        };
        constexpr std::array<unsigned,4> impactLayers{DarkStrikeImpactLayers,DarkStrikeImpactLayers,
                                                     DarkStrikeImpactLayers,DarkStrikeImpactLayers};
        return load(darkStrikeFlyParticles,"fly",DarkStrikeFlyLayers)&&
               load(darkStrikeImpactParticles,"impact",impactLayers)&&
               darkStrikeParticleView.Load(images,darkStrikeError)&&
               darkStrikeFlightView.Load({std::move(texture)},darkStrikeError);
    }
    void ResetClassSkillFlights(){
        localClassSkillFlights={};expectedClassSkillShot=expectedClassSkill=0;
        remoteClassSkillFlights.clear();
    }
    void BeginClassSkillFlight(unsigned skill){
        expectedClassSkillShot=game.OffensiveSkill().shotsSent+1;
        expectedClassSkill=skill;
    }
    template<class Flight>
    void FollowClassSkillTarget(Flight& shot,std::uint32_t now){
        if(shot.target==game.World().vid){
            if(game.Combat().dead)return;
            const auto height=(characterModel.minZ+characterModel.maxZ)*.5f;
            shot.goal={float(GlobalX()),-float(GlobalY()),localHeight+height};
            return;
        }
        if(!shot.generation)return;
        const auto target=game.Actors().find(shot.target);
        if(target==game.Actors().end()||target->second.generation!=shot.generation||target->second.dead)return;
        const auto pose=m2::net::GameClient::SampleActorAt(target->second,now);
        const auto& cell=terrainScene.Center();
        float ground=0.f;
        if(!WorldHeight(pose.x-cell.baseX,pose.y-cell.baseY,ground))return;
        const auto visual=FindActorVisual(target->second);
        m2::net::SkillContactPoint offset{0.,0.,80.};
        if(visual.asset){
            for(unsigned i=0;i<offset.size();++i)offset[i]=(visual.asset->minimum[i]+visual.asset->maximum[i])*.5;
            offset[2]=std::max(offset[2],0.);
        }
        const auto center=m2::net::SkillSphereCenter({pose.x,pose.y,ground},pose.rotation,offset);
        shot.goal={float(center[0]),-float(center[1]),float(center[2])};
    }
    bool StartClassSkillProjectile(ClassSkillFlight& shot,unsigned skill,unsigned race,unsigned grade,
                                  std::uint32_t now,std::uint32_t launched,std::uint32_t target,std::uint32_t generation,
                                  std::int32_t aimX,std::int32_t aimY,const std::array<float,3>& origin,float heading){
        if(grade>=m2::net::SkillMotionGrades||!target)return false;
        m2::model::Matrix4 hand;
        const bool shaman=skill==m2::net::FlyingTalismanSkillId||skill==m2::net::LightningShotSkillId;
        const bool poison=skill==m2::net::PoisonCloudSkillId;
        auto start=origin;
        if(poison){
            if(race!=1&&race!=5)return false;
            const auto& delta=poisonLaunch[race/4][grade];
            for(unsigned i=0;i<3;++i)start[i]+=delta[i];
        }else if(shaman){
            if(!SampleShamanProjectileLaunch(skill,race,grade,hand))return false;
        }else if(skill==m2::net::DarkOrbSkillId){
            if((race!=2&&race!=6)||!SampleSwordShotHand(darkOrbRightHand[race/4],m2::net::DarkOrbRelease,hand))return false;
        }else if(skill==m2::net::DispelSkillId){
            if((race!=2&&race!=6)||!SampleSwordShotHand(dispelHand[race/4],m2::net::DispelRelease,hand))return false;
        }else if((race!=2&&race!=6)||
                 !SampleSwordShotHand(darkStrikeLaunchHand[race/4],
                    skill==m2::net::SpiritStrikeSkillId?m2::net::SpiritStrikeRelease:m2::net::DarkStrikeRelease,hand))return false;
        const auto& cell=terrainScene.Center();
        float ground=origin[2];
        WorldHeight(float(aimX-cell.baseX),float(aimY-cell.baseY),ground);
        shot={};
        shot.launched=launched;shot.target=target;shot.generation=generation;shot.skill=skill;shot.grade=grade;
        shot.goal={float(aimX),-float(aimY),ground+80.f};
        FollowClassSkillTarget(shot,now);
        const auto profile=poison?m2::effects::PoisonCloudFlightProfile(grade):
            skill==m2::net::DispelSkillId?m2::effects::DispelFlightProfile(grade):
            skill==m2::net::DarkOrbSkillId?m2::effects::DarkOrbFlightProfile:
            skill==m2::net::SpiritStrikeSkillId?m2::effects::SpiritStrikeFlightProfile:
            shaman?m2::effects::ShamanProjectileFlightProfile:m2::effects::DarkStrikeFlightProfile;
        if(!poison)start=WorldHandPosition(hand,origin,heading);
        shot.motion.Start(start,shot.goal,profile);
        shot.emitterFrames={shot.SampleEmitter()};
        return true;
    }
    void AdvanceClassSkillFlight(ClassSkillFlight& shot,std::uint32_t now){
        if(!shot.motion.Flying())return;
        FollowClassSkillTarget(shot,now);
        shot.motion.Advance(std::uint32_t(now-shot.launched)/1000.,shot.goal,[&](const auto&){
            shot.emitterFrames.push_back(shot.SampleEmitter());
        });
        if(!shot.motion.Flying()){
            shot.emitterFrames.clear();
            if(shot.motion.Impacted())shot.impactedAt=now;
        }
    }
    void UpdateClassSkillFlights(){
        if(game.GetState()!=m2::net::GameState::World||!terrainScene.Ready()){
            ResetClassSkillFlights();return;
        }
        const auto now=m2::net::GameClient::ActorTimeMs();
        const auto& attack=game.OffensiveSkill();
        if(expectedClassSkillShot){
            if(attack.id==expectedClassSkill&&attack.shotsSent>=expectedClassSkillShot){
                const unsigned grade=attack.id==m2::net::DarkStrikeSkillId?darkStrikeLocalGrade:
                    attack.id==m2::net::SpiritStrikeSkillId?spiritStrikeLocalGrade:
                    attack.id==m2::net::DarkOrbSkillId?darkOrbLocalGrade:
                    attack.id==m2::net::DispelSkillId?dispelLocalGrade:
                    attack.id==m2::net::LightningShotSkillId?lightningShotGrade:game.Skills().levels[attack.id].master;
                const auto skill=std::find(OriginalClassFlightSkills.begin(),OriginalClassFlightSkills.end(),attack.id);
                if(skill!=OriginalClassFlightSkills.end())
                    StartClassSkillProjectile(localClassSkillFlights[skill-OriginalClassFlightSkills.begin()],
                        attack.id,modelRace,grade,now,now,attack.shotTarget,attack.shotTargetGeneration,
                        attack.shotAimX,attack.shotAimY,{float(GlobalX()),-float(GlobalY()),localHeight},heading);
                expectedClassSkillShot=0;
            }else if(!attack.active||attack.id!=expectedClassSkill)expectedClassSkillShot=0;
        }
        for(auto& shot:localClassSkillFlights)AdvanceClassSkillFlight(shot,now);
        for(auto it=remoteClassSkillFlights.begin();it!=remoteClassSkillFlights.end();){
            if(std::uint32_t(now-it->second.launched)>6200u)it=remoteClassSkillFlights.erase(it);
            else{AdvanceClassSkillFlight(it->second,now);++it;}
        }
        const auto& cell=terrainScene.Center();
        for(const auto& [vid,actor]:game.Actors()){
            if(remoteClassSkillFlights.size()>=24)break;
            const auto& cast=actor.classProjectile;
            if(!HasOriginalClassFlight(cast.skill)||!cast.launched||!m2::net::IsPlayerActor(actor)||
               std::uint32_t(now-cast.launchedMs)>1000u||
               std::hypot(double(cast.x)-GlobalX(),double(cast.y)-GlobalY())>3000.)continue;
            const auto key=std::make_tuple(vid,actor.generation,cast.launchedMs);
            if(remoteClassSkillFlights.count(key))continue;
            float z=0.f;
            if(!WorldHeight(float(cast.x-cell.baseX),float(cast.y-cell.baseY),z))continue;
            ClassSkillFlight shot;
            if(StartClassSkillProjectile(shot,cast.skill,actor.race,cast.grade,now,cast.launchedMs,
                    cast.target,cast.targetGeneration,cast.targetX,cast.targetY,
                    {float(cast.x),-float(cast.y),z},cast.heading)){
                AdvanceClassSkillFlight(shot,now);
                remoteClassSkillFlights.emplace(key,std::move(shot));
            }
        }
    }
    static bool HasOriginalClassFlight(unsigned skill){
        return std::find(OriginalClassFlightSkills.begin(),OriginalClassFlightSkills.end(),skill)!=OriginalClassFlightSkills.end();
    }
    const ClassSkillFlight* RemoteOriginalClassFlight(std::uint32_t vid,const m2::net::GameActor& actor)const{
        const auto key=std::make_tuple(vid,actor.generation,actor.classProjectile.launchedMs);
        const auto found=remoteClassSkillFlights.find(key);
        return found==remoteClassSkillFlights.end()||found->second.skill!=actor.classProjectile.skill?nullptr:&found->second;
    }
    static void PlaceFlightParticles(std::vector<m2::effects::FlatParticle>& particles,const ClassSkillFlight& shot,
                                     float baseX,float baseY){
        for(auto& q:particles){
            const auto& birth=shot.emitterFrames[std::min<std::size_t>(q.birthFrame,shot.emitterFrames.size()-1)];
            const auto rotate=[&](float x,float y,float z){
                return std::array<float,3>{birth[0]*x+birth[4]*y+birth[8]*z,
                                           birth[1]*x+birth[5]*y+birth[9]*z,
                                           birth[2]*x+birth[6]*y+birth[10]*z};
            };
            const auto p=rotate(q.x,q.y,q.z);
            q.x=p[0]+birth[12]-baseX;
            q.y=p[1]+birth[13]+baseY;
            q.z=p[2]+birth[14];
            q.displacement=rotate(q.displacement[0],q.displacement[1],q.displacement[2]);
        }
    }
    void DrawDarkStrikeFlightParticles(const ClassSkillFlight& shot,const m2::model::Matrix4& local,
                                       float baseX,float baseY){
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const auto& camera=terrainView.WorldToClip();
        if(shot.motion.Impacted()){
            const auto& p=shot.motion.Location();
            const double elapsed=std::uint32_t(frameActorTime-shot.impactedAt)/1000.;
            for(unsigned layer=0;layer<DarkStrikeImpactLayers;++layer){
                const auto particles=m2::effects::SampleBakedEffect(darkStrikeImpactParticles[shot.grade][layer],elapsed);
                darkStrikeParticleView.Draw(particles,camera,{p[0]-baseX,p[1]+baseY,p[2]},0.f,identity,width,height,layer==0);
            }
            return;
        }
        if(shot.emitterFrames.empty())return;
        const double elapsed=(shot.emitterFrames.size()-1)*m2::effects::SwordShotFlight::Step;
        for(unsigned layer=0;layer<DarkStrikeFlyLayers[shot.grade];++layer){
            auto particles=m2::effects::SampleBakedEffect(darkStrikeFlyParticles[shot.grade][layer],elapsed);
            const bool attached=layer==0||layer==2;
            if(!attached)PlaceFlightParticles(particles,shot,baseX,baseY);
            darkStrikeParticleView.Draw(particles,camera,{},0.f,attached?local:identity,width,height,layer==0);
        }
    }
    void DrawOriginalClassFlights(const m2::world::CollisionVec& eye){
        if(!terrainScene.Ready())return;
        constexpr std::array<std::array<float,2>,4> offsets{{
            {{68.293282f,0.f}},{{68.292999f,112.274002f}},{{68.292999f,108.736f}},{{68.292999f,108.736f}}}};
        const auto& cell=terrainScene.Center();
        const auto draw=[&](const ClassSkillFlight& shot){
            if(shot.skill==m2::net::PoisonCloudSkillId){
                DrawPoisonFlight(shot,float(cell.baseX),float(cell.baseY),eye);
                return;
            }
            if(shot.skill==m2::net::DispelSkillId){
                DrawDispelFlight(shot,float(cell.baseX),float(cell.baseY));
                return;
            }
            if(shot.skill==m2::net::DarkOrbSkillId){
                DrawDarkOrbFlight(shot,float(cell.baseX),float(cell.baseY));
                return;
            }
            if(shot.skill==m2::net::SpiritStrikeSkillId){
                DrawSpiritStrikeFlight(shot,float(cell.baseX),float(cell.baseY));
                return;
            }
            if(shot.skill==m2::net::FlyingTalismanSkillId){
                DrawFlyingTalismanFlight(shot,float(cell.baseX),float(cell.baseY));
                return;
            }
            if(shot.skill==m2::net::LightningShotSkillId){
                DrawLightningShotFlight(shot,float(cell.baseX),float(cell.baseY));
                return;
            }
            if(!darkStrikeFlightView.Ready()||darkStrikeFlightMesh.frames.empty())return;
            if(shot.motion.Impacted()){
                DrawDarkStrikeFlightParticles(shot,{},float(cell.baseX),float(cell.baseY));
                return;
            }
            if(!shot.motion.Flying())return;
            const double elapsed=std::uint32_t(frameActorTime-shot.launched)/1000.;
            const auto& frames=darkStrikeFlightMesh.frames;
            const auto frame=std::size_t(elapsed/.022)%frames.size();
            std::vector<m2::effects::EffectMeshInstance> meshes;
            for(unsigned i=0;i<(shot.grade?2u:1u);++i)
                meshes.push_back({&frames[frame],{0.f,offsets[shot.grade][i],0.f}});
            auto matrix=shot.motion.Transform();
            matrix[12]-=float(cell.baseX);
            matrix[13]+=float(cell.baseY);
            DrawDarkStrikeFlightParticles(shot,matrix,float(cell.baseX),float(cell.baseY));
            darkStrikeFlightView.DrawMeshes(meshes,0,terrainView.WorldToClip(),matrix,width,height,true);
        };
        for(const auto& shot:localClassSkillFlights)draw(shot);
        for(const auto& entry:remoteClassSkillFlights)draw(entry.second);
    }

    void DrawPoisonFlight(const ClassSkillFlight& shot,float baseX,float baseY,const m2::world::CollisionVec& eye){
        if(shot.grade>=4||!poisonBeamView.Ready())return;
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const auto& tracks=poisonBeamTracks[shot.grade];
        const auto& camera=terrainView.WorldToClip();
        if(shot.motion.Impacted()){
            const auto age=std::uint32_t(frameActorTime-shot.impactedAt)/1000.;
            const auto particles=m2::effects::SampleBakedEffect(tracks[2],age);
            const auto& p=shot.motion.Location();
            if(!particles.empty())poisonBeamView.Draw(particles,camera,{p[0]-baseX,p[1]+baseY,p[2]},0,identity,width,height);
            return;
        }
        if(!shot.motion.Flying()||shot.emitterFrames.empty())return;
        DrawProjectileTail(shot.motion,eye,.15,7.f,poisonTailColors[shot.grade]);
        auto matrix=shot.emitterFrames.back();matrix[12]-=baseX;matrix[13]+=baseY;
        for(unsigned channel=0;channel<2;++channel){
            auto particles=m2::effects::SampleBakedEffect(tracks[channel],shot.motion.Age());
            if(!channel)PlaceFlightParticles(particles,shot,baseX,baseY);
            if(!particles.empty())poisonBeamView.Draw(particles,camera,{},0,channel?matrix:identity,width,height);
        }
    }
