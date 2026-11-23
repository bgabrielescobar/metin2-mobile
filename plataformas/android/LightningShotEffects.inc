    EffectView lightningShotEffects,lightningShotImpactView;
    std::string lightningShotError;
    static constexpr std::array<unsigned,m2::net::SkillMotionGrades> LightningShotLayers{6,6,7,7};
    std::array<std::array<m2::effects::BakedEffect,7>,m2::net::SkillMotionGrades> lightningShotPrep;
    std::array<std::array<m2::effects::BakedEffect,7>,m2::net::SkillMotionGrades> lightningShotFly;
    std::array<std::array<m2::effects::BakedEffect,8>,3> lightningShotImpact;
    unsigned lightningShotGrade=0;

    bool LoadLightningShotEffects(){
        const std::string root="effects/lightning-shot/";
        std::vector<std::uint8_t> bytes;
        const auto loadTextures=[&](const std::string& prefix,unsigned count,EffectView& view){
            std::vector<m2::assets::DecodedTexture> images;
            for(unsigned i=0;i<count;++i){
                m2::assets::DecodedTexture image;
                if(!AssetBytes(root+prefix+std::to_string(i)+".dds",bytes,lightningShotError,2*1024*1024)||
                   !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,lightningShotError,2*1024*1024))return false;
                images.push_back(std::move(image));
            }
            return view.Load(images,lightningShotError);
        };
        const auto loadTracks=[&](const std::string& prefix,auto& tracks,const auto& layers,unsigned textures){
            for(unsigned grade=0;grade<tracks.size();++grade){
                for(unsigned layer=0;layer<layers[grade];++layer){
                    auto& track=tracks[grade][layer];
                    const auto path=root+prefix+std::to_string(grade)+"-"+std::to_string(layer)+".m2effect";
                    if(!AssetBytes(path,bytes,lightningShotError,2*1024*1024)||
                       !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,lightningShotError))return false;
                    if(track.textureCount!=textures||track.framesPerSecond!=60){
                        lightningShotError="Secuencia original de Tiro relámpago incompatible";
                        return false;
                    }
                }
            }
            return true;
        };
        return loadTracks("grade",lightningShotPrep,LightningShotLayers,9)&&
               loadTracks("flight/fly",lightningShotFly,LightningShotLayers,9)&&
               loadTracks("flight/impact",lightningShotImpact,std::array<unsigned,3>{8,8,8},12)&&
               loadTextures("texture",9,lightningShotEffects)&&loadTextures("flight/impact-texture",12,lightningShotImpactView);
    }
    void DrawLightningShotPrep(unsigned race,unsigned grade,double elapsed,const LocalRenderPose& pose,
                               const m2::model::FrameSample& frame){
        if(!lightningShotEffects.Ready()||(race!=3&&race!=7)||grade>=LightningShotLayers.size())return;
        m2::model::Matrix4 hand;
        if(!m2::model::SampleAttachment(shamanRightFinger[race/4],frame,0,hand))return;
        for(unsigned layer=0;layer<LightningShotLayers[grade];++layer){
            const auto particles=m2::effects::SampleBakedEffect(lightningShotPrep[grade][layer],elapsed);
            lightningShotEffects.Draw(particles,terrainView.WorldToClip(),pose.position,pose.heading,hand,width,height);
        }
    }
    void DrawLocalLightningShotPrep(const LocalRenderPose& pose){
        if(game.OffensiveSkill().id!=m2::net::LightningShotSkillId||!classSkillMotionEnds||
           characterView.CurrentAnimation()!="shoot"||game.Combat().dead||game.Combat().stunned)return;
        m2::model::FrameSample frame;
        if(characterView.SamplePose(modelSeconds,frame))
            DrawLightningShotPrep(modelRace,lightningShotGrade,
                                  modelSeconds-classSkillMotionEnds+m2::net::LightningShotDuration,pose,frame);
    }
    void DrawRemoteLightningShotPrep(const m2::net::GameActor& actor,double elapsed,const LocalRenderPose& pose){
        if((actor.race!=3&&actor.race!=7)||actor.classProjectile.skill!=m2::net::LightningShotSkillId)return;
        m2::model::FrameSample frame;
        if(SampleRemoteHandFrame(shamanRightFinger[actor.race/4],elapsed,false,frame))
            DrawLightningShotPrep(actor.race,actor.classProjectile.grade,elapsed,pose,frame);
    }
    void DrawLightningShotFlight(const ClassSkillFlight& shot,float baseX,float baseY){
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const auto& camera=terrainView.WorldToClip();
        if(shot.motion.Impacted()){
            const auto& p=shot.motion.Location();
            const std::array<float,3> origin{p[0]-baseX,p[1]+baseY,p[2]};
            const double elapsed=std::uint32_t(frameActorTime-shot.impactedAt)/1000.;
            const auto& layers=lightningShotImpact[shot.grade?shot.grade-1:0];
            for(unsigned layer=0;layer<layers.size();++layer){
                const auto source=layer==7?ParticleSourceBlend::Color:ParticleSourceBlend::Alpha;
                const auto particles=m2::effects::SampleBakedEffect(layers[layer],elapsed,source==ParticleSourceBlend::Alpha);
                lightningShotImpactView.Draw(particles,camera,origin,0.f,identity,width,height,false,source);
            }
            return;
        }
        if(!shot.motion.Flying()||shot.emitterFrames.empty())return;
        auto transform=shot.emitterFrames.back();
        transform[12]-=baseX;transform[13]+=baseY;
        const double elapsed=(shot.emitterFrames.size()-1)*m2::effects::SwordShotFlight::Step;
        for(unsigned layer=0;layer<LightningShotLayers[shot.grade];++layer){
            const auto particles=m2::effects::SampleBakedEffect(lightningShotFly[shot.grade][layer],elapsed);
            lightningShotEffects.Draw(particles,camera,{},0.f,transform,width,height);
        }
    }
