    struct BodySkillEffectEvent {
        unsigned track;
        double start;
        std::array<float,3> offset;
    };
    struct ChargeMeshCue {
        double start=0,delay=0;
        std::array<float,3> offset{};
        std::vector<std::array<float,4>> tints;
    };
    std::array<ChargeMeshCue,8> chargeMeshes;
    std::vector<m2::effects::EffectMesh> chargeParts;
    unsigned chargeTexture=0;
    EffectView bodySkillView;
    std::array<m2::effects::BakedEffect,8> bodySkillTracks;
    std::array<std::vector<BodySkillEffectEvent>,8> bodySkillGrades;
    std::array<float,3> bodySkillOrigin{};
    float bodySkillHeading=0;
    unsigned bodySkillGrade=0;
    std::optional<std::uint32_t> bodySkillStarted;
    double bodySkillLifetime=0;

    bool LoadBodyWarriorEffects(std::string& error){
        const std::string root="effects/body-warrior/";
        std::vector<std::uint8_t> bytes;
        if(!AssetBytes(root+"manifest.json",bytes,error,16384))return false;
        rapidjson::Document doc;
        doc.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(!doc.IsObject()||!doc.HasMember("textures")||!doc["textures"].IsUint()||
           !doc.HasMember("tracks")||!doc["tracks"].IsUint()||doc["tracks"].GetUint()!=bodySkillTracks.size()||
           !doc.HasMember("grades")||!doc["grades"].IsArray()||doc["grades"].Size()!=bodySkillGrades.size())return false;
        const auto count=doc["textures"].GetUint();
        if(!count||count>=m2::effects::MaxEffectTextures)return false;
        std::vector<m2::assets::DecodedTexture> textures(count);
        for(unsigned i=0;i<count;++i){
            if(!AssetBytes(root+std::to_string(i)+".dds",bytes,error,2*1024*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),textures[i],error,2*1024*1024))return false;
        }
        for(unsigned i=0;i<bodySkillTracks.size();++i){
            auto& track=bodySkillTracks[i];
            if(!AssetBytes(root+std::to_string(i)+".m2effect",bytes,error,2*1024*1024)||
               !m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),track,error)||track.textureCount!=count)return false;
        }
        bodySkillLifetime=0;
        for(unsigned i=0;i<bodySkillGrades.size();++i){
            bodySkillGrades[i].clear();
            const auto& rows=doc["grades"][i];
            if(!rows.IsArray()||rows.Empty()||rows.Size()>8)return false;
            for(const auto& row:rows.GetArray()){
                if(!row.IsArray()||row.Size()!=5||!row[0].IsUint()||row[0].GetUint()>=bodySkillTracks.size())return false;
                for(unsigned j=1;j<5;++j)if(!row[j].IsNumber())return false;
                BodySkillEffectEvent cue{row[0].GetUint(),row[1].GetDouble(),{row[2].GetFloat(),row[3].GetFloat(),row[4].GetFloat()}};
                const auto& track=bodySkillTracks[cue.track];
                bodySkillLifetime=std::max(bodySkillLifetime,cue.start+double(track.frames.size())/track.framesPerSecond);
                bodySkillGrades[i].push_back(cue);
            }
        }
        if(!AssetBytes(root+"charge.mde",bytes,error,2*1024*1024)||
           !m2::effects::DecodeEffectMeshParts(bytes.data(),bytes.size(),chargeParts,error)||chargeParts.size()!=24||
           !doc.HasMember("meshes")||!doc["meshes"].IsArray()||doc["meshes"].Size()!=4)return false;
        chargeMeshes={};
        for(const auto& row:doc["meshes"].GetArray()){
            if(!row.IsObject()||!row.HasMember("track")||!row["track"].IsUint()||
               row["track"].GetUint()>=chargeMeshes.size()||!row.HasMember("start")||!row["start"].IsNumber()||
               !row.HasMember("delay")||!row["delay"].IsNumber()||row["delay"].GetDouble()<=0||
               !row.HasMember("offset")||!row["offset"].IsArray()||row["offset"].Size()!=3||
               !row.HasMember("tints")||!row["tints"].IsArray()||row["tints"].Size()!=chargeParts.size())return false;
            auto& mesh=chargeMeshes[row["track"].GetUint()];
            mesh.start=row["start"].GetDouble();
            mesh.delay=row["delay"].GetDouble();
            for(unsigned j=0;j<3;++j){
                if(!row["offset"][j].IsNumber())return false;
                mesh.offset[j]=row["offset"][j].GetFloat();
            }
            for(const auto& color:row["tints"].GetArray()){
                if(!color.IsArray()||color.Size()!=4)return false;
                std::array<float,4> tint{};
                for(unsigned j=0;j<4;++j){
                    if(!color[j].IsNumber())return false;
                    tint[j]=color[j].GetFloat();
                }
                mesh.tints.push_back(tint);
            }
        }
        chargeTexture=count;
        textures.emplace_back();
        if(!AssetBytes(root+"beam.tga",bytes,error,2*1024*1024)||
           !m2::assets::DecodeTexture(bytes.data(),bytes.size(),textures.back(),error,2*1024*1024))return false;
        return bodySkillView.Load(textures,error);
    }

    void DrawBodyWarriorEffect(unsigned grade,double age,const std::array<float,3>& origin,float facing){
        if(grade>=bodySkillGrades.size()||age>=bodySkillLifetime)return;
        for(const auto& cue:bodySkillGrades[grade]){
            const auto particles=m2::effects::SampleBakedEffect(bodySkillTracks[cue.track],age-cue.start);

            const auto& p=cue.offset;
            const m2::model::Matrix4 offset{1,0,0,0,0,1,0,0,0,0,1,0,p[0],p[1],p[2],1};
            const auto& mesh=chargeMeshes[cue.track];
            const auto meshAge=age-cue.start-mesh.start;
            if(mesh.delay>0&&meshAge>=0&&meshAge<mesh.delay*chargeParts.front().frames.size()){
                const auto frame=std::size_t(meshAge/mesh.delay);
                const float radians=facing*3.141592654f/180.f,c=std::cos(radians),sn=std::sin(radians);
                const auto world=m2::model::ComposeAttachment({c,sn,0,0,-sn,c,0,0,0,0,1,0,origin[0],origin[1],origin[2],1},offset);
                std::vector<m2::effects::EffectMeshInstance> instances;
                instances.reserve(chargeParts.size());
                for(std::size_t i=0;i<chargeParts.size();++i)
                    instances.push_back({&chargeParts[i].frames[frame],mesh.offset,mesh.tints[i]});
                bodySkillView.DrawMeshes(instances,chargeTexture,terrainView.WorldToClip(),world,width,height);
            }
            if(!particles.empty())bodySkillView.Draw(particles,terrainView.WorldToClip(),origin,facing,offset,width,height);
        }
    }
    void DrawLocalBodyWarriorEffect(){
        if(!bodySkillStarted)return;
        const auto elapsed=std::uint32_t(frameActorTime-*bodySkillStarted)/1000.;
        if(elapsed>=bodySkillLifetime){bodySkillStarted.reset();return;}
        DrawBodyWarriorEffect(bodySkillGrade,elapsed,bodySkillOrigin,bodySkillHeading);
    }