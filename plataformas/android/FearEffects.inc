    EffectView fearView;
    std::string fearError;
    static constexpr double FearEvent=.053528;
    static constexpr std::array<unsigned,4> FearCastLayers{6,6,10,12};
    struct FearLayer {
        m2::effects::BakedEffect track;
        ParticleSourceBlend source=ParticleSourceBlend::Alpha;
        bool destinationAlpha=false;
    };
    std::array<std::array<FearLayer,12>,4> fearCastLayers;
    std::array<FearLayer,5> fearAuraLayers;
    struct FearPresentation {
        std::uint32_t generation=0;
        std::optional<std::uint32_t> castStart,auraStart;
        unsigned grade=0;
        std::optional<LocalRenderPose> castOrigin;
    };
    FearPresentation localFear;
    std::map<std::uint32_t,FearPresentation> remoteFear;

    bool LoadFearEffects(){
        constexpr std::array<const char*,7> names{"2-star.dds","blueburn copy.dds","fear.dds","mine_edge copy.dds","feared.dds",
                                                  "shwe_ryoung _ji_core_edge copy_1.dds","v_ball_core copy.dds"};
        const std::string root="effects/fear/";
        std::vector<std::uint8_t> bytes;
        if(!AssetBytes(root+"manifest.json",bytes,fearError,64*1024))return false;
        rapidjson::Document catalog;
        catalog.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(catalog.HasParseError()||!catalog.IsObject()||!catalog.HasMember("format")||
           !catalog["format"].IsString()||std::string_view(catalog["format"].GetString())!="m2fear-v1"||
           !catalog.HasMember("cast_materials")||!catalog["cast_materials"].IsArray()||
           catalog["cast_materials"].Size()!=FearCastLayers.size()||!catalog.HasMember("aura_materials")||
           !catalog["aura_materials"].IsArray()||catalog["aura_materials"].Size()!=fearAuraLayers.size())return false;
        std::vector<m2::assets::DecodedTexture> images;
        for(const char* name:names){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(root+name,bytes,fearError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,fearError,2*1024*1024))return false;
            images.push_back(std::move(image));
        }
        const auto load=[&](const std::string& name,const rapidjson::Value& material,FearLayer& layer){
            if(!material.IsArray()||material.Size()!=2||!material[0].IsUint()||!material[1].IsUint())return false;
            switch(material[0].GetUint()){
            case 2:layer.source=ParticleSourceBlend::One;break;
            case 3:layer.source=ParticleSourceBlend::Color;break;
            case 5:layer.source=ParticleSourceBlend::Alpha;break;
            default:return false;
            }
            const auto destination=material[1].GetUint();
            if(destination!=2&&destination!=7)return false;
            layer.destinationAlpha=destination==7;
            return AssetBytes(root+name+".m2effect",bytes,fearError,2*1024*1024)&&
                   m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),layer.track,fearError)&&
                   layer.track.framesPerSecond==60&&layer.track.textureCount==names.size();
        };
        for(unsigned i=0;i<fearAuraLayers.size();++i)
            if(!load("aura"+std::to_string(i),catalog["aura_materials"][i],fearAuraLayers[i]))return false;
        for(unsigned grade=0;grade<FearCastLayers.size();++grade){
            const auto& materials=catalog["cast_materials"][grade];
            if(!materials.IsArray()||materials.Size()!=FearCastLayers[grade])return false;
            for(unsigned i=0;i<FearCastLayers[grade];++i)
                if(!load("cast"+std::to_string(grade)+"-"+std::to_string(i),materials[i],fearCastLayers[grade][i]))return false;
        }
        return fearView.Load(images,fearError);
    }

    void ResetFearEffects(){localFear={};remoteFear.clear();}
    void BeginFearCast(){
        localFear.castStart=m2::net::GameClient::ActorTimeMs();
        localFear.grade=game.Skills().levels[m2::net::FearSkillId].master;
        localFear.castOrigin.reset();
    }
    void DrawFear(FearPresentation& state,const LocalRenderPose& pose,bool aura,bool casting){
        if(aura){
            if(!state.auraStart)state.auraStart=frameActorTime;
        }else state.auraStart.reset();
        const auto draw=[&](const FearLayer& layer,double elapsed,const LocalRenderPose& origin){
            const auto particles=m2::effects::SampleBakedEffect(layer.track,elapsed);
            if(particles.empty())return;
            constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
            fearView.Draw(particles,terrainView.WorldToClip(),origin.position,origin.heading,identity,width,height,
                          false,layer.source,1.f,layer.destinationAlpha);
        };
        if(state.castStart){
            const double elapsed=std::uint32_t(frameActorTime-*state.castStart)/1000.;
            if(elapsed>=2.||(!casting&&!state.castOrigin)){
                state.castStart.reset();state.castOrigin.reset();
            }else if(elapsed>=FearEvent&&state.grade<FearCastLayers.size()){
                if(!state.castOrigin)state.castOrigin=pose;
                for(unsigned i=0;i<FearCastLayers[state.grade];++i)
                    draw(fearCastLayers[state.grade][i],elapsed,*state.castOrigin);
            }
        }
        if(state.auraStart){
            const double elapsed=std::uint32_t(frameActorTime-*state.auraStart)/1000.;
            // Start with the original empty emitter, then reuse its warmed one-second cycle.
            const double phase=elapsed<3.?elapsed:2.+std::fmod(elapsed-2.,1.);
            for(const auto& layer:fearAuraLayers)draw(layer,phase,pose);
        }
    }
    void DrawLocalFear(const LocalRenderPose& pose){
        const bool alive=!game.Combat().dead;
        DrawFear(localFear,pose,alive&&game.SkillActiveMs(m2::net::FearSkillId),
                 alive&&!game.Combat().stunned&&characterView.CurrentAnimation()=="gongpo");
    }
    void DrawRemoteFear(const m2::net::GameActor& actor,const LocalRenderPose& pose,const std::string& clip){
        using namespace m2::net;
        if(!IsPlayerActor(actor)||actor.race%4!=2)return;
        const auto& cast=actor.buffCast;
        const bool casting=cast.skill==FearSkillId&&clip=="gongpo"&&!actor.dead&&!actor.stunned;
        const bool aura=!actor.dead&&ActorHasAffect(actor,FearAffectFlag);
        auto found=remoteFear.find(actor.vid);
        if(!aura&&!casting&&found==remoteFear.end())return;
        if(found==remoteFear.end())found=remoteFear.try_emplace(actor.vid).first;
        auto& state=found->second;
        if(state.generation!=actor.generation){state={};state.generation=actor.generation;}
        if(casting&&state.castStart!=cast.startedMs){
            state.castStart=cast.startedMs;state.castOrigin.reset();state.grade=cast.grade;
        }
        DrawFear(state,pose,aura,casting);
        if(!state.auraStart&&!state.castStart)remoteFear.erase(found);
    }
    void PruneFearEffects(){
        for(auto it=remoteFear.begin();it!=remoteFear.end();){
            const auto found=game.Actors().find(it->first);
            if(found==game.Actors().end()||found->second.generation!=it->second.generation||found->second.dead)
                it=remoteFear.erase(it);
            else ++it;
        }
    }
