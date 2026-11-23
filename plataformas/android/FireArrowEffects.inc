    EffectView fireArrowEffects;
    std::string fireArrowError;
    static constexpr double FireArrowGroundCue=.076923,FireArrowMeshDelay=.015;
    static constexpr std::array<std::array<unsigned,2>,4> FireArrowLayers{{{2,2},{2,2},{3,4},{3,5}}};
    std::array<std::array<std::array<m2::effects::BakedEffect,5>,2>,4> fireArrowTracks;
    std::array<m2::model::AttachmentPose,2> fireArrowFeet,fireArrowHands;
    std::vector<m2::effects::EffectMesh> fireArrowMesh;
    struct FireArrowMeshPart {
        std::array<float,4> color;
        std::vector<m2::effects::Key> alpha;
    };
    struct FireArrowMeshCue {
        float start;
        std::array<float,3> offset;
        std::array<FireArrowMeshPart,4> parts;
    };
    std::array<std::vector<FireArrowMeshCue>,4> fireArrowMeshes;
    unsigned fireArrowGrade=0;

    bool LoadFireArrowMeshes(const std::string& root,std::vector<std::uint8_t>& bytes){
        if(!AssetBytes(root+"energyup.mde",bytes,fireArrowError,2*1024*1024)||
           !m2::effects::DecodeEffectMeshParts(bytes.data(),bytes.size(),fireArrowMesh,fireArrowError)||
           !AssetBytes(root+"meshes.json",bytes,fireArrowError,16*1024))return false;
        auto fail=[&](){fireArrowError="Malla original de Flecha de fuego incompatible";return false;};
        if(fireArrowMesh.size()!=4||fireArrowMesh.front().frames.size()!=41)return fail();
        rapidjson::Document data;
        data.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(data.HasParseError()||!data.IsArray()||data.Size()!=fireArrowMeshes.size())return fail();
        const auto number=[](const auto& value,float lo,float hi){
            return value.IsNumber()&&std::isfinite(value.GetDouble())&&value.GetDouble()>=lo&&value.GetDouble()<=hi;
        };
        const auto readVector=[&](const auto& value,auto& out,float lo,float hi){
            if(!value.IsArray()||value.Size()!=out.size())return false;
            for(unsigned i=0;i<out.size();++i){
                if(!number(value[i],lo,hi))return false;
                out[i]=value[i].GetFloat();
            }
            return true;
        };
        for(unsigned grade=0;grade<fireArrowMeshes.size();++grade){
            auto& cues=fireArrowMeshes[grade];
            cues.clear();
            if(!data[grade].IsArray()||data[grade].Size()!=(grade>=2?2u:1u))return fail();
            for(const auto& row:data[grade].GetArray()){
                FireArrowMeshCue cue{};
                if(!row.IsObject()||!row.HasMember("start")||!number(row["start"],0,2)||
                   !row.HasMember("offset")||!readVector(row["offset"],cue.offset,-100,100)||
                   !row.HasMember("parts")||!row["parts"].IsArray()||row["parts"].Size()!=cue.parts.size())return fail();
                cue.start=row["start"].GetFloat();
                for(unsigned i=0;i<cue.parts.size();++i){
                    auto& part=cue.parts[i];
                    const auto& fields=row["parts"][i];
                    if(!fields.IsObject()||!fields.HasMember("color")||!readVector(fields["color"],part.color,0,1)||
                       !fields.HasMember("alpha")||!fields["alpha"].IsArray()||
                       fields["alpha"].Empty()||fields["alpha"].Size()>16)return fail();
                    for(const auto& key:fields["alpha"].GetArray()){
                        std::array<float,2> point;
                        if(!readVector(key,point,0,2)||point[1]>1||
                           (!part.alpha.empty()&&point[0]<=part.alpha.back().time))return fail();
                        part.alpha.push_back({point[0],point[1]});
                    }
                }
                cues.push_back(std::move(cue));
            }
        }
        return true;
    }
    bool LoadFireArrowEffects(){
        const std::string root="effects/fire-arrow/";
        std::vector<std::uint8_t> bytes;
        std::vector<m2::assets::DecodedTexture> textures;
        for(unsigned i=0;i<5;++i){
            const auto name=i<4?"texture"+std::to_string(i)+".dds":"energy.tga";
            m2::assets::DecodedTexture image;
            if(!AssetBytes(root+name,bytes,fireArrowError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,fireArrowError,2*1024*1024))return false;
            textures.push_back(std::move(image));
        }
        for(unsigned race:{1u,5u}){
            auto& feet=fireArrowFeet[race/4];
            auto& hands=fireArrowHands[race/4];
            if(!AssetBytes(root+"race"+std::to_string(race)+".m2attach",bytes,fireArrowError,128032)||
               !m2::model::DecodeAttachment(bytes.data(),bytes.size(),feet,fireArrowError)||
               !AssetBytes("ninja-shaman-skills/race"+std::to_string(race)+"/hwajo.m2attach",bytes,fireArrowError,128032)||
               !m2::model::DecodeAttachment(bytes.data(),bytes.size(),hands,fireArrowError))return false;
            if(feet.hands!=1||hands.hands!=2||feet.frames!=hands.frames||feet.fps!=hands.fps||feet.duration!=hands.duration){
                fireArrowError="Anclajes de Flecha de fuego incompatibles";
                return false;
            }
        }
        for(unsigned grade=0;grade<FireArrowLayers.size();++grade){
            for(unsigned phase=0;phase<2;++phase){
                for(unsigned layer=0;layer<FireArrowLayers[grade][phase];++layer){
                    auto& track=fireArrowTracks[grade][phase][layer];
                    const auto path=root+"grade"+std::to_string(grade)+"-"+std::to_string(phase)+"-"+std::to_string(layer)+".m2effect";
                    if(!AssetBytes(path,bytes,fireArrowError,2*1024*1024)||
                       !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,fireArrowError))return false;
                    if(track.textureCount!=4||track.framesPerSecond!=60){
                        fireArrowError="Secuencia de Flecha de fuego incompatible";
                        return false;
                    }
                }
            }
        }
        return LoadFireArrowMeshes(root,bytes)&&fireArrowEffects.Load(textures,fireArrowError);
    }
    bool SampleFireArrowLaunch(unsigned race,m2::model::Matrix4& hand)const{
        if(race!=1&&race!=5)return false;
        const auto& track=fireArrowHands[race/4];
        m2::model::FrameSample frame;
        return SampleRemoteHandFrame(track,m2::net::FireArrowRelease,false,frame)&&
               m2::model::SampleAttachment(track,frame,0,hand);
    }
    void DrawFireArrowMeshes(unsigned grade,double elapsed,const LocalRenderPose& pose,const m2::model::Matrix4& foot){
        const float angle=pose.heading*.01745329252f,c=std::cos(angle),s=std::sin(angle);
        const auto& p=pose.position;
        const auto world=m2::model::ComposeAttachment({c,s,0,0,-s,c,0,0,0,0,1,0,p[0],p[1],p[2],1},foot);
        for(const auto& cue:fireArrowMeshes[grade]){
            const double age=elapsed-FireArrowGroundCue-cue.start;
            if(age<0.||age>=FireArrowMeshDelay*41.*6.)continue;
            const auto frame=std::size_t(age/FireArrowMeshDelay)%41;
            std::vector<m2::effects::EffectMeshInstance> parts;
            for(unsigned i=0;i<cue.parts.size();++i){
                auto color=cue.parts[i].color;
                color[3]*=m2::effects::Curve(cue.parts[i].alpha,float(age));
                if(color[3]>0.f)parts.push_back({&fireArrowMesh[i].frames[frame],cue.offset,color});
            }
            fireArrowEffects.DrawMeshes(parts,4,terrainView.WorldToClip(),world,width,height,false,ParticleSourceBlend::Alpha);
        }
    }
    void DrawFireArrowPrep(unsigned race,unsigned grade,double elapsed,const LocalRenderPose& pose,
                            const m2::model::FrameSample& frame){
        if(!fireArrowEffects.Ready()||(race!=1&&race!=5)||grade>=FireArrowLayers.size())return;
        const auto& feet=fireArrowFeet[race/4];
        const auto& hands=fireArrowHands[race/4];
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        for(unsigned phase=0;phase<2;++phase){
            const auto& track=phase?hands:feet;
            for(unsigned layer=0;layer<FireArrowLayers[grade][phase];++layer){
                const auto& effect=fireArrowTracks[grade][phase][layer];
                auto particles=m2::effects::SampleBakedEffect(effect,elapsed);
                for(auto& q:particles){
                    m2::model::FrameSample birth;
                    auto bone=identity;
                    if(SampleRemoteHandFrame(track,double(q.birthFrame)/effect.framesPerSecond,false,birth))
                        m2::model::SampleAttachment(track,birth,phase?1:0,bone);
                    const auto rotate=[&](float x,float y,float z){
                        return std::array<float,3>{bone[0]*x+bone[4]*y+bone[8]*z,
                                                   bone[1]*x+bone[5]*y+bone[9]*z,
                                                   bone[2]*x+bone[6]*y+bone[10]*z};
                    };
                    const auto p=rotate(q.x,q.y,q.z);
                    q.x=p[0]+bone[12];q.y=p[1]+bone[13];q.z=p[2]+bone[14];
                    q.displacement=rotate(q.displacement[0],q.displacement[1],q.displacement[2]);
                    if(q.facing==m2::effects::ParticleFacing::Ground)
                        q.rotation-=std::atan2(bone[1],bone[5])*57.29577951f;
                }
                fireArrowEffects.Draw(particles,terrainView.WorldToClip(),pose.position,pose.heading,identity,width,height);
            }
            if(phase==0){
                m2::model::Matrix4 foot;
                if(m2::model::SampleAttachment(feet,frame,0,foot))DrawFireArrowMeshes(grade,elapsed,pose,foot);
            }
        }
    }
    void DrawLocalFireArrowPrep(const LocalRenderPose& pose){
        if(game.OffensiveSkill().id!=m2::net::FireArrowSkillId||!classSkillMotionEnds||
           characterView.CurrentAnimation()!="hwajo"||game.Combat().dead||game.Combat().stunned)return;
        m2::model::FrameSample frame;
        if(characterView.SamplePose(modelSeconds,frame))
            DrawFireArrowPrep(modelRace,fireArrowGrade,modelSeconds-classSkillMotionEnds+m2::net::FireArrowDuration,pose,frame);
    }
    void DrawRemoteFireArrowPrep(const m2::net::GameActor& actor,double elapsed,const LocalRenderPose& pose){
        if((actor.race!=1&&actor.race!=5)||actor.classProjectile.skill!=m2::net::FireArrowSkillId)return;
        m2::model::FrameSample frame;
        if(SampleRemoteHandFrame(fireArrowFeet[actor.race/4],elapsed,false,frame))
            DrawFireArrowPrep(actor.race,actor.classProjectile.grade,elapsed,pose,frame);
    }
