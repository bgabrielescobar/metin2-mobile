    struct SwordShotAssets {
        m2::model::AttachmentPose hand;
        SkillCues cues;
    };
    struct SwordShotPresentation {
        std::uint32_t target=0,generation=0;
        unsigned expectedShot=0;
        std::size_t nextCue=0;
        bool targetKnown=false,charging=false;
        m2::effects::SwordShotFlight::Position goal{};
        m2::effects::SwordShotFlight flight;
        std::chrono::steady_clock::time_point launched{},impact{};
    };
    SwordShotPresentation swordShot;
    struct RemoteSwordPresentation {
        std::uint32_t target=0,generation=0,castStartedMs=0;
        m2::effects::SwordShotFlight::Position goal{};
        m2::effects::SwordShotFlight flight;
        std::chrono::steady_clock::time_point launched{},impact{};
    };
    std::map<std::tuple<std::uint32_t,std::uint32_t,std::uint32_t>,RemoteSwordPresentation> remoteSwordShots;
    EffectView swordShotView,swordShotParticles;
    m2::effects::BakedEffect swordShotCharge,swordShotImpact;
    std::vector<m2::effects::EffectMesh> swordShotMeshes;
    std::map<unsigned,SwordShotAssets> swordShotAssets;
    std::array<float,3> swordShotMeshOffset{};
    std::array<std::array<float,4>,3> swordShotTints{};
    std::string swordShotEffectError;
    unsigned swordShotLaunches=0,swordShotSoundRequests=0;
    unsigned swordShotChargeDraws=0,swordShotTrailDraws=0,swordShotImpactDraws=0;
    unsigned remoteSwordShotLaunches=0,remoteSwordShotDraws=0,remoteSwordShotChargeDraws=0;

    bool LoadSwordShotParticles(const std::string& folder){
        std::vector<m2::assets::DecodedTexture> textures(8);
        std::vector<std::uint8_t> data;
        for(unsigned i=0;i<textures.size();++i)
            if(!AssetBytes(folder+"particle"+std::to_string(i)+".dds",data,swordShotEffectError,512*1024)||
               !m2::assets::DecodeTexture(data.data(),data.size(),textures[i],swordShotEffectError,1024*1024))return false;
        for(const auto& [name,effect]:std::array<std::pair<const char*,m2::effects::BakedEffect*>,2>{{
            {"charge",&swordShotCharge},{"impact",&swordShotImpact}}}){
            if(!AssetBytes(folder+name+".m2effect",data,swordShotEffectError,2*1024*1024)||
               !m2::effects::DecodeBakedEffect(data.data(),data.size(),*effect,swordShotEffectError)||
               effect->textureCount!=textures.size())return false;
        }
        return swordShotParticles.Load(textures,swordShotEffectError);
    }

    bool LoadSwordShotEffects(){
        constexpr const char* folder="effects/sword-shot/";
        std::vector<std::uint8_t> data;
        if(!AssetBytes(std::string(folder)+"geompung.mde",data,swordShotEffectError,2*1024*1024)||
           !m2::effects::DecodeEffectMeshParts(data.data(),data.size(),swordShotMeshes,swordShotEffectError))return false;
        m2::assets::DecodedTexture texture;
        if(!AssetBytes(std::string(folder)+"jangpung.tga",data,swordShotEffectError,2*1024*1024)||
           !m2::assets::DecodeTexture(data.data(),data.size(),texture,swordShotEffectError,2*1024*1024)||
           !AssetBytes(std::string(folder)+"manifest.json",data,swordShotEffectError,128*1024))return false;
        rapidjson::Document catalog;
        catalog.Parse(reinterpret_cast<const char*>(data.data()),data.size());
        swordShotEffectError="Catálogo del proyectil incompatible";
        if(catalog.HasParseError()||!catalog.IsObject()||!catalog.HasMember("format")||!catalog["format"].IsString()||
           std::string(catalog["format"].GetString())!="m2swordshotfx-v1"||!catalog.HasMember("release")||!catalog["release"].IsNumber()||
           std::abs(catalog["release"].GetDouble()-m2::net::SwordShotRelease)>.00001||
           !catalog.HasMember("offset")||!catalog.HasMember("tints")||!catalog["tints"].IsArray()||
           catalog["tints"].Size()!=swordShotTints.size()||swordShotMeshes.size()!=swordShotTints.size()||
           !catalog.HasMember("sound_cues")||!catalog["sound_cues"].IsObject())return false;
        const auto readVector=[](const rapidjson::Value& row,auto& values,float low,float high){
            if(!row.IsArray()||row.Size()!=values.size())return false;
            for(unsigned i=0;i<values.size();++i){
                if(!row[i].IsNumber())return false;
                const auto v=row[i].GetDouble();
                if(!std::isfinite(v)||v<low||v>high)return false;
                values[i]=float(v);
            }
            return true;
        };
        if(!readVector(catalog["offset"],swordShotMeshOffset,-1000,1000))return false;
        for(unsigned i=0;i<swordShotTints.size();++i)
            if(!readVector(catalog["tints"][i],swordShotTints[i],0,1)||swordShotMeshes[i].frames.size()!=2)return false;
        const auto& sounds=catalog["sound_cues"];
        swordShotAssets.clear();
        for(unsigned race:{0u,4u}){
            const auto key=std::to_string(race);
            SwordShotAssets asset;
            if(!sounds.HasMember(key.c_str())||
               !ReadSkillCues(sounds[key.c_str()],m2::net::OffensiveSkillRule(m2::net::SwordShotSkillId)->duration,asset.cues)||
               !AssetBytes(std::string(folder)+"race"+key+".m2attach",data,swordShotEffectError,128032)||
               !m2::model::DecodeAttachment(data.data(),data.size(),asset.hand,swordShotEffectError)||
               asset.hand.hands!=1||std::abs(asset.hand.duration-1.4f)>.00001)return false;
            swordShotAssets.emplace(race,std::move(asset));
        }
        std::vector<m2::assets::DecodedTexture> textures;
        textures.push_back(std::move(texture));
        textures.push_back({1,1,{255,255,255,255}});
        return swordShotView.Load(textures,swordShotEffectError)&&LoadSwordShotParticles(folder);
    }
    void ResetSwordShotEffects(){
        swordShot={};swordShotLaunches=swordShotSoundRequests=0;swordShotView.ResetStats();
        swordShotChargeDraws=swordShotTrailDraws=swordShotImpactDraws=0;swordShotParticles.ResetStats();
        remoteSwordShots.clear();remoteSwordShotLaunches=remoteSwordShotDraws=remoteSwordShotChargeDraws=0;
    }
    void UpdateSwordShotGoal(){
        const auto actor=game.Actors().find(swordShot.target);
        if(actor==game.Actors().end()||actor->second.generation!=swordShot.generation||actor->second.dead)return;
        const auto pose=game.SampleActor(actor->second);
        const auto& center=terrainScene.Center();
        float ground=localHeight;
        WorldHeight(pose.x-center.baseX,pose.y-center.baseY,ground);
        float height=80.f;
        if(const auto race=actorRaces.find(actor->second.race);race!=actorRaces.end()){
            const auto& bounds=actorAssets.at(race->second);
            if(bounds.declaredBounds)height=(bounds.minimum[2]+bounds.maximum[2])*.5f;
        }
        swordShot.goal={pose.x,-pose.y,ground+height};
        swordShot.targetKnown=true;
    }
    void BeginSwordShotEffects(std::uint32_t target){
        swordShot={};
        const auto actor=game.Actors().find(target);
        if(actor==game.Actors().end())return;
        swordShot.target=target;
        swordShot.generation=actor->second.generation;
        swordShot.expectedShot=game.OffensiveSkill().shotsSent+1;
        UpdateSwordShotGoal();
    }
    bool SampleSwordShotHand(const m2::model::AttachmentPose& track,double seconds,m2::model::Matrix4& hand)const{
        const double index=(track.frames-1)*std::clamp(seconds/double(track.duration),0.,1.);
        const auto first=unsigned(index);
        return m2::model::SampleAttachment(track,{first,std::min(first+1,track.frames-1),float(index-first)},0,hand);
    }
    m2::world::CollisionVec WorldHandPosition(const m2::model::Matrix4& hand,
                                                           std::array<float,3> position,float rotation)const{
        const float radians=rotation*3.141592654f/180.f,c=std::cos(radians),s=std::sin(radians);
        const auto world=m2::model::ComposeAttachment(
            {c,s,0,0,-s,c,0,0,0,0,1,0,position[0],position[1],position[2],1},hand);
        return {world[12],world[13],world[14]};
    }
    void StartSwordShotFlight(const m2::model::AttachmentPose& track){
        m2::model::Matrix4 hand;
        if(!SampleSwordShotHand(track,m2::net::SwordShotRelease,hand))return;
        const auto& center=terrainScene.Center();
        const auto position=ActorPosition();
        swordShot.flight.Start(WorldHandPosition(hand,{position[0]+center.baseX,position[1]-center.baseY,position[2]},heading),swordShot.goal);
        swordShot.launched=std::chrono::steady_clock::now();
        if(swordShot.flight.Flying())++swordShotLaunches;
    }
    void FollowRemoteSwordTarget(RemoteSwordPresentation& shot,std::uint32_t tick){
        if(shot.target==game.World().vid){
            const auto p=ActorPosition();
            shot.goal={float(GlobalX()),-float(GlobalY()),p[2]+80};
            return;
        }
        const auto found=game.Actors().find(shot.target);
        if(found==game.Actors().end()||found->second.generation!=shot.generation||found->second.dead)return;
        const auto pose=m2::net::GameClient::SampleActorAt(found->second,tick);
        const auto& center=terrainScene.Center();
        float ground=pose.z;
        WorldHeight(pose.x-center.baseX,pose.y-center.baseY,ground);
        shot.goal={pose.x,-pose.y,ground+80.f};
    }
    void UpdateRemoteSwordShots(){
        if(game.GetState()!=m2::net::GameState::World||!terrainScene.Ready()){
            remoteSwordShots.clear();return;
        }
        const auto now=std::chrono::steady_clock::now();
        const auto tick=m2::net::GameClient::ActorTimeMs();
        for(auto it=remoteSwordShots.begin();it!=remoteSwordShots.end();){
            auto& shot=it->second;
            if(shot.flight.Flying()){
                FollowRemoteSwordTarget(shot,tick);
                shot.flight.Advance(std::chrono::duration<double>(now-shot.launched).count(),shot.goal);
                if(shot.flight.Impacted())shot.impact=now;
            }
            if(!shot.flight.Flying()&&std::uint32_t(tick-shot.castStartedMs)>1400&&
               (!shot.flight.Impacted()||now-shot.impact>=std::chrono::seconds(3)))
                it=remoteSwordShots.erase(it);
            else ++it;
        }
        const auto& center=terrainScene.Center();
        for(const auto& [vid,actor]:game.Actors()){
            if(remoteSwordShots.size()>=24)break;
            const auto& cast=actor.swordCast;
            const auto key=std::make_tuple(vid,actor.generation,cast.serial);
            const double elapsed=std::uint32_t(tick-cast.startedMs)*.001;
            if(!cast.active||!cast.aimed||elapsed<m2::net::SwordShotRelease||elapsed>1.4||
               remoteSwordShots.count(key)||std::hypot(double(cast.x)-GlobalX(),double(cast.y)-GlobalY())>2500.)continue;
            const auto asset=swordShotAssets.find(actor.race);
            m2::model::Matrix4 hand;
            if(asset==swordShotAssets.end()||!SampleSwordShotHand(asset->second.hand,m2::net::SwordShotRelease,hand))continue;
            float ground=float(actor.z),destination=ground;
            WorldHeight(float(cast.x-center.baseX),float(cast.y-center.baseY),ground);
            WorldHeight(float(cast.targetX-center.baseX),float(cast.targetY-center.baseY),destination);
            auto& shot=remoteSwordShots[key];
            shot.castStartedMs=cast.startedMs;
            shot.target=cast.target;shot.generation=cast.targetGeneration;
            shot.goal={float(cast.targetX),-float(cast.targetY),destination+80.f};
            FollowRemoteSwordTarget(shot,tick);
            shot.flight.Start(WorldHandPosition(hand,{float(cast.x),-float(cast.y),ground},cast.heading),shot.goal);
            shot.launched=now;
            if(shot.flight.Flying())++remoteSwordShotLaunches;
        }
    }
    void UpdateSwordShotEffects(){
        if(!swordShot.target)return;
        if(game.GetState()!=m2::net::GameState::World||!terrainScene.Ready()){swordShot={};return;}
        const auto asset=swordShotAssets.find(modelRace);
        if(asset==swordShotAssets.end()){swordShot={};return;}
        const auto& attack=game.OffensiveSkill();
        const bool casting=attack.id==m2::net::SwordShotSkillId&&attack.active&&skillAnimating&&characterView.CurrentAnimation()==skillAnimation;
        swordShot.charging=casting&&swordShot.expectedShot;
        if(casting)
            swordShotSoundRequests+=PlaySoundCues(asset->second.cues,swordShot.nextCue,modelSeconds-offensiveAnimationStarted,4);
        if(swordShot.expectedShot||swordShot.flight.Flying())UpdateSwordShotGoal();
        if(swordShot.expectedShot&&attack.shotsSent>=swordShot.expectedShot){
            if(swordShot.targetKnown)StartSwordShotFlight(asset->second.hand);
            swordShot.expectedShot=0;
            swordShot.charging=false;
        }else if(!casting)swordShot.expectedShot=0;
        const auto now=std::chrono::steady_clock::now();
        if(swordShot.flight.Flying()){
            swordShot.flight.Advance(std::chrono::duration<double>(now-swordShot.launched).count(),swordShot.goal);
            if(swordShot.flight.Impacted())swordShot.impact=now;
        }
        const bool showingImpact=swordShot.flight.Impacted()&&now-swordShot.impact<std::chrono::milliseconds(3000);
        if(!casting&&!swordShot.flight.Flying()&&!showingImpact)swordShot={};
    }
    bool DrawSwordShotChargeAt(unsigned race,double elapsed,const std::array<float,3>& origin,float facing){
        constexpr double chargeEvent=.034063;
        if(elapsed<chargeEvent)return false;
        const auto asset=swordShotAssets.find(race);
        m2::model::Matrix4 hand;
        return asset!=swordShotAssets.end()&&SampleSwordShotHand(asset->second.hand,elapsed,hand)&&
            swordShotParticles.Draw(m2::effects::SampleBakedEffect(swordShotCharge,elapsed-chargeEvent),
                                    terrainView.WorldToClip(),origin,facing,hand,width,height);
    }
    void DrawRemoteSwordShotCharges(){
        if(!terrainScene.Ready())return;
        unsigned drawn=0;
        for(const auto vid:actorVisibleLast){
            const auto found=game.Actors().find(vid);
            if(found==game.Actors().end())continue;
            const auto cast=ActiveRemoteWarriorCast(found->second,frameActorTime);
            if(!cast||cast->rule->id!=m2::net::SwordShotSkillId||cast->elapsed>=m2::net::SwordShotRelease||
               std::hypot(double(cast->x)-GlobalX(),double(cast->y)-GlobalY())>2500.)continue;
            std::array<float,3> origin;
            if(RemoteWarriorOrigin(*cast,origin)&&DrawSwordShotChargeAt(found->second.race,cast->elapsed,origin,cast->heading)){
                ++remoteSwordShotChargeDraws;
                if(++drawn>=8)break;
            }
        }
    }
    void DrawSwordShotEffects(){
        if(game.GetState()!=m2::net::GameState::World)return;
        if(swordShot.charging&&DrawSwordShotChargeAt(modelRace,modelSeconds-offensiveAnimationStarted,ActorPosition(),heading))
            ++swordShotChargeDraws;
        DrawRemoteSwordShotCharges();
        DrawSwordShotFlight(swordShot.flight,swordShot.impact);
        for(const auto& entry:remoteSwordShots)
            if(DrawSwordShotFlight(entry.second.flight,entry.second.impact))++remoteSwordShotDraws;
    }
    bool DrawSwordShotFlight(const m2::effects::SwordShotFlight& flight,std::chrono::steady_clock::time_point impact){
        const auto& center=terrainScene.Center();
        const auto& view=terrainView.WorldToClip();
        const auto local=[&](auto point){point[0]-=center.baseX;point[1]+=center.baseY;return point;};
        if(flight.Impacted()){
            constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
            const auto age=std::chrono::duration<double>(std::chrono::steady_clock::now()-impact).count();
            if(swordShotParticles.Draw(m2::effects::SampleBakedEffect(swordShotImpact,age),
                                       view,local(flight.Location()),0,identity,width,height))++swordShotImpactDraws;
        }
        if(!flight.Flying())return false;
        std::vector<m2::effects::SwordShotFlight::Position> trail;
        trail.reserve(flight.Trail().size());
        for(const auto& point:flight.Trail())trail.push_back(local(point));
        if(swordShotView.DrawTrail(trail,1,view,width,height))++swordShotTrailDraws;
        auto transform=flight.Transform();
        transform[12]-=center.baseX;transform[13]+=center.baseY;
        const auto frame=unsigned(flight.Age()/.020)%2;
        std::vector<m2::effects::EffectMeshInstance> pieces;
        for(unsigned i=0;i<swordShotMeshes.size();++i)
            pieces.push_back({&swordShotMeshes[i].frames[frame],swordShotMeshOffset,swordShotTints[i]});
        return swordShotView.DrawMeshes(pieces,0,view,transform,width,height);
    }
    void SwordShotEffectDiagnostics(std::ostringstream& out)const{
        const auto& s=swordShotView.Stats();
        out<<",\"sword_shot_effect_ready\":"<<(swordShotView.Ready()?"true":"false")
           <<",\"sword_shot_effect_launches\":"<<swordShotLaunches<<",\"sword_shot_effect_draws\":"<<s.meshDraws
           <<",\"sword_shot_effect_triangles\":"<<s.meshTriangles<<",\"sword_shot_sound_requests\":"<<swordShotSoundRequests
           <<",\"sword_shot_charge_draws\":"<<swordShotChargeDraws<<",\"sword_shot_trail_draws\":"<<swordShotTrailDraws
           <<",\"sword_shot_impact_draws\":"<<swordShotImpactDraws
           <<",\"remote_sword_shot_launches\":"<<remoteSwordShotLaunches
           <<",\"remote_sword_shot_draws\":"<<remoteSwordShotDraws
           <<",\"remote_sword_shot_charge_draws\":"<<remoteSwordShotChargeDraws;
    }
