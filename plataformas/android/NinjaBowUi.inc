    m2::input::BowAttack bowAttack;
    float bowSpeed=1;
    double bowModelStarted=0;
    std::chrono::steady_clock::time_point bowWallStarted{};
    std::uint32_t bowWeapon=0,bowGeneration=0;
    EffectView ninjaArrowView;
    m2::effects::EffectMesh ninjaArrowMesh;
    std::array<m2::model::AttachmentPose,2> ninjaBowHands;
    std::string ninjaBowError;
    struct BasicArrow {
        m2::effects::SwordShotFlight motion;
        std::uint32_t target=0,generation=0,launched=0;
        std::array<float,3> goal{};
        bool repeated=false;
        unsigned impactVariant=0;
        std::vector<m2::model::Matrix4> emitterFrames;
    };
    std::deque<BasicArrow> localBasicArrows,repeatedArrows;
    unsigned repeatedShotSeen=0,repeatedFlightGrade=0;
    struct RepeatedReleaseCursor {std::uint32_t generation=0,started=0;unsigned emitted=0;};
    std::map<std::uint32_t,RepeatedReleaseCursor> remoteRepeatedShots;
    EffectView arrowImpactView,repeatedFlightView;
    std::array<std::array<m2::effects::BakedEffect,2>,4> repeatedFlightTracks;
    std::array<std::vector<m2::effects::BakedEffect>,4> arrowImpactLayers;
    std::array<double,4> arrowImpactDuration{};
    struct ArrowImpact {std::array<float,3> position;std::uint32_t started;unsigned variant;};
    std::deque<ArrowImpact> arrowImpacts;
    m2::model::BowLocomotion localBowLocomotion;
    double localBowLocomotionRate=-1;
    std::map<std::uint32_t,m2::model::BowLocomotion> remoteBowLocomotion;
    std::map<std::uint32_t,m2::model::ActorPoseTransition> remoteBowPoseTransitions;
    m2::model::LoopSoundCursor localBowSteps;
    struct BowStepCursor {std::uint32_t generation=0;m2::model::LoopSoundCursor sound;};
    std::map<std::uint32_t,BowStepCursor> remoteBowSteps;
    unsigned remoteBowStepBudget=0;
    std::array<std::array<m2::model::RootMotion,2>,2> bowRootMotion;
    m2::model::RootMotionMixer bowRootMixer;
    unsigned bowRootMixerRace=8;
    std::map<std::uint32_t,m2::model::RemoteBowAttack> remoteBowCursors;
    std::deque<BasicArrow> remoteBasicArrows;
    bool LoadNinjaBow(){
        std::vector<std::uint8_t> bytes;
        if(!AssetBytes("ninja-bow/manifest.json",bytes,ninjaBowError,64*1024))return false;
        rapidjson::Document catalog;catalog.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(catalog.HasParseError()||!catalog.IsObject()||!catalog.HasMember("format")||!catalog["format"].IsString()||
           std::string(catalog["format"].GetString())!="m2ninja-bow-v6"||!catalog.HasMember("locomotion")||!catalog["locomotion"].IsObject())return false;
        for(unsigned race:{1u,5u}){
            const auto key=std::to_string(race);const auto& locomotion=catalog["locomotion"];
            if(!locomotion.HasMember(key.c_str())||!locomotion[key.c_str()].IsObject())return false;
            for(unsigned i=0;i<2;++i){
                const auto* clip=i?"run_bow":"walk_bow";const auto& row=locomotion[key.c_str()];
                if(!row.HasMember(clip)||!row[clip].IsObject()||!row[clip].HasMember("duration")||!row[clip]["duration"].IsNumber())return false;
                if(!AssetBytes("ninja-bow/race"+key+"/"+clip+".m2root",bytes,ninjaBowError,28)||
                   !m2::model::DecodeRootMotion(bytes.data(),bytes.size(),bowRootMotion[race/4][i],ninjaBowError)||
                   std::abs(bowRootMotion[race/4][i].duration-row[clip]["duration"].GetDouble())>.00001)return false;
            }
        }
        if(!AssetBytes("ninja-bow/arrow_01.mde",bytes,ninjaBowError,2*1024*1024)||
           !m2::effects::DecodeEffectMesh(bytes.data(),bytes.size(),ninjaArrowMesh,ninjaBowError))return false;
        m2::assets::DecodedTexture texture;
        if(!AssetBytes("ninja-bow/arrow_01.tga",bytes,ninjaBowError,2*1024*1024)||
           !m2::assets::DecodeTexture(bytes.data(),bytes.size(),texture,ninjaBowError))return false;
        for(unsigned race:{1u,5u}){
            auto& hands=ninjaBowHands[race/4];
            m2::model::BoneAnimation bones;
            if(!ReadBattleClip(race,"attack_bow","ninja-bow",m2::input::NinjaBowDuration,bones,hands,ninjaBowError)||hands.hands!=2)return false;
        }
        return ninjaArrowView.Load({std::move(texture),m2::assets::DecodedTexture{1,1,{255,255,255,255}}},ninjaBowError)&&LoadArrowImpact()&&LoadRepeatedFlight();
    }
    bool NinjaBowReady()const{
        return NinjaBowSelected()&&TargetedBasicWeaponEquipped()&&characterView.HasAnimation("attack_bow")&&
            battleError.empty()&&!game.World().mountVnum&&game.World().appearanceRace==modelRace;
    }
    void CancelBowWindup(){
        game.CancelBowAttack();bowAttack.Cancel();
        if(characterView.CurrentAnimation()=="attack_bow")ApplyLocalLocomotion(.1);
    }
    void ResetNinjaBow(){CancelBowWindup();localBasicArrows.clear();repeatedArrows.clear();remoteRepeatedShots.clear();repeatedShotSeen=game.OffensiveSkill().shotsQueued;remoteBowCursors.clear();remoteBasicArrows.clear();remoteBowSounds.clear();arrowImpacts.clear();localBowLocomotion.Reset();localBowLocomotionRate=-1;remoteBowLocomotion.clear();remoteBowPoseTransitions.clear();localBowSteps.Reset();remoteBowSteps.clear();bowRootMixer.Reset();bowRootMixerRace=8;}
    float LocalMovementSpeed()const{
        return NinjaBowSelected()&&!game.World().mountVnum?-bowRootMotion[modelRace/4][runMode?1:0].velocity[1]:(runMode?runSpeed:walkSpeed);
    }
    static double BowRootClock(std::chrono::steady_clock::time_point now){return std::chrono::duration<double>(now.time_since_epoch()).count();}
    bool SelectBowRootGait(m2::model::RootGait gait,std::chrono::steady_clock::time_point now){
        if(!NinjaBowSelected()||game.World().mountVnum){bowRootMixer.Reset();bowRootMixerRace=8;return false;}
        const auto time=BowRootClock(now);const auto rate=std::clamp(game.World().points[19]/100.,0.,3.);
        if(bowRootMixerRace!=modelRace){
            if(!bowRootMixer.Configure(bowRootMotion[modelRace/4][0],bowRootMotion[modelRace/4][1]))return false;
            bowRootMixerRace=modelRace;bowRootMixer.Select(m2::model::RootGait::Idle,time,rate);
        }
        if(!bowRootMixer.Select(gait,time,rate)){bowRootMixer.Reset();bowRootMixerRace=8;return false;}
        return true;
    }
    float LocalMovementDistance(float seconds,float speedRatio){
        if(NinjaBowSelected()&&!game.World().mountVnum){
            const auto now=std::chrono::steady_clock::now();
            return SelectBowRootGait(runMode?m2::model::RootGait::Run:m2::model::RootGait::Walk,now)?
                float(bowRootMixer.Distance(BowRootClock(now),seconds)):0.f;
        }
        bowRootMixer.Reset();bowRootMixerRace=8;return seconds*LocalMovementSpeed()*speedRatio;
    }
    void ApplyLocalLocomotion(double blend=-1){
        if(!UpdateBowLocomotion(true,blend))characterView.SetAnimation(moving?(runMode?"run":"walk"):"idle",modelSeconds,blend>=0?blend:0);
    }
    bool UpdateBowLocomotion(bool force=false,double blend=-1){
        const auto& current=characterView.CurrentAnimation();
        const bool bowClip=m2::model::IsBowLocomotion(current);
        const bool eligible=game.GetState()==m2::net::GameState::World&&NinjaBowSelected()&&!game.World().mountVnum&&!game.Combat().dead&&!game.Combat().stunned&&
            !bowAttack.Active()&&!strike.Active()&&!skillAnimating&&!game.SkillCastMs()&&
            (force||bowClip||current=="idle"||current=="walk"||current=="run");
        if(!eligible){
            localBowLocomotion.Reset();localBowLocomotionRate=-1;localBowSteps.Reset();
            if(bowClip)characterView.SetAnimation(moving?(runMode?"run":"walk"):"idle",modelSeconds,.1);
            return false;
        }
        for(const auto* clip:m2::model::BowLocomotionClips)if(!characterView.HasAnimation(clip)||!battleBones.count(clip)){localBowLocomotion.Reset();localBowLocomotionRate=-1;return false;}
        if(!bowClip)localBowLocomotion.Reset();
        const auto rate=std::clamp(game.World().points[19]/100.,0.,3.);
        if(moving&&localBowLocomotionRate>=0&&localBowLocomotionRate!=rate)localBowLocomotion.Reset();
        localBowLocomotionRate=moving?rate:-1;
        const auto gait=!moving?m2::model::BowGait::Idle:runMode?m2::model::BowGait::Run:m2::model::BowGait::Walk;
        const auto frame=localBowLocomotion.Sample(gait,modelSeconds,
            {battleBones.at("idle_bow")->duration,battleBones.at("idle_bow_alt")->duration},modelRace,[]{return std::rand()%100;});
        double playbackRate=moving?rate:1.;
        if(moving&&manualDriving){const auto axis=touchControls.Axis();playbackRate*=std::clamp(double(std::hypot(axis[0],axis[1])),0.,1.);}
        if(frame.changed)characterView.SetAnimation(frame.clip,modelSeconds,blend>=0?blend:frame.blend,true,true,playbackRate);
        else characterView.SetPlaybackRate(playbackRate);
        if(frame.changed||gait!=m2::model::BowGait::Run)localBowSteps.Reset();
        if(gait==m2::model::BowGait::Run)if(const auto* cues=AnimationSoundCues(modelRace,"run_bow"))
            localBowSteps.Consume(*cues,frame.seconds,battleBones.at("run_bow")->duration,[&](unsigned clip){return PlayGameSound(clip);});
        return true;
    }
    bool BeginLocalBow(std::uint32_t vid,float direction){
        if(bowAttack.Active()||!NinjaBowReady()||moving)return false;
        if(!game.BeginBowAttack(vid,weaponVnum,direction))return false;
        if(!bowAttack.Start(vid,modelSeconds,modelRace)){game.CancelBowAttack();return false;}
        bowWeapon=weaponVnum;bowGeneration=game.Actors().at(vid).generation;
        bowSpeed=std::clamp(game.World().points[17],50,200)/100.f;
        bowModelStarted=modelSeconds;bowWallStarted=std::chrono::steady_clock::now();
        characterView.SetAnimation("attack_bow",modelSeconds,.1,false,false,bowSpeed);
        StartAnimationSound("attack_bow");return true;
    }
    void LaunchBasicArrow(const m2::net::GameActor& victim){
        const auto& track=ninjaBowHands[modelRace/4];m2::model::FrameSample frame;m2::model::Matrix4 hand;
        if(!SampleRemoteHandFrame(track,m2::input::NinjaBowRelease(modelRace),false,frame))return;
        if(!characterView.SampleSkeletalClipAttachment("attack_bow",frame,0,hand)&&
           !m2::model::SampleAttachment(track,frame,0,hand))return;
        auto from=WorldHandPosition(hand,{float(GlobalX()),-float(GlobalY()),localHeight},heading);
        from[1]-=30.f; // The PC adds FlyPosition in world coordinates, after the hand translation.
        BasicArrow arrow;arrow.target=victim.vid;arrow.generation=victim.generation;
        arrow.launched=m2::net::GameClient::ActorTimeMs();
        const auto pose=game.SampleActor(victim);arrow.goal={pose.x,-pose.y,localHeight+80.f};
        FollowClassSkillTarget(arrow,arrow.launched);
        arrow.motion.Start(from,arrow.goal,m2::effects::NinjaArrowFlightProfile);
        if(localBasicArrows.size()>=4)localBasicArrows.pop_front();
        localBasicArrows.push_back(std::move(arrow));
    }
    void UpdateLocalBow(){
        if(!bowAttack.Active())return;
        const auto target=game.Actors().find(bowAttack.Victim());
        const bool valid=ManualEligible()&&NinjaBowReady()&&!moving&&bowWeapon==weaponVnum&&
            target!=game.Actors().end()&&target->second.generation==bowGeneration&&!target->second.dead&&
            characterView.CurrentAnimation()=="attack_bow";
        const auto event=bowAttack.Tick(modelSeconds,valid);
        if(event==m2::input::BowAttack::Event::Release){
            const auto pose=game.SampleActor(target->second);const auto& map=terrainScene.Center();
            float ground=0;
            if(!WorldHeight(pose.x-map.baseX,pose.y-map.baseY,ground)||
               CombatTargetLineBlocked(pose.x-map.baseX,pose.y-map.baseY,ground)||
               !game.SendBowAttack(target->first,bowWeapon)){CancelBowWindup();return;}
            LaunchBasicArrow(target->second);WorldReport();
        }else if(event==m2::input::BowAttack::Event::Finished)CancelBowWindup();
    }
    void UpdateRemoteBowArrows(std::uint32_t now){
        for(auto it=remoteBowPoseTransitions.begin();it!=remoteBowPoseTransitions.end();){
            if(!game.Actors().count(it->first))it=remoteBowPoseTransitions.erase(it);else ++it;
        }
        for(auto it=remoteBowSteps.begin();it!=remoteBowSteps.end();){
            if(!game.Actors().count(it->first))it=remoteBowSteps.erase(it);else ++it;
        }
        for(auto it=remoteBowLocomotion.begin();it!=remoteBowLocomotion.end();){
            if(!game.Actors().count(it->first))it=remoteBowLocomotion.erase(it);else ++it;
        }
        for(auto it=remoteBowCursors.begin();it!=remoteBowCursors.end();){
            if(!game.Actors().count(it->first))it=remoteBowCursors.erase(it);else ++it;
        }
        for(const auto& [vid,actor]:game.Actors()){
            if(!RemoteNinjaBow(actor)&&!remoteBowCursors.count(vid))continue;
            auto& cursor=remoteBowCursors[vid];
            if(!cursor.Update(actor,now,RemoteNinjaBow(actor))||remoteBasicArrows.size()>=32)continue;
            const auto& aim=actor.flyTarget;const auto& map=terrainScene.Center();
            const auto pose=m2::net::GameClient::SampleActorAt(actor,now);
            float ground=0,goalGround=0;
            if(!WorldHeight(pose.x-map.baseX,pose.y-map.baseY,ground))continue;
            WorldHeight(float(aim.x-map.baseX),float(aim.y-map.baseY),goalGround);
            const auto& track=ninjaBowHands[actor.race/4];m2::model::FrameSample frame;m2::model::Matrix4 hand;
            if(!SampleRemoteHandFrame(track,m2::input::NinjaBowRelease(actor.race),false,frame)||
               !m2::model::SampleAttachment(track,frame,0,hand))continue;
            auto from=WorldHandPosition(hand,{pose.x,-pose.y,ground},actor.basicSwing.heading);from[1]-=30.f;
            BasicArrow arrow;arrow.target=aim.target;arrow.generation=aim.targetGeneration;arrow.launched=now;
            arrow.goal={float(aim.x),-float(aim.y),goalGround+60.f}; // PC coordinate-target fallback.
            FollowClassSkillTarget(arrow,now);
            arrow.motion.Start(from,arrow.goal,m2::effects::NinjaArrowFlightProfile);
            remoteBasicArrows.push_back(std::move(arrow));
        }
    }
    void LaunchVolleyArrow(bool shower,unsigned race,unsigned grade,const m2::model::AttachmentPose& hands,
                             const LocalRenderPose& pose,const m2::net::RemoteFlyTarget& aim,std::uint32_t started){
        m2::model::FrameSample frame;
        m2::model::Matrix4 hand;
        if(!SampleRemoteHandFrame(hands,shower?m2::net::ArrowShowerRelease:m2::net::RepeatedShotRelease,false,frame)||
           !m2::model::SampleAttachment(hands,frame,0,hand))return;
        auto from=WorldHandPosition(hand,pose.position,pose.heading);
        from[1]-=100.f;
        const auto& map=terrainScene.Center();
        float ground=pose.position[2];
        WorldHeight(float(aim.x-map.baseX),float(aim.y-map.baseY),ground);
        BasicArrow arrow;
        arrow.repeated=true;
        arrow.target=aim.target;arrow.generation=aim.targetGeneration;arrow.launched=started;
        arrow.goal={float(aim.x),-float(aim.y),ground+60.f};
        FollowClassSkillTarget(arrow,started);
        // Only yeonsa on pc2 uses the base file at every grade.
        const unsigned variant=!shower&&race==5?0:grade;
        arrow.impactVariant=variant;
        const float speed=variant==0?4000.f:variant==1?5000.f:6000.f;
        const float range=variant==1?10000.f:5000.f;
        arrow.motion.Start(from,arrow.goal,{speed,0.f,3.141592654f,range/speed+1./60.,range,true,0.f,true,10.f,.18});
        arrow.emitterFrames.push_back(arrow.motion.Transform());
        if(repeatedArrows.size()>=128)repeatedArrows.pop_front();
        repeatedArrows.push_back(std::move(arrow));
    }
    void UpdateRepeatedArrows(std::uint32_t now){
        const auto& local=game.OffensiveSkill();
        const bool shower=local.id==m2::net::ArrowShowerSkillId;
        if((shower||local.id==m2::net::RepeatedShotSkillId)&&local.shotsQueued!=repeatedShotSeen){
            repeatedShotSeen=local.shotsQueued;
            const auto track=weaponTracks.find("gwangyeok");
            if(track!=weaponTracks.end()&&local.shotTarget){
                const LocalRenderPose pose{{float(GlobalX()),-float(GlobalY()),localHeight},heading};
                LaunchVolleyArrow(shower,modelRace,repeatedFlightGrade,track->second,pose,
                    {local.shotTarget,local.shotTargetGeneration,local.shotAimX,local.shotAimY,true},now);
                if(shower)for(const auto& aim:local.fan)
                    LaunchVolleyArrow(true,modelRace,repeatedFlightGrade,track->second,pose,aim,now);
            }
        }
        for(auto it=remoteRepeatedShots.begin();it!=remoteRepeatedShots.end();){
            const auto actor=game.Actors().find(it->first);
            if(actor==game.Actors().end()||(actor->second.meleeSkill.skill!=m2::net::RepeatedShotSkillId&&actor->second.meleeSkill.skill!=m2::net::ArrowShowerSkillId))
                it=remoteRepeatedShots.erase(it);
            else ++it;
        }
        const auto& map=terrainScene.Center();
        for(const auto vid:actorVisibleLast){
            const auto found=game.Actors().find(vid);
            if(found==game.Actors().end())continue;
            const auto& actor=found->second;
            const auto& cast=actor.meleeSkill;
            const bool fan=cast.skill==m2::net::ArrowShowerSkillId;
            if((!fan&&cast.skill!=m2::net::RepeatedShotSkillId)||!cast.aim.valid||actor.dead||actor.stunned)continue;
            const double age=std::uint32_t(now-cast.startedMs)/1000.;
            const auto release=fan?m2::net::ArrowShowerRelease:m2::net::RepeatedShotRelease;
            if(age<release||age>(fan?2.:4.6))continue;
            const unsigned pass=fan?unsigned(cast.fan.size()):unsigned((age-release)/m2::net::RepeatedShotSpan);
            if(!fan&&pass>=(cast.motionCount?cast.motionCount:7u))continue;
            auto& cursor=remoteRepeatedShots[vid];
            if(cursor.generation!=actor.generation||cursor.started!=cast.startedMs)cursor={actor.generation,cast.startedMs,0};
            if(cursor.emitted>pass)continue;
            const auto& skills=RemoteSkills(actor.race);
            const auto clip=skills.find("gwangyeok");
            float z=0;
            if(clip==skills.end()||!WorldHeight(float(cast.x-map.baseX),float(cast.y-map.baseY),z))continue;
            const auto released=cast.startedMs+std::uint32_t(std::lround((release+(fan?0.:pass*m2::net::RepeatedShotSpan))*1000.));
            const LocalRenderPose pose{{float(cast.x),-float(cast.y),z},cast.heading};
            if(!fan)cursor.emitted=pass;
            while(cursor.emitted<=pass){
                const auto& aim=fan&&cursor.emitted?cast.fan[cursor.emitted-1]:cast.aim;
                LaunchVolleyArrow(fan,actor.race,cast.grade,clip->second.hands,pose,aim,released);
                ++cursor.emitted;
            }
        }
    }
    void DrawBasicBowFlight(d3dlite::Device&,const m2::world::CollisionVec& eye){
        if(!ninjaArrowView.Ready()||!terrainScene.Ready())return;
        const auto now=m2::net::GameClient::ActorTimeMs();
        UpdateRemoteBowArrows(now);
        UpdateRepeatedArrows(now);
        for(auto it=repeatedArrows.begin();it!=repeatedArrows.end();){
            DrawBasicArrow(*it,now,eye);
            if(!it->launched)it=repeatedArrows.erase(it);else ++it;
        }
        for(auto it=localBasicArrows.begin();it!=localBasicArrows.end();){
            DrawBasicArrow(*it,now,eye);
            if(!it->launched)it=localBasicArrows.erase(it);else ++it;
        }
        for(auto it=remoteBasicArrows.begin();it!=remoteBasicArrows.end();){
            DrawBasicArrow(*it,now,eye);
            if(!it->launched)it=remoteBasicArrows.erase(it);else ++it;
        }
        DrawArrowImpacts(now);
    }
    void DrawBasicArrow(BasicArrow& arrow,std::uint32_t now,const m2::world::CollisionVec& eye){
        if(!arrow.launched)return;
        FollowClassSkillTarget(arrow,now);
        arrow.motion.Advance(std::uint32_t(now-arrow.launched)/1000.,arrow.goal,[&](const auto& motion){
            if(arrow.repeated)arrow.emitterFrames.push_back(motion.Transform());
        });
        if(!arrow.motion.Flying()){
            if(arrow.motion.Impacted()){
                if(arrowImpacts.size()>=64)arrowImpacts.pop_front();
                arrowImpacts.push_back({arrow.motion.Location(),now,arrow.impactVariant});
            }
            arrow={};return;
        }
        const auto& map=terrainScene.Center();auto world=arrow.motion.Transform();
        world[12]-=map.baseX;world[13]+=map.baseY;
        const auto index=std::size_t(arrow.motion.Age()/.02)%ninjaArrowMesh.frames.size();
        ninjaArrowView.DrawMeshes({{&ninjaArrowMesh.frames[index],{0,0,0}}},0,terrainView.WorldToClip(),world,width,height,
                                 arrow.repeated,arrow.repeated?ParticleSourceBlend::Alpha:ParticleSourceBlend::Color,!arrow.repeated);
        if(arrow.repeated){
            DrawRepeatedFlight(arrow,world,map.baseX,map.baseY);
            DrawProjectileTail(arrow.motion,eye,.18,1.f,{.8f,.8f,.8f,.8f});
        }
        else DrawProjectileTail(arrow.motion,eye,.18,1.f,{225.f/255,225.f/255,225.f/255,102.f/255});
    }
    bool LoadRepeatedFlight(){
        const std::string stem="effects/repeated-flight/";
        std::vector<std::uint8_t> bytes;
        std::vector<m2::assets::DecodedTexture> textures(7);
        for(unsigned i=0;i<textures.size();++i){
            if(!AssetBytes(stem+std::to_string(i)+".dds",bytes,ninjaBowError,4*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),textures[i],ninjaBowError))return false;
        }
        for(unsigned variant=0;variant<repeatedFlightTracks.size();++variant){
            for(unsigned channel=0;channel<2;++channel){
                auto& track=repeatedFlightTracks[variant][channel];
                const auto path=stem+std::to_string(variant)+"-"+std::to_string(channel)+".m2effect";
                if(!AssetBytes(path,bytes,ninjaBowError,2*1024*1024)||
                   !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,ninjaBowError))return false;
                if(track.textureCount!=textures.size()||track.framesPerSecond!=60||track.frames.empty()){
                    ninjaBowError="Invalid repeated shot track: "+path;
                    return false;
                }
            }
        }
        return repeatedFlightView.Load(textures,ninjaBowError);
    }
    void DrawRepeatedFlight(const BasicArrow& arrow,const m2::model::Matrix4& world,float baseX,float baseY){
        if(!repeatedFlightView.Ready()||arrow.emitterFrames.empty())return;
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const auto& tracks=repeatedFlightTracks[arrow.impactVariant];
        for(unsigned channel=0;channel<2;++channel){
            auto particles=m2::effects::SampleBakedEffect(tracks[channel],arrow.motion.Age());
            if(particles.empty())continue;
            // AttachEnable=0 retains the transform at emission, even when the target moves.
            if(!channel)PlaceFlightParticles(particles,arrow.emitterFrames,baseX,baseY);
            repeatedFlightView.Draw(particles,terrainView.WorldToClip(),{},0,channel?world:identity,width,height);
        }
    }
    bool LoadArrowImpact(){
        std::vector<m2::assets::DecodedTexture> textures;std::vector<std::uint8_t> bytes;
        const auto stem=std::string("effects/arrow-impact/");
        for(unsigned i=0;i<4;++i){
            m2::assets::DecodedTexture texture;
            if(!AssetBytes(stem+"texture"+std::to_string(i)+".dds",bytes,ninjaBowError,4*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),texture,ninjaBowError))return false;
            textures.push_back(std::move(texture));
        }
        arrowImpactDuration={};
        for(unsigned variant=0;variant<arrowImpactLayers.size();++variant){
            auto& layers=arrowImpactLayers[variant];
            layers.resize(variant<2?4:5);
            const auto name=variant?"yeonsa-"+std::to_string(variant+1)+"-":std::string("layer");
            for(unsigned i=0;i<layers.size();++i){
                auto& track=layers[i];
                if(!AssetBytes(stem+name+std::to_string(i)+".m2effect",bytes,ninjaBowError,2*1024*1024)||
                   !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,ninjaBowError)||
                   track.textureCount!=4||track.framesPerSecond!=60||track.frames.empty())return false;
                arrowImpactDuration[variant]=std::max(arrowImpactDuration[variant],double(track.frames.size())/track.framesPerSecond);
            }
        }
        return arrowImpactView.Load(textures,ninjaBowError);
    }
    void DrawArrowImpacts(std::uint32_t now){
        if(!arrowImpactView.Ready())return;
        // PC __Bomb uses the projectile position and an identity rotation, without target attachment.
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const auto& map=terrainScene.Center();
        for(auto it=arrowImpacts.begin();it!=arrowImpacts.end();){
            const auto elapsed=std::uint32_t(now-it->started)/1000.;
            if(elapsed>=arrowImpactDuration[it->variant]){it=arrowImpacts.erase(it);continue;}
            const std::array<float,3> origin{it->position[0]-map.baseX,it->position[1]+map.baseY,it->position[2]};
            for(const auto& layer:arrowImpactLayers[it->variant]){
                const auto particles=m2::effects::SampleBakedEffect(layer,elapsed);
                arrowImpactView.Draw(particles,terrainView.WorldToClip(),origin,0.f,identity,width,height);
            }
            ++it;
        }
    }
    void DrawProjectileTail(const m2::effects::SwordShotFlight& motion,const m2::world::CollisionVec& eye,
                            double length,float size,const std::array<float,4>& color){
        using V=std::array<float,3>;
        const auto cross=[](V a,V b)->V{return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};};
        const auto unit=[](V a)->V{const auto length=std::hypot(a[0],a[1],a[2]);if(length>1e-6f)for(auto& v:a)v/=length;return a;};
        const auto& matrix=terrainView.WorldToClip();const auto forward=unit(V{matrix[3],matrix[7],matrix[11]});
        const auto& points=motion.Trail();const auto& map=terrainScene.Center();
        std::vector<EffectOverlayVertex> triangles;
        constexpr std::array<unsigned,12> order{{0,1,2,2,1,3,2,3,4,4,3,5}};
        for(std::size_t i=points.size();i>1;--i){
            const auto& a=points[i-1];const auto& b=points[i-2];
            const V delta{b[0]-a[0],b[1]-a[1],b[2]-a[2]};
            const V toEye{eye[0]+map.baseX-a[0],eye[1]-map.baseY-a[1],eye[2]-a[2]};
            const auto up=unit(cross(forward,cross(delta,toEye)));const auto right=cross(forward,up);
            const float s1=size*std::max(0.f,1.f-float((points.size()-i)*m2::effects::SwordShotFlight::Step/length));
            const float s2=size*std::max(0.f,1.f-float((points.size()-i+1)*m2::effects::SwordShotFlight::Step/length));
            std::array<V,6> corners{};
            for(unsigned k=0;k<3;++k){
                corners[0][k]=a[k]+up[k]*s1;corners[1][k]=a[k]-right[k]*s1;corners[2][k]=a[k]+right[k]*s1;
                corners[3][k]=b[k]-right[k]*s2;corners[4][k]=b[k]+right[k]*s2;corners[5][k]=b[k]-up[k]*s2;
            }
            for(auto vertex:order){auto p=corners[vertex];p[0]-=map.baseX;p[1]+=map.baseY;triangles.push_back({p,color});}
        }
        ninjaArrowView.DrawOverlay(triangles,1,terrainView.WorldToClip(),width,height,true,true);
    }
