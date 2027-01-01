    std::uint32_t offensiveEnemy=0,offensiveEnemyGeneration=0;
    unsigned pendingOffensiveSkill=0;
    std::chrono::steady_clock::time_point chargeRequestedAt{};
    unsigned offensiveApproaches=0,offensiveDraws=0,offensiveSyncedDraws=0;double offensiveAnimationStarted=0;
    std::chrono::steady_clock::time_point offensiveApproachStarted{},nextOffensiveRoute{};
    struct ClassProjectileTarget {
        std::uint32_t vid=0,generation=0,elapsed=0;
        std::int32_t aimX=0,aimY=0;
        m2::world::CollisionVec position{};
    };
    struct TrackedClassProjectile {
        std::uint32_t casterGeneration=0,launchedMs=0;
        ClassProjectileTarget target;
        std::optional<m2::world::CollisionVec> origin;
    };
    std::map<std::uint32_t,TrackedClassProjectile> remoteClassTargets;
    struct OffensiveEffect {
        ProjectileTrail trail{};
        unsigned id=0,releases=0;
        std::uint32_t started=0;
        bool released=false;
        std::size_t nextPrepCue=0;
        std::int32_t baseX=0,baseY=0;
        bool arrivalSoundPlayed=false;
        ClassProjectileTarget target;
    } offensiveEffect;
    std::uint32_t OffensiveColor(unsigned id)const{
        switch(id){
        case m2::net::AmbushSkillId:return 0x72ebff;
        case m2::net::FireArrowSkillId:return 0xff7534;
        case m2::net::FlyingTalismanSkillId:return 0xffdd8e;
        case m2::net::LightningShotSkillId:return 0x83aaff;
        default:return 0;
        }
    }
    static constexpr unsigned ClassArrivalMs=160,MaxClassFlightMs=420;
    static std::uint32_t ClassFlightMs(float distance){
        return std::uint32_t(std::clamp(distance*.17f,160.f,float(MaxClassFlightMs)));
    }
    static std::uint32_t ClassFlightMs(const m2::net::RemoteClassProjectile& cast){
        const auto distance=std::hypot(double(cast.x)-cast.targetX,double(cast.y)-cast.targetY);
        return ClassFlightMs(float(distance));
    }
    static bool ClassFlightArriving(std::uint32_t age,std::uint32_t duration){
        return age>=duration&&age-duration<ClassArrivalMs;
    }
    struct ClassArrivalFlash {float spread,opacity;};
    static std::optional<ClassArrivalFlash> SampleClassArrival(std::uint32_t age,std::uint32_t duration){
        if(!ClassFlightArriving(age,duration))return std::nullopt;
        const float remaining=1.f-float(age-duration)/ClassArrivalMs;
        return ClassArrivalFlash{1.f-remaining*remaining,remaining*remaining};
    }
    static void AdvanceClassTarget(ClassProjectileTarget& target,const m2::world::CollisionVec& desired,
                                   std::uint32_t elapsed){
        if(elapsed<=target.elapsed)return;
        const float budget=float(elapsed-target.elapsed)*1.8f;
        target.elapsed=elapsed;
        if(std::hypot(double(desired[0])-target.aimX,double(desired[1])+target.aimY)>420.)return;
        const float dx=desired[0]-target.position[0],dy=desired[1]-target.position[1],dz=desired[2]-target.position[2];
        const float distance=std::hypot(dx,dy,dz);
        const float step=distance>budget?budget/distance:1.f;
        target.position[0]+=dx*step;target.position[1]+=dy*step;target.position[2]+=dz*step;
    }
    void FollowClassTarget(ClassProjectileTarget& target,std::uint32_t age,std::uint32_t duration,std::uint32_t now)const{
        if(!target.vid||target.elapsed>=duration)return;
        const auto elapsed=std::min(age,duration);
        auto desired=target.position;
        if(target.vid==game.World().vid&&!game.Combat().dead){
            desired={float(GlobalX()),-float(GlobalY()),localHeight+100.f};
        }else if(target.generation){
            const auto found=game.Actors().find(target.vid);
            if(found!=game.Actors().end()&&found->second.generation==target.generation&&!found->second.dead&&
               (found->second.type!=6||m2::net::IsPlayerActor(found->second))){
                const auto& cell=terrainScene.Center();
                const auto pose=m2::net::GameClient::SampleActorAt(found->second,now);
                float ground=0;
                if(WorldHeight(pose.x-cell.baseX,pose.y-cell.baseY,ground))desired={pose.x,-pose.y,ground+100.f};
            }
        }
        AdvanceClassTarget(target,desired,elapsed);
    }
    const TrackedClassProjectile* RemoteClassFlight(std::uint32_t vid,const m2::net::GameActor& actor)const{
        const auto found=remoteClassTargets.find(vid);
        if(found==remoteClassTargets.end()||found->second.casterGeneration!=actor.generation||
           found->second.launchedMs!=actor.classProjectile.launchedMs)return nullptr;
        return &found->second;
    }
    static unsigned ProjectileLaunchHand(const m2::net::OffensiveRule& rule){return rule.arrows?1u:0u;}
    m2::world::CollisionVec ClassHandPosition(const LocalRenderPose& pose,m2::model::Matrix4 hand)const{
        if(pose.tilt)hand=m2::model::ComposeAttachment(*pose.tilt,hand);
        return WorldHandPosition(hand,pose.position,pose.heading);
    }
    std::optional<m2::world::CollisionVec> RemoteClassLaunchOrigin(const m2::net::GameActor& actor){
        const auto& cast=actor.classProjectile;
        const auto* rule=m2::net::OffensiveSkillRule(cast.skill);
        if(!rule||!playerAssets[actor.race])return std::nullopt;
        const auto& cell=terrainScene.Center();
        float ground=0;
        if(!WorldHeight(float(cast.x-cell.baseX),float(cast.y-cell.baseY),ground))return std::nullopt;
        m2::model::Matrix4 hand;
        if(rule->id==m2::net::FireArrowSkillId){
            if(!SampleFireArrowLaunch(actor.race,hand))return std::nullopt;
            auto position=WorldHandPosition(hand,{float(cast.x),-float(cast.y),ground},cast.heading);
            position[1]-=30.f;
            return position;
        }
        if(rule->job==3){
            if(!SampleShamanProjectileLaunch(rule->id,actor.race,cast.grade,hand))return std::nullopt;
            return WorldHandPosition(hand,{float(cast.x),-float(cast.y),ground},cast.heading);
        }
        const auto animation=actorClocks.find(actor.vid);
        const double seconds=animation!=actorClocks.end()&&animation->second.generation==actor.generation&&animation->second.clip=="idle"?
            std::max(0.,frameActorSeconds-animation->second.started):0.;
        const auto& track=remoteHands[actor.race][0];
        m2::model::FrameSample frame;
        if(!SampleRemoteHandFrame(track,seconds,true,frame)||
           !m2::model::SampleAttachment(track,frame,ProjectileLaunchHand(*rule),hand))return std::nullopt;
        LocalRenderPose pose{{float(cast.x),-float(cast.y),ground},cast.heading};
        const auto age=std::uint32_t(cast.launchedMs-cast.startedMs);
        if(const auto sample=OriginalClassSkillMotion(rule->id)?std::nullopt:
            m2::model::SampleSkillBodyMotion(rule->id,age,RemoteReleaseMs(*rule)*73/100,0))
            pose=ApplySkillBodyPose(pose,*sample);
        return ClassHandPosition(pose,hand);
    }
    void UpdateClassProjectileTargets(){
        if(game.GetState()!=m2::net::GameState::World||!terrainScene.Ready()){
            remoteClassTargets.clear();
            return;
        }
        const auto now=m2::net::GameClient::ActorTimeMs();
        const auto& cell=terrainScene.Center();
        if(offensiveEffect.released&&offensiveEffect.target.vid){
            const auto& flight=offensiveEffect.trail;
            FollowClassTarget(offensiveEffect.target,now-flight.started,flight.duration,now);
        }
        for(auto it=remoteClassTargets.begin();it!=remoteClassTargets.end();){
            const auto actor=game.Actors().find(it->first);
            if(actor==game.Actors().end()||!actor->second.classProjectile.launched||
               !RemoteClassFlight(it->first,actor->second)||
               std::uint32_t(now-it->second.launchedMs)>=MaxClassFlightMs+ClassArrivalMs)
                it=remoteClassTargets.erase(it);
            else ++it;
        }
        const double playerX=GlobalX(),playerY=GlobalY();
        for(const auto& [vid,actor]:game.Actors()){
            const auto& cast=actor.classProjectile;
            if(!cast.launched||!m2::net::IsPlayerActor(actor)||actor.dead||HasOriginalClassFlight(cast.skill)||
               std::hypot(double(cast.x)-playerX,double(cast.y)-playerY)>3000.)continue;
            const auto age=std::uint32_t(now-cast.launchedMs);
            const auto duration=ClassFlightMs(cast);
            if(age>=duration+ClassArrivalMs)continue;
            auto track=remoteClassTargets.find(vid);
            if(track==remoteClassTargets.end()){
                if(remoteClassTargets.size()>=24||age>=duration)continue;
                float ground=0;
                if(!WorldHeight(float(cast.targetX-cell.baseX),float(cast.targetY-cell.baseY),ground))continue;
                track=remoteClassTargets.emplace(vid,TrackedClassProjectile{actor.generation,cast.launchedMs,
                    {cast.target,cast.targetGeneration,0,cast.targetX,cast.targetY,{float(cast.targetX),-float(cast.targetY),ground+100.f}},
                    RemoteClassLaunchOrigin(actor)}).first;
            }
            FollowClassTarget(track->second.target,age,duration,now);
        }
    }
    void BeginClassOffensiveEffect(const m2::net::OffensiveRule& rule,float x,float y,float ground){
        const auto origin=ActorPosition();
        auto destination=m2::world::CollisionVec{x,-y,ground+100.f};
        auto from=m2::world::CollisionVec{origin[0],origin[1],origin[2]+100.f};
        const auto distance=std::hypot(x-origin[0],-y-origin[1]);
        const bool melee=rule.delivery==m2::net::OffensiveDelivery::SelectedHit;
        if(melee){
            const float radians=heading*3.141592654f/180.f;
            from[0]-=65.f*std::cos(radians);
            from[1]-=65.f*std::sin(radians);
            destination[0]+=65.f*std::cos(radians);
            destination[1]+=65.f*std::sin(radians);
            destination[2]+=45.f;
        }
        const auto& cast=game.OffensiveSkill();
        const auto& cell=terrainScene.Center();
        offensiveEffect={{0,melee?210u:ClassFlightMs(distance),from,destination},
            rule.id,cast.hitsQueued+cast.shotsQueued,m2::net::GameClient::ActorTimeMs(),false,0,cell.baseX,cell.baseY};
    }
    LocalRenderPose LocalCastRenderPose(LocalRenderPose pose,std::uint32_t now)const{
        const auto& cast=game.OffensiveSkill();
        if(!offensiveEffect.id||cast.id!=offensiveEffect.id||moving||game.Combat().dead||game.Combat().stunned||
           (!cast.active&&!offensiveEffect.released))return pose;
        const auto* rule=m2::net::OffensiveSkillRule(cast.id);
        if(!rule||OriginalClassSkillMotion(rule->id))return pose;
        const auto age=std::uint32_t(now-offensiveEffect.started);
        if(age>rule->recoveryMs+400)return pose;
        const auto release=offensiveEffect.released?
            std::optional<std::uint32_t>(now-offensiveEffect.trail.started):std::nullopt;
        const auto sample=m2::model::SampleSkillBodyMotion(cast.id,age,
            unsigned(rule->FirstImpact()*1000*.73),release);
        return sample?ApplySkillBodyPose(pose,*sample):pose;
    }
    static LocalRenderPose ApplySkillBodyPose(LocalRenderPose pose,const m2::model::SkillBodyPose& sample){
        const float radians=pose.heading*3.141592654f/180.f;
        pose.position[0]+=sample.forward*std::sin(radians)+sample.side*std::cos(radians);
        pose.position[1]-=sample.forward*std::cos(radians)-sample.side*std::sin(radians);
        pose.position[2]+=sample.lift;
        pose.heading+=sample.turn;
        pose.tilt=m2::model::SkillBodyTilt(sample);
        return pose;
    }
    void UpdateClassOffensiveEffect(){
        if(!offensiveEffect.id||offensiveEffect.released)return;
        const auto& cast=game.OffensiveSkill();
        if(cast.id!=offensiveEffect.id||game.Combat().dead||game.Combat().stunned)return;
        if(cast.hitsQueued+cast.shotsQueued!=offensiveEffect.releases){
            offensiveEffect.trail.started=m2::net::GameClient::ActorTimeMs();
            offensiveEffect.released=true;
            const auto origin=ActorPosition();
            const auto pose=LocalCastRenderPose({origin,heading},offensiveEffect.trail.started);
            const float radians=pose.heading*3.141592654f/180.f;
            auto& from=offensiveEffect.trail.from;
            from[0]+=pose.position[0]-origin[0];
            from[1]+=pose.position[1]-origin[1];
            from[2]+=pose.position[2]-origin[2];
            if(pose.tilt){
                from[0]-=100.f*(std::sin(radians)*(*pose.tilt)[9]-std::cos(radians)*(*pose.tilt)[8]);
                from[1]+=100.f*(std::cos(radians)*(*pose.tilt)[9]+std::sin(radians)*(*pose.tilt)[8]);
                from[2]+=100.f*((*pose.tilt)[10]-1.f);
            }
            if(const auto* rule=m2::net::OffensiveSkillRule(cast.id);
               rule&&rule->delivery==m2::net::OffensiveDelivery::Projectile){
                auto& flight=offensiveEffect.trail;
                const auto& cell=terrainScene.Center();
                float ground=flight.to[2]-100.f;
                WorldHeight(float(cast.shotAimX-cell.baseX),float(cast.shotAimY-cell.baseY),ground);
                flight.to={float(cast.shotAimX-offensiveEffect.baseX),-float(cast.shotAimY-offensiveEffect.baseY),ground+100.f};
                flight.duration=ClassFlightMs(std::hypot(flight.to[0]-from[0],flight.to[1]-from[1]));
                m2::model::FrameSample frame;
                m2::model::Matrix4 hand;
                const bool fireArrow=rule->id==m2::net::FireArrowSkillId;
                const bool attached=fireArrow?SampleFireArrowLaunch(modelRace,hand):
                    rule->job==3?SampleShamanProjectileLaunch(rule->id,modelRace,game.Skills().levels[rule->id].master,hand):
                    characterView.SamplePose(modelSeconds,frame)&&SampleWeaponAttachment(ProjectileLaunchHand(*rule),frame,hand);
                if(attached){
                    from=ClassHandPosition(pose,hand);
                    if(fireArrow)from[1]-=30.f;
                    from[0]+=float(cell.baseX-offensiveEffect.baseX);
                    from[1]-=float(cell.baseY-offensiveEffect.baseY);
                }
                offensiveEffect.target={cast.shotTarget,cast.shotTargetGeneration,0,cast.shotAimX,cast.shotAimY,
                    {float(cast.shotAimX),-float(cast.shotAimY),flight.to[2]}};
            }
            PlayOffensiveReleaseSound(cast.id);
        }else if(cast.active){
            const auto* rule=m2::net::OffensiveSkillRule(cast.id);
            const auto age=std::uint32_t(m2::net::GameClient::ActorTimeMs()-offensiveEffect.started);
            if(rule&&age<RemoteReleaseMs(*rule,game.Skills().levels[cast.id].master))
                if(const auto* cues=OffensivePrepCues(modelRace,cast.id,game.Skills().levels[cast.id].master))
                    PlaySoundCues(*cues,offensiveEffect.nextPrepCue,age/1000.);
        }
    }
    struct ClassFlightStyle {
        float lift=0,lateral=0,lateralFrequency=0,trailWidth=0,tipLength=0,tipWidth=0,turn=0;
        std::uint32_t core=0;
    };
    static ClassFlightStyle ClassProjectileStyle(unsigned id){
        switch(id){
        case m2::net::FireArrowSkillId:return {80.f,0.f,0.f,2.4f,11.f,3.f,0.f,0xffefd7};
        case m2::net::FlyingTalismanSkillId:return {52.f,20.f,9.424778f,2.1f,8.f,5.f,16.f,0xfff8ca};
        case m2::net::LightningShotSkillId:return {14.f,52.f,28.274334f,2.7f,7.f,2.8f,0.f,0xc2ecff};
        default:return {};
        }
    }
    static m2::world::CollisionVec SampleClassFlightPoint(const ProjectileTrail& flight,const ClassFlightStyle& style,float t){
        if(t<=0.f)return flight.from;
        if(t>=1.f)return flight.to;
        const float dx=flight.to[0]-flight.from[0],dy=flight.to[1]-flight.from[1];
        const float distance=std::hypot(dx,dy),arch=4.f*t*(1.f-t);
        m2::world::CollisionVec point{flight.from[0]+dx*t,flight.from[1]+dy*t,
            flight.from[2]+(flight.to[2]-flight.from[2])*t+style.lift*arch};
        if(style.lateral&&distance>1.f){
            const float drift=style.lateral*arch*std::sin(t*style.lateralFrequency)/distance;
            point[0]-=dy*drift;point[1]+=dx*drift;
        }
        return point;
    }
    void DrawClassFlight(d3dlite::Device& dev,const ProjectileTrail& flight,unsigned id,float phase,unsigned alpha)const{
        if(scale<=0||phase<=0)return;
        const auto style=ClassProjectileStyle(id);
        if(!style.core)return;
        constexpr unsigned segments=4;
        constexpr float trailLength=.34f;
        std::array<std::array<float,2>,segments+1> projected{};
        for(unsigned i=0;i<=segments;++i){
            const float t=std::max(0.f,phase-trailLength*float(segments-i)/segments);
            const auto point=SampleClassFlightPoint(flight,style,t);
            auto& [x,y]=projected[i];
            if(!m2::world::ProjectTerrain(terrainView.WorldToClip(),point[0],point[1],point[2],x,y))return;
            x*=width;y*=height;
        }
        const auto color=OffensiveColor(id);
        std::array<Vertex,segments*6+12> vertices{};
        unsigned count=0;
        const auto vertex=[](float x,float y,std::uint32_t col){return Vertex{x,y,0,1,col,0,0};};
        for(unsigned i=0;i<segments;++i){
            const auto [x,y]=projected[i];
            const auto [endX,endY]=projected[i+1];
            const float dx=endX-x,dy=endY-y,length=std::hypot(dx,dy);
            if(length<.5f)continue;
            const float a=float(i)/segments,b=float(i+1)/segments;
            const float nx=-dy*scale*style.trailWidth/length,ny=dx*scale*style.trailWidth/length;
            const auto startColor=(std::uint32_t(alpha*a*a)<<24)|color;
            const auto endColor=(std::uint32_t(alpha*b*b)<<24)|color;
            const auto startLeft=vertex(x+nx*a,y+ny*a,startColor),startRight=vertex(x-nx*a,y-ny*a,startColor);
            const auto endLeft=vertex(endX+nx*b,endY+ny*b,endColor),endRight=vertex(endX-nx*b,endY-ny*b,endColor);
            vertices[count++]=startLeft;vertices[count++]=startRight;vertices[count++]=endLeft;
            vertices[count++]=endLeft;vertices[count++]=startRight;vertices[count++]=endRight;
        }
        const auto [x,y]=projected.back();
        const auto [prevX,prevY]=projected[segments-1];
        const float rotation=std::atan2(y-prevY,x-prevX)+style.turn*phase;
        const float c=std::cos(rotation),s=std::sin(rotation);
        const float alongX=c*style.tipLength*scale,alongY=s*style.tipLength*scale;
        const float sideX=-s*style.tipWidth*scale,sideY=c*style.tipWidth*scale;
        const auto rim=(std::uint32_t(alpha/2)<<24)|color;
        const auto center=vertex(x,y,(std::uint32_t(alpha)<<24)|style.core);
        const std::array<Vertex,4> corners{vertex(x+alongX,y+alongY,rim),vertex(x+sideX,y+sideY,rim),
            vertex(x-alongX,y-alongY,rim),vertex(x-sideX,y-sideY,rim)};
        for(unsigned i=0;i<corners.size();++i){
            vertices[count++]=center;vertices[count++]=corners[i];vertices[count++]=corners[(i+1)%corners.size()];
        }
        dev.SetTexture(0,0);
        dev.DrawPrimitiveUP(d3dlite::D3DPT_TRIANGLELIST,count/3,vertices.data(),sizeof(Vertex));
    }
    void DrawClassProjectile(d3dlite::Device& dev,const ProjectileTrail& flight,const m2::world::CollisionVec& eye,
                             unsigned skill,unsigned alpha)const{
        const auto age=std::uint32_t(frameActorTime-flight.started);
        if(age<flight.duration){
            DrawClassFlight(dev,flight,skill,float(age)/flight.duration,alpha);
            return;
        }
        const auto flash=SampleClassArrival(age,flight.duration);
        if(!flash||scale<=0)return;
        float x=0,y=0;
        if(!m2::world::ProjectTerrain(terrainView.WorldToClip(),flight.to[0],flight.to[1],flight.to[2],x,y)||
           x<0.f||x>1.f||y<0.f||y>1.f||WorldRayBlocked(eye,flight.to))return;
        x*=width;y*=height;
        const float radius=scale*(8.f+20.f*flash->spread),spread=scale*(2.f+7.f*flash->spread);
        const auto color=OffensiveColor(skill);
        const auto spark=(std::uint32_t(210*flash->opacity)<<24)|color;
        constexpr std::array<std::array<float,2>,6> directions{{{1,0},{.5f,.866f},{-.5f,.866f},{-1,0},{-.5f,-.866f},{.5f,-.866f}}};
        std::array<Vertex,18> vertices{};
        for(unsigned i=0;i<directions.size();++i){
            const auto [dx,dy]=directions[i];
            vertices[3*i]={x+dx*radius,y+dy*radius,0,1,color,0,0};
            vertices[3*i+1]={x+dx*spread-dy*scale*2.f,y+dy*spread+dx*scale*2.f,0,1,spark,0,0};
            vertices[3*i+2]={x+dx*spread+dy*scale*2.f,y+dy*spread-dx*scale*2.f,0,1,spark,0,0};
        }
        dev.SetTexture(0,0);
        dev.DrawPrimitiveUP(d3dlite::D3DPT_TRIANGLELIST,directions.size(),vertices.data(),sizeof(Vertex));
    }
    void DrawClassOffensiveEffect(d3dlite::Device& dev,const m2::world::CollisionVec& eye)const{
        if(!offensiveEffect.released||game.Combat().dead||!terrainScene.Ready())return;
        const auto* rule=m2::net::OffensiveSkillRule(offensiveEffect.id);
        if(!rule||OriginalClassSkillMotion(rule->id))return;
        auto flight=offensiveEffect.trail;
        const auto& cell=terrainScene.Center();
        for(auto* point:{&flight.from,&flight.to}){
            (*point)[0]+=float(offensiveEffect.baseX-cell.baseX);
            (*point)[1]-=float(offensiveEffect.baseY-cell.baseY);
        }
        const auto color=OffensiveColor(rule->id);
        if(rule->delivery==m2::net::OffensiveDelivery::Projectile){
            if(offensiveEffect.target.vid){
                const auto& goal=offensiveEffect.target.position;
                flight.to={goal[0]-cell.baseX,goal[1]+cell.baseY,goal[2]};
            }
            DrawClassProjectile(dev,flight,eye,rule->id,232);
        }else DrawProjectileTrail(dev,flight,0xe8000000|color,color,7.f);
    }
    static unsigned RemoteReleaseMs(const m2::net::OffensiveRule& rule,unsigned grade=0){
        return unsigned(std::lround(m2::net::OffensiveFirstImpact(rule,grade)*1000));
    }
    static const m2::net::SelfSkillRule* ActiveRemoteBuff(const m2::net::GameActor& actor,std::uint32_t now){
        const auto& cast=actor.buffCast;
        if(!cast.skill||cast.skill==m2::net::StealthSkillId||actor.dead||actor.stunned||!m2::net::IsPlayerActor(actor))return nullptr;
        const auto* rule=m2::net::SelfSkill(cast.skill);
        return rule&&std::uint32_t(now-cast.startedMs)<rule->castMs?rule:nullptr;
    }
    static constexpr unsigned BuffReleaseMs=240;
    struct RemoteSwingFrame {float elapsed,impact,duration;unsigned step;};
    bool RemoteNinjaDaggers(const m2::net::GameActor& actor)const{
        const auto weapon=weaponCatalog.find(actor.parts[WeaponPart]);
        return m2::input::IsNinjaSwordRace(actor.race)&&weapon!=weaponCatalog.end()&&weapon->second.hands==3;
    }
    bool RemoteNinjaBow(const m2::net::GameActor& actor)const{
        const auto weapon=weaponCatalog.find(actor.parts[WeaponPart]);
        return m2::input::IsNinjaSwordRace(actor.race)&&weapon!=weaponCatalog.end()&&weapon->second.hands==2;
    }
    bool RemoteNinjaMelee(const m2::net::GameActor& actor)const{
        return RemoteNinjaDaggers(actor)||(m2::input::IsNinjaSwordRace(actor.race)&&battleSwords.count(actor.parts[WeaponPart]));
    }
    std::optional<RiderStyle> RemoteMountedStyle(const m2::net::GameActor& actor)const{
        if(actor.race>=8||!m2::net::IsHorseMount(actor.mountVnum)||m2::net::IsBeginnerHorse(actor.mountVnum))return std::nullopt;
        const auto id=actor.parts[WeaponPart];
        if(actor.race%4==3){
            if(!shamanWeapons.count(id))return std::nullopt;
            return shamanFans.count(id)?RiderStyle::MountedFan:RiderStyle::MountedBell;
        }
        if(RemoteNinjaDaggers(actor))return RiderStyle::MountedDual;
        if(actor.race%4==0&&battleGreatswords.count(id))return RiderStyle::MountedTwo;
        if(battleSwords.count(id))return RiderStyle::MountedOne;
        return std::nullopt;
    }
    std::optional<RemoteSwingFrame> ActiveRemoteBasicSwing(const m2::net::GameActor& actor,std::uint32_t now)const{
        const auto& swing=actor.basicSwing;
        if(!swing.step||actor.dead||actor.stunned||!m2::net::IsPlayerActor(actor))return std::nullopt;
        const auto weapon=weaponCatalog.find(actor.parts[WeaponPart]);
        if(weapon==weaponCatalog.end()||(weapon->second.hands==2&&!RemoteNinjaBow(actor)))return std::nullopt;
        const auto age=std::uint32_t(now-swing.startedMs);
        if(age>0x7fffffffu)return std::nullopt;
        const float elapsed=age/1000.f*std::clamp(actor.attackSpeed/100.f,.5f,2.f);
        float duration=.68f,impact=.21f;
        if(actor.mountVnum){
            const auto style=RemoteMountedStyle(actor);
            if(!style||swing.step>3)return std::nullopt;
            const auto& step=m2::input::SwordComboForRace(actor.race,*style)[swing.step-1];
            duration=float(step.duration);impact=float(step.impact);
        }else if(actor.race%4==0){
            const auto style=battleGreatswords.count(actor.parts[WeaponPart])?RiderStyle::TwoHand:RiderStyle::OneHand;
            const auto& step=m2::input::SwordComboForRace(actor.race,style)[std::min(swing.step,4u)-1];
            duration=float(step.duration);impact=float(step.impact);
        }else if(RemoteNinjaBow(actor)){
            if(swing.step!=1)return std::nullopt;
            duration=float(m2::input::NinjaBowDuration);impact=float(m2::input::NinjaBowRelease(actor.race));
        }else if(RemoteNinjaDaggers(actor)){
            const auto& motions=m2::input::NinjaDaggerMotionsForRace(actor.race);
            if(swing.step>motions.size())return std::nullopt;
            duration=float(motions[swing.step-1].duration);impact=float(motions[swing.step-1].impact);
        }else if(m2::input::IsNinjaSwordRace(actor.race)&&battleSwords.count(actor.parts[WeaponPart])){
            if(swing.step>m2::input::NinjaSwordMotions.size())return std::nullopt;
            const auto step=swing.step-1;
            const auto& timing=step<4?m2::input::SwordComboForRace(actor.race)[step]:m2::input::NinjaSwordMotions[step];
            duration=float(timing.duration);impact=float(timing.impact);
        }else if(m2::input::IsSuraSwordRace(actor.race)){
            if(!battleSwords.count(actor.parts[WeaponPart])||swing.step>m2::input::SuraSwordMotions.size())return std::nullopt;
            const auto step=swing.step-1;
            const auto& timing=step<4?m2::input::SwordComboForRace(actor.race)[step]:m2::input::SuraSwordMotions[step];
            duration=float(timing.duration);impact=float(timing.impact);
        }
        if(elapsed>=duration)return std::nullopt;
        return RemoteSwingFrame{elapsed,impact,duration,swing.step};
    }
    static m2::model::SkillBodyPose RemoteSwingBody(const RemoteSwingFrame& swing){
        const float side=swing.step%2?1.f:-1.f;
        const bool finish=swing.step>=4;
        const m2::model::SkillBodyPose prepare{-8.f,side*-4.f,4.f,side*-20.f,-7.f,side*-5.f};
        const m2::model::SkillBodyPose follow{finish?28.f:18.f,side*6.f,8.f,side*33.f,finish?19.f:12.f,side*5.f};
        if(swing.elapsed<swing.impact)return m2::model::BlendSkillBodyPose({},prepare,swing.elapsed/swing.impact);
        const float after=swing.elapsed-swing.impact;
        const float strike=.09f;
        if(after<strike)return m2::model::BlendSkillBodyPose(prepare,follow,after/strike);
        return m2::model::BlendSkillBodyPose(follow,{},(after-strike)/(swing.duration-swing.impact-strike));
    }
    LocalRenderPose RemoteSkillRenderPose(const m2::net::GameActor& actor,const m2::net::GameActorPose& sampled,
                                          LocalRenderPose pose,const ActorFrameMotion& motion)const{
        if(!m2::net::IsPlayerActor(actor)||sampled.moving||actor.dead||actor.stunned)return pose;
        if(motion.classSkillHeading){
            pose.heading=*motion.classSkillHeading;
            return pose;
        }
        if(const auto* buff=ActiveRemoteBuff(actor,frameActorTime);buff&&!OriginalClassSkillMotion(buff->id)){
            const auto& cast=actor.buffCast;
            pose.heading=cast.heading;
            if(motion.authoredBuff)return pose;
            const auto age=std::uint32_t(frameActorTime-cast.startedMs);
            const auto release=age>=BuffReleaseMs?std::optional<std::uint32_t>(age-BuffReleaseMs):std::nullopt;
            const auto sample=m2::model::SampleSkillBodyMotion(m2::net::HealingSkillId,age,200,release);
            return sample?ApplySkillBodyPose(pose,*sample):pose;
        }
        const auto& melee=actor.meleeSkill;
        if(const auto cast=ActiveRemoteWarriorCast(actor,frameActorTime)){
            RemoteWarriorOrigin(*cast,pose.position);
            pose.heading=cast->heading;
            return pose;
        }
        if(const auto swing=ActiveRemoteBasicSwing(actor,frameActorTime);swing&&!m2::input::IsSuraSwordRace(actor.race)&&
           !RemoteNinjaMelee(actor)&&!RemoteNinjaBow(actor)){
            pose.heading=actor.basicSwing.heading;
            return ApplySkillBodyPose(pose,RemoteSwingBody(*swing));
        }
        const auto& projectile=actor.classProjectile;
        const auto* rule=m2::net::OffensiveSkillRule(melee.skill?melee.skill:projectile.skill);
        if(!rule||!rule->job||OriginalClassSkillMotion(rule->id))return pose;
        const auto age=std::uint32_t(frameActorTime-(melee.skill?melee.startedMs:projectile.startedMs));
        if(age>rule->recoveryMs+400||(!melee.skill&&!projectile.launched&&age>rule->recoveryMs))return pose;
        const auto release=RemoteReleaseMs(*rule);
        std::optional<std::uint32_t> released;
        if(melee.skill&&age>=release)released=age-release;
        else if(projectile.launched)released=frameActorTime-projectile.launchedMs;
        const auto sample=m2::model::SampleSkillBodyMotion(rule->id,age,release*73/100,released);
        return sample?ApplySkillBodyPose(pose,*sample):pose;
    }
    void DrawRemoteBasicSwings(d3dlite::Device& dev,const m2::world::CollisionVec& eye)const{
        if(game.GetState()!=m2::net::GameState::World||!terrainScene.Ready())return;
        constexpr unsigned duration=125;
        unsigned visible=0;
        for(const auto* item:visiblePlayers){
            const auto& actor=*item->actor;
            if(m2::input::IsSuraSwordRace(actor.race)||RemoteNinjaMelee(actor)||RemoteNinjaBow(actor))continue;
            const auto swing=ActiveRemoteBasicSwing(actor,frameActorTime);
            if(!swing||swing->elapsed<swing->impact)continue;
            const auto age=std::uint32_t((swing->elapsed-swing->impact)*1000.f);
            if(age>=duration)continue;
            const auto& [pose,x,y,distance]=*item->placement;
            if(pose.moving||distance>1800.f)continue;
            const float z=*item->ground;
            if(WorldRayBlocked(eye,{x,-y,z+100.f}))continue;
            const float angle=actor.basicSwing.heading*3.141592654f/180.f,s=std::sin(angle),c=std::cos(angle);
            const float side=swing->step%2?1.f:-1.f;
            DrawProjectileTrail(dev,{frameActorTime-age,duration,{x+70*s-side*82*c,-y-70*c-side*82*s,z+72.f},
                {x+110*s+side*82*c,-y-110*c+side*82*s,z+125.f}},0x96ffebbb,0x00ffdf9a,4.f);
            if(++visible>=16)break;
        }
    }
    void DrawRemoteMeleeSkills(d3dlite::Device& dev)const{
        if(game.GetState()!=m2::net::GameState::World||!terrainScene.Ready())return;
        const auto& cell=terrainScene.Center();
        unsigned visible=0;
        for(const auto& entry:game.Actors()){
            const auto& actor=entry.second;
            const auto* rule=m2::net::OffensiveSkillRule(actor.meleeSkill.skill);
            if(!rule||OriginalClassSkillMotion(rule->id)||rule->delivery!=m2::net::OffensiveDelivery::SelectedHit||
               !m2::net::IsPlayerActor(actor)||actor.dead||actor.stunned)continue;
            constexpr unsigned duration=180;
            const auto started=actor.meleeSkill.startedMs+RemoteReleaseMs(*rule);
            if(std::uint32_t(frameActorTime-started)>=duration)continue;
            const auto sampled=m2::net::GameClient::SampleActorAt(actor,frameActorTime);
            const float x=sampled.x-cell.baseX,y=sampled.y-cell.baseY;
            if(std::hypot(x-localPosition.x,y-localPosition.y)>2500.f)continue;
            float z=0;
            if(!WorldHeight(x,y,z))continue;
            const float angle=sampled.rotation*3.141592654f/180.f,s=std::sin(angle),c=std::cos(angle);
            const float forward=rule->id==m2::net::AmbushSkillId?90.f:135.f;
            const auto color=OffensiveColor(rule->id);
            DrawProjectileTrail(dev,{started,duration,{x+forward*s-65*c,-y-forward*c-65*s,z+84.f},
                {x+forward*s+65*c,-y-forward*c+65*s,z+134.f}},0xdc000000|color,color,6.f);
            if(++visible>=24)break;
        }
    }
    void DrawRemoteClassProjectiles(d3dlite::Device& dev,const m2::world::CollisionVec& eye)const{
        if(game.GetState()!=m2::net::GameState::World||!terrainScene.Ready())return;
        const auto& cell=terrainScene.Center();
        unsigned visible=0;
        for(const auto& [vid,actor]:game.Actors()){
            const auto& cast=actor.classProjectile;
            if(!cast.launched||OriginalClassSkillMotion(cast.skill)||!m2::net::IsPlayerActor(actor)||actor.dead||
               std::uint32_t(frameActorTime-cast.launchedMs)>=MaxClassFlightMs+ClassArrivalMs||
               std::hypot(double(cast.x)-GlobalX(),double(cast.y)-GlobalY())>3000.)continue;
            const float x=cast.x-cell.baseX,y=cast.y-cell.baseY;
            const float targetX=cast.targetX-cell.baseX,targetY=cast.targetY-cell.baseY;
            const auto duration=ClassFlightMs(cast);
            if(std::uint32_t(frameActorTime-cast.launchedMs)>=duration+ClassArrivalMs)continue;
            const auto* tracked=RemoteClassFlight(vid,actor);
            m2::world::CollisionVec origin;
            if(tracked&&tracked->origin){
                const auto& from=*tracked->origin;
                origin={from[0]-cell.baseX,from[1]+cell.baseY,from[2]};
            }else{
                float from=0;
                if(!WorldHeight(x,y,from))continue;
                origin={x,-y,from+100.f};
            }
            m2::world::CollisionVec destination;
            if(tracked){
                const auto& goal=tracked->target.position;
                destination={goal[0]-cell.baseX,goal[1]+cell.baseY,goal[2]};
            }else{
                float to=0;
                if(!WorldHeight(targetX,targetY,to))continue;
                destination={targetX,-targetY,to+100.f};
            }
            DrawClassProjectile(dev,{cast.launchedMs,duration,origin,destination},eye,cast.skill,213);
            if(++visible>=24)break;
        }
    }
    const char* SkillName(unsigned id)const{
        if(id==m2::net::DarkSummonSkillId)return "Invocación oscura";
        if(id==m2::net::DarkAuraSkillId)return "Aura oscura";
        if(const auto* rule=m2::net::OffensiveSkillRule(id))return rule->name;
        const auto* rule=m2::net::SelfSkill(id);
        return rule?rule->name:"Habilidad";
    }
    unsigned SkillManaCost(unsigned id,unsigned level)const{
        if(const auto* rule=m2::net::OffensiveSkillRule(id))return m2::net::OffensiveMana(*rule,level);
        const auto* rule=m2::net::SelfSkill(id);
        return rule?m2::net::SkillMana(*rule,level):0;
    }
    void CancelOffensiveApproach(){if(offensiveEnemy){offensiveEnemy=offensiveEnemyGeneration=0;pendingOffensiveSkill=0;StopMovement();}}
    enum class EnemyRoute { Waiting, Started, Unreachable };
    EnemyRoute FollowEnemyRoute(const m2::net::GameActorPose& pose,std::chrono::steady_clock::time_point now,
                                std::chrono::steady_clock::time_point& nextRoute,float stopDistance){
        const auto& center=terrainScene.Center();
        constexpr float routeRefreshDistance=275.f;
        const auto drift=std::hypot(pose.x-center.baseX-lastTarget.x,pose.y-center.baseY-lastTarget.y);
        if(now<nextRoute||(moving&&drift<=routeRefreshDistance))return EnemyRoute::Waiting;
        nextRoute=now+std::chrono::milliseconds(400);
        if(RouteNearEnemy(pose,false,stopDistance))return EnemyRoute::Started;
        return moving?EnemyRoute::Waiting:EnemyRoute::Unreachable;
    }
    bool RouteNearEnemy(const m2::net::GameActorPose& pose,bool markGroundDestination=false,float stopDistance=175.f){
        const auto& center=terrainScene.Center();
        const m2::world::TerrainPoint target{pose.x-center.baseX,pose.y-center.baseY};
        const auto angle=std::atan2(localPosition.y-target.y,localPosition.x-target.x);
        float targetHeight=pose.z;
        if(markGroundDestination&&!WorldHeight(target.x,target.y,targetHeight))return false;
        for(unsigned i=0;i<8;++i){
            const auto a=angle+float(i)*.785398163f;
            const m2::world::TerrainPoint destination{target.x+stopDistance*std::cos(a),target.y+stopDistance*std::sin(a)};
            if(markGroundDestination){
                float ground=0;
                if(!WorldHeight(destination.x,destination.y,ground)||
                   WorldRayBlocked({destination.x,-destination.y,ground+100.f},{target.x,-target.y,targetHeight+100.f}))continue;
            }
            if(StartRoute(destination,markGroundDestination))return true;
        }
        return false;
    }
    bool OffensivePresentationReady(const m2::net::OffensiveRule& rule)const{
        if(rule.job){
            if(m2::net::OffensiveRequiresWeapon(rule)&&!TargetedBasicWeaponEquipped())return false;
            const auto* clip=OriginalClassSkillMotion(rule.id);
            if(!clip||!characterView.HasAnimation(clip))return false;
            if(rule.job!=1||!m2::net::OffensiveRequiresWeapon(rule))return true;
            return rule.arrows?NinjaBowSelected():(weaponHands==3||((rule.id==m2::net::AmbushSkillId||rule.id==m2::net::QuickAttackSkillId||rule.id==m2::net::RollingDaggerSkillId)&&NinjaSwordEquipped()));
        }
        if(rule.delivery==m2::net::OffensiveDelivery::SelfArea)return characterView.HasAnimation(rule.clip)&&battleError.empty();
        return SwordSkillReady(rule.clip);
    }
    void StartOffensiveAnimation(const m2::net::OffensiveRule& rule){
        movementMessage=rule.name;
        if(rule.id==m2::net::ThreeWayCut||rule.id==m2::net::WarriorCharge){
            bodySkillOrigin=ActorPosition();bodySkillHeading=heading;
            bodySkillGrade=(rule.id==m2::net::WarriorCharge?4u:0u)+game.Skills().levels[rule.id].master;
            bodySkillStarted=m2::net::GameClient::ActorTimeMs();
        }
        if(const auto* clip=OriginalClassSkillMotion(rule.id)){
            StartOriginalClassSkillMotion(clip);
            if(rule.id==m2::net::RepeatedShotSkillId||rule.id==m2::net::ArrowShowerSkillId){
                repeatedShotSeen=game.OffensiveSkill().shotsQueued;
                repeatedFlightGrade=game.Skills().levels[rule.id].master;
                repeatedShotStarted=modelSeconds;
                repeatedShotCount=game.OffensiveSkill().motionCount;
                classSkillMotionEnds+=m2::net::RepeatedShotExtension(repeatedShotCount);
                StartAnimationSound(clip,rule.id,game.Skills().levels[rule.id].master);
            }
            if(rule.id==m2::net::PoisonCloudSkillId||rule.id==m2::net::PoisonArrowSkillId)BeginPoisonCast(clip,rule.id);
            if(rule.id==m2::net::DragonShotSkillId)BeginDragonShot();
            if(rule.id==m2::net::DragonRoarSkillId)BeginDragonRoar();
            if(rule.id==m2::net::QuickAttackSkillId)BeginQuickAttack();
            if(rule.id==m2::net::RollingDaggerSkillId)BeginRollingDagger();
            if(rule.id==m2::net::FingerStrikeSkillId)BeginFingerStrikeEffect();
            if(rule.id==m2::net::AmbushSkillId){BeginAmbushContact();BeginAmbushEffects();}
            if(rule.id==m2::net::FlameStrikeSkillId)BeginFlameStrikeEffects();
            if(rule.id==m2::net::DragonSwirlSkillId)BeginDragonSwirl();
            if(rule.id==m2::net::DispelSkillId){
                dispelLocalGrade=game.Skills().levels[rule.id].master;
                BeginClassSkillFlight(rule.id);
            }
            if(rule.id==m2::net::FireArrowSkillId)fireArrowGrade=game.Skills().levels[rule.id].master;
            if(rule.id==m2::net::LightningClawSkillId){
                BeginClassSkillFlight(rule.id);
                StartAnimationSound(clip,rule.id,game.Skills().levels[rule.id].master);
            }
            if(rule.id==m2::net::LightningShotSkillId){
                lightningShotGrade=game.Skills().levels[rule.id].master;
                BeginClassSkillFlight(rule.id);
            }
            if(rule.id==m2::net::FlyingTalismanSkillId){
                BeginFlyingTalismanPrep();
                BeginClassSkillFlight(rule.id);
            }
            if(rule.id==m2::net::DarkOrbSkillId){
                darkOrbLocalGrade=game.Skills().levels[rule.id].master;
                BeginClassSkillFlight(rule.id);
            }
            if(rule.id==m2::net::SpiritStrikeSkillId){
                spiritStrikeLocalGrade=game.Skills().levels[rule.id].master;
                BeginClassSkillFlight(rule.id);
            }
            if(rule.id==m2::net::DarkStrikeSkillId){
                darkStrikeLocalGrade=game.Skills().levels[rule.id].master;
                BeginClassSkillFlight(rule.id);
            }
            return;
        }
        if(!rule.clip)return;
        classSkillMotionEnds=0;
        offensiveAnimationStarted=modelSeconds;skillAnimating=true;skillAnimation=rule.clip;
        if(rule.id==m2::net::ThreeWayCut||rule.delivery==m2::net::OffensiveDelivery::Charge)classSkillMotionEnds=modelSeconds+rule.duration;
        if(rule.id==m2::net::ThreeWayCut||rule.delivery!=m2::net::OffensiveDelivery::TypedHit)characterView.SetAnimation(skillAnimation,modelSeconds,.05,false);
        else characterView.SetAnimation(skillAnimation,modelSeconds);
        StartAnimationSound(skillAnimation,rule.id,game.Skills().levels[rule.id].master);
        if(rule.id==m2::net::SpinSkillId)BeginSpinEffects();
        else if(rule.id==m2::net::PulseSkillId)BeginPulseEffects();
        else if(rule.id==m2::net::StompSkillId)nextStompSound=0;
    }
    void PrepareOffensive(){
        CancelQuestTravel();CancelMobileControls();CancelCombat();CancelNpcApproach();CancelLootApproach();StopMovement();skillsOpen=false;
    }
    bool RequestOffensive(const m2::net::OffensiveRule& rule){
        const auto& world=game.World();
        if(world.race>=8||world.race%4!=rule.job||world.skillGroup!=rule.group||!game.Skills().ready)return false;
        const auto level=game.Skills().levels[rule.id].level;
        if(!level){OpenSkills();skillMessage="Aprende "+std::string(rule.name)+" con un punto";Report();return false;}
        if(!OffensivePresentationReady(rule)){
            skillMessage=movementMessage=rule.job?(rule.arrows?"Equipa un arco":(rule.job==1&&m2::net::OffensiveRequiresWeapon(rule))?"Equipa dagas o una espada":
                (!m2::net::OffensiveRequiresWeapon(rule)||(rule.job==2&&TargetedBasicWeaponEquipped()))?
                "La animación todavía no está preparada":"Equipa un arma de tu clase"):
                rule.delivery==m2::net::OffensiveDelivery::SelfArea?"La animación todavía no está preparada":"Equipa una espada o un arma de dos manos del guerrero";
            WorldReport();Report();return false;
        }
        if(rule.arrows){
            const auto* ammo=m2::net::FindInventoryItem(game.Inventory(),{1,m2::net::EquippedArrowCell});
            if(!ammo||!ammo->count){skillMessage=movementMessage="Equipa flechas";WorldReport();Report();return false;}
        }
        if(game.SkillCastMs()||game.Skills().pending||game.SkillCooldownMs(rule.id)||
           game.World().points[7]<int(m2::net::OffensiveMana(rule,level))){
            skillMessage=game.SkillCooldownMs(rule.id)?std::string(rule.name)+" sigue recargando":
                game.World().points[7]<int(m2::net::OffensiveMana(rule,level))?"No tienes suficiente maná":"Espera antes de lanzar";
            movementMessage=skillMessage;WorldReport();Report();return false;
        }
        if(rule.delivery==m2::net::OffensiveDelivery::SelfArea||rule.id==m2::net::RollingDaggerSkillId){
            std::uint32_t target=0;
            if(rule.id==m2::net::RollingDaggerSkillId){
                if(const auto* actor=SelectedActor();actor&&m2::net::IsAttackableOffensiveTarget(rule.id,*actor,game.Target())){
                    target=actor->vid;
                    const auto pose=game.SampleActor(*actor);
                    heading=std::atan2(pose.x-GlobalX(),pose.y-GlobalY())*180.f/3.141592654f;
                }else if(touchControls.StickHeld()){
                    const auto axis=m2::input::CameraRelativeAxis(touchControls.Axis(),camera.ViewPose().yaw);
                    if(std::hypot(axis[0],axis[1])>.001f)heading=std::atan2(axis[0],axis[1])*180.f/3.141592654f;
                }
            }
            CancelOffensiveApproach();PrepareOffensive();
            const bool started=game.BeginOffensiveSkill(rule.id,target,heading);
            if(started)StartOffensiveAnimation(rule);
            else skillMessage=movementMessage="Espera antes de lanzar";
            WorldReport();Report();return started;
        }
        const auto* actor=SelectedActor();
        std::uint32_t id=actor&&m2::net::IsCombatTargetType(actor->type)&&!actor->dead?actor->vid:0;
        if(actor&&m2::net::IsPlayerActor(*actor)){
            if(!m2::net::IsDispelPlayerTarget(*actor)){
                skillMessage=movementMessage="Necesitas un PvP activo con este jugador";WorldReport();Report();return false;
            }
            id=actor->vid;
        }
        if(!id){const auto list=NearbyEnemies();if(list.empty()){movementMessage="No hay enemigos cerca";WorldReport();return false;}id=list.front();}
        const auto chosen=game.Actors().find(id);
        if(chosen==game.Actors().end())return false;
        const auto generation=chosen->second.generation;
        PrepareOffensive();
        if(game.Target().requestedVid!=id&&!game.SendTarget(id))return false;
        offensiveEnemy=id;offensiveEnemyGeneration=generation;chargeRequestedAt={};pendingOffensiveSkill=rule.id;offensiveApproachStarted=nextOffensiveRoute=std::chrono::steady_clock::now();
        movementMessage="Preparando "+std::string(rule.name);WorldReport();Report();return true;
    }
    void UpdateOffensive(){
        if(page!=4)return;
        UpdateClassOffensiveEffect();
        if(WorldActionModal()||ItemOverlay()||NpcModal()||skillsOpen||game.Combat().dead||game.Combat().stunned){CancelOffensiveApproach();game.CancelOffensiveSkill();return;}
        if(offensiveEnemy){
            const auto* rule=m2::net::OffensiveSkillRule(pendingOffensiveSkill);
            const auto now=std::chrono::steady_clock::now();
            if(!rule||game.GetState()!=m2::net::GameState::World||!OffensivePresentationReady(*rule)||
               game.Target().requestedVid!=offensiveEnemy||now-offensiveApproachStarted>std::chrono::seconds(15)){
                CancelOffensiveApproach();movementMessage="Acercamiento cancelado";return;}
            const auto found=game.Actors().find(offensiveEnemy);
            if(found==game.Actors().end()||found->second.generation!=offensiveEnemyGeneration){
                CancelOffensiveApproach();return;
            }
            if(game.Target().vid!=offensiveEnemy)return;
            const auto* actor=&found->second;
            if(!m2::net::IsAttackableOffensiveTarget(rule->id,*actor,game.Target())){CancelOffensiveApproach();return;}
            const auto pose=game.SampleActor(*actor);const float distance=std::hypot(pose.x-GlobalX(),pose.y-GlobalY());
            const auto& cell=terrainScene.Center();
            const float x=pose.x-cell.baseX,y=pose.y-cell.baseY;
            float ground=pose.z;
            const bool clear=!rule->job||(WorldHeight(x,y,ground)&&!CombatTargetLineBlocked(x,y,ground));
            if(clear&&distance>=rule->minimumRange+(rule->minimumRange>0?10.f:0.f)&&
               distance<m2::net::OffensiveTargetRange(game.World(),*rule,actor->race)){
                if(chargeRequestedAt.time_since_epoch().count()&&!game.SkillActiveMs(m2::net::WarriorCharge)){
                    if(moving)StopMovement();
                    if(now-chargeRequestedAt>std::chrono::seconds(2)){
                        CancelOffensiveApproach();movementMessage="La carga ha terminado";
                    }
                    return;
                }
                const auto target=offensiveEnemy;CancelOffensiveApproach();
                heading=std::atan2(pose.x-GlobalX(),pose.y-GlobalY())*180.f/3.141592654f;if(heading<0)heading+=360;
                std::vector<std::uint32_t> visible;
                if(rule->id==m2::net::ArrowShowerSkillId)visible.assign(actorVisibleLast.begin(),actorVisibleLast.end());
                if(game.BeginOffensiveSkill(rule->id,target,heading,visible)){
                    StartOffensiveAnimation(*rule);
                    if(rule->id==m2::net::LightningCallSkillId)BeginLightningCall(target,actor->generation,pose.x,pose.y);
                    else if(rule->job&&rule->id!=m2::net::DragonRoarSkillId&&rule->id!=m2::net::DragonShotSkillId&&rule->id!=m2::net::QuickAttackSkillId&&rule->id!=m2::net::PoisonCloudSkillId&&rule->id!=m2::net::PoisonArrowSkillId&&rule->id!=m2::net::RepeatedShotSkillId&&rule->id!=m2::net::ArrowShowerSkillId)BeginClassOffensiveEffect(*rule,x,y,ground);
                    else if(rule->id==m2::net::SwordShotSkillId)BeginSwordShotEffects(target);
                }else movementMessage="El enemigo se ha movido o no puedes lanzar todavía";
                WorldReport();Report();
            }else{
                if(!chargeRequestedAt.time_since_epoch().count()&&rule->delivery==m2::net::OffensiveDelivery::Charge&&distance>=m2::net::OffensiveTargetRange(game.World(),*rule,actor->race)&&game.PrepareWarriorCharge(offensiveEnemy))
                    chargeRequestedAt=now;
                const auto route=FollowEnemyRoute(pose,now,nextOffensiveRoute,float(m2::net::OffensiveApproachDistance(
                    m2::net::OffensiveTargetRange(game.World(),*rule,actor->race))));
                if(route==EnemyRoute::Unreachable){
                    CancelOffensiveApproach();movementMessage="No hay camino hasta el enemigo";WorldReport();return;
                }
                if(route==EnemyRoute::Started){
                    ++offensiveApproaches;movementMessage="Ajustando la distancia para "+std::string(rule->name);WorldReport();
                }
            }
        }
        if(rollingDagger){
            UpdateRollingDagger();
            if(game.OffensiveSkill().id==m2::net::RollingDaggerSkillId)return;
        }
        if(game.OffensiveSkill().active){
            const auto* rule=m2::net::OffensiveSkillRule(game.OffensiveSkill().id);
            if(!rule||!OffensivePresentationReady(*rule)){game.CancelOffensiveSkill();return;}
            if(rule->id==m2::net::DragonShotSkillId){UpdateDragonShotContacts(*rule);return;}
            if(rule->id==m2::net::QuickAttackSkillId){UpdateQuickAttack();return;}
            if(rule->id==m2::net::FingerStrikeSkillId){UpdateFingerStrikeContact();return;}
            if(rule->id==m2::net::AmbushSkillId){UpdateAmbushContact();return;}
            if(rule->delivery==m2::net::OffensiveDelivery::SelfArea){UpdateStompSounds();return;}
            if(rule->delivery!=m2::net::OffensiveDelivery::TypedHit)return;
            std::vector<std::uint32_t> visible;
            for(const auto& [vid,actor]:game.Actors())
                if(m2::net::IsBasicAttackEnemy(actor)&&(actorRaces.count(actor.race)||m2::net::IsPlayerActor(actor)))
                    visible.push_back(vid);
            if(game.PulseOffensiveSkill(visible))WorldReport();
        }
    }
    void OffensiveDiagnostics(std::ostringstream& out)const{
        const auto& a=game.OffensiveSkill();out<<",\"offensive_skill_id\":"<<a.id<<",\"offensive_active\":"<<(a.active?"true":"false")<<",\"offensive_approaching\":"<<(offensiveEnemy?"true":"false")
            <<",\"offensive_mana_observed\":"<<(a.manaObserved?"true":"false")<<",\"offensive_window_closed\":"<<(a.windowClosed?"true":"false")
            <<",\"offensive_casts_queued\":"<<a.castsQueued<<",\"offensive_casts_sent\":"<<a.castsSent<<",\"offensive_motions_sent\":"<<a.motionsSent
            <<",\"offensive_hits_queued\":"<<a.hitsQueued<<",\"offensive_hits_sent\":"<<a.hitsSent<<",\"offensive_latest_victims\":"<<a.latestVictims
            <<",\"offensive_last_damage_flags\":"<<a.lastDamageFlags<<",\"offensive_damage_events\":"<<a.damageEvents<<",\"offensive_positive_damage_events\":"<<a.positiveDamageEvents<<",\"offensive_cancellations\":"<<a.cancellations
            <<",\"offensive_draws\":"<<offensiveDraws<<",\"offensive_synced_draws\":"<<offensiveSyncedDraws<<",\"offensive_approaches\":"<<offensiveApproaches
            <<",\"offensive_level\":"<<unsigned(game.Skills().levels[2].level)<<",\"offensive_cooldown_ms\":"<<game.SkillCooldownMs(2)<<",\"pulse_level\":"<<unsigned(game.Skills().levels[m2::net::PulseSkillId].level)
            <<",\"pulse_cooldown_ms\":"<<game.SkillCooldownMs(m2::net::PulseSkillId)<<",\"stomp_level\":"<<unsigned(game.Skills().levels[m2::net::StompSkillId].level)
            <<",\"stomp_cooldown_ms\":"<<game.SkillCooldownMs(m2::net::StompSkillId)
            <<",\"sword_shot_level\":"<<unsigned(game.Skills().levels[m2::net::SwordShotSkillId].level)
            <<",\"sword_shot_cooldown_ms\":"<<game.SkillCooldownMs(m2::net::SwordShotSkillId)
            <<",\"offensive_shots_queued\":"<<a.shotsQueued<<",\"offensive_shots_sent\":"<<a.shotsSent;
    }
