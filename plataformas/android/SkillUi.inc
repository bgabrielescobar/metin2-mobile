// Original skill icons, slots, thin boards and buttons; no generated UI art.
    static constexpr std::array<std::pair<unsigned,const char*>,11> SuraSkillIcons{{
        {m2::net::FingerStrikeSkillId,"swaeryeong"},{m2::net::DragonSwirlSkillId,"yonggwon"},
        {m2::net::EnchantedBladeSkillId,"gwigeom"},
        {m2::net::FearSkillId,"gongpo"},
        {m2::net::EnchantedArmorSkillId,"jumagap"},{m2::net::DarkStrikeSkillId,"maryeong"},
        {m2::net::FlameStrikeSkillId,"hwayeom"},{m2::net::FlameSpiritSkillId,"muyeong"},
        {m2::net::DarkProtectionSkillId,"heuksin"},{m2::net::SpiritStrikeSkillId,"tusok"},
        {m2::net::DarkOrbSkillId,"geomhwan"}
    }};
    static constexpr std::array<std::pair<unsigned,const char*>,4> NinjaSkillIcons{{
        {m2::net::AmbushSkillId,"amseup"},{m2::net::StealthSkillId,"eunhyeong"},
        {m2::net::FireArrowSkillId,"hwajo"},{m2::net::FeatherWalkSkillId,"gyeonggong"}
    }};
    static constexpr std::array<std::pair<unsigned,const char*>,8> ShamanSkillIcons{{
        {m2::net::FlyingTalismanSkillId,"bipabu"},{m2::net::LightningShotSkillId,"noejeon"},
        {m2::net::BlessingSkillId,"hosin"},{m2::net::ReflectSkillId,"boho"},
        {m2::net::DragonAidSkillId,"gicheon"},{m2::net::HealingSkillId,"jeongeop"},
        {m2::net::SwiftSkillId,"kwaesok"},{m2::net::AttackBuffSkillId,"jeungryeok"}
    }};
    static const char* OriginalClassSkillMotion(unsigned id){
        for(const auto& [skill,clip]:NinjaSkillIcons)
            if(skill==id)return clip;
        switch(id){
        case m2::net::FlyingTalismanSkillId:case m2::net::LightningShotSkillId:return "shoot";
        case m2::net::DispelSkillId:return "pabeop";
        case m2::net::ReflectSkillId:case m2::net::AttackBuffSkillId:return "me";
        case m2::net::BlessingSkillId:case m2::net::DragonAidSkillId:
        case m2::net::SwiftSkillId:case m2::net::HealingSkillId:return "target";
        }
        if(id==m2::net::DarkProtectionSkillId)return "jumagap";
        if(id==m2::net::DarkSummonSkillId)return "dark_summon";
        if(id==m2::net::DarkAuraSkillId)return "dark_aura";
        if(id==m2::net::SpiritStrikeSkillId)return "maryeong";
        for(const auto& [skill,clip]:SuraSkillIcons)
            if(skill==id)return clip;
        return nullptr;
    }
    bool skillsOpen=false,skillMenuPressed=false,skillAnimating=false;
    double classSkillMotionEnds=0;
    void StartOriginalClassSkillMotion(const char* clip){
        if(characterView.CurrentAnimation()==clip)characterView.SetAnimation("idle",modelSeconds);
        skillAnimation=clip;
        skillAnimating=characterView.SetAnimation(skillAnimation,modelSeconds,0,false);
        classSkillMotionEnds=modelSeconds+battleBones.at(clip).duration;
    }
    int skillPressed=0,skillFocus=0;unsigned skillDraws=0,skillRenderMask=0;
    std::string skillMessage,skillAnimation;
    unsigned buffCueId=0,buffCueConfirmed=0;
    std::uint32_t buffCueStarted=0,buffCueTarget=0,buffCueGeneration=0;
    Rect SkillsButtonRect()const{const auto h=WorldStatusRect();return {h.x+4,h.y+h.h+10,MenuButtonSize,MenuButtonSize+MenuLabelHeight};}
    Rect SkillsPanelRect()const{return MenuWindowRect();}
    float SkillRowHeight()const{const unsigned rows=std::max(1u,SkillRows());return std::min(104.f,384.f/rows-8);}
    float SkillRowY(unsigned i)const{return MenuWindowRect().y+128+i*(SkillRowHeight()+8);}
    float SkillActionHeight()const{return std::min(46.f,SkillRowHeight()-6);}
    Rect SkillUseRect(unsigned i)const{const auto r=MenuWindowRect();return {r.x+r.w-318,SkillRowY(i)+(SkillRowHeight()-SkillActionHeight())/2,128,SkillActionHeight()};}
    Rect SkillTrainRect(unsigned i)const{const auto r=MenuWindowRect();return {r.x+r.w-180,SkillRowY(i)+(SkillRowHeight()-SkillActionHeight())/2,156,SkillActionHeight()};}
    Rect SkillsCloseRect()const{return MenuCloseRect();}
    unsigned SkillRows()const{
        if(!WarriorSkills()){
            const auto skills=ClassSkillSlots();
            return unsigned(std::count_if(skills.begin(),skills.end(),[](unsigned id){return id!=0;}));
        }
        switch(game.World().skillGroup){case 1:return 3;case 2:return 5;default:return 0;}
    }
    unsigned SkillId(unsigned slot)const{
        constexpr std::array<unsigned,3> body{4,3,m2::net::SpinSkillId};
        constexpr std::array<unsigned,5> mental{
            19,m2::net::PulseSkillId,m2::net::StrikeSkillId,m2::net::StompSkillId,m2::net::SwordShotSkillId
        };
        if(!WarriorSkills()){
            const auto slots=ClassSkillSlots();
            return slot<slots.size()?slots[slot]:0;
        }
        if(slot>=SkillRows())return 0;
        return game.World().skillGroup==1?body[slot]:mental[slot];
    }
    bool WarriorSkills()const{return game.World().race==0||game.World().race==4;}
    std::array<unsigned,m2::net::BlackMagicSkills.size()> ClassSkillSlots()const{
        std::array<unsigned,m2::net::BlackMagicSkills.size()> slots{};
        const auto& world=game.World();
        if(world.race>=8||WarriorSkills())return slots;
        unsigned next=0;
        if(world.race%4==2){
            if(world.skillGroup==2)return m2::net::BlackMagicSkills;
            for(const auto& [id,icon]:SuraSkillIcons){
                const auto* buff=m2::net::SelfSkill(id);
                const auto* attack=m2::net::OffensiveSkillRule(id);
                const auto group=buff?buff->group:attack?attack->group:0;
                if(group==world.skillGroup)slots[next++]=id;
            }
            return slots;
        }
        for(const auto& rule:m2::net::SelfSkillRules)
            if(rule.job==world.race%4&&rule.group==world.skillGroup&&next<4)slots[next++]=rule.id;
        if(const auto* rule=ClassOffensive()){
            // Preserve the first shortcut of each kind when another buff is added.
            const auto position=slots.begin()+std::min(next,1u);
            std::move_backward(position,slots.begin()+next,slots.begin()+next+1);
            *position=rule->id;
        }
        return slots;
    }
    bool ToggleSkillActive(unsigned id)const{
        const auto* rule=m2::net::SelfSkill(id);
        return rule&&rule->toggle&&game.SkillEffect(id);
    }
    const m2::net::OffensiveRule* ClassOffensive()const{
        const auto& world=game.World();
        if(world.race>=8||WarriorSkills())return nullptr;
        for(const auto& rule:m2::net::OffensiveRules)
            if(rule.job==world.race%4&&rule.group==world.skillGroup)return &rule;
        return nullptr;
    }
    static bool SkillPlayable(unsigned id){return m2::net::SelfSkill(id)||m2::net::OffensiveSkillRule(id);}
    unsigned SkillActionRows()const{
        unsigned count=0;
        while(count<SkillRows()&&SkillPlayable(SkillId(count)))++count;
        return count;
    }
    bool SkillShortcutVisible(unsigned slot)const{
        const auto id=SkillId(slot);
        return SkillPlayable(id)&&game.Skills().ready&&game.Skills().levels[id].level>0;
    }
    Rect SkillTouchRect(unsigned slot)const{return LogicalBox(MobileLayout().skills[slot]);}
    void OpenSkills(){
        CancelDarkAuraAim();
        game.CancelOffensiveSkill();CancelMobileControls();CancelCombat();CancelNpcApproach();CancelLootApproach();StopMovement();
        characterOpen=false;skillsOpen=true;skillPressed=skillFocus=0;skillMessage.clear();Report();WorldReport();
    }
    void CloseSkills(){skillsOpen=false;skillPressed=0;CancelMobileControls();Report();WorldReport();}
    bool UseSkillSlot(unsigned slot){
        const unsigned id=SkillId(slot);
        if(const auto* offensive=m2::net::OffensiveSkillRule(id))return RequestOffensive(*offensive);
        const auto* rule=m2::net::SelfSkill(id);
        if(!rule||!game.Skills().ready)return false;
        if(!game.Skills().levels[id].level){OpenSkills();skillMessage="Aprende la habilidad con un punto disponible";return false;}
        if(rule->aimRange)return BeginDarkAuraAim();
        CancelDarkAuraAim();
        std::uint32_t ally=0;
        float castHeading=heading;
        const auto* selected=SelectedActor();
        if(rule->allyRange&&selected&&m2::net::IsPlayerActor(*selected)){
            const auto tell=[this](const char* message){
                skillMessage=movementMessage=message;WorldReport();Report();return false;
            };
            if(selected->empire!=game.World().empire||!selected->empire)
                return tell("Elige un jugador de tu reino");
            if(game.Target().vid!=selected->vid)return tell("Esperando al objetivo");
            if(!game.CanSupportTarget(id,selected->vid))return tell("Acércate al aliado");
            const auto target=game.SampleActor(*selected);
            const auto& cell=terrainScene.Center();
            const float x=target.x-cell.baseX,y=target.y-cell.baseY;
            float ground=target.z;
            if(!WorldHeight(x,y,ground)||CombatTargetLineBlocked(x,y,ground))
                return tell("Un obstáculo bloquea el hechizo");
            ally=selected->vid;
            castHeading=std::atan2(target.x-GlobalX(),target.y-GlobalY())*180.f/3.141592654f;
            if(castHeading<0)castHeading+=360.f;
        }
        const bool deactivate=ToggleSkillActive(id);
        const auto* original=OriginalClassSkillMotion(id);
        const auto* clip=original?original:rule->clip;
        if(!deactivate&&clip&&!characterView.HasAnimation(clip)){skillMessage="La animación todavía no está preparada";return false;}
        if(!deactivate&&rule->weapon&&!(rule->job==2?TargetedBasicWeaponEquipped():SwordSkillReady(rule->clip))){
            skillMessage=movementMessage=rule->job==2?"Equipa una espada de una mano":"Equipa una espada o un arma de dos manos del guerrero";
            WorldReport();Report();return false;
        }
        CancelQuestTravel();CancelMobileControls();CancelCombat();CancelNpcApproach();CancelLootApproach();StopMovement();
        const bool sent=ally?game.UseSupportSkill(id,ally,castHeading):game.UseSelfSkill(id,heading);
        if(!sent){
            skillMessage=deactivate?"Espera antes de desactivar":
                !ally&&game.SkillActiveMs(id)?"La habilidad ya está activa":game.SkillCooldownMs(id)?"La habilidad sigue recargando":
                game.World().points[7]<int(m2::net::SkillMana(*rule,game.Skills().levels[id].level))?"No tienes suficiente maná":"Espera antes de usar la habilidad";
            movementMessage=skillMessage;WorldReport();Report();return false;
        }
        if(ally)heading=castHeading;
        skillsOpen=false;
        if(!deactivate&&original){
            StartOriginalClassSkillMotion(original);
            if(id==m2::net::FlameSpiritSkillId&&skillAnimating)
                BeginFlameSpiritSummon(game.Skills().levels[id].master);
            if(id==m2::net::DarkProtectionSkillId&&skillAnimating)
                BeginDarkProtectionCast(game.Skills().levels[id].master);
            if(id==m2::net::DarkSummonSkillId&&skillAnimating)BeginDarkSummonCast();
            if(id==m2::net::FearSkillId&&skillAnimating)BeginFearCast();
            StartLocalBuffSound(*rule);
        }else if(!deactivate&&clip){
            classSkillMotionEnds=0;
            skillAnimating=true;skillAnimation=clip;characterView.SetAnimation(skillAnimation,modelSeconds);
            StartAnimationSound(skillAnimation);
        }else if(!deactivate)StartLocalBuffSound(*rule);
        skillMessage=deactivate?"Esperando la desactivación":"Esperando el efecto del servidor";WorldReport();Report();return true;
    }
    int SkillControl(float x,float y)const{
        if(Inside(SkillsCloseRect(),x,y))return 1;
        if(Inside(MenuTabRect(0),x,y))return 2;
        if(Inside(MenuTabRect(1),x,y))return 3;
        if(Inside(MenuTabRect(2),x,y))return 4;
        for(unsigned i=0;i<SkillRows();++i)if(SkillPlayable(SkillId(i))){
            if(Inside(SkillUseRect(i),x,y))return 10+i;
            if(Inside(SkillTrainRect(i),x,y))return 20+i;
        }
        return 0;
    }
    void ActivateSkillControl(int id){
        if(id==1){CloseSkills();return;}
        if(id==2){CloseSkills();OpenCharacter();return;}
        if(id==3)return;
        if(id==4){CloseSkills();OpenJournal(true);return;}
        if(id>=10&&id<10+int(SkillRows())){UseSkillSlot(id-10);return;}
        if(id>=20&&id<20+int(SkillRows())){const auto skill=SkillId(id-20);
            if(!SkillPlayable(skill))return;
            skillMessage=game.UpgradeSkill(skill)?"Esperando el aprendizaje del servidor":
                game.Skills().levels[skill].master?"Los libros se usan en el cliente de PC":game.World().points[28]<=0?"No tienes puntos de habilidad":"Espera antes de entrenar";
            WorldReport();Report();}
    }
    void SkillInput(int action,float x,float y){
        if(action==AMOTION_EVENT_ACTION_DOWN)skillPressed=SkillControl(x,y);
        else if(action==AMOTION_EVENT_ACTION_MOVE){if(skillPressed!=SkillControl(x,y))skillPressed=0;}
        else if(action==AMOTION_EVENT_ACTION_UP){const int id=skillPressed;skillPressed=0;if(id&&id==SkillControl(x,y))ActivateSkillControl(id);}
        else skillPressed=0;
    }
    void UpdateSkills(){
        const auto& skills=game.Skills();
        if(skills.confirmed!=buffCueConfirmed){
            buffCueConfirmed=skills.confirmed;
            if(const auto* rule=m2::net::SelfSkill(skills.requested);rule&&rule->job&&
               (rule->instant||(skills.targetVid==game.World().vid&&game.SkillActiveMs(rule->id)))){
                buffCueId=rule->id;
                buffCueTarget=skills.targetVid;
                buffCueGeneration=skills.targetGeneration;
                buffCueStarted=m2::net::GameClient::ActorTimeMs();
            }
        }
        const bool ended=classSkillMotionEnds?
            modelSeconds>=classSkillMotionEnds||characterView.CurrentAnimation()!=skillAnimation:!game.SkillCastMs();
        if(skillAnimating&&(ended||game.Combat().dead||game.GetState()!=m2::net::GameState::World)){
            classSkillMotionEnds=0;
            skillAnimating=false;if(!game.Combat().dead&&characterView.CurrentAnimation()==skillAnimation)characterView.SetAnimation("idle",modelSeconds);
            skillAnimation.clear();WorldReport();Report();}
        if(skillsOpen&&DeathModal())CloseSkills();
    }
    std::string SkillState(unsigned id)const{
        if(game.Skills().deactivating&&game.Skills().requested==id)return "Desactivando";
        const auto active=game.SkillActiveMs(id);
        if(active)return "Activo "+std::to_string((active+999)/1000)+" s";
        if(ToggleSkillActive(id))return "Activo";
        if(game.SkillCooldownMs(id))return "Recarga "+std::to_string((game.SkillCooldownMs(id)+999)/1000)+" s";
        return game.Skills().levels[id].level?"Disponible":"Sin aprender";
    }
    std::uint32_t BuffColor(unsigned id)const{
        switch(id){
        case m2::net::StealthSkillId:return 0xb5a0ef;
        case m2::net::FeatherWalkSkillId:return 0x70e4df;
        case m2::net::BlessingSkillId:return 0xffd47a;
        case m2::net::SwiftSkillId:return 0x90e6a4;
        case m2::net::ReflectSkillId:return 0x9cccf4;
        case m2::net::DragonAidSkillId:return 0xe7f4a0;
        case m2::net::AttackBuffSkillId:return 0xff9a82;
        case m2::net::HealingSkillId:return 0x7dffd4;
        default:return 0;
        }
    }
    const char* ShamanSupportDescription(unsigned id)const{
        switch(id){
        case m2::net::ReflectSkillId:return "Refleja parte del daño cuerpo a cuerpo";
        case m2::net::DragonAidSkillId:return "Aumenta la probabilidad de golpe crítico";
        case m2::net::AttackBuffSkillId:return "Aumenta el poder de ataque";
        case m2::net::HealingSkillId:return "Recupera vida y puede quitar estados negativos";
        default:return nullptr;
        }
    }
    void DrawBuffCue(d3dlite::Device& dev)const{
        const auto* rule=m2::net::SelfSkill(buffCueId);
        const bool remote=buffCueTarget&&buffCueTarget!=game.World().vid;
        if(!rule||OriginalClassSkillMotion(buffCueId)||game.Combat().dead||(!remote&&!rule->instant&&!game.SkillActiveMs(buffCueId)))return;
        if(std::uint32_t(frameActorTime-buffCueStarted)>=m2::net::SkillAuraPulseDurationMs)return;
        auto position=ActorPosition();
        if(remote){
            const auto actor=game.Actors().find(buffCueTarget);
            if(actor==game.Actors().end()||actor->second.dead||!m2::net::IsPlayerActor(actor->second)||actor->second.generation!=buffCueGeneration)return;
            const auto& cell=terrainScene.Center();
            const auto target=game.SampleActor(actor->second);
            const float x=target.x-cell.baseX,y=target.y-cell.baseY;
            float z=0;
            if(!WorldHeight(x,y,z))return;
            position={x,-y,z};
        }
        DrawBuffPulse(dev,buffCueId,position,buffCueStarted);
    }
    std::uint32_t AuraColor(unsigned id)const{
        switch(id){
        case 3:return 0xe4894f;
        case 4:return 0xf0be60;
        case 19:return 0x7fbdf4;
        default:return BuffColor(id);
        }
    }
    void DrawBuffPulse(d3dlite::Device& dev,unsigned id,const std::array<float,3>& position,std::uint32_t started)const{
        const float t=float(std::uint32_t(frameActorTime-started))/m2::net::SkillAuraPulseDurationMs;
        const bool shield=id==19;
        const float expand=1-(1-t)*(1-t);
        const float radius=(shield?60.f:28.f)+expand*(shield?42.f:104.f);
        const float z=position[2]+(shield?30.f+t*110.f:8.f+t*35.f);
        const auto color=AuraColor(id)|(std::uint32_t(210*(1-t)*(1-t))<<24);
        DrawBuffRing(dev,{position[0],position[1],z},radius,10.f,color);
        if(id==m2::net::DragonAidSkillId)
            DrawBuffRing(dev,{position[0],position[1],z+45.f},radius*.72f,7.f,color);
        if(id==m2::net::HealingSkillId)
            DrawBuffRing(dev,{position[0],position[1],position[2]+42.f+90.f*expand},radius*.58f,8.f,color);
    }
    void DrawBuffRing(d3dlite::Device& dev,const std::array<float,3>& center,float radius,float thickness,std::uint32_t color)const{
        constexpr unsigned segments=32;
        std::array<Vertex,(segments+1)*2> ring{};
        for(unsigned i=0;i<=segments;++i){
            const float angle=float(i)*6.283185307f/segments;
            for(unsigned edge=0;edge<2;++edge){
                const float r=radius+(edge?thickness:0.f);
                float x=0,y=0;
                if(!m2::world::ProjectTerrain(terrainView.WorldToClip(),center[0]+r*std::cos(angle),
                    center[1]+r*std::sin(angle),center[2],x,y))return;
                ring[2*i+edge]={x*width,y*height,0,1,edge?color&0x00ffffff:color,0,0};
            }
        }
        dev.SetTexture(0,0);
        dev.DrawPrimitiveUP(d3dlite::D3DPT_TRIANGLESTRIP,segments*2,ring.data(),sizeof(Vertex));
    }
    void DrawWeaponAura(d3dlite::Device& dev,const LocalRenderPose& pose,const m2::model::Matrix4& hand,
                        float pulse,std::uint32_t color)const{
        const float angle=pose.heading*3.141592654f/180.f,c=std::cos(angle),s=std::sin(angle);
        const float x=pose.position[0]+c*hand[12]-s*hand[13],y=pose.position[1]+s*hand[12]+c*hand[13];
        DrawBuffRing(dev,{x,y,pose.position[2]+hand[14]},18.f+pulse*4.f,7.f,color);
    }
    void DrawRemoteSkillAuras(d3dlite::Device& dev,const m2::world::CollisionVec& eye){
        using namespace m2::net;
        if(game.GetState()!=GameState::World||!terrainScene.Ready())return;
        const auto& cell=terrainScene.Center();
        struct AuraCandidate {const GameActor* actor;GameActorPose sample;std::uint32_t auras;unsigned buff;float distance;};
        std::vector<AuraCandidate> candidates;
        for(const auto vid:actorVisibleLast){
            const auto found=game.Actors().find(vid);
            if(found==game.Actors().end())continue;
            const auto& actor=found->second;
            const auto* buff=ActiveRemoteBuff(actor,frameActorTime);
            const auto auras=(actor.affects[0]||actor.affects[1])?RemoteSkillAuraMask(actor):0u;
            if(!auras&&!buff)continue;
            const auto sample=GameClient::SampleActorAt(actor,frameActorTime);
            const float x=sample.x-cell.baseX,y=sample.y-cell.baseY;
            const float distance=std::hypot(x-localPosition.x,y-localPosition.y);
            if(distance<=1800.f)candidates.push_back({&actor,sample,auras,buff&&!OriginalClassSkillMotion(buff->id)?buff->id:0u,distance});
        }
        std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){
            return a.distance==b.distance?a.actor->vid<b.actor->vid:a.distance<b.distance;
        });
        unsigned rings=0,pulses=0,casts=0;
        for(const auto& entry:candidates){
            const auto& actor=*entry.actor;
            const auto& sample=entry.sample;
            const float x=sample.x-cell.baseX,y=sample.y-cell.baseY;
            float z=0;
            if(!WorldHeight(x,y,z)||WorldRayBlocked(eye,{x,-y,z+100.f}))continue;
            const auto visual=FindActorVisual(actor);
            if(!visual.asset)continue;
            const auto motion=SampleActorFrame(actor,sample,visual);
            const auto pose=RemoteSkillRenderPose(actor,sample,{{x,-y,z},sample.rotation},motion);
            if(entry.buff&&casts<12){
                const auto age=std::uint32_t(frameActorTime-actor.buffCast.startedMs);
                const auto phase=std::uint32_t(age-(BuffReleaseMs-90));
                constexpr unsigned duration=360;
                if(phase<duration){
                    const float t=float(phase)/duration;
                    const auto alpha=std::uint32_t(200.f*std::sin(t*3.141592654f));
                    const auto color=AuraColor(entry.buff)|(alpha<<24);
                    const auto& p=pose.position;
                    DrawBuffRing(dev,{p[0],p[1],p[2]+90.f+t*36.f},24.f+t*30.f,8.f,color);
                    ++casts;
                }
            }
            const float pulse=std::sin(float(frameActorSeconds)*4.f);
            unsigned bodyRings=0;
            for(unsigned i=0;i<RemoteSkillAuras.size();++i){
                if(!(entry.auras&(std::uint32_t(1)<<i)))continue;
                const auto id=RemoteSkillAuras[i].skill;
                if(OriginalClassSkillMotion(id))continue;
                const auto color=AuraColor(id);
                const auto started=actor.auraPulseStartedMs[i];
                if(pulses<16&&(actor.auraPulseMask&(std::uint32_t(1)<<i))&&
                   std::uint32_t(frameActorTime-started)<SkillAuraPulseDurationMs){
                    DrawBuffPulse(dev,id,pose.position,started);
                    ++pulses;
                }
                if(id==4){
                    bool attached=false;
                    ForRemoteWeaponHand(actor,motion.clip,motion.elapsed,motion.loop,[&](const std::string&,const m2::model::Matrix4& hand){
                        if(attached)return;
                        DrawWeaponAura(dev,pose,pose.tilt?m2::model::ComposeAttachment(*pose.tilt,hand):hand,pulse,0xa0000000|color);
                        attached=true;
                    });
                    if(!attached)continue;
                }else{
                    const bool shield=id==19;
                    const float height=(shield?48.f:18.f)+bodyRings*14.f;
                    const float radius=(shield?74.f:56.f)+pulse*5.f;
                    DrawBuffRing(dev,{pose.position[0],pose.position[1],pose.position[2]+height},radius,8.f,0x72000000|color);
                    ++bodyRings;
                }
                if(++rings>=32)return;
            }
        }
    }
    void DrawSkillButtons(d3dlite::Device& dev){
        if(!SkillRows()||!ShowMobileControls())return;
        const auto layout=MobileLayout();
        for(unsigned i=0;i<layout.skills.size();++i){
            if(!layout.skillEnabled[i])continue;
            const auto id=SkillId(i);const auto r=LogicalBox(layout.skills[i]);
            const bool active=ToggleSkillActive(id)||(ShamanSupportDescription(id)&&game.SkillActiveMs(id));
            const auto cooldown=active?0:game.SkillCooldownMs(id);
            const bool disabled=cooldown||game.Skills().pending;
            if(active&&!OriginalClassSkillMotion(id))ControlDisc(dev,sprites.at("stick_ring"),{r.x-3,r.y-3,r.w+6,r.h+6},0xb0000000|BuffColor(id));
            const auto tint=disabled?0xff7b7b7b:game.SkillActiveMs(id)?0xffb0e6a8:0xffffffff;
            RoundControl(dev,"skill_"+std::to_string(id),r,tint,touchControls.SkillHeld(i));
            if(cooldown)Text(dev,std::to_string((cooldown+999)/1000),r.x+r.w/2,r.y+r.h/2+7,.75f);
        }
    }
    void DrawSkills(d3dlite::Device& dev){
        if(skillAnimating){++skillDraws;
            for(unsigned i=0;i<m2::net::SelfSkillRules.size();++i){
                const auto* clip=m2::net::SelfSkillRules[i].clip;
                if(clip&&skillAnimation==clip)skillRenderMask|=1u<<i;
            }}
        if(!skillsOpen)return;
        const auto r=MenuWindowRect();
        DrawMenuTabs(dev,1,skillPressed==2,skillPressed==3,skillPressed==1,skillPressed==4);
        const auto left=[&](const std::string& text,float x,float baseline,float size,std::uint32_t color=0xffffe9bc){
            Text(dev,text,x+TextWidth(text,size)/2,baseline,size,color);
        };
        const auto& points=game.World().points;
        if(hudArtReady){
            const Rect mana{r.x+24,r.y+90,320,24};
            HudBar(dev,mana,points[8]>0?double(points[7])/points[8]:0.,0xff2f6fe0);
            HudValueText(dev,"Maná "+std::to_string(points[7])+" / "+std::to_string(points[8]),mana,.56f);
        }
        const bool spare=points[28]>0;
        UiField(dev,{r.x+r.w-224,r.y+86,200,32},spare);
        Text(dev,"Puntos de habilidad: "+std::to_string(points[28]),r.x+r.w-124,r.y+108,.56f,spare?0xffffe2a0:0xffd8cba8);
        if(!SkillRows())Text(dev,game.World().skillGroup?"Las habilidades de esta doctrina siguen en preparación":
            "Elige tu doctrina con el maestro en el cliente de PC",r.x+r.w/2,r.y+300,.62f);
        else for(unsigned i=0;i<SkillRows();++i){
            const auto id=SkillId(i);const float y=SkillRowY(i),h=SkillRowHeight();
            const auto l=game.Skills().levels[id];
            const bool toggle=ToggleSkillActive(id);
            const bool active=toggle||game.SkillActiveMs(id)!=0,cooling=!toggle&&game.SkillCooldownMs(id)!=0;
            UiPanel(dev,{r.x+24,y,r.w-48,h},12,0xb0080605,active?0xc0a8dfa0:0x70b39560);
            const float icon=std::min(60.f,h-12);
            const Rect slot{r.x+36,y+(h-icon)/2,icon,icon};
            DrawSprite(dev,"slot",slot);
            DrawSprite(dev,"skill_"+std::to_string(id),{slot.x+4,slot.y+4,slot.w-8,slot.h-8},l.level?(cooling?0xff8a8a8a:0xffffffff):0xff707070);
            const float tx=r.x+48+icon;
            const auto* description=ShamanSupportDescription(id);
            const bool playable=SkillPlayable(id),compact=h<50;
            left(SkillName(id),tx,y+h/2-(description?16:compact?3:4),compact?.58f:.66f,0xfffff0d0);
            const auto* effect=game.SkillEffect(id);
            const std::string cost=toggle&&effect?"Maná/s "+std::to_string(effect->manaPerSecond):
                "Maná "+std::to_string(SkillManaCost(id,l.level));
            const std::string detail="Nivel "+std::to_string(l.level)+" · "+
                (playable?cost+" · "+SkillState(id):"Pendiente en Android");
            const float available=r.w-tx+r.x-340;
            left(detail,tx,y+h/2+(description?3:compact?13:20),std::min(compact?.46f:.5f,available/std::max(1.f,TextWidth(detail))),active?0xffa8dfa0:0xffd8cba8);
            if(description)left(description,tx,y+h/2+20,std::min(.49f,available/std::max(1.f,TextWidth(description))),0xffd8cba8);
            if(playable){
                PillButton(dev,SkillUseRect(i),toggle?"Desactivar":"Usar",skillPressed==10+int(i),skillFocus==int(i)*2,l.level>0&&!game.Skills().pending);
                PillButton(dev,SkillTrainRect(i),l.master?"Libros (PC)":"Mejorar +1",skillPressed==20+int(i),skillFocus==int(i)*2+1,!l.master&&spare);
            }
        }
        Text(dev,game.Skills().pending?"Esperando al servidor...":skillMessage,r.x+r.w/2,r.y+r.h-22,.56f,0xffffcf9a);
    }
    void SkillDiagnostics(std::ostringstream& out,bool geometry)const{
        if(geometry){const auto button=SkillsButtonRect();out<<",\"skills_button\":["<<originX+button.x*scale<<','<<originY+button.y*scale<<','<<button.w*scale<<','<<button.h*scale<<']';
            for(unsigned i=0;i<m2::input::MaxSkillShortcuts;++i){for(const auto& row:std::vector<std::pair<std::string,Rect>>{{"skill_touch",SkillTouchRect(i)},{"skill_use",SkillUseRect(i)},{"skill_train",SkillTrainRect(i)}}){const auto r=row.second;out<<",\""<<row.first<<i<<"\":["<<originX+r.x*scale<<','<<originY+r.y*scale<<','<<r.w*scale<<','<<r.h*scale<<']';}}
            const auto r=SkillsCloseRect();out<<",\"skills_close\":["<<originX+r.x*scale<<','<<originY+r.y*scale<<','<<r.w*scale<<','<<r.h*scale<<']';return;}
        const auto& s=game.Skills();out<<",\"skills_ready\":"<<(s.ready?"true":"false")<<",\"skills_open\":"<<(skillsOpen?"true":"false")<<",\"skill_group\":"<<unsigned(game.World().skillGroup)
            <<",\"skill_pending\":"<<(s.pending?"true":"false")<<",\"skill_queued\":"<<s.usesQueued<<",\"skill_sent\":"<<s.usesSent<<",\"skill_motion_sent\":"<<s.motionsSent
            <<",\"skill_confirmed\":"<<s.confirmed<<",\"skill_mana_changes\":"<<s.manaChanges<<",\"skill_timeouts\":"<<s.timeouts<<",\"skill_train_queued\":"<<s.trainingQueued
            <<",\"skill_train_confirmed\":"<<s.trainingConfirmed<<",\"skill_points\":"<<game.World().points[28]<<",\"mana\":"<<game.World().points[7]<<",\"max_mana\":"<<game.World().points[8]
            <<",\"skill_draws\":"<<skillDraws<<",\"skill_render_mask\":"<<skillRenderMask<<",\"skill_cast_ms\":"<<game.SkillCastMs()<<",\"skill_attack_grade\":"<<game.World().points[18]<<",\"skill_defense_grade\":"<<game.World().points[16]
            <<",\"skill_attack_speed\":"<<game.World().points[17]<<",\"skill_move_speed\":"<<game.World().points[19]<<",\"self_skills\":[";
        for(unsigned i=0;i<m2::net::SelfSkillRules.size();++i){if(i)out<<',';const auto id=m2::net::SelfSkillRules[i].id;out<<"{\"id\":"<<id<<",\"level\":"<<unsigned(s.levels[id].level)<<",\"master\":"<<unsigned(s.levels[id].master)<<",\"cooldown_ms\":"<<game.SkillCooldownMs(id)<<",\"active_ms\":"<<game.SkillActiveMs(id)<<",\"value\":"<<s.effects[i].value<<'}';}out<<']';
        out<<",\"skill_slots\":[";
        for(unsigned i=0;i<SkillRows();++i){
            if(i)out<<',';
            const auto id=SkillId(i);
            out<<"{\"id\":"<<id<<",\"level\":"<<unsigned(s.levels[id].level)<<",\"usable\":"<<(SkillPlayable(id)?"true":"false")<<'}';
        }
        out<<']';
    }
