// Original skill icons, slots, thin boards and buttons; no generated UI art.
    static constexpr std::array<std::pair<unsigned,const char*>,12> SuraSkillIcons{{
        {m2::net::FingerStrikeSkillId,"swaeryeong"},{m2::net::DragonSwirlSkillId,"yonggwon"},
        {m2::net::EnchantedBladeSkillId,"gwigeom"},
        {m2::net::FearSkillId,"gongpo"},
        {m2::net::EnchantedArmorSkillId,"jumagap"},{m2::net::DispelSkillId,"pabeop"},
        {m2::net::DarkStrikeSkillId,"maryeong"},
        {m2::net::FlameStrikeSkillId,"hwayeom"},{m2::net::FlameSpiritSkillId,"muyeong"},
        {m2::net::DarkProtectionSkillId,"heuksin"},{m2::net::SpiritStrikeSkillId,"tusok"},
        {m2::net::DarkOrbSkillId,"geomhwan"}
    }};
    static constexpr std::array<std::pair<unsigned,const char*>,10> NinjaSkillIcons{{
        {m2::net::PoisonCloudSkillId,"sangong"},{m2::net::RollingDaggerSkillId,"charyun"},{m2::net::QuickAttackSkillId,"gungsin"},{m2::net::AmbushSkillId,"amseup"},{m2::net::StealthSkillId,"eunhyeong"},
        {m2::net::RepeatedShotSkillId,"yeonsa"},{m2::net::ArrowShowerSkillId,"gwangyeok"},{m2::net::FireArrowSkillId,"hwajo"},{m2::net::FeatherWalkSkillId,"gyeonggong"},{m2::net::PoisonArrowSkillId,"gigung"}
    }};
    static constexpr std::array<std::pair<unsigned,const char*>,12> ShamanSkillIcons{{
        {m2::net::FlyingTalismanSkillId,"bipabu"},{m2::net::DragonShotSkillId,"yongpa"},{m2::net::DragonRoarSkillId,"paeryong"},{m2::net::LightningShotSkillId,"noejeon"},{m2::net::LightningCallSkillId,"byeorak"},{m2::net::LightningClawSkillId,"pokroe"},
        {m2::net::BlessingSkillId,"hosin"},{m2::net::ReflectSkillId,"boho"},
        {m2::net::DragonAidSkillId,"gicheon"},{m2::net::HealingSkillId,"jeongeop"},
        {m2::net::SwiftSkillId,"kwaesok"},{m2::net::AttackBuffSkillId,"jeungryeok"}
    }};
    static const char* OriginalClassSkillMotion(unsigned id){
        if(const auto* cast=m2::net::NinjaCastForSkill(id))return cast->clip;
        for(const auto& [skill,clip]:NinjaSkillIcons)
            if(skill==id)return clip;
        switch(id){
        case m2::net::LightningCallSkillId:case m2::net::DragonRoarSkillId:return "byeorak";
        case m2::net::LightningClawSkillId:case m2::net::DragonShotSkillId:case m2::net::FlyingTalismanSkillId:case m2::net::LightningShotSkillId:return "shoot";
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
    double classSkillMotionEnds=0,repeatedShotStarted=0;
    unsigned repeatedShotCount=0;
    double LocalPoseTime()const{
        if(!skillAnimating||!classSkillMotionEnds||!repeatedShotCount||skillAnimation!="gwangyeok"||characterView.CurrentAnimation()!=skillAnimation)return modelSeconds;
        return repeatedShotStarted+m2::net::SampleRepeatedShot(modelSeconds-repeatedShotStarted,repeatedShotCount).clipTime;
    }
    void StartOriginalClassSkillMotion(const char* clip){
        repeatedShotCount=0;
        if(characterView.CurrentAnimation()==clip)characterView.SetAnimation("idle",modelSeconds);
        skillAnimation=clip;
        skillAnimating=characterView.SetAnimation(skillAnimation,modelSeconds,0,false);
        classSkillMotionEnds=modelSeconds+battleBones.at(clip)->duration;
    }
    int skillPressed=0,skillFocus=0;unsigned skillDraws=0,skillRenderMask=0;
    std::string skillMessage,skillAnimation;
    bool awaitingTrainingResult=false;
    unsigned trainingConfirmationsBefore=0;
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
    struct DoctrineSlots {
        std::array<unsigned,8> ids;
        unsigned count;
    };
    static constexpr auto doctrineSlots=[]{
        std::array<std::array<DoctrineSlots,2>,4> table{};
        for(unsigned job=0;job<table.size();++job){
            for(unsigned group=1;group<=2;++group){
                auto& slots=table[job][group-1];
                for(unsigned motion=0;motion<m2::net::SkillMotionGradeGap;++motion){
                    for(const auto& rule:m2::net::SelfSkillRules)
                        if(rule.job==job&&rule.group==group&&rule.motionIndex==motion)
                            slots.ids[slots.count++]=rule.id;
                    for(const auto& rule:m2::net::OffensiveRules)
                        if(rule.job==job&&rule.group==group&&rule.motionIndex==motion)
                            slots.ids[slots.count++]=rule.id;
                }
            }
        }
        return table;
    }();
    static_assert(doctrineSlots[2][0].count==6);
    static_assert([]{for(unsigned i=0;i<m2::net::BlackMagicSkills.size();++i)if(doctrineSlots[2][1].ids[i]!=m2::net::BlackMagicSkills[i])return false;return true;}());
    const DoctrineSlots& CurrentDoctrineSlots()const{
        static constexpr DoctrineSlots empty{};
        const auto& world=game.World();
        if(world.race>=8||world.skillGroup<1||world.skillGroup>2)return empty;
        return doctrineSlots[world.race%4][world.skillGroup-1];
    }
    unsigned SkillRows()const{return CurrentDoctrineSlots().count;}
    unsigned SkillId(unsigned slot)const{
        const auto& slots=CurrentDoctrineSlots();
        return slot<slots.count?slots.ids[slot]:0;
    }
    bool ToggleSkillActive(unsigned id)const{
        const auto* rule=m2::net::SelfSkill(id);
        return rule&&rule->toggle&&game.SkillEffect(id);
    }
    static bool SkillPlayable(unsigned id){return m2::net::SelfSkill(id)||m2::net::OffensiveSkillRule(id);}
    // questlib.lua: npc_get_skill_teacher_race. Coordinates are local map units
    // from each capital's npc.txt. Only the quest running on the server can teach.
    struct Teacher {unsigned race,x,y;const char* name;const char* map;const char* city;};
    bool CanVisitTeacher()const{
        const auto& w=game.World();
        return !w.skillGroup&&w.race<8&&w.empire>=1&&w.empire<=3&&w.pointsReady&&w.points[1]>=5;
    }
    Teacher TeacherFor(unsigned branch)const{
        static constexpr unsigned xy[3][8][2]={
            {{622,556},{625,555},{629,554},{633,553},{644,551},{647,550},{651,549},{654,548}},
            {{623,594},{627,594},{631,595},{635,595},{645,595},{649,595},{653,595},{657,595}},
            {{444,623},{444,627},{444,631},{444,635},{443,644},{443,648},{443,652},{443,656}}
        };
        static constexpr const char* names[]={"Fuerza corporal","Lucha mental","Asesino","A distancia","Armamento","Magia negra","Dragón","Curación"};
        static constexpr const char* maps[]={"metin2_map_a1","metin2_map_b1","metin2_map_c1"};
        static constexpr const char* cities[]={"Yongan","Joan","Pyungmoo"};
        const auto& w=game.World();
        if(!CanVisitTeacher()||branch>1)return {};
        const unsigned region=w.empire-1,slot=(w.race%4)*2+branch;
        return {20300+20*region+slot,xy[region][slot][0],xy[region][slot][1],names[slot],maps[region],cities[region]};
    }
    Rect TeacherRect(unsigned branch)const{
        const auto r=MenuWindowRect();
        return {r.x+44+branch*314,r.y+284,298,64};
    }
    void VisitTeacher(unsigned branch){
        const auto t=TeacherFor(branch);
        if(!skillsOpen||!t.race||NpcModal()||DeathModal())return;
        if(terrainScene.Center().mapName!=t.map){
            skillMessage=std::string("Busca al maestro en ")+t.city;
            return;
        }
        std::uint32_t vid=0;
        double best=1e9;
        for(const auto& pair:game.Actors()){
            const auto& actor=pair.second;
            if(actor.type!=1||actor.dead||actor.race!=t.race)continue;
            const double distance=std::hypot(double(actor.x)-GlobalX(),double(actor.y)-GlobalY());
            if(distance<best){best=distance;vid=actor.vid;}
        }
        if(vid&&actorRaces.count(t.race)){
            if(game.Target().requestedVid!=vid&&!game.SendTarget(vid)){
                skillMessage="Espera un momento y vuelve a intentarlo";return;
            }
            CloseSkills();
            SyncTargetView();
            TalkToNpc();
            return;
        }
        // Outside the server's visibility radius, guide to the plaza only.
        // Never click an actor based on coordinates or send a dialogue choice.
        CancelQuestTravel();
        for(const float delta:{200.f,-200.f,300.f,-300.f}){
            if(StartRoute({t.x*100.f,t.y*100.f+delta},true)){
                CloseSkills();
                movementMessage="Al llegar, vuelve a pulsar el maestro en Habilidades";
                return;
            }
        }
        skillMessage="Acércate a las coordenadas del maestro e inténtalo de nuevo";
    }
    void DrawTeachers(d3dlite::Device& dev,Rect r)const{
        const float cx=r.x+r.w/2;
        Text(dev,"Maestros de doctrina",cx,r.y+167,.96f,0xffffdf9e);
        Ornament(dev,cx,r.y+193,280);
        Text(dev,"Elige a quién visitar",cx,r.y+230,.73f,0xffc0ead8);
        for(unsigned branch=0;branch<2;++branch){
            const auto t=TeacherFor(branch);
            const auto box=TeacherRect(branch);
            const float x=box.x+box.w/2;
            Text(dev,std::string(t.city)+"  ·  "+std::to_string(t.x)+", "+std::to_string(t.y),x,r.y+269,.61f);
            PillButton(dev,box,t.name,skillPressed==30+int(branch),skillFocus==int(branch),true,.77f);
        }
        Text(dev,"Hablar con el maestro no cambia tu doctrina.",cx,r.y+387,.65f);
        Text(dev,"Confirma tu elección en el diálogo.",cx,r.y+415,.65f);
    }
    void MoveSkillFocus(int direction){
        if(CanVisitTeacher()){skillFocus=(skillFocus+direction+3)%3;return;}
        const int close=int(SkillRows())*2;
        do {
            skillFocus=(skillFocus+direction+close+1)%(close+1);
        }while(skillFocus!=close&&skillFocus%2==0&&!SkillPlayable(SkillId(skillFocus/2)));
    }
    bool SkillShortcutVisible(unsigned slot)const{
        const auto id=SkillId(slot);
        return SkillPlayable(id)&&game.Skills().ready&&game.Skills().levels[id].level>0;
    }
    Rect SkillTouchRect(unsigned slot)const{return LogicalBox(MobileLayout().skills[slot]);}
    void OpenSkills(){
        CancelDarkAuraAim();
        game.CancelOffensiveSkill();CancelMobileControls();CancelCombat();CancelNpcApproach();CancelLootApproach();StopMovement();
        characterOpen=false;skillsOpen=true;skillPressed=0;skillFocus=-1;MoveSkillFocus(1);awaitingTrainingResult=false;skillMessage.clear();Report();WorldReport();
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
        const auto supportSelection=rule->allyRange&&selected&&m2::net::IsPlayerActor(*selected)?selected->vid:0;
        if(rule->allyRange&&selected&&m2::net::IsPlayerActor(*selected)){
            const auto tell=[this](const char* message){
                skillMessage=movementMessage=message;WorldReport();Report();return false;
            };
            if(game.Target().vid!=selected->vid)return tell("Esperando al objetivo");
            if(m2::net::IsSupportAlly(game.World(),*selected)){
                if(!game.CanSupportTarget(id,selected->vid))return tell("Acércate al aliado");
                const auto target=game.SampleActor(*selected);
                ally=selected->vid;
                castHeading=std::atan2(target.x-GlobalX(),target.y-GlobalY())*180.f/3.141592654f;
                if(castHeading<0)castHeading+=360.f;
            }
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
        const bool sent=supportSelection?game.UseSupportSkill(id,supportSelection,ally?castHeading:heading):game.UseSelfSkill(id,heading);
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
        if(CanVisitTeacher())for(unsigned b=0;b<2;++b)if(Inside(TeacherRect(b),x,y))return 30+int(b);
        for(unsigned i=0;i<SkillRows();++i){
            if(SkillPlayable(SkillId(i))&&Inside(SkillUseRect(i),x,y))return 10+i;
            if(Inside(SkillTrainRect(i),x,y))return 20+i;
        }
        return 0;
    }
    void ActivateSkillControl(int id){
        if(id==30||id==31){VisitTeacher(unsigned(id-30));return;}
        if(id==1){CloseSkills();return;}
        if(id==2){CloseSkills();OpenCharacter();return;}
        if(id==3)return;
        if(id==4){CloseSkills();OpenJournal(true);return;}
        if(id>=10&&id<10+int(SkillRows())){awaitingTrainingResult=false;UseSkillSlot(id-10);return;}
        if(id>=20&&id<20+int(SkillRows())){const auto skill=SkillId(id-20);
            if(!SkillPlayable(skill))return;
            if(game.Skills().pending)return;
            trainingConfirmationsBefore=game.Skills().trainingConfirmed;
            awaitingTrainingResult=game.UpgradeSkill(skill);
            skillMessage=awaitingTrainingResult?"":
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
    mutable m2::effects::AuraBatch<Vertex> auraBatch;
    bool batchingAuras=false;
    void FlushAuraRings(d3dlite::Device& dev)const{
        const auto& vertices=auraBatch.Data();
        if(vertices.empty())return;
        dev.SetTexture(0,0);
        dev.DrawPrimitiveUP(d3dlite::D3DPT_TRIANGLESTRIP,static_cast<unsigned>(vertices.size()-2),vertices.data(),sizeof(Vertex));
        auraBatch.Clear();
    }
    bool DrawBuffRing(d3dlite::Device& dev,const std::array<float,3>& center,float radius,float thickness,
                      std::uint32_t color,unsigned lobes=0,float phase=0)const{
        const bool added=auraBatch.Ring([&](float dx,float dy,Vertex& v){
            float x=0,y=0;
            if(!m2::world::ProjectTerrain(terrainView.WorldToClip(),center[0]+dx,center[1]+dy,center[2],x,y))return false;
            v={x*width,y*height,0,1,0,0,0};
            return true;
        },radius,thickness,color,lobes,phase);
        if(!batchingAuras)FlushAuraRings(dev);
        return added;
    }
    static unsigned SupportBit(unsigned id){
        using namespace m2::net;
        switch(id){
        case BlessingSkillId:return 1;
        case ReflectSkillId:return 2;
        case DragonAidSkillId:return 4;
        case SwiftSkillId:return 8;
        case AttackBuffSkillId:return 16;
        default:return 0;
        }
    }
    void DrawWeaponAura(d3dlite::Device& dev,const LocalRenderPose& pose,const m2::model::Matrix4& hand,
                        float pulse,std::uint32_t color)const{
        const float angle=pose.heading*3.141592654f/180.f,c=std::cos(angle),s=std::sin(angle);
        const float x=pose.position[0]+c*hand[12]-s*hand[13],y=pose.position[1]+s*hand[12]+c*hand[13];
        DrawBuffRing(dev,{x,y,pose.position[2]+hand[14]},18.f+pulse*4.f,7.f,color);
    }
    struct AuraCandidate {const FrameActor* item;std::uint32_t auras;unsigned buff;float distance;};
    std::vector<AuraCandidate> auraCandidates;
    void DrawRemoteSkillAuras(d3dlite::Device& dev,const m2::world::CollisionVec& eye){
        using namespace m2::net;
        if(game.GetState()!=GameState::World||!terrainScene.Ready())return;
        auto& candidates=auraCandidates;
        candidates.clear();
        for(const auto* item:visiblePlayers){
            const auto& actor=*item->actor;
            const auto* buff=ActiveRemoteBuff(actor,frameActorTime);
            const auto auras=(actor.affects[0]||actor.affects[1])?RemoteSkillAuraMask(actor):0u;
            // Casting motion belongs to the caster. These five status flags
            // belong to the recipient and persist after the animation ends.
            if(!auras&&(!buff||OriginalClassSkillMotion(buff->id)))continue;
            const auto distance=item->placement->distance;
            if(distance<=1800.f)candidates.push_back({item,auras,buff&&!OriginalClassSkillMotion(buff->id)?buff->id:0u,distance});
        }
        std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){
            return a.distance==b.distance?a.item->actor->vid<b.item->actor->vid:a.distance<b.distance;
        });
        if(candidates.empty())return;
        batchingAuras=true;
        const float pulse=std::sin(float(frameActorSeconds)*4.f);
        unsigned rings=0,pulses=0,casts=0;
        for(const auto& entry:candidates){
            const auto& item=*entry.item;
            const auto& actor=*item.actor;
            const auto& placement=*item.placement;
            if(WorldRayBlocked(eye,{placement.x,-placement.y,*item.ground+100.f}))continue;
            const auto& render=frameActorRenders[*item.renderIndex];
            const auto& pose=render.body;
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
            unsigned bodyRings=0;
            for(unsigned i=0;i<RemoteSkillAuras.size();++i){
                if(!(entry.auras&(std::uint32_t(1)<<i)))continue;
                const auto id=RemoteSkillAuras[i].skill;
                const unsigned support=SupportBit(id);
                if(!support&&OriginalClassSkillMotion(id))continue;
                const auto color=AuraColor(id);
                const auto started=actor.auraPulseStartedMs[i];
                if(pulses<16&&(actor.auraPulseMask&(std::uint32_t(1)<<i))&&
                   std::uint32_t(frameActorTime-started)<SkillAuraPulseDurationMs){
                    DrawBuffPulse(dev,id,pose.position,started);
                    ++pulses;
                }
                if(support){
                    // Broken rotating halo and a narrow counter-rotating rim.
                    // Use separate heights for stacked enchantments.
                    const float phase=float(frameActorSeconds)*2.4f+float(actor.vid%13);
                    const float radius=42.f+3.f*pulse+float(bodyRings%3)*6.f;
                    const auto& p=pose.position;
                    const float h=p[2]+18.f+bodyRings*14.f;
                    if(!DrawBuffRing(dev,{p[0],p[1],h},radius,13.f,0xeb000000u|color,
                                     support==8?4u:3u,phase))continue;
                    DrawBuffRing(dev,{p[0],p[1],h+3.f},radius-8.f,5.f,0xa9000000u|color,2,-phase);
                    remoteSupportMask|=support;
                    ++bodyRings;
                }else if(id==4){
                    if(!render.weapon.count)continue;
                    DrawWeaponAura(dev,pose,render.weapon.hands.front(),pulse,0xa0000000|color);
                }else{
                    const bool shield=id==19;
                    const float height=(shield?48.f:18.f)+bodyRings*14.f;
                    const float radius=(shield?74.f:56.f)+pulse*5.f;
                    DrawBuffRing(dev,{pose.position[0],pose.position[1],pose.position[2]+height},radius,8.f,0x72000000|color);
                    ++bodyRings;
                }
                if(++rings>=32)break;
            }
            if(rings>=32)break;
        }
        remoteAuraRings=rings;
        remoteAuraBatches=auraBatch.Data().empty()?0u:1u;
        batchingAuras=false;
        FlushAuraRings(dev);
        candidates.clear();
    }
    std::string SkillIconKey(unsigned id)const{
        auto key="skill_"+std::to_string(id);
        const unsigned grade=game.Skills().levels[id].master;
        if(grade&&game.World().race%4<=1)key+="_g"+std::to_string(std::min(grade,2u)+1);
        return key;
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
            RoundControl(dev,SkillIconKey(id),r,tint,touchControls.SkillHeld(i));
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
            JewelGauge(dev,mana,Resource::Mana,points[8]>0?double(points[7])/points[8]:0.);
            HudValueText(dev,"Maná "+std::to_string(points[7])+" / "+std::to_string(points[8]),mana,.56f);
        }
        const bool spare=points[28]>0;
        UiField(dev,{r.x+r.w-224,r.y+86,200,32},spare);
        Text(dev,"Puntos de habilidad: "+std::to_string(points[28]),r.x+r.w-124,r.y+108,.56f,spare?0xffffe2a0:0xffd8cba8);
        if(CanVisitTeacher())DrawTeachers(dev,r);
        else if(!SkillRows()){
            const float cx=r.x+r.w/2;
            Medal(dev,{cx-37,r.y+154,74,74},0);
            Insignia(dev,{cx-21,r.y+170,42,42},3);
            Text(dev,game.World().skillGroup?"Habilidades en preparación":"Elige una doctrina",cx,r.y+264,.96f,0xffffd995);
            Text(dev,game.World().skillGroup?"Tu doctrina todavía no está disponible en móvil.":
                 "Alcanza el nivel 5 para visitar a los maestros de tu clase.",cx,r.y+301,.65f);
            Ornament(dev,cx,r.y+328,290);
        }
        else for(unsigned i=0;i<SkillRows();++i){
            const auto id=SkillId(i);const float y=SkillRowY(i),h=SkillRowHeight();
            const auto l=game.Skills().levels[id];
            const bool toggle=ToggleSkillActive(id);
            const bool active=toggle||game.SkillActiveMs(id)!=0,cooling=!toggle&&game.SkillCooldownMs(id)!=0;
            UiPanel(dev,{r.x+24,y,r.w-48,h},12,0xb0080605,active?0xc0a8dfa0:0x70b39560);
            const float icon=std::min(60.f,h-12);
            const Rect slot{r.x+36,y+(h-icon)/2,icon,icon};
            DrawSprite(dev,"slot",slot);
            DrawSprite(dev,SkillIconKey(id),{slot.x+4,slot.y+4,slot.w-8,slot.h-8},l.level?(cooling?0xff8a8a8a:0xffffffff):0xff707070);
            const float tx=r.x+48+icon;
            const auto* description=ShamanSupportDescription(id);
            const bool playable=SkillPlayable(id),compact=h<50;
            const auto* offensive=m2::net::OffensiveSkillRule(id);
            std::string title=SkillName(id);
            if(offensive&&offensive->delivery==m2::net::OffensiveDelivery::Projectile){
                const double range=m2::net::SkillTargetRange(game.World(),offensive->castRange);
                title+=offensive->arrows?" · Flecha":" · Proyectil";
                if(range>0)title+=" · "+std::to_string(int(std::round(range/100.)))+" m";
            }
            left(title,tx,y+h/2-(description?16:compact?3:4),std::min(compact?.58f:.66f,(r.w-tx+r.x-340)/std::max(1.f,TextWidth(title))),0xfffff0d0);
            const auto* effect=game.SkillEffect(id);
            const std::string cost=toggle&&effect?"Maná/s "+std::to_string(effect->manaPerSecond):
                "Maná "+std::to_string(SkillManaCost(id,l.level));
            const std::string detail="Nivel "+std::to_string(l.level)+" · "+
                (playable?cost+" · "+SkillState(id):"Uso en combate pendiente");
            const float available=r.w-tx+r.x-340;
            left(detail,tx,y+h/2+(description?3:compact?13:20),std::min(compact?.46f:.5f,available/std::max(1.f,TextWidth(detail))),active?0xffa8dfa0:0xffd8cba8);
            if(description)left(description,tx,y+h/2+20,std::min(.49f,available/std::max(1.f,TextWidth(description))),0xffd8cba8);
            if(playable)
                PillButton(dev,SkillUseRect(i),toggle?"Desactivar":"Usar",skillPressed==10+int(i),skillFocus==int(i)*2,l.level>0&&!game.Skills().pending);
            PillButton(dev,SkillTrainRect(i),l.master?"Libros (PC)":"Mejorar +1",skillPressed==20+int(i),skillFocus==int(i)*2+1,!l.master&&spare);
        }
        const auto& server=game.Skills();
        if(awaitingTrainingResult&&!server.pending){
            skillMessage=server.trainingConfirmed>trainingConfirmationsBefore?
                "Habilidad mejorada":"Mejora sin confirmar";
            awaitingTrainingResult=false;
        }
        Text(dev,server.pending?"Esperando al servidor...":skillMessage,r.x+r.w/2,r.y+r.h-22,.56f,0xffffcf9a);
    }
    void SkillDiagnostics(std::ostringstream& out,bool geometry)const{
        if(geometry){const auto button=SkillsButtonRect();out<<",\"skills_button\":["<<originX+button.x*scale<<','<<originY+button.y*scale<<','<<button.w*scale<<','<<button.h*scale<<']';
            for(unsigned i=0;i<m2::input::MaxSkillShortcuts;++i){for(const auto& row:std::vector<std::pair<std::string,Rect>>{{"skill_touch",SkillTouchRect(i)},{"skill_use",SkillUseRect(i)},{"skill_train",SkillTrainRect(i)}}){const auto r=row.second;out<<",\""<<row.first<<i<<"\":["<<originX+r.x*scale<<','<<originY+r.y*scale<<','<<r.w*scale<<','<<r.h*scale<<']';}}
            const auto emit=[&](const std::string& key,Rect box){
                out<<",\""<<key<<"\":["<<originX+box.x*scale<<','<<originY+box.y*scale<<','<<box.w*scale<<','<<box.h*scale<<']';
            };
            for(int i=0;i<2;++i)emit("skill_teacher"+std::to_string(i),TeacherRect(i));
            for(int i=0;i<6;++i)emit("npc_choice"+std::to_string(i),DialogueChoiceRect(i));
            emit("npc_continue",NpcNextRect());
            const auto r=SkillsCloseRect();out<<",\"skills_close\":["<<originX+r.x*scale<<','<<originY+r.y*scale<<','<<r.w*scale<<','<<r.h*scale<<']';return;}
        out<<",\"doctrine_slots\":[";
        for(unsigned i=0;i<SkillRows();++i){
            const auto id=SkillId(i);
            if(i)out<<',';
            out<<"{\"id\":"<<id<<",\"level\":"<<unsigned(game.Skills().levels[id].level)
               <<",\"cooldown_ms\":"<<game.SkillCooldownMs(id)<<'}';
        }
        out<<']';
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
