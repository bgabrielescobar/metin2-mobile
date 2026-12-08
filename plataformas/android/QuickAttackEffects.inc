    struct QuickAttackPhase {
        m2::effects::BakedEffect track;
        std::array<double,2> start{};
        std::array<float,3> offset{};
    };
    struct QuickAttackEffectState {
        unsigned model,grade;
        std::uint32_t started;
        LocalRenderPose departure;
        std::optional<LocalRenderPose> arrival;
        double warpAt=0,stoppedAt=std::numeric_limits<double>::infinity();
        std::uint32_t generation=0;
    };
    std::array<std::array<QuickAttackPhase,3>,4> quickAttackPhases;
    EffectView quickAttackView;
    std::optional<QuickAttackEffectState> quickAttackEffect;
    std::map<std::uint32_t,QuickAttackEffectState> remoteQuickAttackEffects;
    double quickAttackEffectLifetime=0;

    bool LoadQuickAttackEffects(std::string& error){
        const std::string root="effects/quick-attack/";
        std::vector<std::uint8_t> bytes;
        if(!AssetBytes(root+"manifest.json",bytes,error,8192))return false;
        rapidjson::Document doc;doc.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(!doc.IsObject()||!doc.HasMember("grades")||!doc["grades"].IsArray()||doc["grades"].Size()!=4||
           !doc.HasMember("textures")||!doc["textures"].IsUint()||doc["textures"].GetUint()!=4)return false;
        std::vector<m2::assets::DecodedTexture> textures(4);
        for(unsigned i=0;i<textures.size();++i){
            if(!AssetBytes(root+std::to_string(i)+".dds",bytes,error,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),textures[i],error,2*1024*1024))return false;
        }
        quickAttackEffectLifetime=0;
        for(unsigned grade=0;grade<4;++grade){
            const auto& rows=doc["grades"][grade];
            if(!rows.IsArray()||rows.Size()!=3)return false;
            for(unsigned phase=0;phase<3;++phase){
                auto& cue=quickAttackPhases[grade][phase];
                const auto& row=rows[phase];
                if(!row.IsArray()||row.Size()!=5)return false;
                for(const auto& v:row.GetArray())if(!v.IsNumber()||!std::isfinite(v.GetDouble()))return false;
                cue.start={row[0].GetDouble(),row[1].GetDouble()};
                cue.offset={row[2].GetFloat(),row[3].GetFloat(),row[4].GetFloat()};
                if(!AssetBytes(root+std::to_string(grade)+"-"+std::to_string(phase)+".m2effect",bytes,error,2*1024*1024)||
                   !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),cue.track,error)||
                   cue.track.textureCount>textures.size()||cue.track.framesPerSecond!=60)return false;
                quickAttackEffectLifetime=std::max(quickAttackEffectLifetime,
                    std::max(cue.start[0],cue.start[1])+cue.track.frames.size()/60.);
            }
        }
        return quickAttackView.Load(textures,error);
    }
    void BeginQuickAttackEffects(){
        quickAttackEffect=QuickAttackEffectState{modelRace/4u,quickAttackCast.grade,quickAttackCast.started,
            {ActorPosition(),heading},std::nullopt};
    }
    void DrawQuickAttackPhases(QuickAttackEffectState& cast,double age,bool casting){
        if(cast.grade>=4||cast.model>=2)return;
        if(!casting)cast.stoppedAt=std::min(cast.stoppedAt,age);
        for(unsigned i=0;i<3;++i){
            const auto& cue=quickAttackPhases[cast.grade][i];
            const auto event=cue.start[cast.model];
            if(age<event||event>cast.stoppedAt||(i>0&&!cast.arrival))continue;
            auto particles=m2::effects::SampleBakedEffect(cue.track,age-event);
            if(particles.empty())continue;
            const auto& p=cue.offset;
            const m2::model::Matrix4 offset{1,0,0,0,0,1,0,0,0,0,1,0,p[0],p[1],p[2],1};
            const auto draw=[&](const auto& batch,const LocalRenderPose& pose){
                if(!batch.empty())quickAttackView.Draw(batch,terrainView.WorldToClip(),pose.position,
                    pose.heading,offset,width,height,false,ParticleSourceBlend::Alpha,1.f,i<2);
            };
            if(i==2){draw(particles,*cast.arrival);continue;}
            // Unattached particles retain the emitter origin at their birth frame.
            std::vector<m2::effects::FlatParticle> before,after;
            for(const auto& q:particles){
                const double born=event+q.birthFrame/60.;
                if(born<=cast.stoppedAt)(cast.arrival&&born>=cast.warpAt?after:before).push_back(q);
            }
            draw(before,cast.departure);
            if(cast.arrival)draw(after,*cast.arrival);
        }
    }

    void DrawQuickAttackEffects(){
        if(quickAttackEffect){
            const auto dt=std::uint32_t(frameActorTime-quickAttackEffect->started);
            if(dt<=0x7fffffffu){
                if(dt/1000.>=quickAttackEffectLifetime)quickAttackEffect.reset();
                else DrawQuickAttackPhases(*quickAttackEffect,dt/1000.,game.OffensiveSkill().active&&
                    game.OffensiveSkill().id==m2::net::QuickAttackSkillId);
            }
        }
        for(auto it=remoteQuickAttackEffects.begin();it!=remoteQuickAttackEffects.end();){
            const auto found=game.Actors().find(it->first);
            if(found==game.Actors().end()||found->second.generation!=it->second.generation||
               std::uint32_t(frameActorTime-it->second.started)/1000.>=quickAttackEffectLifetime)
                it=remoteQuickAttackEffects.erase(it);
            else ++it;
        }
        const auto& cell=terrainScene.Center();
        for(const auto vid:actorVisibleLast){
            const auto found=game.Actors().find(vid);
            if(found==game.Actors().end())continue;
            const auto& actor=found->second;
            if(!m2::net::IsPlayerActor(actor)||(actor.race!=1&&actor.race!=5))continue;
            const auto& motion=actor.meleeSkill;
            auto it=remoteQuickAttackEffects.find(vid);
            const bool casting=motion.skill==m2::net::QuickAttackSkillId&&!actor.dead&&!actor.stunned;
            if(casting&&(it==remoteQuickAttackEffects.end()||it->second.started!=motion.startedMs)){
                if(std::uint32_t(frameActorTime-motion.startedMs)/1000.>=quickAttackEffectLifetime)continue;
                const float x=motion.x-cell.baseX,y=motion.y-cell.baseY;
                float ground=0;
                if(!WorldHeight(x,y,ground))continue;
                QuickAttackEffectState state{actor.race/4u,motion.grade,motion.startedMs,
                    {{x,-y,ground},motion.heading},std::nullopt};
                state.generation=actor.generation;
                it=remoteQuickAttackEffects.insert_or_assign(vid,state).first;
            }
            if(it==remoteQuickAttackEffects.end())continue;
            auto& state=it->second;
            const double age=std::uint32_t(frameActorTime-state.started)/1000.;
            if(casting&&!state.arrival&&age>=(state.grade==3?.240876:.25)){
                const auto pose=m2::net::GameClient::SampleActorAt(actor,frameActorTime);
                const float x=pose.x-cell.baseX,y=pose.y-cell.baseY;
                float ground=0;
                // A blocked warp keeps its origin. Allow time for the remote WAIT
                // position before committing the emitter to either location.
                if((std::hypot(pose.x-motion.x,pose.y-motion.y)>1.f||age>=.456204)&&WorldHeight(x,y,ground)){
                    state.arrival=LocalRenderPose{{x,-y,ground},pose.rotation};
                    state.warpAt=state.grade==3?.240876:.25;
                }
            }
            DrawQuickAttackPhases(state,age,casting);
        }
    }
