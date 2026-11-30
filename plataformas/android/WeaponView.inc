// Original static weapon mesh transformed by the body's sampled equip bones.
    std::set<std::uint32_t> shamanWeapons;
    bool LoadShamanWeapons(){
        std::vector<std::uint8_t> bytes;
        std::string error;
        if(!AssetBytes("weapons/shaman.json",bytes,error,256*1024))return false;
        rapidjson::Document doc;
        doc.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(doc.HasParseError()||!doc.IsObject()||!doc.HasMember("format")||!doc["format"].IsString()||
           std::string(doc["format"].GetString())!="m2shaman-weapons-v1")return false;
        std::set<std::uint32_t> items;
        for(const auto* kind:{"bells","fans"}){
            if(!doc.HasMember(kind)||!doc[kind].IsArray()||doc[kind].Empty()||doc[kind].Size()>20000)return false;
            for(const auto& entry:doc[kind].GetArray()){
                if(!entry.IsUint())return false;
                const auto weapon=weaponCatalog.find(entry.GetUint());
                if(weapon==weaponCatalog.end()||weapon->second.hands!=1||!items.insert(entry.GetUint()).second)return false;
            }
        }
        shamanWeapons=std::move(items);
        return true;
    }
    bool LoadWeaponCatalog(){
        std::vector<std::uint8_t> bytes;std::string error;
        if(!AssetBytes("weapons/manifest.json",bytes,error,4*1024*1024))return false;
        rapidjson::Document d;d.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(d.HasParseError()||!d.IsObject()||!d.HasMember("format")||!d["format"].IsString()||std::string(d["format"].GetString())!="m2weapons-v1"||
            !d.HasMember("models")||!d["models"].IsObject()||d["models"].MemberCount()>512||!d.HasMember("items")||!d["items"].IsArray()||d["items"].Size()>20000)return false;
        weaponCatalog.clear();weaponModels.clear();shamanWeapons.clear();
        const auto hex=[](const std::string& s){return s.size()==16&&std::all_of(s.begin(),s.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});};
        for(auto i=d["models"].MemberBegin();i!=d["models"].MemberEnd();++i){const std::string key=i->name.GetString();
            if(!hex(key)||!i->value.IsObject()||!i->value.HasMember("file")||!i->value["file"].IsString()||std::string(i->value["file"].GetString())!="models/"+key+".m2model")return false;
            weaponModels[key]=i->value["file"].GetString();}
        for(const auto& row:d["items"].GetArray()){
            if(!row.IsObject()||!row.HasMember("vnum")||!row["vnum"].IsUint()||!row["vnum"].GetUint()||!row.HasMember("model")||!row["model"].IsString()||
                !row.HasMember("hands")||!row["hands"].IsUint()||row["hands"].GetUint()<1||row["hands"].GetUint()>3)return false;
            const std::string key=row["model"].GetString();if(!weaponModels.count(key)||!weaponCatalog.emplace(row["vnum"].GetUint(),WeaponEntry{key,row["hands"].GetUint()}).second)return false;}
        if(!LoadShamanWeapons())
            __android_log_print(ANDROID_LOG_WARN,"M2Assets","Shaman weapon catalog unavailable");
        weaponManifestSha=Hash(bytes.data(),bytes.size());return true;
    }
    bool LoadWeaponTracks(){
        weaponTracks.clear();weaponError.clear();weaponVnum=~0u;weaponKey.clear();weaponView.Destroy();
        for(const std::string clip:{"idle","walk","run"}){
            std::vector<std::uint8_t> bytes;m2::model::AttachmentPose data;
            if(!AssetBytes("weapons/race"+std::to_string(modelRace)+"/"+clip+".m2attach",bytes,weaponError,128032)||
               !m2::model::DecodeAttachment(bytes.data(),bytes.size(),data,weaponError))return false;
            const auto& body=clip=="idle"?characterModel:motionModels.at(clip);
            if(data.frames!=body.frameCount||std::abs(data.duration-body.duration)>0.00001f||std::abs(data.fps-body.fps)>0.00001f){weaponError="El arma no coincide con la animación original";return false;}
            weaponTracks.emplace(clip,std::move(data));}
        return true;
    }
    void UpdateWeapon(){
        if(game.GetState()!=m2::net::GameState::World||!characterView.Ready())return;
        const auto* item=m2::net::FindInventoryItem(game.Inventory(),{1,274});const auto vnum=item?item->vnum:0;
        if(vnum==weaponVnum)return;weaponVnum=vnum;++weaponChanges;weaponHands=0;weaponError.clear();
        const auto found=weaponCatalog.find(vnum);
        if(!vnum||found==weaponCatalog.end()){weaponView.Destroy();weaponKey.clear();return;}
        weaponHands=found->second.hands;
        if(weaponKey==found->second.key&&weaponView.Ready())return;
        weaponView.Destroy();weaponKey=found->second.key;m2::model::ModelData model;
        if(!ReadWeaponMesh(weaponKey,model,weaponError))return;
        if(weaponView.Load(model,WeaponTextures(),weaponError)&&!weaponView.SetLighting(characterLight)){
            weaponError="Luz Character original inválida";weaponView.Destroy();
        }
    }
    bool ReadWeaponMesh(const std::string& key,m2::model::ModelData& model,std::string& error){
        const auto file=weaponModels.find(key);
        return file!=weaponModels.end()&&ReadWeaponMesh(activity?activity->assetManager:nullptr,file->second,model,error,nullptr);
    }
    static bool ReadWeaponMesh(AAssetManager* manager,const std::string& file,m2::model::ModelData& model,
                               std::string& error,const std::atomic_bool* cancelled){
        std::vector<std::uint8_t> bytes;
        return ReadAssetBytes(manager,"weapons/"+file,bytes,error,16*1024*1024,cancelled)&&
            m2::model::DecodeModel(bytes.data(),bytes.size(),model,error,16*1024*1024,cancelled);
    }
    static CharacterView::TextureReader WeaponTextures(AAssetManager* manager,const std::atomic_bool* cancelled){
        return [manager,cancelled](const std::string& name,std::vector<std::uint8_t>& data,std::string& error){
            if(name.rfind("textures/",0)!=0||name.find("..")!=name.npos||name.find('\\')!=name.npos||name.find(':')!=name.npos){error="Textura de arma incompatible";return false;}
            return ReadAssetBytes(manager,"weapons/"+name,data,error,ActorView::MaxTextureBytes,cancelled);};
    }
    CharacterView::TextureReader WeaponTextures(){
        return WeaponTextures(activity?activity->assetManager:nullptr,nullptr);
    }
    bool SampleWeaponAttachment(unsigned hand,const m2::model::FrameSample& frame,m2::model::Matrix4& local,
                                const CharacterView::PreparedPose* prepared=nullptr)const {
        const bool skeletal=prepared?prepared->SampleHand(hand,local):
            characterView.SampleSkeletalAttachment(modelSeconds,frame,hand,local);
        if(skeletal)return true;
        const auto clip=weaponTracks.find(characterView.CurrentAnimation());
        if(clip==weaponTracks.end()||!m2::model::SampleAttachment(clip->second,frame,hand,local))return false;
        m2::model::FrameSample previous;
        float weight=0;
        const bool blending=prepared?prepared->SampleTransition(previous,weight):
            characterView.SampleTransition(modelSeconds,previous,weight);
        if(blending){
            const auto prior=weaponTracks.find(characterView.PreviousAnimation());
            m2::model::Matrix4 start;
            if(prior!=weaponTracks.end()&&m2::model::SampleAttachment(prior->second,previous,hand,start)){
                local=m2::model::BlendAttachment(start,local,1.f-weight);
            }
        }
        return true;
    }
    LocalWeaponFrame SampleLocalWeaponFrame(const LocalRenderPose& pose,const CharacterView::PreparedPose& animation)const{
        LocalWeaponFrame frame;
        if(!weaponView.Ready()||weaponTracks.size()<3||!weaponHands)return frame;
        const auto& sample=animation.Sample();
        frame.sampledFrame=sample.first;
        for(unsigned hand=0;hand<2;++hand)if(weaponHands&(1u<<hand)){
            m2::model::Matrix4 local;
            if(!SampleWeaponAttachment(hand,sample,local,&animation))continue;
            frame.attachments[frame.count++]=pose.tilt?m2::model::ComposeAttachment(*pose.tilt,local):local;
        }
        return frame;
    }
    void DrawWeapon(const LocalRenderPose& pose,const LocalWeaponFrame& frame,const CharacterView::DrawPass& pass){
        if(!frame.count)return;
        weaponView.SetFog(fogEnvironment);
        for(std::size_t i=0;i<frame.count;++i){
            if(weaponView.DrawAttached(terrainView.WorldToClip(),pose.position,pose.heading,frame.attachments[i],
                                       width,height,actorShadowLocalTint,&pass)){
                ++weaponDraws;
                weaponFrame=frame.sampledFrame;
                CountActorTint(actorShadowLocalTint);
            }
        }
    }
    void WeaponDiagnostics(std::ostringstream& out)const {
        out<<",\"weapon_vnum\":"<<(weaponVnum==~0u?0:weaponVnum)<<",\"weapon_loaded\":"<<(weaponView.Ready()?"true":"false")
           <<",\"weapon_hands\":"<<weaponHands<<",\"weapon_draws\":"<<weaponDraws<<",\"weapon_changes\":"<<weaponChanges<<",\"weapon_frame\":"<<weaponFrame
           <<",\"weapon_vertices\":"<<weaponView.Stats().vertices<<",\"weapon_gpu_bytes\":"<<(weaponView.Stats().poseBytes+weaponView.Stats().geometryBytes+weaponView.Stats().textureBytes)
           <<",\"weapon_manifest_sha256\":"<<Quote(weaponManifestSha);
    }
