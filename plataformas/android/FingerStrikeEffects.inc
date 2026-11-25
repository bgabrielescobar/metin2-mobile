    EffectView fingerStrikeEffects;
    std::array<m2::effects::BakedEffect,m2::net::SkillMotionGrades> fingerStrikeTracks;
    std::string fingerStrikeError;
    struct FingerStrikeVisual {
        unsigned grade=0;
        std::uint32_t started=0,generation=0;
        std::int32_t x=0,y=0;
        float z=0,heading=0;
        bool emitted=false;
    };
    std::optional<FingerStrikeVisual> localFingerStrike;
    std::map<std::uint32_t,FingerStrikeVisual> remoteFingerStrikes;
    struct ActorDefenseSphere {m2::net::SkillContactPoint offset;double radius;};
    std::map<std::string,ActorDefenseSphere> actorDefenseSpheres;
    std::array<ActorDefenseSphere,8> playerDefenseSpheres;
    struct FingerStrikeDefender {std::uint32_t generation;m2::net::SkillContactPoint center;};
    std::map<std::uint32_t,FingerStrikeDefender> fingerStrikeDefenders;

    bool LoadActorDefense(const std::set<std::string>& modelKeys){
        actorDefenseSpheres.clear();
        std::vector<std::uint8_t> bytes;
        if(!AssetBytes("actors/defense.json",bytes,actorError,32*1024))return false;
        rapidjson::Document catalog;
        catalog.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        const auto fail=[this](){actorError="Esferas de defensa de actores incompatibles";return false;};
        if(catalog.HasParseError()||!catalog.IsObject()||!catalog.HasMember("format")||!catalog["format"].IsString()||
           std::string(catalog["format"].GetString())!="m2actor-defense-v1"||
           !catalog.HasMember("actor_manifest_sha256")||!catalog["actor_manifest_sha256"].IsString()||
           catalog["actor_manifest_sha256"].GetString()!=actorManifestSha||
           !catalog.HasMember("models")||!catalog["models"].IsObject()||catalog["models"].MemberCount()>modelKeys.size())return fail();
        std::map<std::string,ActorDefenseSphere> spheres;
        for(auto it=catalog["models"].MemberBegin();it!=catalog["models"].MemberEnd();++it){
            const std::string key=it->name.GetString();
            const auto& values=it->value;
            if(!modelKeys.count(key)||!values.IsArray()||values.Size()!=4)return fail();
            for(const auto& value:values.GetArray())
                if(!value.IsNumber()||!std::isfinite(value.GetDouble())||std::abs(value.GetDouble())>=1000.)return fail();
            ActorDefenseSphere sphere{{values[0].GetDouble(),values[1].GetDouble(),values[2].GetDouble()},values[3].GetDouble()};
            if(sphere.radius<=0||!spheres.emplace(key,sphere).second)return fail();
        }
        if(!catalog.HasMember("players")||!catalog["players"].IsArray()||catalog["players"].Size()!=playerDefenseSpheres.size())return fail();
        for(unsigned race=0;race<playerDefenseSpheres.size();++race){
            const auto& values=catalog["players"][race];
            if(!values.IsArray()||values.Size()!=4)return fail();
            for(const auto& value:values.GetArray())
                if(!value.IsNumber()||!std::isfinite(value.GetDouble())||std::abs(value.GetDouble())>=1000.)return fail();
            if(values[3].GetDouble()<=0)return fail();
            playerDefenseSpheres[race]={{values[0].GetDouble(),values[1].GetDouble(),values[2].GetDouble()},values[3].GetDouble()};
        }
        actorDefenseSpheres.swap(spheres);
        return true;
    }

    std::optional<FingerStrikeVisual> localAmbushContact;
    std::map<std::uint32_t,FingerStrikeDefender> ambushDefenders;
    void UpdateSkillSphereContact(const FingerStrikeVisual& cast,const m2::net::SkillContactPoint& offset,
                                  std::map<std::uint32_t,FingerStrikeDefender>& previousDefenders){
        using namespace m2::net;
        if(game.OffensiveSkill().windowClosed)return;
        const auto impact=SkillSphereCenter({double(cast.x),double(cast.y),cast.z},cast.heading,offset);
        const auto& cell=terrainScene.Center();
        const auto now=GameClient::ActorTimeMs();
        std::map<std::uint32_t,FingerStrikeDefender> defenders;
        std::vector<std::uint32_t> contacts;
        for(const auto& [vid,actor]:game.Actors()){
            if(!IsBasicAttackEnemy(actor))continue;
            const ActorDefenseSphere* sphere=nullptr;
            if(IsPlayerActor(actor))sphere=&playerDefenseSpheres[actor.race];
            else{
                const auto model=actorRaces.find(actor.race);
                if(model==actorRaces.end())continue;
                const auto found=actorDefenseSpheres.find(model->second);
                if(found==actorDefenseSpheres.end())continue;
                sphere=&found->second;
            }
            const auto sampled=GameClient::SampleActorAt(actor,now);
            const auto previous=previousDefenders.find(vid);
            const bool hasPrevious=previous!=previousDefenders.end()&&previous->second.generation==actor.generation;
            // A distant actor with no last sample cannot contribute a sweep this tick.
            const auto distance=std::hypot(sampled.x-impact[0],sampled.y-impact[1]);
            if(!hasPrevious&&distance>=1000.)continue;
            float ground=0;
            if(!WorldHeight(sampled.x-cell.baseX,sampled.y-cell.baseY,ground))continue;
            const auto center=SkillSphereCenter({sampled.x,sampled.y,ground},sampled.rotation,sphere->offset);
            const auto& from=hasPrevious?previous->second.center:center;
            if(FingerStrikeTouches(impact,from,center,sphere->radius))contacts.push_back(vid);
            defenders.emplace(vid,FingerStrikeDefender{actor.generation,center});
        }
        previousDefenders.swap(defenders);
        if(!contacts.empty()&&game.PulseOffensiveSkill(contacts))WorldReport();
    }

    void UpdateFingerStrikeContact(){
        if(localFingerStrike)UpdateSkillSphereContact(*localFingerStrike,m2::net::FingerStrikeCenter,fingerStrikeDefenders);
    }
    void BeginAmbushContact(){
        ambushDefenders.clear();
        localAmbushContact=FingerStrikeVisual{game.Skills().levels[m2::net::AmbushSkillId].master,
            m2::net::GameClient::ActorTimeMs(),0,GlobalX(),GlobalY(),localHeight,heading};
    }
    void UpdateAmbushContact(){
        if(localAmbushContact)UpdateSkillSphereContact(*localAmbushContact,m2::net::AmbushCenter(localAmbushContact->grade),ambushDefenders);
    }

    bool LoadFingerStrikeEffects(){
        std::vector<std::uint8_t> bytes;
        std::vector<m2::assets::DecodedTexture> images;
        const std::string root="effects/finger-strike/";
        for(unsigned i=0;i<8;++i){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(root+"texture"+std::to_string(i)+".dds",bytes,fingerStrikeError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,fingerStrikeError,2*1024*1024))return false;
            images.push_back(std::move(image));
        }
        for(unsigned grade=0;grade<fingerStrikeTracks.size();++grade){
            auto& track=fingerStrikeTracks[grade];
            if(!AssetBytes(root+"grade"+std::to_string(grade)+".m2effect",bytes,fingerStrikeError,2*1024*1024)||
               !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,fingerStrikeError))return false;
            if(track.textureCount!=images.size()){
                fingerStrikeError="Texturas de Golpe de dedo incompatibles";
                return false;
            }
        }
        return fingerStrikeEffects.Load(images,fingerStrikeError);
    }
    void ResetFingerStrikeEffects(){
        localAmbushContact.reset();ambushDefenders.clear();
        localFingerStrike.reset();
        fingerStrikeDefenders.clear();
        remoteFingerStrikes.clear();
    }
    void BeginFingerStrikeEffect(){
        fingerStrikeDefenders.clear();
        localFingerStrike=FingerStrikeVisual{game.Skills().levels[m2::net::FingerStrikeSkillId].master,
            m2::net::GameClient::ActorTimeMs(),0,GlobalX(),GlobalY(),localHeight,heading};
    }
    bool DrawFingerStrikeAt(FingerStrikeVisual& cast){
        if(cast.grade>=fingerStrikeTracks.size())return false;
        const auto& track=fingerStrikeTracks[cast.grade];
        const auto elapsed=std::uint32_t(frameActorTime-cast.started)/1000.;
        if(!track.framesPerSecond||track.frames.empty()||elapsed*track.framesPerSecond>=track.frames.size()-1)return false;
        const auto particles=m2::effects::SampleBakedEffect(track,elapsed);
        if(particles.empty())return true;
        const auto& cell=terrainScene.Center();
        const std::array<float,3> origin{float(cast.x-cell.baseX),-float(cast.y-cell.baseY),cast.z};
        constexpr m2::model::Matrix4 identity{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
        fingerStrikeEffects.Draw(particles,terrainView.WorldToClip(),origin,cast.heading,identity,width,height);
        cast.emitted=true;
        return true;
    }
    void DrawFingerStrikeEffects(){
        if(!fingerStrikeEffects.Ready()||game.GetState()!=m2::net::GameState::World||!terrainScene.Ready())return;
        if(localFingerStrike){
            auto& cast=*localFingerStrike;
            const bool cancelled=!cast.emitted&&
                (characterView.CurrentAnimation()!="swaeryeong"||game.Combat().dead||game.Combat().stunned);
            if(cancelled||!DrawFingerStrikeAt(cast))localFingerStrike.reset();
        }
        const auto& cell=terrainScene.Center();
        for(auto it=remoteFingerStrikes.begin();it!=remoteFingerStrikes.end();){
            const auto actor=game.Actors().find(it->first);
            const auto& cast=it->second;
            const bool cancelled=!cast.emitted&&(actor==game.Actors().end()||actor->second.generation!=cast.generation||
                !m2::net::IsPlayerActor(actor->second)||actor->second.dead||actor->second.stunned||
                actor->second.meleeSkill.skill!=m2::net::FingerStrikeSkillId||actor->second.meleeSkill.startedMs!=cast.started);
            if(cancelled||!DrawFingerStrikeAt(it->second))it=remoteFingerStrikes.erase(it);
            else ++it;
        }
        for(const auto vid:actorVisibleLast){
            if(remoteFingerStrikes.size()>=12)break;
            if(remoteFingerStrikes.count(vid))continue;
            const auto actor=game.Actors().find(vid);
            if(actor==game.Actors().end()||!m2::net::IsPlayerActor(actor->second)||actor->second.dead||actor->second.stunned)continue;
            const auto& cast=actor->second.meleeSkill;
            if(cast.skill!=m2::net::FingerStrikeSkillId)continue;
            float z=0;
            if(!WorldHeight(float(cast.x-cell.baseX),float(cast.y-cell.baseY),z))continue;
            FingerStrikeVisual effect{cast.grade,cast.startedMs,actor->second.generation,cast.x,cast.y,z,cast.heading};
            if(DrawFingerStrikeAt(effect))remoteFingerStrikes.emplace(vid,effect);
        }
    }
