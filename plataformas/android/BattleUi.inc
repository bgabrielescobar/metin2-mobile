    using RiderStyle=m2::input::SwordStyle;
    static constexpr std::array<RiderStyle,5> MountedStyles{
        RiderStyle::MountedOne,RiderStyle::MountedTwo,RiderStyle::MountedDual,RiderStyle::MountedBell,RiderStyle::MountedFan};
    static std::string AttackClip(m2::input::SwordStyle style,unsigned step) {
        if(m2::input::MountedStyle(style)){
            const char* kind=style==RiderStyle::MountedTwo?"twohand_sword":
                style==RiderStyle::MountedDual?"dualhand_sword":style==RiderStyle::MountedBell?"bell":
                style==RiderStyle::MountedFan?"fan":"onehand_sword";
            return std::string("attack_ride_")+kind+"_"+std::to_string(step+1);
        }
        std::string name=style==m2::input::SwordStyle::TwoHand?"attack_twohand":
                         style==m2::input::SwordStyle::DualHand?"attack_dagger":"attack";
        return step?name+std::to_string(step+1):name;
    }
    bool LoadBattleMode(const rapidjson::Value& races,const rapidjson::Value& items,m2::input::SwordStyle style,
                        std::set<std::uint32_t>& weapons) {
        const bool twoHand=style==m2::input::SwordStyle::TwoHand;
        if(!races.IsObject()||races.MemberCount()!=2||!items.IsArray()||items.Empty()||items.Size()>20000)return false;
        for(unsigned race:{0u,4u}){
            const auto name=std::to_string(race);
            if(!races.HasMember(name.c_str()))return false;
            const auto& clips=races[name.c_str()];
            if(!clips.IsObject()||clips.MemberCount()!=(twoHand?4:5)||(!twoHand&&!clips.HasMember("dead")))return false;
            for(unsigned step=0;step<4;++step){
                const auto clip=AttackClip(style,step);
                if(!clips.HasMember(clip.c_str())||!clips[clip.c_str()].IsObject())return false;
                const auto& timing=clips[clip.c_str()];
                const auto& ref=m2::input::SwordComboForRace(race,style)[step];
                const char* keys[]={"duration","impact","pre","direct","limit"};
                const double values[]={ref.duration,ref.impact,ref.preInput,ref.directInput,ref.inputLimit};
                for(unsigned k=0;k<5;++k){
                    if(!timing.HasMember(keys[k])||!timing[keys[k]].IsNumber()||
                       !std::isfinite(timing[keys[k]].GetDouble())||std::abs(timing[keys[k]].GetDouble()-values[k])>.00001)return false;
                }
            }
        }
        weapons.clear();
        for(const auto& item:items.GetArray()){
            if(!item.IsUint()||!item.GetUint()||!weapons.insert(item.GetUint()).second)return false;
        }
        return true;
    }
    bool LoadBattleCatalog(){
        std::vector<std::uint8_t> bytes;
        if(!AssetBytes("battle/manifest.json",bytes,battleError,256*1024))return false;
        rapidjson::Document d;
        d.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(d.HasParseError()||!d.IsObject()||!d.HasMember("format")||!d["format"].IsString()||
           std::string(d["format"].GetString())!="m2battle-v3"||
           !d.HasMember("races")||!d.HasMember("swords")||!d.HasMember("twohand")||!d.HasMember("greatswords"))return false;
        using m2::input::SwordStyle;
        if(!LoadBattleMode(d["races"],d["swords"],SwordStyle::OneHand,battleSwords)||
           !LoadBattleMode(d["twohand"],d["greatswords"],SwordStyle::TwoHand,battleGreatswords))return false;
        for(const auto vnum:battleGreatswords)if(battleSwords.count(vnum))return false;
        battleSha=Hash(bytes.data(),bytes.size());
        return true;
    }
    static bool ReadBattleClip(AAssetManager* manager,unsigned race,const std::string& clip,const char* folder,double duration,
                               m2::model::BoneAnimation& bones,m2::model::AttachmentPose& hands,std::string& error,
                               const std::atomic_bool* cancelled){
        const auto base=std::string(folder)+"/race"+std::to_string(race)+"/"+clip;
        std::vector<std::uint8_t> bytes;
        if(std::string(folder)=="ninja-bow"){
            m2::model::LocalPoseAnimation local;
            if(!ReadAssetBytes(manager,base+".m2local",bytes,error,8*1024*1024,cancelled)||
               !m2::model::DecodeLocalPose(bytes.data(),bytes.size(),local,error))return false;
            if(local.oneShot!=(clip=="attack_bow")){error="Modo de reproducción original de arco incompatible";return false;}
            if(!m2::model::RebuildLocalPose(local,bones,hands,error,cancelled))return false;
        }else if(!ReadAssetBytes(manager,base+".m2bones",bytes,error,8*1024*1024,cancelled)||!m2::model::DecodeBoneAnimation(bytes.data(),bytes.size(),bones,error,cancelled)||
                 !ReadAssetBytes(manager,base+".m2attach",bytes,error,128032,cancelled)||!m2::model::DecodeAttachment(bytes.data(),bytes.size(),hands,error))return false;
        if(bones.frames!=hands.frames||std::abs(bones.duration-hands.duration)>.00001f||
           std::abs(bones.fps-hands.fps)>.00001f||(duration&&std::abs(bones.duration-duration)>.00001)){
            error="El arma no coincide con la animación de combate original";
            return false;
        }
        return true;
    }
    bool ReadBattleClip(unsigned race,const std::string& clip,const char* folder,double duration,
                        m2::model::BoneAnimation& bones,m2::model::AttachmentPose& hands,std::string& error){
        return ReadBattleClip(activity?activity->assetManager:nullptr,race,clip,folder,duration,bones,hands,error,nullptr);
    }
    static const char* OriginalClassSkillFolder(unsigned job){
        return job==2?"sura-skills":"ninja-shaman-skills";
    }
    static bool ReadLocalBattleClips(AAssetManager* manager,unsigned race,const std::array<double,2>& bowDurations,
                                     BattleBones& battleBones,WeaponTracks& weaponTracks,std::string& error,
                                     const std::atomic_bool& cancelled){
        const auto loadClip=[&](const std::string& clip,const char* folder,double duration=0){
            m2::model::BoneAnimation bones;
            m2::model::AttachmentPose hands;
            if(!ReadBattleClip(manager,race,clip,folder,duration,bones,hands,error,&cancelled))return false;
            battleBones.emplace(clip,std::make_shared<const m2::model::BoneAnimation>(std::move(bones)));
            weaponTracks.emplace(clip,std::move(hands));
            return true;
        };
        const auto loadClass=[&](const auto& skills){
            const auto* folder=OriginalClassSkillFolder(race%4);
            for(const auto& [id,icon]:skills){
                const auto* clip=OriginalClassSkillMotion(id);
                if(!clip||(!battleBones.count(clip)&&!loadClip(clip,folder)))return false;
            }
            return true;
        };
        for(auto style:MountedStyles)if(m2::input::SupportsSwordCombo(race,style)){
            const auto& timing=m2::input::SwordComboForRace(race,style);
            for(unsigned i=0;i<m2::input::ComboLength(style);++i)
                if(!loadClip(AttackClip(style,i),"mounted",timing[i].duration))return false;
        }
        if(race<8)switch(race%4){
        case 1:{
            if(!loadClip("attack_bow","ninja-bow",m2::input::NinjaBowDuration))return false;
            for(const auto* clip:m2::model::BowLocomotionClips)if(!loadClip(clip,"ninja-bow"))return false;
            for(unsigned i=0;i<2;++i)if(std::abs(bowDurations[i]-battleBones.at(i?"run_bow":"walk_bow")->duration)>.00001)return false;
            const auto& daggers=m2::input::NinjaDaggerMotionsForRace(race);
            for(unsigned step=0;step<daggers.size();++step)
                if(!loadClip(AttackClip(m2::input::SwordStyle::DualHand,step),"ninja-dagger-battle",daggers[step].duration))return false;
            for(unsigned step=0;step<m2::input::NinjaSwordMotions.size();++step)
                if(!loadClip(AttackClip(m2::input::SwordStyle::OneHand,step),"ninja-sword-battle",
                    step<4?m2::input::SwordComboForRace(race)[step].duration:m2::input::NinjaSwordMotions[step].duration))return false;
            return loadClass(NinjaSkillIcons);
        }
        case 2:{
            const auto& timings=m2::input::SwordComboForRace(race);
            for(unsigned step=0;step<timings.size();++step)
                if(!loadClip(AttackClip(m2::input::SwordStyle::OneHand,step),"sura-battle",timings[step].duration))return false;
            return loadClass(SuraSkillIcons)&&loadClip("dark_summon","sura-skills")&&loadClip("dark_aura","sura-skills");
        }
        case 3:return loadClass(ShamanSkillIcons);
        }
        if(race!=0&&race!=4)return true;
        using m2::input::SwordStyle;
        for(auto style:{SwordStyle::OneHand,SwordStyle::TwoHand}){
            const auto& timings=m2::input::SwordComboForRace(race,style);
            for(unsigned step=0;step<timings.size();++step){
                if(!loadClip(AttackClip(style,step),"battle",timings[step].duration))return false;
            }
        }
        for(const auto* clip:{"geomgyeong","jeongwi","cheongeun"})if(!loadClip(clip,"skills"))return false;
        return loadClip("dead","battle")&&loadClip("samyeon","offensive",1.333333)&&loadClip("tanhwan","offensive",.8)&&loadClip("palbang","offensive")&&loadClip("gigongcham","offensive")&&loadClip("gyeoksan","offensive")&&loadClip("daejin","offensive")&&loadClip("geompung","offensive",1.4);
    }
    m2::input::SwordStyle BattleStyle()const {
        if(m2::net::IsHorseMount(game.World().mountVnum)){
            if(IsShaman())return shamanFans.count(weaponVnum)?RiderStyle::MountedFan:RiderStyle::MountedBell;
            if(NinjaDaggersEquipped())return RiderStyle::MountedDual;
            return battleGreatswords.count(weaponVnum)?m2::input::SwordStyle::MountedTwo:m2::input::SwordStyle::MountedOne;
        }
        if(NinjaDaggersEquipped())return m2::input::SwordStyle::DualHand;
        return battleGreatswords.count(weaponVnum)?m2::input::SwordStyle::TwoHand:m2::input::SwordStyle::OneHand;
    }
    bool WarriorSwordEquipped()const {
        return (modelRace==0||modelRace==4)&&LocalWeaponEquipped()&&
            (battleSwords.count(weaponVnum)||battleGreatswords.count(weaponVnum));
    }
    bool IsNinja()const{return modelRace==1||modelRace==5;}
    bool NinjaBowSelected()const{return IsNinja()&&weaponHands==2;}
    double BasicAttackReach()const{
        return NinjaBowSelected()?m2::net::BasicBowReach:m2::input::FreeSwordReach(BattleStyle());
    }
    // Approaches stop at ~80% of the reach (90% for the bow), leaving margin
    // for the monster's own movement before the first hit lands.
    double ApproachStopReach()const{
        return BasicAttackReach()*(NinjaBowSelected()?.9:.78);
    }
    static constexpr double AttackApproachMaxDistance=1800.;
    unsigned approachAttacks=0,approachAttackStarts=0;
    bool EnemyWithinSwordReach()const{
        const auto& map=terrainScene.Center();
        const double reach=m2::input::FreeSwordReach(BattleStyle());
        for(const auto& [vid,actor]:game.Actors()){
            if(!m2::net::IsBasicAttackEnemy(actor))continue;
            const auto pose=game.SampleActor(actor);
            if(std::hypot(double(pose.x-map.baseX-localPosition.x),double(pose.y-map.baseY-localPosition.y))<=reach)return true;
        }
        return false;
    }
    // PC behaviour: attacking a selected enemy that is out of reach (or behind
    // an obstacle) runs to a clear spot next to it and attacks on arrival.
    bool ApproachToAttack(){
        if(targetApproach.vid){
            const auto* target=SelectedActor();
            if(!target||target->vid!=targetApproach.vid)return false;
            targetApproach.attackOnArrival=true;
            return true;
        }
        const auto axis=touchControls.Axis();
        if(std::hypot(axis[0],axis[1])>.0001f||!CanApproachTarget())return false;
        const auto* target=SelectedActor();
        const auto pose=game.SampleActor(*target);
        const auto& cell=terrainScene.Center();
        const double distance=std::hypot(double(pose.x-cell.baseX-localPosition.x),double(pose.y-cell.baseY-localPosition.y));
        if(distance>AttackApproachMaxDistance||BasicTargetInReach(pose))return false;
        ApproachSelectedTarget(true);
        if(!targetApproach.vid)return false;
        targetApproach.attackOnArrival=true;
        ++approachAttackStarts;
        movementMessage="Acercándote para atacar";
        WorldReport();
        return true;
    }
    bool SwordShouldApproach()const{
        const auto* target=SelectedActor();
        if(!target||!m2::net::IsAttackableMeleeTarget(*target,game.Target()))return false;
        if(targetApproach.vid)return true;
        const auto pose=game.SampleActor(*target);
        if(BasicTargetInReach(pose))return false;
        const auto axis=touchControls.Axis();
        if(std::hypot(axis[0],axis[1])>.0001f)return false;
        // A nearby bystander must not intercept an assisted approach.
        return combatAimAssist||!EnemyWithinSwordReach();
    }
    bool IsSura()const{return m2::input::IsSuraSwordRace(modelRace);}
    bool IsShaman()const{return modelRace==3||modelRace==7;}
    bool NinjaSwordEquipped()const{
        return IsNinja()&&LocalWeaponEquipped()&&weaponHands==1&&battleSwords.count(weaponVnum);
    }
    bool NinjaDaggersEquipped()const{
        return IsNinja()&&LocalWeaponEquipped()&&weaponHands==3;
    }
    bool NinjaMeleeEquipped()const{return NinjaSwordEquipped()||NinjaDaggersEquipped();}
    bool UsesTargetedBasicAttack()const{return !game.World().mountVnum&&((IsNinja()&&!NinjaMeleeEquipped())||IsShaman());}
    bool TargetedBasicWeaponEquipped()const{
        if(!IsNinja()&&!IsShaman()&&!IsSura())return false;
        if(!LocalWeaponEquipped())return false;
        if(IsNinja())return weaponHands==3||NinjaBowSelected()||NinjaSwordEquipped();
        return weaponHands==1&&(IsShaman()?shamanWeapons.count(weaponVnum):battleSwords.count(weaponVnum));
    }
    bool BasicAttackWeaponEquipped()const{return WarriorSwordEquipped()||TargetedBasicWeaponEquipped();}
    bool BattleReady()const {
        if(game.World().mountVnum&&(m2::net::IsBeginnerHorse(game.World().mountVnum)||
           !m2::net::IsHorseMount(game.World().mountVnum)||!actorView.HasModel(MountedKey())||
           game.World().appearanceRace!=modelRace))return false;
        if(!battleError.empty())return false;
        if((IsSura()||IsNinja()||IsShaman())?(!TargetedBasicWeaponEquipped()||(IsNinja()&&!NinjaMeleeEquipped())||(IsShaman()&&!game.World().mountVnum)||game.World().appearanceRace!=modelRace):
                     (!WarriorSwordEquipped()||!characterView.HasAnimation("dead")))return false;
        const auto style=BattleStyle();
        for(unsigned step=0;step<m2::input::ComboLength(style);++step)if(!characterView.HasAnimation(AttackClip(style,step)))return false;
        return true;
    }
    bool SwordSkillReady(const char* clip)const {
        return WarriorSwordEquipped()&&characterView.HasAnimation(clip)&&weaponTracks.count(clip)&&
            battleError.empty();
    }
    void CancelCombat(){
        CancelOffensiveApproach();
        game.CancelMeleeCombo();
        CancelBowWindup();
        strikePreferredVid=0;
        targetedSlashStarted.reset();
        targetedAttackHold={};
        if(strikeAdvancePending){
            localPosition=strikeOrigin;localHeight=strikeOriginHeight;strikeAdvancePending=false;
        }
        if(strike.Active()){
            ++strikesCancelled;strike.Cancel();
            if(characterView.CurrentAnimation().rfind("attack",0)==0)characterView.SetAnimation("idle",modelSeconds);
        }
        attackPressed=false;
    }
    bool StrikeEligible()const {return ManualEligible(true)&&BattleReady();}
    std::uint32_t FaceFreeAttack(m2::input::SwordStyle style){
        const auto axis=touchControls.Axis();
        auto direction=m2::input::CameraRelativeAxis(axis,camera.ViewPose().yaw);
        std::uint32_t preferredVid=0;
        if(std::hypot(axis[0],axis[1])<=.0001f){
            if(!combatAimAssist)return 0;
            const auto* target=SelectedActor();
            if(!target||!m2::net::IsBasicAttackEnemy(*target))return 0;
            const auto pose=game.SampleActor(*target);
            const auto& map=terrainScene.Center();
            const float x=pose.x-map.baseX,y=pose.y-map.baseY;
            const float dx=x-localPosition.x,dy=y-localPosition.y;
            const double distance=std::hypot(double(dx),double(dy));
            if(distance<=.0001||distance>300.)return 0;
            const float angle=heading*3.141592654f/180.f;
            const bool inFront=dx*std::sin(angle)+dy*std::cos(angle)>0;
            const bool confirmed=m2::net::IsAttackableMeleeTarget(*target,game.Target());
            if(!inFront&&(distance>m2::input::FreeSwordReach(style)||!confirmed))return 0;
            float ground=pose.z;
            if(!WorldHeight(x,y,ground)||CombatTargetLineBlocked(x,y,ground))return 0;
            direction={dx,dy};
            if(confirmed)preferredVid=target->vid;
        }
        heading=std::atan2(direction[0],direction[1])*180.f/3.141592654f;
        if(heading<0)heading+=360.f;
        return preferredVid;
    }
    void StartStrikePose(double blend){
        strikeModelStarted=modelSeconds;strikeWallStarted=std::chrono::steady_clock::now();
        strikeOrigin=localPosition;strikeOriginHeight=localHeight;
        strikeAdvanceFraction=0;strikeAdvancePending=!m2::input::MountedStyle(strikeStyle);
        strikeSpeed=std::clamp(game.World().points[17],50,200)/100.f;
        const auto clip=AttackClip(strikeStyle,strike.Step());
        characterView.SetAnimation(clip,modelSeconds,blend,false);
        StartAnimationSound(clip);
    }
    bool SwingStepFree(m2::world::TerrainPoint to)const{
        if(!terrainScene.Walkable(to.x,to.y)||!CollisionStepFree(localPosition,to))return false;
        const auto& map=terrainScene.Center();
        const float dx=to.x-localPosition.x,dy=to.y-localPosition.y;
        constexpr float contactRadius=80;
        for(const auto& [vid,actor]:game.Actors()){
            if(!m2::net::IsBasicAttackEnemy(actor))continue;
            const auto pose=game.SampleActor(actor);
            const float x=pose.x-map.baseX-localPosition.x,y=pose.y-map.baseY-localPosition.y;
            if(x*dx+y*dy>0&&std::hypot(x-dx,y-dy)<contactRadius)return false;
        }
        return true;
    }
    void AdvanceStrike(double impact){
        if(!strikeAdvancePending)return;
        const auto [side,forward]=m2::input::SwordAdvance(strikeStyle,modelRace)[strike.Step()];
        const float angle=heading*3.141592654f/180.f;
        const float dx=side*std::cos(angle)+forward*std::sin(angle);
        const float dy=forward*std::cos(angle)-side*std::sin(angle);
        const double t=std::clamp(strike.Elapsed(modelSeconds)/impact,0.,1.);
        const double eased=t*t*(3.-2.*t);
        const double maxStep=20./std::hypot(dx,dy);
        while(strikeAdvanceFraction<eased){
            const double next=std::min(eased,strikeAdvanceFraction+maxStep);
            const float part=float(next-strikeAdvanceFraction);
            const m2::world::TerrainPoint to{localPosition.x+dx*part,localPosition.y+dy*part};
            float z=0;
            if(!SwingStepFree(to)||!WorldHeight(to.x,to.y,z)){
                strikeAdvanceFraction=1.;break;
            }
            localPosition=to;localHeight=z;strikeAdvanceFraction=next;
        }
    }
    bool BeginStrike(){
        if(!StrikeEligible()||moving||strike.Active())return false;
        const auto style=BattleStyle();
        strikePreferredVid=FaceFreeAttack(style);
        if(!strike.Start(0,modelSeconds,modelRace,style))return false;
        if(!game.BeginMeleeCombo(0,0,heading,style)){strike.Cancel();return false;}
        strikeWeapon=weaponVnum;strikeStyle=style;
        StartStrikePose(.10);
        ++strikesStarted;comboStageMask|=1;movementMessage.clear();WorldReport();Report();
        return true;
    }
    struct TargetedAttackHold {
        std::uint32_t vid=0,generation=0,weapon=0;
        std::chrono::steady_clock::time_point lastQueued{};
    } targetedAttackHold;
    std::optional<std::uint32_t> targetedSlashStarted;
    float targetedAdvanceDistance=0;
    struct ProjectileTrail {
        std::uint32_t started,duration;
        m2::world::CollisionVec from,to;
    };

    LocalRenderPose LocalAttackRenderPose()const{
        LocalRenderPose pose{ActorPosition(),heading};
        if(NinjaMeleeEquipped()||!targetedSlashStarted||moving)return pose;
        constexpr unsigned peakMs=76,durationMs=245;
        const auto age=std::uint32_t(frameActorTime-*targetedSlashStarted);
        if(age>=durationMs)return pose;
        const float weight=age<peakMs?Ease(float(age)/peakMs):
            Ease(float(durationMs-age)/(durationMs-peakMs));
        const float radians=heading*3.141592654f/180.f;
        pose.position[0]+=std::sin(radians)*targetedAdvanceDistance*weight;
        pose.position[1]-=std::cos(radians)*targetedAdvanceDistance*weight;
        const float twist=IsNinja()?18.f:9.f;
        pose.heading+=twist*weight;
        return pose;
    }

    bool RequestTargetedBasicAttack(){
        const auto tell=[this](const char* message){
            movementMessage=message;
            WorldReport();
            return false;
        };
        if(!TargetedBasicWeaponEquipped()){
            if(IsShaman())return tell("Equipa una campana o un abanico");
            return tell("Equipa una espada, dagas o un arco");
        }
        const bool bow=NinjaBowSelected();
        if(bow&&bowAttack.Active())return false;
        const auto& world=game.World();
        if(bow){
            const auto* arrows=m2::net::FindInventoryItem(game.Inventory(),{1,m2::net::EquippedArrowCell});
            if(!arrows||!arrows->count)return tell("Equipa flechas para disparar");
            if(world.skillGroup==1&&world.points[7]<5)return tell("Necesitas 5 puntos de maná");
        }
        const auto* target=SelectedActor();
        if(!target||!m2::net::IsAttackableMeleeTarget(*target,game.Target()))
            return tell("Selecciona un enemigo para atacar");
        const auto pose=game.SampleActor(*target);
        const auto& cell=terrainScene.Center();
        const float x=pose.x-cell.baseX,y=pose.y-cell.baseY;
        const float dx=x-localPosition.x,dy=y-localPosition.y;
        const float distance=std::hypot(dx,dy);
        if(distance>BasicAttackReach()){
            if(ApproachToAttack())return false;
            return tell("Acércate al enemigo");
        }
        float ground=pose.z;
        if(!WorldHeight(x,y,ground)||CombatTargetLineBlocked(x,y,ground)){
            if(ApproachToAttack())return false;
            return tell("Un obstáculo bloquea el ataque");
        }
        const auto axis=touchControls.Axis();
        const bool steering=std::hypot(axis[0],axis[1])>.0001f;
        const bool assisted=combatAimAssist&&!steering;
        float attackHeading=heading;
        if(steering){
            const auto aim=m2::input::CameraRelativeAxis(axis,camera.ViewPose().yaw);
            attackHeading=std::atan2(aim[0],aim[1])*180.f/3.141592654f;
        }else if(assisted&&distance>.0001f)attackHeading=std::atan2(dx,dy)*180.f/3.141592654f;
        if(attackHeading<0)attackHeading+=360.f;
        if(!assisted){
            const float angle=attackHeading*3.141592654f/180.f;
            const float front=dx*std::sin(angle)+dy*std::cos(angle);
            const float lateral=std::abs(dx*std::cos(angle)-dy*std::sin(angle));
            if(front<0||lateral>front+42.f)return tell("Gira hacia el enemigo");
        }
        CancelQuestTravel();CancelLootApproach();CancelNpcApproach();CancelOffensiveApproach();
        SuspendManualMovement();
        StopMovement();
        const bool queued=bow?BeginLocalBow(target->vid,attackHeading):game.SendMeleeAttack(target->vid);
        if(!queued)return false;
        heading=attackHeading;
        const auto started=m2::net::GameClient::ActorTimeMs();
        if(bow){
            targetedSlashStarted.reset();
        }else{
            targetedSlashStarted=started;
            const float advance=IsNinja()?42.f:24.f;
            targetedAdvanceDistance=std::clamp(distance-90.f,0.f,advance);
            PlayGameSound(8);
        }
        ++strikesStarted;
        movementMessage.clear();WorldReport();Report();
        return true;
    }
    void DrawTargetedBasicSlash(d3dlite::Device& dev,const LocalRenderPose& pose)const{
        if(NinjaMeleeEquipped()||!targetedSlashStarted||!characterView.Ready()||scale<=0)return;
        constexpr unsigned durationMs=200;
        const auto age=std::uint32_t(frameActorTime-*targetedSlashStarted);
        if(age>=durationMs)return;
        float sx=0,sy=0;
        if(!m2::world::ProjectTerrain(terrainView.WorldToClip(),pose.position[0],pose.position[1],pose.position[2]+120.f,sx,sy))return;

        const float t=float(age)/durationMs;
        const float x=sx*width,y=sy*height,stretch=scale*(.65f+t*.55f);
        const bool dual=IsNinja();
        const std::uint32_t tint=dual?0x00b4f5ff:0x00ffdb87;
        const std::uint32_t color=(std::uint32_t(220.f*(1.f-t))<<24)|tint;
        for(unsigned i=0;i<(dual?2u:1u);++i){
            const float side=i?1.f:-1.f;
            const Vertex stroke[]{
                {x-38*stretch,y+side*19*stretch,0,1,tint,0,0},
                {x+8*stretch,y-side*5*stretch,0,1,color,0,0},
                {x+9*stretch,y+side*2*stretch,0,1,color,0,0},
                {x+42*stretch,y-side*21*stretch,0,1,tint,0,0}};
            dev.SetTexture(0,0);
            dev.DrawPrimitiveUP(d3dlite::D3DPT_TRIANGLESTRIP,2,stroke,sizeof(Vertex));
        }
    }
    void DrawProjectileTrail(d3dlite::Device& dev,const ProjectileTrail& flight,std::uint32_t head,
                             std::uint32_t tail,float thickness)const{
        if(scale<=0)return;
        const auto age=std::uint32_t(frameActorTime-flight.started);
        if(age>=flight.duration)return;
        const auto project=[&](float t,float& sx,float& sy){
            const auto coordinate=[&](unsigned axis){
                return flight.from[axis]+(flight.to[axis]-flight.from[axis])*t;
            };
            return m2::world::ProjectTerrain(terrainView.WorldToClip(),coordinate(0),coordinate(1),coordinate(2),sx,sy);
        };
        const float t=float(age)/flight.duration;
        float headX,headY,tailX,tailY;
        if(!project(t,headX,headY)||!project(std::max(0.f,t-.18f),tailX,tailY))return;
        headX*=width;headY*=height;tailX*=width;tailY*=height;
        const float dx=headX-tailX,dy=headY-tailY,length=std::hypot(dx,dy);
        if(length<1.f)return;
        const float nx=-dy*scale/length,ny=dx*scale/length;
        const Vertex stroke[]{
            {tailX,tailY,0,1,tail,0,0},
            {headX+nx*thickness,headY+ny*thickness,0,1,head,0,0},
            {headX-nx*thickness,headY-ny*thickness,0,1,head,0,0}};
        dev.SetTexture(0,0);
        dev.DrawPrimitiveUP(d3dlite::D3DPT_TRIANGLELIST,1,stroke,sizeof(Vertex));
    }
    bool RequestAttack(std::optional<std::int64_t> eventNs=std::nullopt){
        if(!ManualEligible())return false;
        CancelDarkAuraAim();
        if(UsesTargetedBasicAttack())return RequestTargetedBasicAttack();
        if(!BattleReady()){
            movementMessage=IsNinja()?"Equipa una espada o dagas":IsSura()?"Equipa una espada de una mano":"Equipa una espada de una mano o un arma de dos manos del guerrero";
            WorldReport();return false;
        }
        if(strike.Active()){
            bool accepted=false;
            if(eventNs){
                using namespace std::chrono;
                const auto now=steady_clock::now();
                const auto startNs=duration_cast<nanoseconds>(strikeWallStarted.time_since_epoch()).count();
                const auto nowNs=duration_cast<nanoseconds>(now.time_since_epoch()).count();
                const auto tap=m2::input::StrikeTouchTime(*eventNs,startNs,nowNs,strikeModelStarted,strikeSpeed);
                accepted=tap&&strike.Queue(*tap,.13);
                if(qaTerrainControls)__android_log_print(ANDROID_LOG_INFO,"M2Strike",
                    "step=%u tap_ms=%.2f handled_ms=%.2f accepted=%d",strike.Step()+1,
                    tap?strike.Elapsed(*tap)*1000.:-1.,strike.Elapsed(StrikeModelTime(now))*1000.,int(accepted));
            }else accepted=strike.Queue(modelSeconds,.13);
            if(!accepted)return false;
            ++comboInputsQueued;
            // Pump ran before dispatch. Service an already due transition now.
            if(eventNs&&strike.BufferedStepDue(StrikeModelTime(std::chrono::steady_clock::now())))
                UpdateRenderedStrike("touch");
            WorldReport();Report();return true;
        }
        if(SwordShouldApproach()&&ApproachToAttack())return true;
        CancelQuestTravel();CancelLootApproach();CancelNpcApproach();CancelOffensiveApproach();
        SuspendManualMovement();StopMovement();
        return BeginStrike();
    }
    void StartTouchAttack(std::optional<std::int64_t> eventNs=std::nullopt){
        targetedAttackHold={};
        if(!RequestAttack(eventNs)||!UsesTargetedBasicAttack())return;
        if(const auto* target=SelectedActor()){
            targetedAttackHold={target->vid,target->generation,weaponVnum,std::chrono::steady_clock::now()};
        }
    }
    void UpdateTargetedAttackHold(std::chrono::steady_clock::time_point now){
        if(!targetedAttackHold.vid)return;
        const auto* target=SelectedActor();
        if(!touchControls.AttackHeld()||!ManualEligible()||!TargetedBasicWeaponEquipped()||
           weaponVnum!=targetedAttackHold.weapon||!target||target->vid!=targetedAttackHold.vid||
           target->generation!=targetedAttackHold.generation){
            targetedAttackHold={};
            return;
        }
        if(bowAttack.Active())return;
        const auto interval=std::chrono::milliseconds(m2::input::BasicMeleeAttackIntervalMs(game.World().points[17]));
        if(!NinjaBowSelected()&&now-targetedAttackHold.lastQueued<interval)return;
        if(RequestTargetedBasicAttack())targetedAttackHold.lastQueued=std::chrono::steady_clock::now();
        // The target stepped out of reach: follow it and keep the held attack.
        else if(!targetApproach.vid||!targetApproach.attackOnArrival)targetedAttackHold={};
    }
    double StrikeModelTime(std::chrono::steady_clock::time_point now)const{
        return strikeModelStarted+std::max(0.,std::chrono::duration<double>(now-strikeWallStarted).count())*strikeSpeed;
    }
    void UpdateRenderedStrike(const char* phase){
        if(terrainRecoveryPending||!strike.Active())return;
        const double now=StrikeModelTime(std::chrono::steady_clock::now());
        if(!strike.BufferedStepDue(now,touchControls.AttackHeld())){
            if(!(comboRenderMask&(1u<<strike.Step()))||!strike.ContactDue(now))return;
            // Keep terrain changes in the normal update. Bound the entire
            // remaining displacement before touching the current scene.
            const auto [side,forward]=m2::input::SwordAdvance(strikeStyle,modelRace)[strike.Step()];
            const int margin=int(std::ceil(std::hypot(side,forward)))+1;
            const auto x=GlobalX(),y=GlobalY();
            if(!terrainScene.ContainsCenter(x-margin,y-margin)||
               !terrainScene.ContainsCenter(x+margin,y+margin))return;
        }
        if(qaTerrainControls)__android_log_print(ANDROID_LOG_INFO,"M2Strike","step=%u phase=%s",strike.Step()+1,phase);
        modelSeconds=now;
        UpdateCombat();
    }
    void UpdateCombat(){
        if(page!=4||game.GetState()!=m2::net::GameState::World)return;
        const bool dead=game.Combat().dead||game.World().points[5]<=0;
        if(dead){
            CancelCombat();
            if(characterView.HasAnimation("dead")){
                if(!deathPose){deathPose=true;deathStarted=modelSeconds;characterView.SetAnimation("dead",modelSeconds);}
                modelSeconds=std::min(modelSeconds,deathStarted+double(battleBones.at("dead")->duration)-.00001);
            }
            movementMessage="Has caído";return;
        }
        if(deathPose){deathPose=false;characterView.SetAnimation("idle",modelSeconds);}
        UpdateLocalBow();
        if(UsesTargetedBasicAttack()){
            // A server equipment change can leave the sword combo without a sword.
            if(strike.Active())CancelCombat();
            UpdateTargetedAttackHold(std::chrono::steady_clock::now());
            return;
        }
        const bool held=touchControls.AttackHeld();
        if(strike.Active()){
            const bool valid=StrikeEligible()&&weaponVnum==strikeWeapon&&BattleStyle()==strikeStyle&&!moving;
            const auto& timing=m2::input::SwordComboForRace(modelRace,strikeStyle)[strike.Step()];
            const auto elapsed=strike.Elapsed(modelSeconds);
            if(valid&&elapsed<timing.duration&&elapsed<=timing.impact+.2)AdvanceStrike(timing.impact);
            const auto step=strike.Step();
            const char* trace=nullptr;
            const auto event=strike.Tick(modelSeconds,valid,held,qaTerrainControls?&trace:nullptr);
            if(trace)__android_log_print(ANDROID_LOG_INFO,"M2Strike",
                "step=%u elapsed_ms=%.2f speed=%.2f valid=%d result=%s",step+1,elapsed*1000.,double(strikeSpeed),int(valid),trace);
            if(event==m2::input::SwordCombo::Event::Impact){
                // Publish the reached position before testing the frontal sweep.
                if(game.SyncMeleePosition(GlobalX(),GlobalY(),heading)){
                    strikeAdvancePending=false;
                    const auto attacks=game.Combat().attacksQueued;
                    if(!game.ResolveFreeMeleeImpact(strikePreferredVid,combatAimAssist))CancelCombat();
                    else{
                        const bool queued=game.Combat().attacksQueued>attacks;
                        UpdateSwingContact(queued);
                        if(queued)PlayGameSound(8);
                    }
                }else CancelCombat();
                if(!EnsureScene(GlobalX(),GlobalY()))movementCellValid=false;
                WorldReport();
            }else if(event==m2::input::SwordCombo::Event::Next){
                strikePreferredVid=FaceFreeAttack(strikeStyle);
                if(!game.BeginMeleeCombo(0,strike.Step(),heading,strikeStyle)){
                    if(qaTerrainControls)__android_log_print(ANDROID_LOG_INFO,"M2Strike","step=%u result=motion_rejected",strike.Step()+1);
                    CancelCombat();
                }
                else{
                    StartStrikePose(.12);
                    ++strikesStarted;comboStageMask|=1u<<strike.Step();
                }
                WorldReport();Report();
            }
            if(!strike.Active()){CancelCombat();characterView.SetAnimation("idle",modelSeconds,.14);WorldReport();Report();}
        }else if(held&&StrikeEligible()&&!moving&&!(SwordShouldApproach()&&ApproachToAttack()))BeginStrike();
    }
    void BattleDiagnostics(std::ostringstream& out)const {
        const auto& c=game.Combat();out<<",\"combat_ready\":"<<((UsesTargetedBasicAttack()?TargetedBasicWeaponEquipped():BattleReady())?"true":"false")<<",\"combat_active\":"<<((strike.Active()||bowAttack.Active())?"true":"false")
            <<",\"combat_approaching\":"<<(targetApproach.attackOnArrival?"true":"false")<<",\"combat_approach_starts\":"<<approachAttackStarts<<",\"combat_approach_attacks\":"<<approachAttacks<<",\"combat_starts\":"<<strikesStarted<<",\"combat_cancels\":"<<strikesCancelled
            <<",\"combat_attack_draws\":"<<strikeDraws<<",\"combat_attacks_queued\":"<<c.attacksQueued<<",\"combat_attacks_sent\":"<<c.attacksSent
            <<",\"combat_damage_packets\":"<<c.damagePacketsReceived<<",\"combat_unknown_damage\":"<<c.unknownDamagePackets
            <<",\"combat_own_damage_packets\":"<<c.ownDamagePackets<<",\"combat_target_damage_packets\":"<<c.targetDamagePackets<<",\"combat_enemy_deaths\":"<<c.selectedEnemyDeaths
            <<",\"combat_selected_contacts\":"<<c.selectedContacts<<",\"combat_other_contacts\":"<<c.otherContacts
            <<",\"combat_combo_length\":"<<(strike.Active()?m2::input::ComboLength(strikeStyle):0)
            <<",\"combat_combo_step\":"<<(strike.Active()?strike.Step()+1:0)<<",\"combat_combo_buffered\":"<<(strike.Buffered()?"true":"false")
            <<",\"combat_combo_inputs\":"<<comboInputsQueued<<",\"combat_combo_stage_mask\":"<<comboStageMask
            <<",\"combat_combo_render_mask\":"<<comboRenderMask<<",\"combat_combo_sync_mask\":"<<comboSyncMask
            <<",\"combat_combo_motions_sent\":"<<c.comboMotionsSent
            <<",\"combat_dead\":"<<(c.dead?"true":"false")<<",\"combat_stunned\":"<<(c.stunned?"true":"false")<<",\"combat_death_pose\":"<<(deathPose?"true":"false")
            <<",\"combat_last_damage\":"<<c.lastDamage.amount<<",\"combat_last_damage_own\":"<<(c.lastDamage.victimVid==game.World().vid&&c.lastDamage.victimVid?"true":"false")
            <<",\"combat_hp\":"<<game.World().points[5]<<",\"combat_max_hp\":"<<game.World().points[6]<<",\"combat_manifest\":"<<Quote(battleSha)<<",\"combat_error\":"<<Quote(battleError);
    }
