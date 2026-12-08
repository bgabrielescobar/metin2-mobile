    GameSkills skills;
    std::map<std::uint32_t,GameDarkAura> darkAuras;
    unsigned darkAuraAimRadius=300;
    struct GroundAim {std::int32_t x,y,flyY;};
    std::array<Clock::time_point,SelfSkillRules.size()> skillCooldown{},skillExpiry{};
    Clock::time_point skillStarted{},skillCast{},dispelExpires{};
    unsigned skillOldLevel=0;int skillOldMana=0;bool skillManaSeen=false;
    struct SkillFrame {std::size_t end;unsigned kind;};std::vector<SkillFrame> skillFrames;
    static std::size_t SkillIndex(unsigned id){for(std::size_t i=0;i<SelfSkillRules.size();++i)if(SelfSkillRules[i].id==id)return i;return SelfSkillRules.size();}
    static unsigned Remaining(Clock::time_point end){const auto now=Clock::now();return end>now?unsigned(std::chrono::duration_cast<std::chrono::milliseconds>(end-now).count()+1):0;}
    unsigned SkillCooldownMs(unsigned id)const{if(const auto* rule=OffensiveSkillRule(id))return Remaining(OffensiveCooldown(*rule));const auto i=SkillIndex(id);return i<skillCooldown.size()?Remaining(skillCooldown[i]):0;}
    unsigned SkillActiveMs(unsigned id)const{
        if(id==WarriorCharge)return Remaining(chargeExpiry);
        if(id==DispelSkillId)return Remaining(dispelExpires);
        const auto i=SkillIndex(id);return i<skillExpiry.size()?Remaining(skillExpiry[i]):0;
    }
    const GameSkillEffect* SkillEffect(unsigned id)const{
        const auto i=SkillIndex(id);
        return i<skills.effects.size()&&skills.effects[i].id?&skills.effects[i]:nullptr;
    }
    unsigned SkillCastMs()const{return std::max(Remaining(skillCast),Remaining(offensiveRecovery));}
    void ResetSkills(){ResetOffensive();skills={};skillCooldown={};skillExpiry={};skillStarted=skillCast=dispelExpires={};skillFrames.clear();skillOldLevel=0;skillOldMana=0;skillManaSeen=false;darkAuras.clear();darkAuraAimRadius=300;}
    bool SkillContextReady(unsigned job,unsigned group)const{
        return state==GameState::World&&cipher.active&&movement.clockReady&&world.mainCharacterReady&&world.pointsReady&&skills.ready&&
            world.race<8&&world.race%4==job&&world.appearanceRace==world.race&&!world.mountVnum&&world.skillGroup==group&&world.points[1]>=5&&world.points[5]>0&&
            !combat.dead&&!combat.stunned&&!movement.moving&&!skills.pending&&!SkillCastMs()&&Clock::now()>=comboRecovery&&
            !npc.awaitingReply&&!npc.answerPending&&!npc.shop.open&&!npc.shopClosing&&!npc.dialogue.visible&&
            !inventory.action.pending&&!ground.pending&&!revival.pending;
    }
    bool SkillReady(unsigned id)const{const auto* rule=SelfSkill(id);return rule&&SkillContextReady(rule->job,rule->group);}
    bool CanSupportTarget(unsigned id,std::uint32_t vid)const{
        const auto* rule=SelfSkill(id);
        if(!rule||!rule->allyRange||!vid||vid==world.vid||world.race>=8||
           world.race%4!=rule->job||world.skillGroup!=rule->group||target.requestedVid!=vid||target.vid!=vid)return false;
        const auto found=actors.find(vid);
        if(found==actors.end()||!IsSupportAlly(world,found->second))return false;
        const auto pose=GameClient::SampleActorAt(found->second,MonotonicMs());
        const auto x=movement.hasRequestedPosition?movement.lastRequestedX:world.x;
        const auto y=movement.hasRequestedPosition?movement.lastRequestedY:world.y;
        return std::hypot(double(pose.x)-x,double(pose.y)-y)<SkillTargetRange(world,rule->allyRange);
    }
    bool QueueSelfSkillUse(const SelfSkillRule& rule,bool deactivate,std::uint32_t allyVid=0){
        std::array<unsigned char,12> use{};
        Write16(use.data(),0x0402);Write16(use.data()+2,use.size());Write32(use.data()+4,rule.id);
        if(rule.explicitSelfTarget)Write32(use.data()+8,allyVid?allyVid:world.vid);
        if(!Queue(use.data(),use.size()))return false;
        RecordSkillUse(rule,deactivate,allyVid);
        return true;
    }
    void RecordSkillUse(const SelfSkillRule& rule,bool deactivate,std::uint32_t allyVid){
        skillFrames.push_back({output.size(),1});
        skills.pending=true;skills.training=false;skills.deactivating=deactivate;skills.requested=rule.id;
        skills.targetVid=allyVid?allyVid:world.vid;
        skills.targetGeneration=allyVid?actors.at(allyVid).generation:0;
        skillOldMana=world.points[7];skillManaSeen=deactivate;skillStarted=Clock::now();
        ++skills.usesQueued;++skills.revision;
    }
    bool UseSelfSkill(unsigned id,float heading,std::uint32_t allyVid,
                      std::optional<GroundAim> aim={}){
        const auto* rule=SelfSkill(id);
        if(!rule||!SkillContextReady(rule->job,rule->group)||!std::isfinite(heading)||!skills.levels[id].level)return false;
        if(bool(rule->aimRange)!=aim.has_value())return false;
        if(allyVid&&!CanSupportTarget(id,allyVid))return false;
        if(rule->toggle&&SkillEffect(id))return output.size()+12<=MaxBuffer&&QueueSelfSkillUse(*rule,true);
        const auto speed=world.points[21];
        if(SkillCooldownMs(id)||(!allyVid&&id!=FearSkillId&&SkillActiveMs(id))||speed<=0||speed>1000||
           world.points[7]<int(SkillMana(*rule,skills.levels[id].level)))return false;
        const auto cooldown=SkillCooldown(*rule,skills.levels[id].level,speed);
        // Aura needs a real equipped sword; unsupported polymorph/horse models
        // are rejected by the race guard. The server repeats every authority check.
        const auto* weapon=FindInventoryItem(inventory,{1,274});
        if(rule->weapon&&(!weapon||!weapon->vnum))return false;
        const auto x=movement.hasRequestedPosition?movement.lastRequestedX:world.x;
        const auto y=movement.hasRequestedPosition?movement.lastRequestedY:world.y;
        if(aim&&std::hypot(double(aim->x)-x,double(aim->y)-y)>rule->aimRange)return false;
        std::array<unsigned char,19> motion{};Write16(motion.data(),0x0301);Write16(motion.data()+2,motion.size());
        motion[4]=static_cast<unsigned char>(0x80|SelfSkillMotionIndex(*rule,skills.levels[id].master));
        motion[6]=static_cast<unsigned char>(Rotation(heading)/5.f);
        Write32(motion.data()+7,unsigned(x));Write32(motion.data()+11,unsigned(y));Write32(motion.data()+15,ServerTimeMs());
        if(aim){
            const auto command="/aim "+std::to_string(id)+" "+std::to_string(aim->x)+" "+std::to_string(aim->y);
            constexpr std::size_t flySize=16;
            const auto motionEnd=flySize+motion.size();
            if(output.size()+motionEnd+6+command.size()>MaxBuffer)return false;
            std::vector<unsigned char> frames(motionEnd+6+command.size(),0);
            Write16(frames.data(),0x0404);Write16(frames.data()+2,flySize);
            Write32(frames.data()+8,unsigned(aim->x));Write32(frames.data()+12,unsigned(aim->flyY));
            std::copy(motion.begin(),motion.end(),frames.begin()+flySize);
            auto* chat=frames.data()+motionEnd;
            Write16(chat,0x0601);Write16(chat+2,std::uint16_t(6+command.size()));
            std::memcpy(chat+5,command.data(),command.size());
            const auto start=output.size();
            if(!Queue(frames.data(),frames.size()))return false;
            skillFrames.push_back({start+motionEnd,0});
            RecordSkillUse(*rule,false,0);
        }else{
            if(output.size()+31>MaxBuffer||!Queue(motion.data(),motion.size()))return false;
            skillFrames.push_back({output.size(),0});
            if(!QueueSelfSkillUse(*rule,false,allyVid))return false;
        }
        CancelMeleeCombo();
        skillCast=skillStarted+std::chrono::milliseconds(rule->castMs);
        if(cooldown)skillCooldown[SkillIndex(id)]=skillStarted+std::chrono::milliseconds(cooldown+250);
        return true;
    }
    bool UpgradeSelfSkill(unsigned id){return SelfSkill(id)&&UpgradeSkill(id);}
    bool UpgradeSkill(unsigned id){
        const auto* rule=OffensiveSkillRule(id);
        const bool ready=rule?SkillContextReady(rule->job,rule->group):SkillReady(id);
        if(!ready||world.points[28]<=0||skills.levels[id].master||skills.levels[id].level>=20)return false;
        const auto text="/skillup "+std::to_string(id);std::vector<unsigned char> p(6+text.size(),0);
        Write16(p.data(),0x0601);Write16(p.data()+2,std::uint16_t(p.size()));std::memcpy(p.data()+5,text.data(),text.size());
        if(!Queue(p.data(),p.size()))return false;skillFrames.push_back({output.size(),2});
        skills.pending=skills.training=true;skills.deactivating=false;skills.requested=id;skillOldLevel=skills.levels[id].level;skillStarted=Clock::now();++skills.trainingQueued;++skills.revision;return true;
    }
    void ObserveSkillPoint(unsigned point,int previous,int current){
        if(point!=7||!skills.pending||skills.training||skills.deactivating||
           skills.usesSent!=skills.usesQueued||Clock::now()-skillStarted>std::chrono::seconds(5))return;
        const auto* rule=SelfSkill(skills.requested);
        if(!rule||(!rule->instant&&skills.targetVid==world.vid))return;
        const auto cost=SkillMana(*rule,skills.levels[rule->id].level);
        // Instant casts report the normal SP debit but create no active affect.
        if(cost&&std::int64_t(previous)-current==cost){
            skills.pending=false;
            ++skills.confirmed;++skills.revision;
        }
    }
    bool SkillPacket(std::uint16_t h,const unsigned char* p,std::size_t size){
        if(h==0x021a||h==0x021b){
            std::array<GameSkillLevel,255> next{};const unsigned stride=h==0x021a?1:unsigned((size-4)/255);
            for(unsigned i=0;i<255;++i){const auto* row=p+4+i*stride;next[i]=h==0x021a?GameSkillLevel{0,row[0]}:GameSkillLevel{row[0],row[1]};
                if(next[i].level>40||next[i].master>3){Fail("PROTOCOL_ERROR","Nivel de habilidad incompatible.");return false;}}
            skills.levels=next;skills.ready=true;
            if(skills.pending&&skills.training&&next[skills.requested].level>skillOldLevel){skills.pending=false;++skills.trainingConfirmed;}
            ++skills.revision;
        }else if(h==0x021d){if(p[4]>2){Fail("PROTOCOL_ERROR","Doctrina incompatible.");return false;}world.skillGroup=p[4];++skills.revision;
        }else if(h==0x021c){
            // PC RecvSkillCoolTimeEnd passes this skill vnum directly to
            // EndSkillCoolTime, which resolves its registered slot internally.
            const unsigned id=p[4];
            const auto i=SkillIndex(id);if(const auto* rule=OffensiveSkillRule(id)){OffensiveCooldown(*rule)={};++offensive.revision;}else if(i<skillCooldown.size()){skillCooldown[i]={};++skills.revision;}
        }else if(h==0x0a20||h==0x0a21){
            const unsigned id=Read32(p+4);
            if(id==WarriorCharge&&p[8]==19){
                const auto seconds=h==0x0a20?Signed32(p+17):0;
                chargeExpiry=seconds>0&&seconds<=31536000?Clock::now()+std::chrono::seconds(seconds):Clock::time_point{};
                ++skills.revision;
                return true;
            }
            if(id==DispelSkillId&&p[8]==0){
                if(h==0x0a21){
                    dispelExpires={};
                    skills.dispelStartedMs=0;
                }else{
                    if(Read32(p+13)!=DispelAffectFlag)return true;
                    const auto seconds=Signed32(p+17);
                    if(seconds<=0||seconds>31536000){Fail("PROTOCOL_ERROR","Duración de anulación incompatible.");return false;}
                    if(!Remaining(dispelExpires))skills.dispelStartedMs=MonotonicMs();
                    dispelExpires=Clock::now()+std::chrono::seconds(seconds);
                }
                ++skills.revision;
                return true;
            }
            const auto i=SkillIndex(id);
            if(i>=SelfSkillRules.size()||SelfSkillRules[i].instant||p[8]!=SelfSkillRules[i].point)return true;
            if(h==0x0a20){const int seconds=Signed32(p+17);if(seconds<=0||seconds>31536000){Fail("PROTOCOL_ERROR","Duración de habilidad incompatible.");return false;}
                skills.effects[i]={id,p[8],Signed32(p+9),std::max(0,Signed32(p+21))};
                skillExpiry[i]=Clock::now()+std::chrono::seconds(seconds);
                if(skills.pending&&!skills.training&&!skills.deactivating&&skills.requested==id&&skills.targetVid==world.vid){
                    skills.pending=false;++skills.confirmed;
                }
            }else{
                skills.effects[i]={};skillExpiry[i]={};
                if(skills.pending&&skills.deactivating&&skills.requested==id){
                    skills.pending=skills.deactivating=false;++skills.deactivationsConfirmed;
                }
            }
            ++skills.revision;
        }
        return true;
    }
    void CheckSkills(){
        const auto nowMs=MonotonicMs();
        for(auto it=darkAuras.begin();it!=darkAuras.end();){
            if(std::int32_t(nowMs-it->second.expiresMs)>=0)it=darkAuras.erase(it);
            else ++it;
        }
        if(skills.requested&&!skills.training&&!skillManaSeen&&Clock::now()-skillStarted<std::chrono::seconds(5)&&world.points[7]<skillOldMana){skillManaSeen=true;++skills.manaChanges;++skills.revision;}
        if(skills.pending&&(combat.dead||Clock::now()-skillStarted>std::chrono::seconds(5))){skills.pending=skills.deactivating=false;++skills.timeouts;++skills.revision;}
        if(combat.dead)skillCast={};
    }
