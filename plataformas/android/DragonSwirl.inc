    EffectView dragonSwirlView;
    std::string dragonSwirlError;
    struct DragonSwirlMeshCue {
        unsigned mesh;
        double start,frameDelay;
        std::array<float,3> offset;
        std::array<float,4> tint;
        bool pairedAlpha;
    };
    struct DragonSwirlGrade {
        double start=0,end=0;
        std::vector<m2::effects::BakedEffect> particles;
        std::vector<DragonSwirlMeshCue> meshes;
        m2::world::CameraWaveCue camera{};
    };
    std::array<m2::effects::EffectMesh,2> dragonSwirlMeshes;
    std::array<DragonSwirlGrade,4> dragonSwirlGrades;
    struct DragonSwirlCast {
        std::uint32_t started=0,generation=0;
        unsigned grade=0;
        std::optional<LocalRenderPose> origin;
    };
    std::optional<DragonSwirlCast> localDragonSwirl;
    std::map<std::uint32_t,DragonSwirlCast> remoteDragonSwirls;

    bool LoadDragonSwirlEffects(){
        const std::string root="effects/dragon-swirl/";
        std::vector<std::uint8_t> bytes;
        if(!AssetBytes(root+"manifest.json",bytes,dragonSwirlError,64*1024))return false;
        rapidjson::Document doc;
        doc.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(doc.HasParseError()||!doc.IsObject()||!doc.HasMember("format")||!doc["format"].IsString()||
           std::string_view(doc["format"].GetString())!="m2dragon-swirl-v1"||
           !doc.HasMember("grades")||!doc["grades"].IsArray()||doc["grades"].Size()!=dragonSwirlGrades.size())return false;
        constexpr std::array<const char*,2> meshes{"yonggwonpa.mde","yonggwonpabig.mde"};
        constexpr std::array<const char*,6> textures{"14.dds","2.dds","yong_gwon_pa copy.dds","gwangsinjugeomred.dds",
                                                     "wind.tga","yong_gwon_pa_twist-1 copy.tga"};
        std::vector<m2::assets::DecodedTexture> images;
        for(auto* name:textures){
            m2::assets::DecodedTexture image;
            if(!AssetBytes(root+name,bytes,dragonSwirlError,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,dragonSwirlError,2*1024*1024))return false;
            images.push_back(std::move(image));
        }
        for(unsigned i=0;i<meshes.size();++i){
            std::vector<m2::effects::EffectMesh> parts;
            if(!AssetBytes(root+meshes[i],bytes,dragonSwirlError,2*1024*1024)||
               !m2::effects::DecodeEffectMeshParts(bytes.data(),bytes.size(),parts,dragonSwirlError)||parts.size()!=1)return false;
            dragonSwirlMeshes[i]=std::move(parts.front());
        }
        const auto number=[](const rapidjson::Value& value,const char* key,double low,double high){
            if(!value.IsObject()||!value.HasMember(key)||!value[key].IsNumber())return false;
            const double scalar=value[key].GetDouble();
            return std::isfinite(scalar)&&scalar>=low&&scalar<=high;
        };
        const auto vector=[](const rapidjson::Value& value,auto& result,float low,float high){
            if(!value.IsArray()||value.Size()!=result.size())return false;
            for(unsigned i=0;i<result.size();++i){
                if(!value[i].IsNumber())return false;
                const float number=value[i].GetFloat();
                if(!std::isfinite(number)||number<low||number>high)return false;
                result[i]=number;
            }
            return true;
        };
        for(unsigned grade=0;grade<dragonSwirlGrades.size();++grade){
            const auto& src=doc["grades"][grade];
            if(!number(src,"start",0,1)||!number(src,"impact",0,1)||
               std::abs(src["impact"].GetDouble()-m2::net::DragonSwirlImpact[grade])>1e-6||
               !number(src,"particle_layers",1,8)||!src["particle_layers"].IsUint()||
               !src.HasMember("meshes")||!src["meshes"].IsArray()||src["meshes"].Empty()||src["meshes"].Size()>5||
               !src.HasMember("camera"))return false;
            auto& result=dragonSwirlGrades[grade];
            result={};
            result.start=src["start"].GetDouble();
            for(unsigned i=0;i<src["particle_layers"].GetUint();++i){
                auto& clip=result.particles.emplace_back();
                const auto name=root+"grade"+std::to_string(grade)+"-"+std::to_string(i)+".m2effect";
                if(!AssetBytes(name,bytes,dragonSwirlError,2*1024*1024)||
                   !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),clip,dragonSwirlError)||
                   clip.textureCount!=4||clip.framesPerSecond!=60)return false;
                result.end=std::max(result.end,(clip.frames.size()-1)/60.);
            }
            for(const auto& spec:src["meshes"].GetArray()){
                if(!number(spec,"start",0,1)||!number(spec,"frame_delay",.001,1)||
                   !number(spec,"blend_source",5,12)||!number(spec,"color_operation",4,6)||
                   !spec.HasMember("file")||!spec["file"].IsString()||!spec.HasMember("offset")||!spec.HasMember("tint"))return false;
                const std::string_view file=spec["file"].GetString();
                const unsigned mesh=file==meshes[0]?0:file==meshes[1]?1:2;
                const auto source=spec["blend_source"].GetDouble(),op=spec["color_operation"].GetDouble();
                if(mesh>=meshes.size()||(source!=5&&source!=12)||(op!=4&&op!=6))return false;
                DragonSwirlMeshCue cue{mesh,result.start+spec["start"].GetDouble(),spec["frame_delay"].GetDouble(),{},{},source==12};
                if(!vector(spec["offset"],cue.offset,-1000,1000)||!vector(spec["tint"],cue.tint,0,1))return false;
                if(op==6)for(unsigned channel=0;channel<3;++channel)cue.tint[channel]*=4;
                result.end=std::max(result.end,cue.start+cue.frameDelay*dragonSwirlMeshes[mesh].frames.size());
                result.meshes.push_back(cue);
            }
            const auto& camera=src["camera"];
            if(!camera.IsNull()){
                if(!number(camera,"start",0,1)||!number(camera,"duration",0,1)||
                   !number(camera,"power",1,1000)||!number(camera,"range",1,1000))return false;
                result.camera={camera["start"].GetDouble(),unsigned(std::lround(camera["duration"].GetDouble()*1000)),
                    unsigned(camera["power"].GetDouble()),unsigned(camera["range"].GetDouble())};
            }
        }
        return dragonSwirlView.Load(images,dragonSwirlError);
    }
    void BeginDragonSwirl(){
        localDragonSwirl=DragonSwirlCast{m2::net::GameClient::ActorTimeMs(),0,game.Skills().levels[m2::net::DragonSwirlSkillId].master,{}};
        StartAnimationSound("yonggwon");
    }
    void ResetDragonSwirls(){
        localDragonSwirl.reset();
        remoteDragonSwirls.clear();
    }
    void CaptureDragonSwirlOrigin(DragonSwirlCast& cast,const LocalRenderPose& body)const{
        if(cast.origin||cast.grade>=dragonSwirlGrades.size())return;
        const auto age=std::uint32_t(frameActorTime-cast.started)/1000.;
        if(age>=dragonSwirlGrades[cast.grade].start&&age<dragonSwirlGrades[cast.grade].end)cast.origin=body;
    }
    void TrackRemoteDragonSwirl(const m2::net::GameActor& actor,const LocalRenderPose& body,const std::string& clip){
        const auto& motion=actor.meleeSkill;
        if(clip!="yonggwon"||motion.skill!=m2::net::DragonSwirlSkillId)return;
        auto found=remoteDragonSwirls.find(actor.vid);
        if(found==remoteDragonSwirls.end()||found->second.started!=motion.startedMs||found->second.generation!=actor.generation)
            found=remoteDragonSwirls.insert_or_assign(actor.vid,DragonSwirlCast{motion.startedMs,actor.generation,motion.grade,{}}).first;
        CaptureDragonSwirlOrigin(found->second,body);
    }
    bool DrawDragonSwirl(const DragonSwirlCast& cast){
        if(cast.grade>=dragonSwirlGrades.size())return false;
        const auto& track=dragonSwirlGrades[cast.grade];
        const double age=std::uint32_t(frameActorTime-cast.started)/1000.;
        if(age>=track.end)return false;
        if(!cast.origin||age<track.start)return true;
        const auto& pose=*cast.origin;
        const float a=pose.heading*3.141592654f/180.f,c=std::cos(a),s=std::sin(a);
        const auto& p=pose.position;
        const m2::model::Matrix4 world{c,s,0,0,-s,c,0,0,0,0,1,0,p[0],p[1],p[2],1};
        constexpr m2::model::Matrix4 identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        for(const auto& cue:track.meshes){
            if(age<cue.start)continue;
            const auto& mesh=dragonSwirlMeshes[cue.mesh];
            const auto frame=std::size_t((age-cue.start)/cue.frameDelay);
            if(frame>=mesh.frames.size())continue;
            dragonSwirlView.DrawMeshes({{&mesh.frames[frame],cue.offset,cue.tint}},4+cue.mesh,terrainView.WorldToClip(),
                                        world,width,height,cue.pairedAlpha,ParticleSourceBlend::Alpha);
        }
        for(const auto& layer:track.particles){
            const auto particles=m2::effects::SampleBakedEffect(layer,age);
            if(!particles.empty())dragonSwirlView.Draw(particles,terrainView.WorldToClip(),p,pose.heading,identity,width,height);
        }
        return true;
    }
    void DrawDragonSwirls(const LocalRenderPose& body){
        if(localDragonSwirl){
            if(characterView.CurrentAnimation()=="yonggwon"&&!game.Combat().dead&&!game.Combat().stunned)
                CaptureDragonSwirlOrigin(*localDragonSwirl,body);
            if(!DrawDragonSwirl(*localDragonSwirl))localDragonSwirl.reset();
        }
        for(auto it=remoteDragonSwirls.begin();it!=remoteDragonSwirls.end();){
            if(!DrawDragonSwirl(it->second))it=remoteDragonSwirls.erase(it);
            else ++it;
        }
    }
