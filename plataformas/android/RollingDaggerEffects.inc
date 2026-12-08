    using RollOrigin=std::array<float,3>;
    struct RollTrail {
        unsigned model,grade;
        std::uint32_t started,generation;
        float facing;
        std::vector<std::pair<double,RollOrigin>> origins;
        double stopped=std::numeric_limits<double>::infinity();
    };
    EffectView rollView;
    std::array<std::array<std::array<m2::effects::BakedEffect,4>,4>,2> rollTracks;
    double rollLifetime=0;
    std::optional<RollTrail> localRollTrail;
    std::map<std::uint32_t,RollTrail> remoteRollTrails;

    bool LoadRollingDaggerEffects(std::string& error){
        const std::string root="effects/rolling-dagger/";
        std::vector<std::uint8_t> bytes;
        std::vector<m2::assets::DecodedTexture> textures(9);
        for(unsigned i=0;i<textures.size();++i){
            if(!AssetBytes(root+std::to_string(i)+".dds",bytes,error,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),textures[i],error,2*1024*1024))return false;
        }
        rollLifetime=0;
        for(unsigned model=0;model<2;++model)for(unsigned grade=0;grade<4;++grade){
            for(unsigned channel=0;channel<4;++channel){
                auto& track=rollTracks[model][grade][channel];
                const auto name=std::to_string(model)+"-"+std::to_string(grade)+"-"+std::to_string(channel);
                if(!AssetBytes(root+name+".m2effect",bytes,error,2*1024*1024)||
                   !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,error)||
                   track.textureCount>textures.size()||track.framesPerSecond!=60)return false;
                rollLifetime=std::max(rollLifetime,track.frames.size()/60.);
            }
        }
        return rollView.Load(textures,error);
    }
    static RollOrigin RollingOriginAt(const RollTrail& trail,double age){
        const auto& rows=trail.origins;
        const auto b=std::lower_bound(rows.begin(),rows.end(),age,[](const auto& row,double t){return row.first<t;});
        if(b==rows.end())return rows.back().second;
        if(b==rows.begin())return b->second;
        const auto& a=*(b-1);
        const float t=float((age-a.first)/(b->first-a.first));
        RollOrigin origin;
        for(unsigned i=0;i<3;++i)origin[i]=a.second[i]+(b->second[i]-a.second[i])*t;
        return origin;
    }
    void DrawRollTrail(RollTrail& trail,double age,bool casting){
        if(trail.grade>=4||trail.model>=2||trail.origins.empty())return;
        if(!casting)trail.stopped=std::min(age,trail.stopped);
        const auto& origin=trail.origins.back().second;
        const float angle=trail.facing*.01745329252f,c=std::cos(angle),s=std::sin(angle);
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        for(unsigned channel=0;channel<4;++channel){
            auto particles=m2::effects::SampleBakedEffect(rollTracks[trail.model][trail.grade][channel],age);
            particles.erase(std::remove_if(particles.begin(),particles.end(),[&](const auto& q){
                return q.birthFrame/60.>trail.stopped;
            }),particles.end());
            // Foot and detached body particles keep the actor position at emission.
            // The fourth channel follows the current actor matrix.
            if(channel!=3)for(auto& q:particles){
                const auto birth=RollingOriginAt(trail,q.birthFrame/60.);
                const float dx=birth[0]-origin[0],dy=birth[1]-origin[1];
                q.x+=c*dx+s*dy;q.y+=c*dy-s*dx;q.z+=birth[2]-origin[2];
            }
            if(!particles.empty())rollView.Draw(particles,terrainView.WorldToClip(),origin,trail.facing,
                identity,width,height);
        }
    }
    void DrawRollingDaggerEffects(){
        using namespace m2::net;
        if(localRollTrail){
            auto& trail=*localRollTrail;
            const auto dt=std::uint32_t(frameActorTime-trail.started);
            if(dt<0x80000000u){
                if(dt/1000.>=rollLifetime)localRollTrail.reset();
                else DrawRollTrail(trail,dt/1000.,game.OffensiveSkill().active&&game.OffensiveSkill().id==RollingDaggerSkillId);
            }
        }
        for(auto it=remoteRollTrails.begin();it!=remoteRollTrails.end();){
            const auto actor=game.Actors().find(it->first);
            if(actor==game.Actors().end()||actor->second.generation!=it->second.generation||
               std::uint32_t(frameActorTime-it->second.started)/1000.>=rollLifetime)it=remoteRollTrails.erase(it);
            else ++it;
        }
        const auto& cell=terrainScene.Center();
        for(const auto vid:actorVisibleLast){
            const auto found=game.Actors().find(vid);
            if(found==game.Actors().end())continue;
            const auto& actor=found->second;
            if(!IsPlayerActor(actor)||(actor.race!=1&&actor.race!=5))continue;
            const auto& cast=actor.meleeSkill;
            const bool casting=cast.skill==RollingDaggerSkillId&&!actor.dead&&!actor.stunned;
            auto it=remoteRollTrails.find(vid);
            if(casting&&(it==remoteRollTrails.end()||it->second.started!=cast.startedMs)){
                if(std::uint32_t(frameActorTime-cast.startedMs)/1000.>=rollLifetime)continue;
                const float x=cast.x-cell.baseX,y=cast.y-cell.baseY;
                float ground=0;
                if(!WorldHeight(x,y,ground))continue;
                RollTrail trail{actor.race/4u,cast.grade,cast.startedMs,actor.generation,cast.heading,{{0.,{x,-y,ground}}}};
                it=remoteRollTrails.insert_or_assign(vid,std::move(trail)).first;
            }
            if(it==remoteRollTrails.end())continue;
            auto& trail=it->second;
            const double age=std::uint32_t(frameActorTime-trail.started)/1000.;
            if(age-trail.origins.back().first>=1./60.){
                const auto pose=GameClient::SampleActorAt(actor,frameActorTime);
                const float x=pose.x-cell.baseX,y=pose.y-cell.baseY;
                float ground=0;
                if(WorldHeight(x,y,ground))trail.origins.emplace_back(age,RollOrigin{x,-y,ground});
            }
            DrawRollTrail(trail,age,casting);
        }
    }
