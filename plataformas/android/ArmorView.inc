// Armor changes are committed only after every clip and texture loaded.
    bool LoadArmorCatalog(){
        std::vector<std::uint8_t> bytes;std::string failure;
        if(!AssetBytes("armors/manifest.json",bytes,failure,4*1024*1024))return false;
        rapidjson::Document d;d.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(d.HasParseError()||!d.IsObject()||!d.HasMember("format")||!d["format"].IsString()||std::string(d["format"].GetString())!="m2armors-v2"||
           !d.HasMember("models")||!d["models"].IsObject()||d["models"].MemberCount()>256||!d.HasMember("items")||!d["items"].IsArray()||d["items"].Size()>20000||
           !d.HasMember("appearances")||!d["appearances"].IsArray()||d["appearances"].Size()>512)return false;
        armorItems.clear();armorAppearances.clear();
        const auto hex=[](const std::string& s,unsigned n){return s.size()==n&&std::all_of(s.begin(),s.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});};
        for(const auto& row:d["items"].GetArray()){
            if(!row.IsObject()||!row.HasMember("vnum")||!row["vnum"].IsUint()||!row["vnum"].GetUint()||!row.HasMember("shape")||!row["shape"].IsUint()||row["shape"].GetUint()>65535||
               !armorItems.emplace(row["vnum"].GetUint(),row["shape"].GetUint()).second)return false;}
        for(const auto& row:d["appearances"].GetArray()){
            if(!row.IsObject()||!row.HasMember("race")||!row["race"].IsUint()||row["race"].GetUint()>7||!row.HasMember("shape")||!row["shape"].IsUint()||row["shape"].GetUint()>65535||
               !row.HasMember("model")||!row["model"].IsString()||!row.HasMember("skins")||!row["skins"].IsObject()||!row["skins"].MemberCount()||row["skins"].MemberCount()>128)return false;
            ArmorAppearance a;a.key=row["model"].GetString();if(!hex(a.key,16)||!d["models"].HasMember(a.key.c_str()))return false;
            const auto& model=d["models"][a.key.c_str()];
            if(!model.IsObject()||!model.HasMember("race")||!model["race"].IsUint()||model["race"].GetUint()!=row["race"].GetUint()||!model.HasMember("clips")||!model["clips"].IsObject())return false;
            if(!model.HasMember("file")||!model["file"].IsString()||std::string(model["file"].GetString())!="models/"+a.key+".m2skin")return false;
            if(!model.HasMember("materials")||!model["materials"].IsArray()||!model.HasMember("cutouts")||!model["cutouts"].IsArray()||model["cutouts"].Size()!=model["materials"].Size()||!model["cutouts"].Size()||model["cutouts"].Size()>128)return false;
            for(const auto& flag:model["cutouts"].GetArray()){if(!flag.IsBool())return false;a.cutouts.push_back(flag.GetBool());}
            for(const auto* clip:{"idle","walk","run"})if(!model["clips"].HasMember(clip)||!model["clips"][clip].IsString()||std::string(model["clips"][clip].GetString())!="race"+std::to_string(row["race"].GetUint())+"/"+clip+".m2bones")return false;
            for(auto it=row["skins"].MemberBegin();it!=row["skins"].MemberEnd();++it){
                const std::string name=it->name.GetString();if(!it->value.IsString()||name.rfind("ymir work/",0)||name.find("..")!=name.npos||name.find(':')!=name.npos||name.find('\\')!=name.npos)return false;
                const std::string target=it->value.GetString();const auto dot=target.rfind('.');
                if(target.rfind("textures/",0)||dot!=73||!hex(target.substr(9,64),64)||(target.substr(dot)!=".dds"&&target.substr(dot)!=".tga"&&target.substr(dot)!=".png")||!a.skins.emplace(name,target).second)return false;}
            if(!armorAppearances.emplace(std::make_pair(row["race"].GetUint(),row["shape"].GetUint()),std::move(a)).second)return false;
        }
        for(unsigned race=0;race<8;++race)if(!armorAppearances.count({race,0}))return false;
        armorManifestSha=Hash(bytes.data(),bytes.size());return true;
    }
    static bool ReadArmorMesh(AAssetManager* manager,const ArmorAppearance& appearance,m2::model::SkinMesh& mesh,
                              std::string& error,const std::atomic_bool* cancelled,std::string* digest=nullptr){
        std::vector<std::uint8_t> bytes;
        if(!ReadAssetBytes(manager,"armors/models/"+appearance.key+".m2skin",bytes,error,8*1024*1024,cancelled)||
           !m2::model::DecodeSkinMesh(bytes.data(),bytes.size(),mesh,error))return false;
        if(digest)*digest=Hash(bytes.data(),bytes.size());
        return true;
    }
    bool ReadArmorMesh(const ArmorAppearance& appearance,m2::model::SkinMesh& mesh,std::string& error,std::string* digest=nullptr){
        return ReadArmorMesh(activity?activity->assetManager:nullptr,appearance,mesh,error,nullptr,digest);
    }
    static bool BakeArmorClip(const ArmorAppearance& appearance,const m2::model::SkinMesh& mesh,
                      const m2::model::BoneAnimation& bones,m2::model::ModelData& data,std::string& error,
                      const std::atomic_bool* cancelled=nullptr){
        if(!m2::model::BakeSkinAnimation(mesh,bones,data,error,cancelled))return false;
        for(auto& material:data.materials){
            const auto skin=appearance.skins.find(material.texture);
            if(skin==appearance.skins.end()){error="Falta un material original de armadura";return false;}
            material.texture=skin->second;
        }
        return true;
    }
    bool ConfigureLocalBowSkeleton(CharacterView& view,const m2::model::SkinMesh& mesh,std::string& error){
        std::map<std::string,m2::model::LocalPoseAnimation> localClips;
        for(const auto* name:m2::model::BowSkeletonClips){std::vector<std::uint8_t> bytes;auto& pose=localClips[name];
            if(!AssetBytes("ninja-bow/race"+std::to_string(modelRace)+"/"+name+".m2local",bytes,error,8*1024*1024)||
               !m2::model::DecodeLocalPose(bytes.data(),bytes.size(),pose,error))return false;
        }
        return view.ConfigureBowSkeleton(mesh,localClips,error);
    }
    void UpdateArmor(){
        if(game.GetState()!=m2::net::GameState::World||!characterView.Ready()||!game.Inventory().ready)return;
        const auto* item=m2::net::FindInventoryItem(game.Inventory(),{1,270});const auto vnum=item?item->vnum:0;
        if(vnum==armorVnum)return;CancelCombat();armorVnum=vnum;++armorChanges;armorError.clear();
        const auto itemShape=armorItems.find(vnum);const auto requested=itemShape==armorItems.end()?0:itemShape->second;
        auto found=armorAppearances.find({modelRace,requested});armorSupported=!vnum||(itemShape!=armorItems.end()&&found!=armorAppearances.end());
        if(found==armorAppearances.end())found=armorAppearances.find({modelRace,0});
        if(found==armorAppearances.end()){armorError="Falta la apariencia base";return;}
        const auto shape=found->first.second;const auto& appearance=found->second;
        if(armorShape==shape&&armorKey==appearance.key)return;
        const auto started=std::chrono::steady_clock::now();
        if(armorBoneClips.empty()){
            std::map<std::string,m2::model::BoneAnimation> prepared;std::uint64_t bytesLoaded=0;
            for(const std::string clip:{"idle","walk","run"}){
                std::vector<std::uint8_t> bytes;m2::model::BoneAnimation poses;
                if(!AssetBytes("armors/race"+std::to_string(modelRace)+"/"+clip+".m2bones",bytes,armorError,32*1024*1024)||!m2::model::DecodeBoneAnimation(bytes.data(),bytes.size(),poses,armorError))return;
                const auto& reference=clip=="idle"?characterModel:motionModels.at(clip);
                if(poses.frames!=reference.frameCount||std::abs(poses.fps-reference.fps)>.00001f||std::abs(poses.duration-reference.duration)>.00001f){armorError="Esqueleto y animación original no coinciden";return;}
                bytesLoaded+=poses.matrices.size()*sizeof(poses.matrices[0]);prepared.emplace(clip,std::move(poses));
            }
            armorBoneClips=std::move(prepared);armorBoneBytes=bytesLoaded;
        }
        std::vector<std::uint8_t> meshBytes;m2::model::SkinMesh mesh;
        if(!AssetBytes("armors/models/"+appearance.key+".m2skin",meshBytes,armorError,8*1024*1024)||!m2::model::DecodeSkinMesh(meshBytes.data(),meshBytes.size(),mesh,armorError))return;
        m2::model::ModelData idle;std::map<std::string,m2::model::ModelData> clips;
        const auto digest=Hash(meshBytes.data(),meshBytes.size());
        std::vector<std::string> names{"idle","walk","run"};for(const auto& clip:battleBones)names.push_back(clip.first);
        for(const std::string& clip:names){
            auto& data=clip=="idle"?idle:clips[clip];
            if(!BakeArmorClip(appearance,mesh,battleBones.count(clip)?battleBones.at(clip):armorBoneClips.at(clip),data,armorError))return;
            if(!battleBones.count(clip)){
                const auto& reference=clip=="idle"?characterModel:motionModels.at(clip);
                if(data.frameCount!=reference.frameCount||std::abs(data.fps-reference.fps)>.00001f||std::abs(data.duration-reference.duration)>.00001f){armorError="La armadura no coincide con los clips originales";return;}
            }
        }
        const auto textures=[this](const std::string& name,std::vector<std::uint8_t>& data,std::string& failure){return AssetBytes("armors/"+name,data,failure,16*1024*1024);};
        CharacterView candidate;if(!candidate.Load(idle,textures,armorError,appearance.cutouts))return;
        if(!candidate.SetLighting(characterLight)){armorError="Luz Character original inválida";return;}
        for(const auto& clip:clips)if(!candidate.AddAnimation(clip.first,clip.second,armorError))return;
        if(modelRace%4==1&&!ConfigureLocalBowSkeleton(candidate,mesh,armorError))return;
        candidate.SetAnimation(moving?(runMode?"run":"walk"):"idle",modelSeconds);
        characterView.Swap(candidate);characterModel=std::move(idle);motionModels=std::move(clips);armorCutouts=appearance.cutouts;modelSha=digest;armorShape=shape;armorKey=appearance.key;++armorLoads;
        armorMeshBytes=meshBytes.size();armorRebuiltClips=3;armorRebuildUs=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-started).count();
    }
    void ArmorDiagnostics(std::ostringstream& out)const{
        out<<",\"armor_vnum\":"<<(armorVnum==~0u?0:armorVnum)<<",\"armor_shape\":"<<armorShape<<",\"armor_loaded\":"<<(!armorKey.empty()&&armorError.empty()?"true":"false")
           <<",\"armor_supported\":"<<(armorSupported?"true":"false")<<",\"armor_changes\":"<<armorChanges<<",\"armor_loads\":"<<armorLoads
           <<",\"armor_model\":"<<Quote(armorKey)<<",\"armor_error\":"<<Quote(armorError)<<",\"armor_manifest_sha256\":"<<Quote(armorManifestSha)
           <<",\"armor_storage\":\"shared_skeleton_v1\",\"armor_bone_bytes\":"<<armorBoneBytes<<",\"armor_mesh_bytes\":"<<armorMeshBytes
           <<",\"armor_reconstructed_clips\":"<<armorRebuiltClips<<",\"armor_rebuild_us\":"<<armorRebuildUs;
    }
