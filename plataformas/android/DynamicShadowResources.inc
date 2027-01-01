    struct PreparedDynamicShadows {
        m2::world::DynamicShadowConfig config;
        std::string manifestSha;
    };
    static bool ReadDynamicShadows(AAssetManager* manager,PreparedDynamicShadows& prepared,
                                   std::string& failure,const std::atomic_bool* cancelled=nullptr){
        std::vector<std::uint8_t> bytes;
        if(!ReadAssetBytes(manager,"dynamic-shadows/manifest.json",bytes,failure,65536,cancelled))return false;
        rapidjson::Document catalog;
        catalog.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(catalog.HasParseError()||!catalog.IsObject()||!catalog.HasMember("format")||!catalog["format"].IsString()||
           std::string(catalog["format"].GetString())!="m2dynamic-shadow-v1"){
            failure="Catálogo de sombra dinámica incompatible";
            return false;
        }
        prepared.manifestSha=Hash(bytes.data(),bytes.size());
        return ReadAssetBytes(manager,"dynamic-shadows/original.m2shadow",bytes,failure,56,cancelled)&&
            m2::world::DecodeDynamicShadow(bytes.data(),bytes.size(),prepared.config,failure);
    }
    bool InstallDynamicShadows(PreparedDynamicShadows&& prepared){
        if(!dynamicShadow.Load(prepared.config,terrainError))return false;
        dynamicShadowSha=std::move(prepared.manifestSha);
        return true;
    }
    ActorFrameMotion SampleUnblendedActorFrame(const m2::net::GameActor& actor,const m2::net::GameActorPose& pose,const ActorVisual& visual){
        const auto interruptBow=[&](ActorFrameMotion frame){remoteBowLocomotion.erase(actor.vid);return frame;};
        if((m2::input::IsSuraSwordRace(actor.race)||RemoteNinjaMelee(actor)||RemoteNinjaBow(actor))&&!pose.moving){
            if(const auto swing=ActiveRemoteBasicSwing(actor,frameActorTime)){
                const auto clip=RemoteNinjaBow(actor)?std::string("attack_bow"):
                    AttackClip(RemoteNinjaDaggers(actor)?m2::input::SwordStyle::DualHand:m2::input::SwordStyle::OneHand,swing->step-1);
                if(visual.view->HasAnimation(visual.key,clip))
                    return interruptBow({clip,swing->elapsed,false,false,actor.basicSwing.heading});
            }
        }
        if(const auto cast=ActiveRemoteWarriorCast(actor,frameActorTime);
           cast&&visual.view->HasAnimation(visual.key,cast->rule->clip))
            return interruptBow({cast->rule->clip,cast->elapsed,false});
        if(const auto* buff=ActiveRemoteBuff(actor,frameActorTime);
           buff&&buff->clip&&!pose.moving&&visual.view->HasAnimation(visual.key,buff->clip))
            return interruptBow({buff->clip,std::uint32_t(frameActorTime-actor.buffCast.startedMs)/1000.,false,true});
        if(const auto cast=m2::model::SampleRemoteClassSkill(actor,pose,frameActorTime)){
            if(const auto* name=OriginalClassSkillMotion(cast->skill)){
                const auto& catalog=RemoteSkills(actor.race);
                const auto clip=catalog.find(name);
                if(clip!=catalog.end()&&cast->seconds<clip->second.bones.duration&&visual.view->HasAnimation(visual.key,name))
                    return interruptBow({name,cast->seconds,false,false,cast->heading});
            }
        }
        const auto motion=m2::model::SampleActorMotion(actor,pose,frameActorTime,visual.asset->durations);std::string clip=m2::model::ActorMotionName(motion.motion);if(!visual.view->HasAnimation(visual.key,clip))clip="idle";
        if(RemoteNinjaBow(actor)&&!actor.mountVnum&&!actor.dead&&!actor.stunned&&motion.loop&&
           (clip=="idle"||clip=="walk"||clip=="run")){
            const auto& tracks=RemoteSkills(actor.race);
            bool ready=true;
            for(auto name:m2::model::BowLocomotionClips)ready=ready&&tracks.count(name)&&visual.view->HasAnimation(visual.key,name);
            if(ready){
                const auto gait=clip=="idle"?m2::model::BowGait::Idle:clip=="walk"?m2::model::BowGait::Walk:m2::model::BowGait::Run;
                const auto frame=remoteBowLocomotion[actor.vid].Sample(gait,frameActorSeconds,
                    {tracks.at("idle_bow").bones.duration,tracks.at("idle_bow_alt").bones.duration},actor.generation,[]{return std::rand()%100;});
                const double speed=gait==m2::model::BowGait::Idle?1.:std::clamp(actor.movingSpeed/100.,.1,3.);
                return {frame.clip,frame.seconds*speed,true,false,{},frame.blend};
            }
        }
        remoteBowLocomotion.erase(actor.vid);
        auto& clock=actorClocks[actor.vid];if(clock.clip!=clip||clock.generation!=actor.generation){clock.clip=clip;clock.started=frameActorSeconds;clock.generation=actor.generation;}const double speed=clip=="idle"?1.:std::clamp(actor.movingSpeed/100.,.1,3.);
        return {clip,motion.loop?(frameActorSeconds-clock.started)*speed:motion.seconds,motion.loop};
    }
    ActorFrameMotion SampleActorFrame(const m2::net::GameActor& actor,const m2::net::GameActorPose& pose,const ActorVisual& visual){
        auto frame=SampleUnblendedActorFrame(actor,pose,visual);
        if(RemoteNinjaBow(actor)&&!actor.mountVnum&&!actor.dead&&!actor.stunned){
            frame.previous=remoteBowPoseTransitions[actor.vid].Sample(frame.clip,frame.elapsed,frame.loop,frameActorSeconds,
                actor.generation,visual.key,frame.blendSeconds);
            if(!frame.previous.clip.empty()&&!visual.view->HasAnimation(visual.key,frame.previous.clip))frame.previous={};
            UpdateRemoteBowSteps(actor,pose,frame);
        }else{remoteBowPoseTransitions.erase(actor.vid);remoteBowSteps.erase(actor.vid);}
        return frame;
    }
    const FrameActorRender& ResolveActorFrame(FrameActor& item,const ActorVisual& visual){
        if(!item.renderIndex){
            const auto& actor=*item.actor;
            const auto& placement=*item.placement;
            auto motion=SampleActorFrame(actor,placement.pose,visual);
            auto body=ScaleSummonActor(actor,RemoteSkillRenderPose(actor,placement.pose,
                {{placement.x,-placement.y,*item.ground},placement.pose.rotation},motion));
            std::string mountKey;
            std::optional<CharacterView::PreparedPose> mountPose;
            if(const auto horse=m2::net::VisibleHorse(actor)){
                const auto key=actorRaces.find(horse);
                const std::string gait=placement.pose.moving?(placement.pose.walking?"walk":"run"):"idle";
                const auto ride="ride_"+gait;
                if(key!=actorRaces.end()&&actorView.HasModel(key->second)&&visual.view->HasAnimation(visual.key,ride)){
                    const auto& tracks=actorAssets.at(key->second).saddles;
                    const auto track=tracks.find(gait);
                    const double seconds=motion.clip==gait?motion.elapsed:frameActorSeconds;
                    m2::model::FrameSample sample;
                    m2::model::Matrix4 seat;
                    if(track!=tracks.end()&&SampleRemoteHandFrame(track->second,seconds,true,sample)&&
                       m2::model::SampleAttachment(track->second,sample,0,seat)){
                        mountPose=actorView.PrepareAnimation(key->second,gait,seconds,true,nullptr);
                        if(mountPose){
                            mountKey=key->second;
                            motion={ride,seconds,true};
                            if(!placement.pose.moving){
                                if(const auto swing=ActiveRemoteBasicSwing(actor,frameActorTime)){
                                    const auto style=*RemoteMountedStyle(actor);
                                    const auto attack=AttackClip(style,actor.basicSwing.step-1);
                                    if(visual.view->HasAnimation(visual.key,attack))motion={attack,swing->elapsed,false};
                                }
                            }
                            body={{placement.x,-placement.y,*item.ground},placement.pose.rotation,seat};
                        }
                    }
                }
            }
            auto weapon=SampleRemoteWeaponPose(actor,motion,body);
            // gungsin's MSA hides the actor and its equipment between these events.
            const bool hidden=motion.clip=="gungsin" && motion.elapsed>=.061538 && motion.elapsed<.457692;
            auto animation=hidden?std::nullopt:
                visual.view->PrepareAnimation(visual.key,motion.clip,motion.elapsed,motion.loop,&motion.previous);
            frameActorRenders.push_back({std::move(motion),std::move(body),std::move(weapon),std::move(animation),
                                         std::move(mountKey),std::move(mountPose)});
            item.renderIndex=frameActorRenders.size()-1;
        }
        return frameActorRenders[*item.renderIndex];
    }
    void DrawActorShadows(){
        const auto& c=dynamicShadow.Pass().config;
        const auto local=ActorPosition();
        struct Caster {FrameActor* item;float distance;ActorVisual visual;};
        std::vector<Caster> casters;
        for(auto& item:frameActors){
            const auto& actor=*item.actor;
            auto visual=FindActorVisual(actor);
            if(actor.dead||!visual.asset||!visual.view->HasModel(visual.key))continue;
            const auto& placement=ActorFramePlacement(item);
            if(!m2::world::DynamicShadowCaster(local,{placement.x,-placement.y,0},c.radius)||!ActorFrameGround(item))continue;
            casters.push_back({&item,placement.distance,std::move(visual)});
        }
        std::sort(casters.begin(),casters.end(),[](const auto& a,const auto& b){return a.distance==b.distance?a.item->actor->vid<b.item->actor->vid:a.distance<b.distance;});
        unsigned rendered=0;
        for(const auto& caster:casters){
            if(rendered>=96){dynamicShadow.BudgetCull();continue;}
            const auto& actor=*caster.item->actor;
            const auto& render=ResolveActorFrame(*caster.item,caster.visual);
            const auto& body=render.body;
            const auto& weapon=render.weapon;
            if(render.mountPose&&render.animation&&actorView.DrawShadow(render.mountKey,*render.mountPose,dynamicShadow.Pass(),
                                                                      body.position,body.heading,nullptr))
                dynamicShadow.Count(3);
            if(render.animation&&caster.visual.view->DrawShadow(caster.visual.key,*render.animation,dynamicShadow.Pass(),
                                                                 body.position,body.heading,body.tilt?&*body.tilt:nullptr)){
                dynamicShadow.Count(m2::net::IsCombatTargetType(actor.type)?2:3);++rendered;
                for(std::size_t hand=0;hand<weapon.count;++hand)
                    remoteGearView.DrawShadowAttached(weapon.key,dynamicShadow.Pass(),body.position,body.heading,weapon.hands[hand]);
            }
        }
    }
    void DrawDynamicShadows(const LocalRenderPose& pose,const std::optional<CharacterView::PreparedPose>& animation,
                            const LocalWeaponFrame& weapon,const m2fxgl::State* entry,const std::string& mountKey,
                            const std::optional<CharacterView::PreparedPose>& horse){
        const auto& pass=dynamicShadow.Pass();
        GLuint texture=0;
        if(dynamicShadow.Begin({localPosition.x,-localPosition.y,localHeight+80},entry)){
            if(horse&&actorView.DrawShadow(mountKey,*horse,pass,pose.position,pose.heading,nullptr))
                dynamicShadow.Count(2,actorView.ModelStats(mountKey)->shadowFrame);
            if(animation&&characterView.DrawShadow(pass,pose.position,pose.heading,*animation,pose.tilt?&*pose.tilt:nullptr))
                dynamicShadow.Count(0,characterView.Stats().shadowFrame);
            for(std::size_t i=0;i<weapon.count;++i){
                if(weaponView.DrawShadowAttached(weaponKey,pass,pose.position,pose.heading,weapon.attachments[i]))
                    dynamicShadow.Count(1,weapon.sampledFrame);
            }
            DrawActorShadows();
            if(dynamicShadow.End(qaTerrainControls&&!shadowCadence.limited))texture=dynamicShadow.Texture();
        }
        shadowReusable=texture!=0;
        terrainView.SetDynamicShadow(texture,pass.projection.texture);
        objectView.SetDynamicShadow(texture,pass.projection.texture);
    }
    std::string DynamicShadowReport()const {
        const auto& s=dynamicShadow.Stats();std::ostringstream out;
        out<<",\"dynamic_shadow_ready\":"<<(dynamicShadow.Ready()?"true":"false")<<",\"dynamic_shadow_manifest\":"<<Quote(dynamicShadowSha)<<",\"dynamic_shadow_size\":"<<(dynamicShadow.Ready()?dynamicShadow.Pass().config.size:0)
           <<",\"dynamic_shadow_frames\":"<<s.frames<<",\"dynamic_shadow_draws\":"<<s.draws<<",\"dynamic_shadow_casters\":"<<s.casters<<",\"dynamic_shadow_body\":"<<s.bodyCasters<<",\"dynamic_shadow_weapon\":"<<s.weaponCasters<<",\"dynamic_shadow_enemies\":"<<s.enemyCasters<<",\"dynamic_shadow_npcs\":"<<s.npcCasters<<",\"dynamic_shadow_budget_culls\":"<<s.budgetCulls
           <<",\"dynamic_shadow_body_frame\":"<<s.bodyFrame<<",\"dynamic_shadow_weapon_frame\":"<<s.weaponFrame<<",\"dynamic_shadow_gpu_bytes\":"<<s.gpuBytes<<",\"dynamic_shadow_errors\":"<<s.errors<<",\"dynamic_shadow_readbacks\":"<<s.readbacks<<",\"dynamic_shadow_mask_changes\":"<<s.maskChanges
           <<",\"dynamic_shadow_body_draws\":"<<s.bodyDraws<<",\"dynamic_shadow_weapon_draws\":"<<s.weaponDraws<<",\"dynamic_shadow_enemy_draws\":"<<s.enemyDraws<<",\"dynamic_shadow_npc_draws\":"<<s.npcDraws
           <<",\"dynamic_shadow_dark_pixels\":"<<s.pixels.dark<<",\"dynamic_shadow_mask_hash\":"<<s.pixels.hash<<",\"dynamic_shadow_sum_x\":"<<s.pixels.sumX<<",\"dynamic_shadow_sum_y\":"<<s.pixels.sumY<<",\"dynamic_shadow_white_border\":"<<(s.pixels.whiteBorder?"true":"false")
           <<",\"dynamic_shadow_terrain_draws\":"<<terrainView.Stats().dynamicShadowDraws<<",\"dynamic_shadow_object_draws\":"<<objectView.Stats().dynamicShadowDraws;return out.str();
    }
