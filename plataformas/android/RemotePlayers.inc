    std::string PlayerModelKey(unsigned race)const{return "player_"+std::to_string(race);}
    void ResetPlayerModels(){
        playerView.Destroy();playerAssets={};failedPlayerAssets={};ResetRemoteEquipment();
    }
    struct RemoteWarriorCast {
        const m2::net::OffensiveRule* rule;
        std::uint32_t startedMs,serial;
        std::int32_t x,y;
        float heading;
        double elapsed;
    };
    static std::optional<RemoteWarriorCast> ActiveRemoteWarriorCast(const m2::net::GameActor& actor,std::uint32_t now){
        if(!m2::net::IsPlayerActor(actor)||actor.race%4||actor.dead||actor.stunned)return std::nullopt;
        const auto& shot=actor.swordCast;
        const auto& melee=actor.meleeSkill;
        const auto* rule=m2::net::OffensiveSkillRule(shot.active?m2::net::SwordShotSkillId:melee.skill);
        if(!rule||rule->job||!rule->clip)return std::nullopt;
        const auto started=shot.active?shot.startedMs:melee.startedMs;
        const auto age=std::uint32_t(now-started);
        if(age>=rule->recoveryMs)return std::nullopt;
        return RemoteWarriorCast{rule,started,shot.active?shot.serial:0u,
            shot.active?shot.x:melee.x,shot.active?shot.y:melee.y,shot.active?shot.heading:melee.heading,age/1000.};
    }
    bool RemoteWarriorOrigin(const RemoteWarriorCast& cast,std::array<float,3>& origin)const{
        const auto& cell=terrainScene.Center();
        const float x=cast.x-cell.baseX,y=cast.y-cell.baseY;
        float z=0;
        if(!WorldHeight(x,y,z))return false;
        origin={x,-y,z};
        return true;
    }
    void LoadVisiblePlayerModel(){
        if(game.GetState()!=m2::net::GameState::World||!terrainScene.Ready())return;
        const auto& cell=terrainScene.Center();
        unsigned candidate=8;
        float best=5500.f;
        for(const auto& [vid,actor]:game.Actors()){
            if(!m2::net::IsPlayerActor(actor)||actor.dead||playerAssets[actor.race]||failedPlayerAssets[actor.race])continue;
            const auto pose=game.SampleActor(actor);
            const float x=pose.x-cell.baseX,y=pose.y-cell.baseY,distance=std::hypot(x-localPosition.x,y-localPosition.y);
            float z=0;
            if(distance>=best||!WorldHeight(x,y,z))continue;
            const m2::world::ActorPickCandidate bounds{vid,{x,-y,z},{-90,-90,-15},{90,90,250},pose.rotation,true};
            if(!m2::world::ActorIntersectsFrustum(terrainView.WorldToClip(),bounds))continue;
            best=distance;candidate=actor.race;
        }
        if(candidate>=playerAssets.size())return;
        ActorView::Clips clips;
        ActorAsset asset;
        std::string error;
        for(const char* clip:{"idle","walk","run"}){
            std::vector<std::uint8_t> bytes;
            m2::model::ModelData data;
            const auto path="models/race"+std::to_string(candidate)+"/"+clip+".m2model";
            if(!AssetBytes(path,bytes,error)||!m2::model::DecodeModel(bytes.data(),bytes.size(),data,error)){
                failedPlayerAssets[candidate]=true;return;
            }
            const std::array<float,3> minimum{data.minX,data.minY,data.minZ},maximum{data.maxX,data.maxY,data.maxZ};
            for(unsigned axis=0;axis<3;++axis){
                asset.minimum[axis]=clips.empty()?minimum[axis]:std::min(asset.minimum[axis],minimum[axis]);
                asset.maximum[axis]=clips.empty()?maximum[axis]:std::max(asset.maximum[axis],maximum[axis]);
            }
            asset.durations[clips.size()]=data.duration;
            asset.locomotion[clips.size()]={data.frameCount,data.fps,data.duration};
            clips.emplace_back(clip,std::move(data));
        }
        if(playerView.AddModel(PlayerModelKey(candidate),clips,CharacterTextures(),error)){
            playerAssets[candidate]=std::move(asset);
            ReadRemoteSkillClips(candidate);
        }else failedPlayerAssets[candidate]=true;
    }
    struct ActorVisual {ActorView* view=nullptr;const ActorAsset* asset=nullptr;std::string key;};
    ActorVisual FindActorVisual(const m2::net::GameActor& actor){
        if(m2::net::IsDarkSummonRace(actor.race)){
            if(!EnsureDarkSummonModel(actor.race))return {};
            const auto& asset=darkSummonActors[actor.race-m2::net::DarkSummonMaleRace];
            return {&darkSummonView,&asset,std::to_string(actor.race)};
        }
        if(m2::net::IsPlayerActor(actor)){
            const auto armor=RemoteArmor(actor);
            if(armor!=armorAppearances.end()){
                const auto key=RemoteArmorKey(armor->first);
                const auto found=remoteArmorAssets.find(key);
                if(found!=remoteArmorAssets.end()&&remoteGearView.HasModel(key))
                    return {&remoteGearView,&found->second,key};
            }
            const auto& asset=playerAssets[actor.race];
            return asset?ActorVisual{&playerView,&*asset,PlayerModelKey(actor.race)}:ActorVisual{};
        }
        if(!m2::net::IsSelectableActorType(actor.type))return {};
        const auto race=actorRaces.find(actor.race);
        return race!=actorRaces.end()?ActorVisual{&actorView,&actorAssets.at(race->second),race->second}:ActorVisual{};
    }
