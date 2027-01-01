    EffectView spinEffects;m2::effects::FlatEffect spinDefinition;
    std::map<unsigned,m2::model::AttachmentPose> spinFeet;
    std::string spinEffectSha,spinEffectError;
    bool spinEffectPlaying=false;double spinEffectStarted=0;
    unsigned spinEffectStarts=0,spinEffectSynced=0;
    bool LoadSpinEffects(){
        std::vector<std::uint8_t> bytes;spinFeet.clear();spinEffectError.clear();
        if(!AssetBytes("effects/spin.m2effect",bytes,spinEffectError,16384)||!m2::effects::DecodeFlatEffect(bytes.data(),bytes.size(),spinDefinition,spinEffectError))return false;
        if(spinDefinition.emitters.size()!=2||spinDefinition.emitters[0].texture!=0||spinDefinition.emitters[1].texture!=1)return false;
        std::vector<m2::assets::DecodedTexture> images;
        for(const char* name:{"palbang_spin.dds","palbang_spin_round.dds"}){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(std::string("effects/")+name,bytes,spinEffectError,4*1024*1024)||!m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,spinEffectError,4*1024*1024))return false;
            images.push_back(std::move(image));
        }
        for(unsigned race:{0u,4u}){
            m2::model::AttachmentPose track;
            if(!AssetBytes("effects/race"+std::to_string(race)+"/footsteps.m2attach",bytes,spinEffectError,128032)||!m2::model::DecodeAttachment(bytes.data(),bytes.size(),track,spinEffectError)||track.hands!=1)return false;
            spinFeet.emplace(race,std::move(track));
        }
        if(!AssetBytes("effects/manifest.json",bytes,spinEffectError,128*1024))return false;
        spinEffectSha=Hash(bytes.data(),bytes.size());return spinEffects.Load(images,spinEffectError);
    }
    void ResetSpinEffects(){spinEffectPlaying=false;spinEffectStarted=0;spinEffectStarts=spinEffectSynced=0;spinEffects.ResetStats();}
    void BeginSpinEffects(){spinEffectPlaying=true;spinEffectStarted=modelSeconds;++spinEffectStarts;}
    void DrawSpinEffects(){
        if(!spinEffectPlaying)return;
        if(game.GetState()!=m2::net::GameState::World||!skillAnimating||characterView.CurrentAnimation()!=m2::net::SpinClip||
           game.Combat().dead||game.Combat().stunned||WorldActionModal()||ItemOverlay()||NpcModal()||skillsOpen){spinEffectPlaying=false;return;}
        const double elapsed=modelSeconds-spinEffectStarted;
        if(elapsed<0||elapsed>m2::net::SpinDuration){spinEffectPlaying=false;return;}
        const auto found=spinFeet.find(modelRace);m2::model::FrameSample sample;m2::model::Matrix4 bone;
        if(found==spinFeet.end()||!characterView.SamplePose(modelSeconds,sample)||!m2::model::SampleAttachment(found->second,sample,0,bone))return;
        const auto particles=m2::effects::SampleFlatEffect(spinDefinition,elapsed);
        if(spinEffects.Draw(particles,terrainView.WorldToClip(),ActorPosition(),heading,bone,width,height)&&sample.first==characterView.Stats().sampledFrame)++spinEffectSynced;
    }
    void SpinEffectDiagnostics(std::ostringstream& out)const{
        const auto& s=spinEffects.Stats();
        out<<",\"spin_effect_ready\":"<<(spinEffects.Ready()?"true":"false")<<",\"spin_effect_active\":"<<(spinEffectPlaying?"true":"false")
           <<",\"spin_effect_starts\":"<<spinEffectStarts<<",\"spin_effect_draws\":"<<s.draws<<",\"spin_effect_quads\":"<<s.quads
           <<",\"spin_effect_live\":"<<(spinEffectPlaying?s.live:0)<<",\"spin_effect_mask\":"<<s.textureMask<<",\"spin_effect_synced\":"<<spinEffectSynced
           <<",\"spin_effect_texture_bytes\":"<<s.textureBytes<<",\"spin_effect_manifest_sha256\":"<<Quote(spinEffectSha);
    }

    EffectView pulseEffects;
    std::map<unsigned,m2::effects::BakedEffect> pulseSequences;
    bool pulseEffectPlaying=false;
    double pulseEffectStarted=0;
    std::int32_t pulseEffectX=0,pulseEffectY=0;
    float pulseEffectZ=0,pulseEffectHeading=0;
    unsigned pulseEffectStarts=0;
    std::string pulseEffectError,pulseEffectSha;

    bool LoadPulseEffects(){
        std::vector<std::uint8_t> bytes;
        std::vector<m2::assets::DecodedTexture> images;
        for(unsigned i=0;i<4;++i){
            m2::assets::DecodedTexture image;
            const auto name="effects/pulse/texture"+std::to_string(i)+".dds";
            if(!AssetBytes(name,bytes,pulseEffectError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,pulseEffectError,2*1024*1024))return false;
            images.push_back(std::move(image));
        }
        pulseSequences.clear();
        for(unsigned race:{0u,4u}){
            m2::effects::BakedEffect sequence;
            const auto name="effects/pulse/race"+std::to_string(race)+".m2effect";
            if(!AssetBytes(name,bytes,pulseEffectError,2*1024*1024)||
               !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),sequence,pulseEffectError)||
               sequence.textureCount!=images.size())return false;
            pulseSequences.emplace(race,std::move(sequence));
        }
        if(!AssetBytes("effects/pulse/manifest.json",bytes,pulseEffectError,128*1024))return false;
        pulseEffectSha=Hash(bytes.data(),bytes.size());
        return pulseEffects.Load(images,pulseEffectError);
    }
    void ResetPulseEffects(){
        pulseEffectPlaying=false;
        pulseEffectStarts=0;
        pulseEffects.ResetStats();
    }
    void BeginPulseEffects(){
        if(!pulseEffects.Ready()||!pulseSequences.count(modelRace))return;
        pulseEffectPlaying=true;
        pulseEffectStarted=modelSeconds;
        pulseEffectX=GlobalX();
        pulseEffectY=GlobalY();
        pulseEffectZ=localHeight;
        pulseEffectHeading=heading;
        ++pulseEffectStarts;
    }
    void DrawPulseEffects(){
        if(!pulseEffectPlaying)return;
        const auto& attack=game.OffensiveSkill();
        const auto elapsed=modelSeconds-pulseEffectStarted;
        const auto* rule=m2::net::OffensiveSkillRule(m2::net::PulseSkillId);
        if(game.GetState()!=m2::net::GameState::World||attack.id!=m2::net::PulseSkillId||!attack.active||
           !skillAnimating||characterView.CurrentAnimation()!=rule->clip||elapsed<0||elapsed>=rule->duration||
           game.Combat().dead||game.Combat().stunned||WorldActionModal()||ItemOverlay()||NpcModal()||skillsOpen){
            pulseEffectPlaying=false;
            return;
        }
        const auto& center=terrainScene.Center();
        const std::array<float,3> origin{float(pulseEffectX-center.baseX),-float(pulseEffectY-center.baseY),pulseEffectZ};
        DrawPulseAt(modelRace,elapsed,origin,pulseEffectHeading);
    }
    void DrawPulseAt(unsigned race,double elapsed,const std::array<float,3>& origin,float facing){
        const auto sequence=pulseSequences.find(race);
        if(sequence==pulseSequences.end())return;
        const auto particles=m2::effects::SampleBakedEffect(sequence->second,elapsed);
        constexpr m2::model::Matrix4 identity{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
        pulseEffects.Draw(particles,terrainView.WorldToClip(),origin,facing,identity,width,height);
    }
    void PulseEffectDiagnostics(std::ostringstream& out)const{
        const auto& s=pulseEffects.Stats();
        out<<",\"pulse_effect_ready\":"<<(pulseEffects.Ready()?"true":"false")
           <<",\"pulse_effect_active\":"<<(pulseEffectPlaying?"true":"false")<<",\"pulse_effect_starts\":"<<pulseEffectStarts
           <<",\"pulse_effect_draws\":"<<s.draws<<",\"pulse_effect_quads\":"<<s.quads
           <<",\"pulse_effect_live\":"<<(pulseEffectPlaying?s.live:0)<<",\"pulse_effect_mask\":"<<s.textureMask
           <<",\"pulse_effect_manifest_sha256\":"<<Quote(pulseEffectSha);
    }

    EffectView strikeEffects;
    m2::effects::EffectMesh strikeEffectMesh;
    std::map<unsigned,m2::model::AttachmentPose> strikeFeet;
    std::map<unsigned,m2::effects::BakedEffect> strikeParticles;
    std::string strikeEffectError,strikeEffectSha;

    bool LoadStrikeEffects(){
        constexpr const char* directory="effects/strike/";
        std::vector<std::uint8_t> bytes;
        if(!AssetBytes(std::string(directory)+"gyeoksantau.mde",bytes,strikeEffectError,2*1024*1024)||
           !m2::effects::DecodeEffectMesh(bytes.data(),bytes.size(),strikeEffectMesh,strikeEffectError))return false;
        std::vector<m2::assets::DecodedTexture> images;
        for(const char* name:{"bottom_under.dds","spark copy.dds","sparkred.dds","wave.tga"}){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(std::string(directory)+name,bytes,strikeEffectError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,strikeEffectError,2*1024*1024))return false;
            images.push_back(std::move(image));
        }
        strikeFeet.clear();
        strikeParticles.clear();
        for(unsigned race:{0u,4u}){
            const std::string prefix=std::string(directory)+"race"+std::to_string(race)+"/";
            m2::model::AttachmentPose feet;
            m2::effects::BakedEffect sequence;
            if(!AssetBytes(prefix+"footsteps.m2attach",bytes,strikeEffectError,128032)||
               !m2::model::DecodeAttachment(bytes.data(),bytes.size(),feet,strikeEffectError)||feet.hands!=1||
               !AssetBytes(prefix+"particles.m2effect",bytes,strikeEffectError,2*1024*1024)||
               !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),sequence,strikeEffectError)||
               sequence.textureCount!=images.size()-1)return false;
            strikeFeet.emplace(race,std::move(feet));
            strikeParticles.emplace(race,std::move(sequence));
        }
        if(!AssetBytes(std::string(directory)+"manifest.json",bytes,strikeEffectError,128*1024))return false;
        strikeEffectSha=Hash(bytes.data(),bytes.size());
        return strikeEffects.Load(images,strikeEffectError);
    }
    void DrawStrikeEffects(){
        const auto& attack=game.OffensiveSkill();
        if(!strikeEffects.Ready()||game.GetState()!=m2::net::GameState::World||
           attack.id!=m2::net::StrikeSkillId||!attack.active||!skillAnimating||characterView.CurrentAnimation()!=skillAnimation||
           game.Combat().dead||game.Combat().stunned||WorldActionModal()||ItemOverlay()||NpcModal()||skillsOpen)return;
        m2::model::FrameSample sample;
        const bool sampled=characterView.SamplePose(modelSeconds,sample);
        DrawStrikeAt(modelRace,modelSeconds-offensiveAnimationStarted,ActorPosition(),heading,sampled?&sample:nullptr);
    }
    void DrawStrikeAt(unsigned race,double elapsed,const std::array<float,3>& origin,float facing,
                      const m2::model::FrameSample* sample){
        if(elapsed<m2::effects::StrikeEffectEvent)return;
        const auto feet=strikeFeet.find(race);
        const auto particles=strikeParticles.find(race);
        if(feet==strikeFeet.end()||particles==strikeParticles.end())return;
        const auto& view=terrainView.WorldToClip();
        const auto meshes=m2::effects::SampleStrikeMeshes(strikeEffectMesh,elapsed);
        if(!meshes.empty()&&sample){
            m2::model::Matrix4 bone;
            if(m2::model::SampleAttachment(feet->second,*sample,0,bone)){
                const float radians=facing*3.141592654f/180.f,c=std::cos(radians),s=std::sin(radians);
                bone[13]+=m2::effects::StrikeEffectForward;
                const auto world=m2::model::ComposeAttachment({c,s,0,0,-s,c,0,0,0,0,1,0,origin[0],origin[1],origin[2],1},bone);
                strikeEffects.DrawMeshes(meshes,3,view,world,width,height);
            }
        }
        constexpr m2::model::Matrix4 identity{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
        strikeEffects.Draw(m2::effects::SampleBakedEffect(particles->second,elapsed),view,origin,facing,identity,width,height);
    }
    void StrikeEffectDiagnostics(std::ostringstream& out)const{
        const auto& s=strikeEffects.Stats();
        out<<",\"strike_effect_ready\":"<<(strikeEffects.Ready()?"true":"false")
           <<",\"strike_effect_mesh_draws\":"<<s.meshDraws<<",\"strike_effect_triangles\":"<<s.meshTriangles
           <<",\"strike_effect_particle_draws\":"<<s.draws<<",\"strike_effect_quads\":"<<s.quads
           <<",\"strike_effect_particle_mask\":"<<s.textureMask
           <<",\"strike_effect_manifest_sha256\":"<<Quote(strikeEffectSha);
    }

    using SkillCues=std::vector<std::pair<double,unsigned>>;
    bool ReadSkillCues(const rapidjson::Value& rows,double duration,SkillCues& out,unsigned sampleLimit=4)const{
        if(!rows.IsArray()||rows.Empty()||rows.Size()>4)return false;
        double last=-1.;
        for(const auto& row:rows.GetArray()){
            if(!row.IsArray()||row.Size()!=2||!row[0].IsNumber()||!row[1].IsUint()||row[1].GetUint()>=sampleLimit)return false;
            const auto time=row[0].GetDouble();
            if(!std::isfinite(time)||time<0||time<last||time>duration)return false;
            out.emplace_back(time,row[1].GetUint());
            last=time;
        }
        return true;
    }
    bool PlayGameSound(unsigned clip){
        m2::android::JavaCall call(activity);
        if(!call.type)return false;
        const auto method=call.env->GetMethodID(call.type,"playGameSound","(I)V");
        if(method)call.env->CallVoidMethod(activity->clazz,method,static_cast<jint>(clip));
        return call.Result("playGameSound","M2Audio")&&method;
    }
    template<typename Play>
    static unsigned ConsumeSoundCues(const SkillCues& cues,std::size_t& next,double elapsed,Play play){
        unsigned requests=0;
        while(next<cues.size()&&elapsed>=cues[next].first){
            const auto [time,clip]=cues[next++];
            // Skip expired cues after a long frame or a suspended activity.
            if(elapsed-time<=.15&&play(clip))++requests;
        }
        return requests;
    }
    unsigned PlaySoundCues(const SkillCues& cues,std::size_t& next,double elapsed,unsigned bank=0){
        return ConsumeSoundCues(cues,next,elapsed,[&](unsigned clip){return PlayGameSound(bank+clip);});
    }
    struct StompPresentation {
        m2::effects::BakedEffect particles;
        SkillCues cues;
    };
    EffectView stompEffects;
    std::map<unsigned,StompPresentation> stompPresentations;
    std::size_t nextStompSound=0;
    unsigned stompSoundRequests=0;
    std::string stompEffectError,stompEffectSha;

    bool LoadStompEffects(){
        constexpr const char* directory="effects/stomp/";
        std::vector<std::uint8_t> bytes;
        std::vector<m2::assets::DecodedTexture> images;
        for(const char* name:{"amseup.dds","spark copy.dds","bottom_under.dds","newdaejin.dds"}){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(std::string(directory)+name,bytes,stompEffectError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,stompEffectError,2*1024*1024))return false;
            images.push_back(std::move(image));
        }
        if(!AssetBytes(std::string(directory)+"manifest.json",bytes,stompEffectError,128*1024))return false;
        stompEffectSha=Hash(bytes.data(),bytes.size());
        rapidjson::Document manifest;
        manifest.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        stompEffectError="Catálogo audiovisual incompatible";
        if(manifest.HasParseError()||!manifest.IsObject()||!manifest.HasMember("format")||
           !manifest["format"].IsString()||std::string(manifest["format"].GetString())!="m2stompfx-v1"||
           !manifest.HasMember("event")||!manifest["event"].IsNumber()||
           std::abs(manifest["event"].GetDouble()-m2::net::StompImpact)>.00001||
           !manifest.HasMember("sound_cues")||!manifest["sound_cues"].IsObject())return false;
        const auto& cues=manifest["sound_cues"];
        stompPresentations.clear();
        for(unsigned race:{0u,4u}){
            const auto key=std::to_string(race);
            StompPresentation presentation;
            if(!cues.HasMember(key.c_str())||
               !ReadSkillCues(cues[key.c_str()],m2::net::OffensiveSkillRule(m2::net::StompSkillId)->duration,presentation.cues))return false;
            if(!AssetBytes(std::string(directory)+"race"+key+".m2effect",bytes,stompEffectError,2*1024*1024)||
               !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),presentation.particles,stompEffectError)||
               presentation.particles.textureCount!=images.size())return false;
            stompPresentations.emplace(race,std::move(presentation));
        }
        stompEffectError.clear();
        return stompEffects.Load(images,stompEffectError);
    }
    void ResetStompEffects(){nextStompSound=0;stompSoundRequests=0;stompEffects.ResetStats();}
    void UpdateStompSounds(){
        const auto presentation=stompPresentations.find(modelRace);
        if(presentation==stompPresentations.end()||!skillAnimating||characterView.CurrentAnimation()!=skillAnimation)return;
        stompSoundRequests+=PlaySoundCues(presentation->second.cues,nextStompSound,modelSeconds-offensiveAnimationStarted);
    }
    void DrawStompEffects(){
        const auto& attack=game.OffensiveSkill();
        if(!stompEffects.Ready()||game.GetState()!=m2::net::GameState::World||
           attack.id!=m2::net::StompSkillId||!attack.active||!skillAnimating||characterView.CurrentAnimation()!=skillAnimation||
           game.Combat().dead||game.Combat().stunned||WorldActionModal()||ItemOverlay()||NpcModal()||skillsOpen)return;
        DrawStompAt(modelRace,modelSeconds-offensiveAnimationStarted,ActorPosition(),heading);
    }
    void DrawStompAt(unsigned race,double elapsed,const std::array<float,3>& origin,float facing){
        const auto presentation=stompPresentations.find(race);
        if(elapsed<m2::net::StompImpact||presentation==stompPresentations.end())return;
        constexpr m2::model::Matrix4 identity{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
        const auto particles=m2::effects::SampleBakedEffect(presentation->second.particles,elapsed);
        stompEffects.Draw(particles,terrainView.WorldToClip(),origin,facing,identity,width,height);
    }
    bool SampleRemoteSkillTrack(const std::map<unsigned,m2::model::AttachmentPose>& tracks,
                                unsigned race,double elapsed,m2::model::FrameSample& sample)const{
        const auto track=tracks.find(race);
        if(track==tracks.end())return false;
        m2::model::ModelData timing;
        timing.frameCount=track->second.frames;
        timing.duration=track->second.duration;
        return m2::model::SampleFrames(timing,std::min(elapsed,double(timing.duration)-.00001),sample);
    }
    void DrawRemoteWarriorEffects(){
        if(game.GetState()!=m2::net::GameState::World||!terrainScene.Ready())return;
        const auto& cell=terrainScene.Center();
        unsigned draws=0;
        for(const auto* item:visiblePlayers){
            const auto& actor=*item->actor;
            const auto& cast=actor.meleeSkill;
            const auto* rule=m2::net::OffensiveSkillRule(cast.skill);
            if(!rule||rule->job||!m2::net::IsPlayerActor(actor)||actor.dead||actor.stunned)continue;
            const auto elapsed=std::uint32_t(frameActorTime-cast.startedMs)/1000.;
            if(elapsed>=((rule->id==m2::net::ThreeWayCut||rule->id==m2::net::WarriorCharge)?bodySkillLifetime:rule->duration))continue;
            const float x=cast.x-cell.baseX,y=cast.y-cell.baseY;
            float z=0;
            if(std::hypot(x-localPosition.x,y-localPosition.y)>2500.f||!WorldHeight(x,y,z))continue;
            const std::array<float,3> origin{x,-y,z};
            switch(rule->id){
            case m2::net::ThreeWayCut:
            case m2::net::WarriorCharge:
                DrawBodyWarriorEffect((rule->id==m2::net::WarriorCharge?4u:0u)+cast.grade,elapsed,origin,cast.heading);
                break;
            case m2::net::SpinSkillId:{
                m2::model::FrameSample sample;
                m2::model::Matrix4 bone;
                if(SampleRemoteSkillTrack(spinFeet,actor.race,elapsed,sample)&&
                   m2::model::SampleAttachment(spinFeet.at(actor.race),sample,0,bone))
                    spinEffects.Draw(m2::effects::SampleFlatEffect(spinDefinition,elapsed),
                        terrainView.WorldToClip(),origin,cast.heading,bone,width,height);
                break;
            }
            case m2::net::PulseSkillId:
                DrawPulseAt(actor.race,elapsed,origin,cast.heading);
                break;
            case m2::net::StrikeSkillId:{
                m2::model::FrameSample sample;
                const bool sampled=SampleRemoteSkillTrack(strikeFeet,actor.race,elapsed,sample);
                DrawStrikeAt(actor.race,elapsed,origin,cast.heading,sampled?&sample:nullptr);
                break;
            }
            case m2::net::StompSkillId:
                DrawStompAt(actor.race,elapsed,origin,cast.heading);
                break;
            }
            if(++draws>=8)break;
        }
    }
    void StompEffectDiagnostics(std::ostringstream& out)const{
        const auto& s=stompEffects.Stats();
        out<<",\"stomp_effect_ready\":"<<(stompEffects.Ready()?"true":"false")
           <<",\"stomp_effect_draws\":"<<s.draws<<",\"stomp_effect_quads\":"<<s.quads
           <<",\"stomp_effect_mask\":"<<s.textureMask<<",\"stomp_sound_requests\":"<<stompSoundRequests
           <<",\"stomp_effect_manifest_sha256\":"<<Quote(stompEffectSha);
    }
