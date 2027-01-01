    GameOffensiveSkill offensive;
    Clock::time_point offensiveStarted{},offensiveRecovery{};
    std::array<Clock::time_point,OffensiveRules.size()> offensiveCooldowns{};
    unsigned offensiveGrade=0,nextRepeatedShot=0;
    bool dragonShotReleased=false;
    int offensiveMana=0;unsigned offensiveWeapon=0,offensiveAreaCooldown=0;
    bool offensiveAreaReleased=false,offensivePlayerTarget=false;
    std::uint32_t offensiveTarget=0,offensiveTargetGeneration=0;
    double offensiveHeading=0;
    std::set<std::uint32_t> offensiveVictims;
    Clock::time_point chargeExpiry{};
    bool quickAttackWarped=false,rollingMovementOpen=false;
    unsigned lastContactEvent=0,rollingHits=0;
    std::set<std::uint32_t> eventVictims;
    struct OffensiveFrame {std::size_t end;unsigned kind;};std::vector<OffensiveFrame> offensiveFrames;
    void ResetOffensive(){rollingMovementOpen=false;chargeExpiry={};offensive={};offensiveStarted=offensiveRecovery={};offensiveCooldowns={};offensiveGrade=0;offensiveMana=0;offensiveWeapon=offensiveAreaCooldown=0;offensiveAreaReleased=offensivePlayerTarget=false;offensiveTarget=offensiveTargetGeneration=0;offensiveHeading=0;offensiveVictims.clear();offensiveFrames.clear();}
    void CancelOffensive(){rollingMovementOpen=false;if(offensive.active){offensive.active=false;offensive.windowClosed=true;++offensive.cancellations;++offensive.revision;}}
    Clock::time_point& OffensiveCooldown(const OffensiveRule& rule){return offensiveCooldowns[&rule-OffensiveRules.data()];}
    const Clock::time_point& OffensiveCooldown(const OffensiveRule& rule)const{return offensiveCooldowns[&rule-OffensiveRules.data()];}
    bool OffensiveArrowsReady(const OffensiveRule& rule)const{
        if(!rule.arrows)return true;
        const auto* arrows=FindInventoryItem(inventory,{1,EquippedArrowCell});
        return arrows&&arrows->count;
    }
    bool OffensiveValid(const OffensiveRule& rule)const{
        const auto* weapon=FindInventoryItem(inventory,{1,274});
        return state==GameState::World&&cipher.active&&world.mainCharacterReady&&world.pointsReady&&world.race<8&&world.race%4==rule.job&&
            world.appearanceRace==world.race&&!world.mountVnum&&world.skillGroup==rule.group&&skills.levels[rule.id].level&&world.points[5]>0&&!combat.dead&&!combat.stunned&&!movement.moving&&
            !skills.pending&&!inventory.action.pending&&!ground.pending&&!revival.pending&&!npc.awaitingReply&&!npc.answerPending&&!npc.shop.open&&!npc.shopClosing&&!npc.dialogue.visible&&
            (!OffensiveRequiresWeapon(rule)||(weapon&&weapon->vnum==offensiveWeapon))&&
            (offensive.windowClosed||(rule.id==RepeatedShotSkillId&&offensive.latestVictims)||OffensiveArrowsReady(rule));
    }
    bool QueueOffensiveUse(const OffensiveRule& rule,std::uint32_t victim,unsigned cooldown){
        std::array<unsigned char,28> frames{};
        const unsigned aimBytes=AimsAtCast(rule.id)?16:0;
        if(aimBytes)WriteFlyTarget(frames.data(),actors.at(victim));
        auto* use=frames.data()+aimBytes;
        Write16(use,0x0402);Write16(use+2,12);
        Write32(use+4,rule.id);Write32(use+8,victim);
        if(!Queue(frames.data(),aimBytes+12))return false;
        offensiveFrames.push_back({output.size(),1});
        if(cooldown)OffensiveCooldown(rule)=Clock::now()+std::chrono::milliseconds(cooldown+250);
        ++offensive.castsQueued;
        return true;
    }
    const GameActor* OffensiveVictimInRange(const OffensiveRule& rule)const{
        const auto found=actors.find(offensiveTarget);
        if(found==actors.end()||found->second.generation!=offensiveTargetGeneration||
           !IsAttackableOffensiveTarget(rule.id,found->second,target))return nullptr;
        const auto* victim=&found->second;
        const auto pose=GameClient::SampleActorAt(*victim,MonotonicMs());
        const auto x=movement.hasRequestedPosition?movement.lastRequestedX:world.x;
        const auto y=movement.hasRequestedPosition?movement.lastRequestedY:world.y;
        return std::hypot(double(pose.x)-x,double(pose.y)-y)<OffensiveTargetRange(world,rule,victim->race)?victim:nullptr;
    }
    void SelectArrowShower(const OffensiveRule& rule,const std::vector<std::uint32_t>& visible,int x,int y){
        const auto now=MonotonicMs();
        const auto primary=GameClient::SampleActorAt(actors.at(offensiveTarget),now);
        std::vector<std::pair<double,std::uint32_t>> candidates;
        for(const auto vid:visible){
            const auto it=actors.find(vid);
            if(vid==world.vid||vid==offensiveTarget||it==actors.end()||!IsBasicAttackEnemy(it->second))continue;
            const auto pose=GameClient::SampleActorAt(it->second,now);
            const double dx=double(pose.x)-x,dy=double(pose.y)-y,distance=std::hypot(dx,dy);
            if(distance<SkillTargetRange(world,rule.castRange)&&
               InArrowShowerFan(double(primary.x)-x,double(primary.y)-y,dx,dy))
                candidates.emplace_back(distance,vid);
        }
        std::sort(candidates.begin(),candidates.end());
        const unsigned limit=ArrowShowerCount(skills.levels[rule.id].level);
        for(const auto& candidate:candidates){
            if(offensive.fan.size()+1>=limit)break;
            const auto& actor=actors.at(candidate.second);
            if(!offensive.fan.empty()&&offensive.fan.back().target==actor.vid)continue;
            offensive.fan.push_back({actor.vid,actor.generation,actor.x,actor.y,true});
        }
    }
    bool QueueArrowShower(const OffensiveRule& rule,const GameActor& main){
        // Send secondary aims together with SHOOT. The server retains them until that packet.
        std::array<unsigned char,16*ArrowShowerLimit+5> frames{};
        WriteFlyTarget(frames.data(),main);
        const auto x=movement.hasRequestedPosition?movement.lastRequestedX:world.x;
        const auto y=movement.hasRequestedPosition?movement.lastRequestedY:world.y;
        std::vector<RemoteFlyTarget> released;
        const auto now=MonotonicMs();
        for(const auto& aim:offensive.fan){
            const auto it=actors.find(aim.target);
            if(it==actors.end()||it->second.generation!=aim.targetGeneration||!IsBasicAttackEnemy(it->second))continue;
            const auto pose=GameClient::SampleActorAt(it->second,now);
            if(std::hypot(double(pose.x)-x,double(pose.y)-y)>=SkillTargetRange(world,rule.castRange))continue;
            released.push_back({aim.target,aim.targetGeneration,it->second.x,it->second.y,true});
        }
        const auto victims=released.size()+1;
        // Empty slots in the PC fan use coordinate-only targets, never additional damage.
        const auto total=ArrowShowerCount(skills.levels[rule.id].level);
        if(!total||victims>total)return false;
        auto seed=now;
        while(released.size()+1<total){
            seed=1664525u*seed+1013904223u;
            const double angle=offensiveHeading+(double(seed%20001)-10000.)*3.141592653589793/180000.;
            const auto coordinate=[](double v){return std::int32_t(std::clamp(v,0.,2147483647.));};
            released.push_back({0,0,coordinate(x+8000.*std::sin(angle)),coordinate(y+8000.*std::cos(angle)),true});
        }
        auto* out=frames.data()+16;
        for(const auto& aim:released){
            Write16(out,0x0405);Write16(out+2,16);Write32(out+4,aim.target);
            Write32(out+8,aim.x);Write32(out+12,aim.y);out+=16;
        }
        Write16(out,0x0403);Write16(out+2,5);out[4]=ArrowShowerSkillId;
        if(!Queue(frames.data(),total*16+5))return false;
        offensive.fan=std::move(released);
        for(const auto& aim:offensive.fan)if(aim.target)offensiveVictims.insert(aim.target);
        return true;
    }
    bool QueueOffensiveShot(const OffensiveRule& rule){
        const auto* victim=OffensiveVictimInRange(rule);
        if(!victim)return false;
        if(rule.id==ArrowShowerSkillId){
            if(!QueueArrowShower(rule,*victim))return false;
        }else if(AimsAtCast(rule.id)){
            std::array<unsigned char,5> shot{};
            Write16(shot.data(),0x0403);Write16(shot.data()+2,shot.size());shot[4]=static_cast<unsigned char>(rule.id);
            if(!Queue(shot.data(),shot.size()))return false;
        }else if(!QueueTargetedShot(*victim,static_cast<unsigned char>(rule.id)))return false;
        offensiveFrames.push_back({output.size(),3});
        offensiveVictims.insert(offensiveTarget);
        offensive.latestVictims=unsigned(offensiveVictims.size());
        offensive.shotAimX=victim->x;offensive.shotAimY=victim->y;
        offensive.shotTarget=victim->vid;offensive.shotTargetGeneration=victim->generation;
        ++offensive.shotsQueued;
        return true;
    }
    bool QueueOffensiveHit(std::uint32_t victim){
        std::array<unsigned char,11> hit{};
        Write16(hit.data(),0x0401);Write16(hit.data()+2,hit.size());
        hit[4]=static_cast<unsigned char>(offensive.id);Write32(hit.data()+5,victim);
        if(!Queue(hit.data(),hit.size()))return false;
        offensiveFrames.push_back({output.size(),2});offensiveVictims.insert(victim);
        ++offensive.hitsQueued;offensive.latestVictims=unsigned(offensiveVictims.size());++offensive.revision;
        return true;
    }
    bool PrepareWarriorCharge(std::uint32_t vid){
        const auto& rule=*OffensiveSkillRule(WarriorCharge);
        const auto actor=actors.find(vid);
        if(Remaining(chargeExpiry)||Remaining(OffensiveCooldown(rule))||actor==actors.end()||
           !SkillContextReady(rule.job,rule.group)||!IsAttackableOffensiveTarget(rule.id,actor->second,target)||
           !skills.levels[rule.id].level||world.points[7]<int(OffensiveMana(rule,skills.levels[rule.id].level)))return false;
        const auto cooldown=OffensiveCooldownDuration(world.points[21],rule.cooldownMs);
        return cooldown&&QueueOffensiveUse(rule,0,cooldown);
    }
    bool BeginOffensive(unsigned id,std::uint32_t victim,float heading,const std::vector<std::uint32_t>& visible){
        if(visible.size()>GameClient::MaxActors)return false;
        const auto* rule=OffensiveSkillRule(id);
        const bool charged=id==WarriorCharge&&Remaining(chargeExpiry);
        if(!rule||!SkillContextReady(rule->job,rule->group)||!std::isfinite(heading)||!skills.levels[id].level||
           skills.levels[id].level>=SkillPower.size()||(!charged&&Remaining(OffensiveCooldown(*rule))))return false;
        const bool selfArea=rule->delivery==OffensiveDelivery::SelfArea;
        const bool deferredArea=selfArea&&rule->id==StompSkillId;
        const auto found=actors.find(victim);
        const bool freeRoll=id==RollingDaggerSkillId;
        if(selfArea&&victim)return false;
        if(!selfArea&&!MeleeContextReady())return false;
        if(!selfArea&&(victim||!freeRoll)&&(found==actors.end()||
           !IsAttackableOffensiveTarget(id,found->second,target)))return false;
        const auto* weapon=FindInventoryItem(inventory,{1,274});
        const auto cost=OffensiveMana(*rule,skills.levels[id].level),cooldown=OffensiveCooldownDuration(world.points[21],rule->cooldownMs);
        const auto x=movement.hasRequestedPosition?movement.lastRequestedX:world.x,y=movement.hasRequestedPosition?movement.lastRequestedY:world.y;
        const unsigned castBytes=AimsAtCast(id)?47:31;
        if(!cooldown||(!charged&&world.points[7]<int(cost))||output.size()+castBytes>MaxBuffer)return false;
        if((OffensiveRequiresWeapon(*rule)&&(!weapon||!weapon->vnum))||!OffensiveArrowsReady(*rule))return false;
        if(!selfArea&&!freeRoll){
            const auto pose=GameClient::SampleActorAt(found->second,MonotonicMs());
            const auto distance=std::hypot(double(pose.x)-x,double(pose.y)-y);
            if(distance<rule->minimumRange||distance>=OffensiveTargetRange(world,*rule,found->second.race))return false;
        }
        std::array<unsigned char,19> motion{};Write16(motion.data(),0x0301);Write16(motion.data()+2,motion.size());
        const auto grade=skills.levels[id].master;
        motion[4]=static_cast<unsigned char>(0x80|OffensiveMotionIndex(*rule,grade));
        const unsigned count=id==RepeatedShotSkillId?2+6*SkillPower.at(skills.levels[id].level)/100:0;
        motion[5]=static_cast<unsigned char>(count);
        motion[6]=static_cast<unsigned char>(Rotation(heading)/5.f);
        Write32(motion.data()+7,unsigned(x));Write32(motion.data()+11,unsigned(y));Write32(motion.data()+15,ServerTimeMs());
        if(!Queue(motion.data(),motion.size()))return false;offensiveFrames.push_back({output.size(),0});
        if(!deferredArea&&!QueueOffensiveUse(*rule,victim,charged?0:cooldown))return false;
        if(charged)chargeExpiry={};
        CancelMeleeCombo();offensiveVictims.clear();eventVictims.clear();lastContactEvent=0;offensive.active=true;offensive.manaObserved=offensive.windowClosed=false;offensive.latestVictims=0;
        rollingHits=0;rollingMovementOpen=freeRoll;quickAttackWarped=false;
        offensiveStarted=Clock::now();offensiveRecovery=offensiveStarted+std::chrono::milliseconds(rule->recoveryMs+std::lround(1000.*RepeatedShotExtension(count)));
        offensive.motionCount=count;nextRepeatedShot=0;dragonShotReleased=false;
        offensive.id=id;offensiveGrade=grade;offensiveHeading=motion[6]*5.*3.141592653589793/180.;
        offensive.shotAimX=offensive.shotAimY=0;
        offensive.shotTarget=offensive.shotTargetGeneration=0;
        offensiveAreaReleased=(selfArea&&!deferredArea)||rule->delivery==OffensiveDelivery::TargetArea;offensiveAreaCooldown=deferredArea?cooldown:0;
        if(offensiveAreaReleased||rule->delivery==OffensiveDelivery::Charge)offensive.windowClosed=true;
        offensiveWeapon=weapon?weapon->vnum:0;offensiveTarget=victim;offensiveTargetGeneration=victim?actors.at(victim).generation:0;offensiveMana=world.points[7];
        offensive.fan.clear();
        if(id==ArrowShowerSkillId)SelectArrowShower(*rule,visible,x,y);
        offensivePlayerTarget=victim&&actors.at(victim).type==6;
        ++offensive.revision;return true;
    }
    void CheckOffensive(){
        if(!offensive.active)return;
        const auto* rule=OffensiveSkillRule(offensive.id);
        if(!rule||!OffensiveValid(*rule)){CancelOffensive();return;}
        const auto victim=actors.find(offensiveTarget);
        if(!offensive.windowClosed&&victim!=actors.end()&&
           victim->second.type==6&&!IsAttackableOffensiveTarget(rule->id,victim->second,target)){
            CancelOffensive();return;
        }
        if(!offensive.manaObserved&&(rule->delivery!=OffensiveDelivery::SelfArea||offensiveAreaReleased)&&world.points[7]<offensiveMana){offensive.manaObserved=true;++offensive.revision;}
        const double seconds=std::chrono::duration<double>(Clock::now()-offensiveStarted).count();
        if(rule->id==DragonShotSkillId&&!dragonShotReleased&&seconds>=DragonShotRelease){
            // YONGBI's SHOOT advances the cast. Damage is reported by the two MSA contacts.
            if(seconds>rule->areas[0].End()){CancelOffensive();return;}
            const auto* enemy=OffensiveVictimInRange(*rule);
            if(!enemy){CancelOffensive();return;}
            if(!offensive.manaObserved||!QueueTargetedShot(*enemy,DragonShotSkillId))return;
            offensiveFrames.push_back({output.size(),3});
            ++offensive.shotsQueued;
            ++offensive.revision;
            dragonShotReleased=true;
        }
        if(rule->id==RepeatedShotSkillId){
            if(!offensive.windowClosed&&seconds>=RepeatedShotRelease){
                const auto pass=unsigned((seconds-RepeatedShotRelease)/RepeatedShotSpan);
                if(pass>=offensive.motionCount)offensive.windowClosed=true;
                else if(pass>=nextRepeatedShot&&offensive.manaObserved&&QueueOffensiveShot(*rule)){
                    nextRepeatedShot=pass+1;
                    offensive.windowClosed=nextRepeatedShot==offensive.motionCount;
                    ++offensive.revision;
                }
            }
            if(seconds>=rule->duration+RepeatedShotExtension(offensive.motionCount)){offensive.active=false;++offensive.revision;}
            return;
        }
        const auto impact=OffensiveFirstImpact(*rule,offensiveGrade,world.race);
        const auto impactEnd=OffensiveLastImpactEnd(*rule,offensiveGrade,world.race);
        if(!offensive.windowClosed&&seconds>=impact&&seconds<=impactEnd){
            if(rule->delivery==OffensiveDelivery::SelfArea&&world.points[7]>=int(OffensiveMana(*rule,skills.levels[rule->id].level))&&
               QueueOffensiveUse(*rule,0,offensiveAreaCooldown)){
                offensiveMana=world.points[7];offensiveAreaReleased=true;offensive.windowClosed=true;++offensive.revision;
            }else if(rule->delivery==OffensiveDelivery::Projectile&&offensive.manaObserved&&QueueOffensiveShot(*rule)){
                offensive.windowClosed=true;++offensive.revision;
            }
        }
        if(seconds>impactEnd&&!offensive.windowClosed){offensive.windowClosed=true;++offensive.revision;}
        if(seconds>=rule->duration){offensive.active=false;++offensive.revision;}
    }
    bool SyncQuickAttackWarp(std::uint32_t vid,std::uint32_t generation,std::int32_t x,std::int32_t y,float heading){
        CheckOffensive();
        if(!offensive.active||offensive.id!=QuickAttackSkillId||quickAttackWarped||
           vid!=offensiveTarget||generation!=offensiveTargetGeneration)return false;
        const auto& rule=*OffensiveSkillRule(QuickAttackSkillId);
        const auto* victim=OffensiveVictimInRange(rule);
        if(!victim||!SendMovement(x,y,heading,true,true,OffensiveTargetRange(world,rule,victim->race)))return false;
        quickAttackWarped=true;
        return true;
    }
    bool PulseOffensive(const std::vector<std::uint32_t>& visibleEnemies,unsigned event=3){
        CheckOffensive();if(!offensive.active||offensive.windowClosed||!offensive.manaObserved||visibleEnemies.size()>GameClient::MaxActors)return false;
        const double seconds=std::chrono::duration<double>(Clock::now()-offensiveStarted).count();
        const auto* rule=OffensiveSkillRule(offensive.id);
        if(rule->id==RollingDaggerSkillId){
            if(event>=rule->areas.size()||!rule->areas[event].Active(seconds))return false;
            if(lastContactEvent!=event){lastContactEvent=event;eventVictims.clear();}
            bool queued=false;
            for(const auto vid:visibleEnemies){
                if(rollingHits>=rule->maxVictims)break;
                const auto found=actors.find(vid);
                if(found==actors.end()||vid==world.vid||!IsBasicAttackEnemy(found->second)||
                   eventVictims.count(vid)||(vid==offensiveTarget&&found->second.generation!=offensiveTargetGeneration))continue;
                if(!QueueOffensiveHit(vid))break;
                ++rollingHits;eventVictims.insert(vid);queued=true;
            }
            if(rollingHits==rule->maxVictims)offensive.windowClosed=true;
            return queued;
        }
        if(rule->id==DragonShotSkillId){
            if(!dragonShotReleased||event>=2||!rule->areas[event].Active(seconds))return false;
            if(lastContactEvent!=event){eventVictims.clear();lastContactEvent=event;}
            bool queued=false;
            for(auto vid:visibleEnemies){
                if(eventVictims.size()>=DragonShotAreaLimit||offensiveVictims.size()>=rule->maxVictims)break;
                const auto it=actors.find(vid);
                if(vid==world.vid||it==actors.end()||!IsBasicAttackEnemy(it->second)||offensiveVictims.count(vid)||
                   (vid==offensiveTarget&&it->second.generation!=offensiveTargetGeneration))continue;
                if(!QueueOffensiveHit(vid))break;
                eventVictims.insert(vid);
                queued=true;
            }
            return queued;
        }
        if(rule->id==FingerStrikeSkillId||rule->id==AmbushSkillId||rule->id==QuickAttackSkillId){
            if(rule->id==QuickAttackSkillId&&!quickAttackWarped)return false;
            if(seconds<OffensiveFirstImpact(*rule,offensiveGrade))return false;
            bool queued=false;
            for(const auto vid:visibleEnemies){
                if(offensiveVictims.size()>=rule->maxVictims)break;
                if(!vid||vid==world.vid||offensiveVictims.count(vid))continue;
                const auto found=actors.find(vid);
                if(found==actors.end()||!IsBasicAttackEnemy(found->second)||
                   (vid==offensiveTarget&&found->second.generation!=offensiveTargetGeneration))continue;
                // Original amseup AttackType=SNIPE restricts a player-targeted
                // cast to its captured fly target, including nearby monsters.
                if((rule->id==AmbushSkillId||rule->id==QuickAttackSkillId)&&offensivePlayerTarget&&vid!=offensiveTarget)continue;
                if(!QueueOffensiveHit(vid))break;
                queued=true;
            }
            if(offensiveVictims.size()==rule->maxVictims)offensive.windowClosed=true;
            return queued;
        }
        if(rule->delivery!=OffensiveDelivery::TypedHit||seconds<OffensiveFirstImpact(*rule,offensiveGrade)||seconds>rule->LastImpactEnd())return false;
        const auto x=movement.hasRequestedPosition?movement.lastRequestedX:world.x;
        const auto y=movement.hasRequestedPosition?movement.lastRequestedY:world.y;
        const double headingX=std::sin(offensiveHeading),headingY=std::cos(offensiveHeading);
        // Project each original area onto the ground for the network actor positions.
        struct ActiveArea {double x,y,radiusSquared;};
        std::array<ActiveArea,OffensiveRule{}.areas.size()> activeAreas{};
        std::size_t activeCount=0;
        const bool repeatedContact=rule->id==ThreeWayCut;
        for(std::size_t i=0;i<rule->areas.size();++i){
            auto area=rule->areas[i];
            if(repeatedContact&&i==0)area.impact=OffensiveFirstImpact(*rule,offensiveGrade);
            if(repeatedContact&&area.Active(seconds)&&lastContactEvent!=i){
                eventVictims.clear();
                lastContactEvent=unsigned(i);
            }
            if(area.Active(seconds))
                activeAreas[activeCount++]={x+area.forward*headingX,y+area.forward*headingY,double(area.radius)*area.radius};
        }
        if(!activeCount)return false;
        const auto& hitTargets=repeatedContact?eventVictims:offensiveVictims;
        std::vector<std::pair<double,std::uint32_t>> candidates;
        const auto sampleTime=MonotonicMs();
        for(const auto vid:visibleEnemies){
            const auto it=actors.find(vid);
            if(vid==world.vid||it==actors.end()||!IsBasicAttackEnemy(it->second)||hitTargets.count(vid))continue;
            if(vid==offensiveTarget&&it->second.generation!=offensiveTargetGeneration)continue;
            const auto pose=GameClient::SampleActorAt(it->second,sampleTime);
            double nearest=std::numeric_limits<double>::infinity();
            for(std::size_t n=0;n<activeCount;++n){
                const auto& area=activeAreas[n];
                const double dx=pose.x-area.x,dy=pose.y-area.y;
                const double squared=dx*dx+dy*dy;
                if(squared<=area.radiusSquared)nearest=std::min(nearest,squared);
            }
            if(std::isfinite(nearest))candidates.emplace_back(nearest,vid);
        }
        std::sort(candidates.begin(),candidates.end());
        // The cast has a main target on the server. Include it before nearby
        // secondary targets can fill the hit limit.
        const auto primary=std::find_if(candidates.begin(),candidates.end(),[this](const auto& entry){
            return entry.second==offensiveTarget;
        });
        if(primary!=candidates.end())std::rotate(candidates.begin(),primary,primary+1);
        bool queued=false;
        for(const auto& entry:candidates){
            const auto vid=entry.second;
            if(hitTargets.size()>=rule->maxVictims)break;
            if(hitTargets.count(vid))continue;
            if(!QueueOffensiveHit(vid))return queued;
            if(repeatedContact)eventVictims.insert(vid);
            queued=true;}
        return queued;
    }
    void ObserveOffensiveDamage(std::uint32_t victim,unsigned flags,int amount){
        // GC_DAMAGE_INFO does not identify the attacker. Keep this as received
        // damage observed near the cast, never an acknowledgement of a request.
        // The server also sets DAMAGE_NORMAL for melee skill damage.
        const auto actor=actors.find(victim);
        const bool areaTarget=offensiveAreaReleased&&victim&&actor!=actors.end()&&
            IsAttackableMeleeTarget(actor->second,target);
        if(offensive.castsQueued&&Clock::now()-offensiveStarted<std::chrono::seconds(3)&&(areaTarget||offensiveVictims.count(victim))){
            offensive.lastDamageFlags=flags;++offensive.damageEvents;if(amount>0)++offensive.positiveDamageEvents;++offensive.revision;}
    }
