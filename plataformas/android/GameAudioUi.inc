    std::map<std::string,SkillCues> animationSounds;
    struct RemoteBowSoundCursor {
        std::uint32_t generation=0,serial=0,started=0;
        std::size_t next=0;
    };
    std::map<std::uint32_t,RemoteBowSoundCursor> remoteBowSounds;
    std::array<unsigned,255> skillReleaseSounds{},skillArrivalSounds{};
    const SkillCues* playingAnimationSounds=nullptr;
    std::string soundAnimation,musicTrack;
    std::size_t nextAnimationSound=0;
    double soundAnimationStarted=0;
    unsigned soundRepeatCount=0,soundLoopPass=0;
    float musicLevel=-1;
    bool musicInWorld=false;
    struct LocalBuffSound {
        const SkillCues* cues=nullptr;
        std::uint32_t startedMs=0;
        std::size_t next=0;
    } localBuffSound;
    struct RemoteSkillSound {
        std::uint32_t generation=0,startedMs=0,serial=0;
        unsigned skill=0;
        std::size_t next=0;
        bool released=false,arrived=false;
        unsigned loopPass=0;
    };
    std::map<std::uint32_t,RemoteSkillSound> remoteSkillSounds;
    unsigned remoteWarriorSoundRequests=0,remoteClassSoundRequests=0;

    bool LoadAnimationSounds(){
        remoteSkillSounds.clear();localBuffSound={};
        playingAnimationSounds=nullptr;animationSounds.clear();skillReleaseSounds={};skillArrivalSounds={};
        std::vector<std::uint8_t> bytes;
        std::string error;
        if(!AssetBytes("audio/manifest.json",bytes,error,64*1024))return false;
        rapidjson::Document doc;
        doc.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(doc.HasParseError()||!doc.IsObject()||!doc.HasMember("animations")||!doc["animations"].IsObject())return false;
        std::map<std::string,SkillCues> sounds;
        for(const auto& entry:doc["animations"].GetObject()){
            SkillCues cues;
            if(!ReadSkillCues(entry.value,10.,cues,1000))return false;
            sounds.emplace(entry.name.GetString(),std::move(cues));
        }
        const auto readBank=[&](const char* name,auto& bank,bool projectileOnly){
            const auto found=doc.FindMember(name);
            if(found==doc.MemberEnd()||!found->value.IsArray())return;
            for(const auto& row:found->value.GetArray()){
                if(!row.IsArray()||row.Size()!=2||!row[0].IsUint()||!row[1].IsUint())continue;
                const auto id=row[0].GetUint(),sample=row[1].GetUint();
                const auto* rule=m2::net::OffensiveSkillRule(id);
                if(id<bank.size()&&rule&&rule->job&&sample>=200&&sample<1000&&
                   (!projectileOnly||rule->delivery==m2::net::OffensiveDelivery::Projectile))
                    bank[id]=sample;
            }
        };
        readBank("skill_releases",skillReleaseSounds,false);
        readBank("skill_arrivals",skillArrivalSounds,true);
        animationSounds=std::move(sounds);
        return true;
    }

    unsigned OffensiveReleaseClip(unsigned id)const{
        if(id<skillReleaseSounds.size()&&skillReleaseSounds[id])return skillReleaseSounds[id];
        const auto* rule=m2::net::OffensiveSkillRule(id);
        return rule&&rule->delivery==m2::net::OffensiveDelivery::SelectedHit?8u:0u;
    }

    void PlayOffensiveReleaseSound(unsigned id){
        if(const auto clip=OffensiveReleaseClip(id))PlayGameSound(clip);
    }

    const SkillCues* AnimationSoundCues(unsigned race,const std::string& clip)const{
        const auto found=animationSounds.find(std::to_string(race)+"/"+clip);
        return found==animationSounds.end()?nullptr:&found->second;
    }

    const SkillCues* BuffSoundCues(unsigned race,const m2::net::SelfSkillRule& rule)const{
        if(rule.id==m2::net::StealthSkillId)return nullptr;
        return AnimationSoundCues(race,rule.clip?std::string(rule.clip):std::to_string(rule.id));
    }

    const SkillCues* OffensivePrepCues(unsigned race,unsigned id,unsigned grade)const{
        // No mahwan.mss exists for the base male animation in the PC packs.
        if(id==m2::net::DarkOrbSkillId&&race==2&&grade==0)return nullptr;
        return AnimationSoundCues(race,"prep_"+std::to_string(id));
    }

    void StartLocalBuffSound(const m2::net::SelfSkillRule& rule){
        localBuffSound={BuffSoundCues(modelRace,rule),m2::net::GameClient::ActorTimeMs(),0};
    }

    static std::string GradedCueName(const std::string& clip,unsigned id,unsigned grade){
        if(id==m2::net::LightningClawSkillId)return grade?"pokroe_"+std::to_string(grade+1):"pokroe";
        if(id==m2::net::LightningCallSkillId)return grade?"byeorak_"+std::to_string(grade+1):"byeorak";
        if(id==m2::net::DragonRoarSkillId)return grade?"paeryong_"+std::to_string(grade+1):"paeryong";
        if(id==m2::net::DragonShotSkillId)return grade?"yongpa_"+std::to_string(grade+1):"yongpa";
        if(grade&&(id==m2::net::ThreeWayCut||id==m2::net::WarriorCharge||id==m2::net::QuickAttackSkillId||id==m2::net::RollingDaggerSkillId||id==m2::net::PoisonCloudSkillId||id==m2::net::ArrowShowerSkillId||id==m2::net::PoisonArrowSkillId))
            return clip+"_"+std::to_string(grade+1);
        return clip;
    }
    static void SeekLoopSound(const SkillCues& cues,const m2::net::RepeatedShotFrame& frame,unsigned& pass,std::size_t& next){
        if(pass==frame.pass)return;
        pass=frame.pass;
        next=std::lower_bound(cues.begin(),cues.end(),m2::net::RepeatedShotLoopStart,
            [](const auto& cue,double start){return cue.first<start;})-cues.begin();
    }
    void StartAnimationSound(const std::string& clip,unsigned id=0,unsigned grade=0){
        soundRepeatCount=id==m2::net::RepeatedShotSkillId?repeatedShotCount:0;
        soundLoopPass=0;
        const auto cueName=soundRepeatCount?std::string("yeonsa")+(grade?"_"+std::to_string(grade+1):""):GradedCueName(clip,id,grade);
        playingAnimationSounds=AnimationSoundCues(modelRace,cueName);
        soundAnimation=clip;nextAnimationSound=0;soundAnimationStarted=modelSeconds;
    }

    bool PlayNearbyGameSound(unsigned clip,m2audio::NearbyMix mix){
        if(!(mix.gain>0))return false;
        m2::android::JavaCall call(activity);
        if(!call.type)return false;
        const auto method=call.env->GetMethodID(call.type,"playNearbyGameSound","(IFF)V");
        if(method)call.env->CallVoidMethod(activity->clazz,method,static_cast<jint>(clip),static_cast<jfloat>(mix.gain),static_cast<jfloat>(mix.pan));
        return call.Result("playNearbyGameSound","M2Audio")&&method;
    }

    struct RemoteClassSoundEvent {
        unsigned skill;
        std::uint32_t startedMs;
        bool released;
        std::int32_t x,y;
    };
    static std::optional<RemoteClassSoundEvent> RemoteClassSound(const m2::net::GameActor& actor,std::uint32_t now){
        if(!m2::net::IsPlayerActor(actor)||actor.dead||actor.stunned)return std::nullopt;
        const auto& projectile=actor.classProjectile;
        if(projectile.skill){
            if(projectile.launched&&std::uint32_t(now-projectile.launchedMs)<=0x7fffffffu){
                if(std::uint32_t(now-projectile.launchedMs)>150)return std::nullopt;
                return RemoteClassSoundEvent{projectile.skill,projectile.startedMs,true,projectile.x,projectile.y};
            }
            const auto* rule=m2::net::OffensiveSkillRule(projectile.skill);
            if(!rule||std::uint32_t(now-projectile.startedMs)>=RemoteReleaseMs(*rule,projectile.grade))return std::nullopt;
            return RemoteClassSoundEvent{projectile.skill,projectile.startedMs,false,projectile.x,projectile.y};
        }
        const auto& melee=actor.meleeSkill;
        if(!melee.skill)return std::nullopt;
        const auto* rule=m2::net::OffensiveSkillRule(melee.skill);
        if(!rule||rule->delivery!=m2::net::OffensiveDelivery::SelectedHit)return std::nullopt;
        const auto impact=RemoteReleaseMs(*rule);
        const auto age=std::uint32_t(now-melee.startedMs);
        if(age>impact+150)return std::nullopt;
        return RemoteClassSoundEvent{rule->id,melee.startedMs,age>=impact,melee.x,melee.y};
    }

    RemoteSkillSound& RemoteSoundCursor(std::uint32_t vid,std::uint32_t generation,std::uint32_t startedMs,
                                        unsigned skill,std::uint32_t serial=0){
        auto& sound=remoteSkillSounds[vid];
        if(sound.generation!=generation||sound.startedMs!=startedMs||sound.serial!=serial||sound.skill!=skill)
            sound={generation,startedMs,serial,skill,0};
        return sound;
    }

    template<typename Play>
    void UpdateRemoteWarriorSound(std::uint32_t vid,const m2::net::GameActor& actor,const RemoteWarriorCast& cast,Play play){
        const auto& rule=*cast.rule;
        auto& sound=RemoteSoundCursor(vid,actor.generation,cast.startedMs,rule.id,cast.serial);
        const SkillCues* cues=nullptr;
        unsigned bank=0;
        if(rule.id==m2::net::SwordShotSkillId){
            const auto shot=swordShotAssets.find(actor.race);
            if(shot!=swordShotAssets.end())cues=&shot->second.cues;
            bank=4;
        }else if(rule.id==m2::net::StompSkillId){
            const auto stomp=stompPresentations.find(actor.race);
            if(stomp!=stompPresentations.end())cues=&stomp->second.cues;
        }else cues=AnimationSoundCues(actor.race,GradedCueName(rule.clip,rule.id,actor.meleeSkill.grade));
        if(cues)remoteWarriorSoundRequests+=ConsumeSoundCues(*cues,sound.next,cast.elapsed,[&](unsigned clip){
            return play(bank+clip,cast.x,cast.y);
        });
    }

    unsigned OffensiveArrivalClip(unsigned id,unsigned grade=0)const{
        if(id==m2::net::DispelSkillId){
            const auto* cues=grade==0?AnimationSoundCues(2,"pabeopsul_blow"):nullptr;
            return cues&&!cues->empty()?cues->front().second:0u;
        }
        // Only geomhwangyeok_blow.mse has an impact sound in the PC packs.
        if(id==m2::net::DarkOrbSkillId&&grade!=0)return 0;
        return id<skillArrivalSounds.size()?skillArrivalSounds[id]:0u;
    }

    void UpdateLocalClassArrivalSound(std::uint32_t now){
        for(auto& shot:localClassSkillFlights){
            if(!shot.motion.Impacted()||shot.arrivalSoundPlayed)continue;
            shot.arrivalSoundPlayed=true;
            if(const auto clip=OffensiveArrivalClip(shot.skill,shot.grade);clip&&!game.Combat().dead)PlayGameSound(clip);
        }
        if(HasOriginalClassFlight(offensiveEffect.id))return;
        const auto clip=OffensiveArrivalClip(offensiveEffect.id);
        if(!clip||!offensiveEffect.released||offensiveEffect.arrivalSoundPlayed||game.Combat().dead)return;
        const auto& flight=offensiveEffect.trail;
        if(!ClassFlightArriving(now-flight.started,flight.duration))return;
        offensiveEffect.arrivalSoundPlayed=true;
        PlayGameSound(clip);
    }

    template<typename Play>
    void UpdateRemoteClassArrivalSound(std::uint32_t vid,const m2::net::GameActor& actor,std::uint32_t now,Play play){
        const auto& cast=actor.classProjectile;
        if(!cast.launched||actor.dead||actor.stunned||!m2::net::IsPlayerActor(actor))return;
        const auto clip=OffensiveArrivalClip(cast.skill,cast.grade);
        if(!clip)return;
        const auto* original=RemoteOriginalClassFlight(vid,actor);
        if(HasOriginalClassFlight(cast.skill)){
            if(!original||!original->motion.Impacted())return;
        }else if(!ClassFlightArriving(now-cast.launchedMs,ClassFlightMs(cast)))return;
        auto& sound=RemoteSoundCursor(vid,actor.generation,cast.startedMs,cast.skill);
        if(sound.arrived)return;
        sound.arrived=true;
        const auto* tracked=RemoteClassFlight(vid,actor);
        const double x=original?original->motion.Location()[0]:tracked?tracked->target.position[0]:double(cast.targetX);
        const double y=original?-original->motion.Location()[1]:tracked?-tracked->target.position[1]:double(cast.targetY);
        if(play(clip,x,y))++remoteClassSoundRequests;
    }

    void UpdateRemoteSkillSounds(bool inWorld){
        if(!inWorld||!terrainScene.Ready()){
            remoteSkillSounds.clear();
            remoteBowSounds.clear();
            return;
        }
        const auto now=m2::net::GameClient::ActorTimeMs();
        for(auto it=remoteBowSounds.begin();it!=remoteBowSounds.end();){
            if(!game.Actors().count(it->first))it=remoteBowSounds.erase(it);else ++it;
        }
        for(auto it=remoteSkillSounds.begin();it!=remoteSkillSounds.end();){
            const auto actor=game.Actors().find(it->first);
            const auto* buff=m2::net::SelfSkill(it->second.skill);
            const unsigned duration=buff?buff->castMs:2000u;
            if(actor==game.Actors().end()||actor->second.generation!=it->second.generation||
               std::uint32_t(now-it->second.startedMs)>duration)
                it=remoteSkillSounds.erase(it);
            else ++it;
        }
        const double playerX=GlobalX(),playerY=GlobalY();
        unsigned remaining=4;
        const auto play=[&](unsigned clip,double x,double y){
            if(!remaining)return false;
            const auto mix=m2audio::Nearby(x-playerX,y-playerY,terrainView.WorldToClip());
            if(!mix.gain)return false;
            --remaining;
            return PlayNearbyGameSound(clip,mix);
        };
        for(const auto& [vid,actor]:game.Actors()){
            const auto& swing=actor.basicSwing;
            if(RemoteNinjaBow(actor)&&!actor.mountVnum&&swing.weapon==actor.parts[1]){
                if(const auto frame=ActiveRemoteBasicSwing(actor,now)){
                    auto& cursor=remoteBowSounds[vid];
                    if(cursor.generation!=actor.generation||cursor.serial!=swing.serial||cursor.started!=swing.startedMs)
                        cursor={actor.generation,swing.serial,swing.startedMs,0};
                    if(const auto* cues=AnimationSoundCues(actor.race,"attack_bow")){
                        const auto pose=game.SampleActor(actor);
                        remoteClassSoundRequests+=ConsumeSoundCues(*cues,cursor.next,frame->elapsed,[&](unsigned clip){
                            return play(clip,pose.x,pose.y);
                        });
                    }
                }
            }
            UpdateRemoteClassArrivalSound(vid,actor,now,play);
            if(const auto cast=ActiveRemoteWarriorCast(actor,now)){
                UpdateRemoteWarriorSound(vid,actor,*cast,play);
            }else if(const auto* buff=ActiveRemoteBuff(actor,now)){
                const auto& cast=actor.buffCast;
                if(const auto* cues=BuffSoundCues(actor.race,*buff)){
                    auto& sound=RemoteSoundCursor(vid,actor.generation,cast.startedMs,buff->id);
                    const double elapsed=std::uint32_t(now-cast.startedMs)/1000.;
                    const auto requests=ConsumeSoundCues(*cues,sound.next,elapsed,[&](unsigned clip){
                        return play(clip,cast.x,cast.y);
                    });
                    if(buff->job)remoteClassSoundRequests+=requests;
                    else remoteWarriorSoundRequests+=requests;
                }
            }else if(const auto& cast=actor.meleeSkill;
                     cast.skill==m2::net::FlameStrikeSkillId||cast.skill==m2::net::DragonSwirlSkillId||cast.skill==m2::net::DragonShotSkillId||cast.skill==m2::net::DragonRoarSkillId||cast.skill==m2::net::LightningCallSkillId){
                const auto age=std::uint32_t(now-cast.startedMs);
                if(age>=m2::net::OffensiveSkillRule(cast.skill)->recoveryMs||actor.dead||actor.stunned)continue;
                if(const auto* cues=AnimationSoundCues(actor.race,GradedCueName(OriginalClassSkillMotion(cast.skill),cast.skill,cast.grade))){
                    auto& sound=RemoteSoundCursor(vid,actor.generation,cast.startedMs,cast.skill);
                    remoteClassSoundRequests+=ConsumeSoundCues(*cues,sound.next,age/1000.,[&](unsigned clip){
                        return play(clip,cast.x,cast.y);
                    });
                }
            }else if(const auto* ninja=m2::net::NinjaCastForSkill(actor.classProjectile.skill?actor.classProjectile.skill:actor.meleeSkill.skill)){
                auto cast=actor.meleeSkill;
                if(actor.classProjectile.skill){
                    const auto& shot=actor.classProjectile;
                    if(shot.poseInterrupted)continue;
                    cast={shot.skill,shot.startedMs,shot.x,shot.y,shot.heading,shot.grade};
                }
                const double elapsed=std::uint32_t(now-cast.startedMs)/1000.;
                const auto frame=cast.skill==m2::net::RepeatedShotSkillId?
                    m2::net::SampleRepeatedShot(elapsed,cast.motionCount):m2::net::RepeatedShotFrame{elapsed,0};
                if(actor.dead||actor.stunned||frame.clipTime>=ninja->duration)continue;
                std::string name=ninja->sound;
                if(cast.grade)name+="_"+std::to_string(cast.grade+1);
                if(const auto* cues=AnimationSoundCues(actor.race,name)){
                    auto& cursor=RemoteSoundCursor(vid,actor.generation,cast.startedMs,cast.skill);
                    SeekLoopSound(*cues,frame,cursor.loopPass,cursor.next);
                    remoteClassSoundRequests+=ConsumeSoundCues(*cues,cursor.next,frame.clipTime,[&](unsigned clip){
                        return play(clip,cast.x,cast.y);
                    });
                }
            }else if(const auto& claw=actor.classProjectile;claw.skill==m2::net::LightningClawSkillId){
                const auto age=std::uint32_t(now-claw.startedMs);
                if(age>=1500||actor.dead||actor.stunned||claw.poseInterrupted)continue;
                if(const auto* cues=AnimationSoundCues(actor.race,GradedCueName("shoot",claw.skill,claw.grade))){
                    auto& cursor=RemoteSoundCursor(vid,actor.generation,claw.startedMs,claw.skill);
                    remoteClassSoundRequests+=ConsumeSoundCues(*cues,cursor.next,age/1000.,[&](unsigned clip){
                        return play(clip,claw.x,claw.y);
                    });
                }
            }else if(const auto event=RemoteClassSound(actor,now)){
                auto& sound=RemoteSoundCursor(vid,actor.generation,event->startedMs,event->skill);
                if(event->released){
                    if(sound.released)continue;
                    sound.released=true;
                    if(const auto clip=OffensiveReleaseClip(event->skill);clip&&play(clip,event->x,event->y))
                        ++remoteClassSoundRequests;
                }else if(const auto* cues=OffensivePrepCues(actor.race,event->skill,actor.classProjectile.grade)){
                    const auto age=std::uint32_t(now-event->startedMs);
                    remoteClassSoundRequests+=ConsumeSoundCues(*cues,sound.next,age/1000.,[&](unsigned clip){
                        return play(clip,event->x,event->y);
                    });
                }
            }
        }
    }

    void UpdateRemoteBowSteps(const m2::net::GameActor& actor,const m2::net::GameActorPose& pose,const ActorFrameMotion& frame){
        if(game.GetState()!=m2::net::GameState::World||frame.clip!="run_bow"){remoteBowSteps.erase(actor.vid);return;}
        const auto* cues=AnimationSoundCues(actor.race,"run_bow");
        const auto& skills=RemoteSkills(actor.race);
        const auto track=skills.find("run_bow");
        if(!cues||track==skills.end())return;
        auto& cursor=remoteBowSteps[actor.vid];
        if(cursor.generation!=actor.generation){cursor.generation=actor.generation;cursor.sound.Reset();}
        cursor.sound.Consume(*cues,frame.elapsed,track->second.bones.duration,[&](unsigned sample){
            if(!remoteBowStepBudget)return false;
            const auto mix=m2audio::Nearby(double(pose.x)-GlobalX(),double(pose.y)-GlobalY(),terrainView.WorldToClip());
            if(!PlayNearbyGameSound(sample,mix))return false;
            --remoteBowStepBudget;return true;
        });
    }
    void UpdateGameAudio(){
        using m2::net::GameState;
        const bool inWorld=page==4&&game.GetState()==GameState::World;
        if(playingAnimationSounds){
            if(!inWorld||characterView.CurrentAnimation()!=soundAnimation)playingAnimationSounds=nullptr;
            else{
                const double elapsed=modelSeconds-soundAnimationStarted;
                const auto frame=soundRepeatCount?m2::net::SampleRepeatedShot(elapsed,soundRepeatCount):m2::net::RepeatedShotFrame{elapsed,0};
                SeekLoopSound(*playingAnimationSounds,frame,soundLoopPass,nextAnimationSound);
                PlaySoundCues(*playingAnimationSounds,nextAnimationSound,frame.clipTime);
            }
        }
        if(localBuffSound.cues){
            if(!inWorld||game.Combat().dead||game.Combat().stunned||!game.SkillCastMs()){
                localBuffSound={};
            }else{
                const auto age=std::uint32_t(m2::net::GameClient::ActorTimeMs()-localBuffSound.startedMs);
                PlaySoundCues(*localBuffSound.cues,localBuffSound.next,age/1000.);
                if(localBuffSound.next==localBuffSound.cues->size())localBuffSound={};
            }
        }
        if(inWorld&&terrainScene.Ready())UpdateLocalClassArrivalSound(m2::net::GameClient::ActorTimeMs());
        UpdateRemoteSkillSounds(inWorld);
        if(page==4&&!inWorld&&musicInWorld&&game.WorldTransfer().pending)return;
        const std::string track=inWorld?game.World().music:page==2?"login_window.mp3":(page==3||page==4)?"characterselect.mp3":"";
        const float level=inWorld?game.World().musicVolume:.5f;
        if(track==musicTrack&&level==musicLevel&&inWorld==musicInWorld)return;
        m2::android::JavaCall call(activity);
        if(!call.type)return;
        const auto method=call.env->GetMethodID(call.type,"setGameMusic","(Ljava/lang/String;FZ)V");
        if(method){
            jstring name=call.env->NewStringUTF(track.c_str());
            if(name){
                call.env->CallVoidMethod(activity->clazz,method,name,static_cast<jfloat>(level),static_cast<jboolean>(inWorld));
                call.env->DeleteLocalRef(name);
            }
        }
        if(call.Result("setGameMusic","M2Audio")&&method){musicTrack=track;musicLevel=level;musicInWorld=inWorld;}
    }
