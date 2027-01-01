    static constexpr unsigned ArmorPart=0,WeaponPart=1;
    static constexpr std::array<const char*,3> RemoteLocomotion{"idle","walk","run"};
    std::map<std::string,ActorAsset> remoteArmorAssets;
    std::map<std::string,std::chrono::steady_clock::time_point> remoteEquipmentRetry;
    using RemoteHandTracks=std::array<m2::model::AttachmentPose,RemoteLocomotion.size()>;
    std::array<RemoteHandTracks,8> remoteHands;
    struct RemoteSkillClip {
        m2::model::BoneAnimation bones;
        m2::model::AttachmentPose hands;
        bool buff=false;
    };
    using RemoteSkillCatalog=std::map<std::string,RemoteSkillClip>;
    std::array<std::shared_ptr<const RemoteSkillCatalog>,8> remoteSkillClips;
    const RemoteSkillCatalog& RemoteSkills(unsigned race)const{
        static const RemoteSkillCatalog empty;
        return remoteSkillClips[race]?*remoteSkillClips[race]:empty;
    }
    struct RemoteEquipmentResult {
        ActorView::PreparedModel model;
        std::optional<ActorAsset> armor;
        std::vector<bool> cutouts;
        std::string error;
        bool ready=false;
    };
    struct RemoteEquipmentJob {
        std::string key;
        std::optional<std::pair<unsigned,unsigned>> armorAppearance;
        std::shared_ptr<std::atomic_bool> cancelled;
        std::future<RemoteEquipmentResult> result;
    };
    std::optional<RemoteEquipmentJob> remoteEquipmentJob;
    struct RemoteEquipmentUpload {
        std::unique_ptr<ActorView::PendingUpload> model;
        std::optional<ActorAsset> armor;
    };
    std::optional<RemoteEquipmentUpload> remoteEquipmentUpload;
    std::uint64_t remoteEquipmentLoads=0,remoteEquipmentFailures=0,remoteEquipmentDiscarded=0;
    std::uint64_t remoteEquipmentSliced=0;
    std::string remoteEquipmentError;

    void ReapCancelledEquipment(){
        if(remoteEquipmentJob&&remoteEquipmentJob->cancelled->load(std::memory_order_relaxed)&&
           remoteEquipmentJob->result.wait_for(std::chrono::seconds(0))==std::future_status::ready)
            remoteEquipmentJob.reset();
    }
    void JoinRemoteEquipment(){
        remoteEquipmentUpload.reset();
        if(!remoteEquipmentJob)return;
        remoteEquipmentJob->cancelled->store(true,std::memory_order_relaxed);
        remoteEquipmentJob.reset();
    }

    void ResetRemoteEquipment(){
        if(remoteEquipmentJob)remoteEquipmentJob->cancelled->store(true,std::memory_order_relaxed);
        ReapCancelledEquipment();
        remoteEquipmentUpload.reset();
        remoteGearView.Destroy();
        remoteArmorAssets.clear();
        remoteEquipmentRetry.clear();
        remoteEquipmentLoads=remoteEquipmentFailures=remoteEquipmentDiscarded=0;
        remoteEquipmentSliced=0;
        remoteEquipmentError.clear();
        remoteHands={};
        remoteSkillClips={};
    }
    std::map<std::pair<unsigned,unsigned>,ArmorAppearance>::const_iterator RemoteArmor(const m2::net::GameActor& actor)const{
        const auto item=armorItems.find(actor.parts[ArmorPart]);
        if(item!=armorItems.end()&&item->second){
            const auto skin=armorAppearances.find({actor.race,item->second});
            if(skin!=armorAppearances.end())return skin;
        }
        return armorAppearances.find({actor.race,0});
    }
    std::string RemoteArmorKey(const std::pair<unsigned,unsigned>& appearance,bool riding)const{
        return (riding?"rider_armor_":"armor_")+std::to_string(appearance.first)+"_"+std::to_string(appearance.second);
    }
    static std::string WeaponModelKey(const WeaponEntry& weapon){return "weapon_"+weapon.key;}

    static void ReadRemoteHands(AAssetManager* manager,unsigned race,const ActorAsset& asset,RemoteHandTracks& tracks,
                                const std::atomic_bool& cancelled){
        for(unsigned i=0;i<RemoteLocomotion.size();++i){
            if(cancelled.load(std::memory_order_relaxed))return;
            std::vector<std::uint8_t> bytes;
            std::string error;
            m2::model::AttachmentPose track;
            const auto path="weapons/race"+std::to_string(race)+"/"+RemoteLocomotion[i]+".m2attach";
            const auto& reference=asset.locomotion[i];
            if(ReadAssetBytes(manager,path,bytes,error,128032,&cancelled)&&m2::model::DecodeAttachment(bytes.data(),bytes.size(),track,error)&&
               track.frames==reference.frames&&std::abs(track.duration-reference.duration)<.00001f&&
               std::abs(track.fps-reference.fps)<.00001f)tracks[i]=std::move(track);
        }
    }
    static std::shared_ptr<const RemoteSkillCatalog> ReadRemoteSkillClips(AAssetManager* manager,unsigned race,
                                                                        const std::atomic_bool& cancelled){
        const auto job=race%4;
        auto catalog=std::make_shared<RemoteSkillCatalog>();
        auto& clips=*catalog;
        for(const std::string gait:RemoteLocomotion){
            RemoteSkillClip clip;
            std::string error;
            if(ReadBattleClip(manager,race,"skin-"+gait,"riders",0,clip.bones,clip.hands,error,&cancelled))
                clips.emplace("ride_"+gait,std::move(clip));
        }
        const auto load=[&](const char* name,const char* folder,double duration,bool buff){
            if(!name||clips.count(name)||cancelled.load(std::memory_order_relaxed))return;
            RemoteSkillClip clip;
            std::string error;
            if(!ReadBattleClip(manager,race,name,folder,duration,clip.bones,clip.hands,error,&cancelled))return;
            clip.buff=buff;
            clips.emplace(name,std::move(clip));
        };
        for(auto style:MountedStyles){
            if(m2::input::SupportsSwordCombo(race,style))
                for(unsigned i=0;i<m2::input::ComboLength(style);++i){
                    const auto name=AttackClip(style,i);
                    load(name.c_str(),"mounted",m2::input::SwordComboForRace(race,style)[i].duration,false);
                }
        }
        const auto* classFolder=OriginalClassSkillFolder(job);
        if(m2::input::IsNinjaSwordRace(race)){
            for(const auto& cast:m2::net::NinjaCastMotions)
                load(cast.clip,classFolder,cast.duration,false);
            load("attack_bow","ninja-bow",m2::input::NinjaBowDuration,false);
            for(const auto* clip:m2::model::BowLocomotionClips)load(clip,"ninja-bow",0,false);
            const auto& daggers=m2::input::NinjaDaggerMotionsForRace(race);
            for(unsigned step=0;step<daggers.size();++step){
                const auto name=AttackClip(m2::input::SwordStyle::DualHand,step);
                load(name.c_str(),"ninja-dagger-battle",daggers[step].duration,false);
            }
            for(unsigned step=0;step<m2::input::NinjaSwordMotions.size();++step){
                const auto name=AttackClip(m2::input::SwordStyle::OneHand,step);
                load(name.c_str(),"ninja-sword-battle",step<4?m2::input::SwordComboForRace(race)[step].duration:m2::input::NinjaSwordMotions[step].duration,false);
            }
        }
        if(m2::input::IsSuraSwordRace(race)){
            for(unsigned step=0;step<m2::input::SuraSwordMotions.size();++step){
                const auto name=AttackClip(m2::input::SwordStyle::OneHand,step);
                const auto duration=step<4?m2::input::SwordComboForRace(race)[step].duration:m2::input::SuraSwordMotions[step].duration;
                load(name.c_str(),"sura-battle",duration,false);
            }
        }
        for(const auto& rule:m2::net::OffensiveRules)
            if(rule.job==job)load(job?OriginalClassSkillMotion(rule.id):rule.clip,
                                  job?classFolder:"offensive",job?0:rule.duration,false);
        for(const auto& rule:m2::net::SelfSkillRules)
            if(rule.job==job)load(job?OriginalClassSkillMotion(rule.id):rule.clip,
                                  job?classFolder:"skills",0,true);
        return catalog;
    }
    static bool ReadRemoteSkinnedModel(AAssetManager* manager,unsigned race,const ArmorAppearance& appearance,
                                      const RemoteSkillCatalog& skills,ActorAsset& asset,ActorView::Clips& clips,
                                      std::size_t& clipsWithoutBuffs,bool riding,std::uint64_t budget,
                                      const std::atomic_bool& cancelled,std::string& error){
        m2::model::SkinMesh skin;
        if(!ReadArmorMesh(manager,appearance,skin,error,&cancelled))return false;
        std::uint64_t poseBytes=0;
        const auto fits=[&](const m2::model::BoneAnimation& bones){
            return std::uint64_t(skin.vertices.size())*bones.frames*sizeof(m2::model::PoseVertex)<=budget-poseBytes;
        };
        const auto includeBounds=[&](const m2::model::ModelData& data){
            const std::array<float,3> low{data.minX,data.minY,data.minZ},high{data.maxX,data.maxY,data.maxZ};
            for(unsigned axis=0;axis<3;++axis){
                asset.minimum[axis]=clips.empty()?low[axis]:std::min(asset.minimum[axis],low[axis]);
                asset.maximum[axis]=clips.empty()?high[axis]:std::max(asset.maximum[axis],high[axis]);
            }
        };
        for(unsigned i=0;i<RemoteLocomotion.size();++i){
            const auto* clip=RemoteLocomotion[i];
            std::vector<std::uint8_t> bytes;
            m2::model::BoneAnimation bones;
            m2::model::ModelData data;
            const auto path="armors/race"+std::to_string(race)+"/"+clip+".m2bones";
            if(!ReadAssetBytes(manager,path,bytes,error,32*1024*1024,&cancelled)||
               !m2::model::DecodeBoneAnimation(bytes.data(),bytes.size(),bones,error,&cancelled))return false;
            if(!fits(bones)){error="Las poses de la armadura exceden el presupuesto";return false;}
            if(!BakeArmorClip(appearance,skin,bones,data,error,&cancelled))return false;
            const auto& reference=asset.locomotion[i];
            if(data.frameCount!=reference.frames||std::abs(data.duration-reference.duration)>.00001f||
               std::abs(data.fps-reference.fps)>.00001f){error="La armadura y el modelo usan tiempos distintos";return false;}
            includeBounds(data);
            poseBytes+=data.poses.size()*sizeof(m2::model::PoseVertex);
            clips.emplace_back(clip,std::move(data));
        }
        for(bool buffs:{false,true}){
            const auto groupStart=clips.size();
            for(const auto& [name,clip]:skills){
                if(clip.buff!=buffs)continue;
                // Keep mounted attacks and gaits together. Ground attacks and skills
                // would otherwise exhaust the per-model budget and discard both sets.
                const bool horseClip=name.rfind("ride_",0)==0||name.rfind("attack_ride_",0)==0;
                if(horseClip!=riding)continue;
                if(cancelled.load(std::memory_order_relaxed))return false;
                if(clips.size()==m2::model::AnimationSet::MaxClips||!fits(clip.bones)){
                    clips.resize(groupStart);
                    clipsWithoutBuffs=groupStart;
                    return true;
                }
                m2::model::ModelData data;
                std::string optionalError;
                if(!BakeArmorClip(appearance,skin,clip.bones,data,optionalError,&cancelled))continue;
                includeBounds(data);
                poseBytes+=data.poses.size()*sizeof(m2::model::PoseVertex);
                clips.emplace_back(name,std::move(data));
            }
            if(!buffs)clipsWithoutBuffs=clips.size();
        }
        return true;
    }
    static RemoteEquipmentResult PrepareRemoteArmor(AAssetManager* manager,unsigned race,ArmorAppearance appearance,
        ActorAsset asset,const RemoteSkillCatalog& skills,bool riding,std::uint64_t budget,const std::atomic_bool& cancelled){
        RemoteEquipmentResult result;
        ActorView::Clips clips;
        std::size_t clipsWithoutBuffs=0;
        if(!ReadRemoteSkinnedModel(manager,race,appearance,skills,asset,clips,clipsWithoutBuffs,riding,budget,cancelled,result.error))
            return result;
        const auto textures=[manager,&cancelled](const std::string& name,std::vector<std::uint8_t>& bytes,std::string& error){
            // BakeArmorClip has already resolved each name through the validated catalog.
            return ReadAssetBytes(manager,"armors/"+name,bytes,error,ActorView::MaxTextureBytes,&cancelled);
        };
        for(;;){
            if(cancelled.load(std::memory_order_relaxed))return result;
            if(ActorView::PrepareModel(std::move(clips),textures,result.model,result.error,0,cancelled,budget,appearance.cutouts)){
                result.armor=std::move(asset);
                result.cutouts=std::move(appearance.cutouts);
                result.ready=true;
                return result;
            }
            if(clips.size()==RemoteLocomotion.size())return result;
            clips.resize(clips.size()>clipsWithoutBuffs?clipsWithoutBuffs:RemoteLocomotion.size());
        }
    }
    static RemoteEquipmentResult PrepareRemoteWeapon(AAssetManager* manager,const std::string& file,
                                          std::uint64_t budget,const std::atomic_bool& cancelled){
        RemoteEquipmentResult result;
        result.ready=PrepareWeaponModel(manager,file,budget,cancelled,result.model,result.error);
        return result;
    }
    struct RemoteEquipmentRequest {
        std::string key;
        unsigned race;
        std::optional<std::pair<unsigned,unsigned>> armorAppearance;
        const ArmorAppearance* armor;
        const std::string* weaponFile;
        bool riding=false;
    };
    void RetryRemoteEquipment(const std::string& key,std::chrono::steady_clock::time_point now,const std::string& error){
        if(remoteEquipmentRetry.size()>=128)remoteEquipmentRetry.clear();
        remoteEquipmentRetry[key]=now+std::chrono::seconds(2);
        ++remoteEquipmentFailures;
        remoteEquipmentError=key+": "+(error.empty()?"No se pudo preparar el equipo.":error);
    }
    void StartRemoteEquipment(const RemoteEquipmentRequest& request,std::uint64_t budget){
        auto* manager=activity?activity->assetManager:nullptr;
        RemoteEquipmentJob job;
        job.key=request.key;
        job.armorAppearance=request.armorAppearance;
        job.cancelled=std::make_shared<std::atomic_bool>(false);
        if(request.armor){
            job.result=std::async(std::launch::async,
                [manager,race=request.race,appearance=*request.armor,asset=*playerAssets[request.race],
                 skills=remoteSkillClips[request.race],riding=request.riding,budget,cancelled=job.cancelled]() mutable {
                    static const RemoteSkillCatalog empty;
                    return PrepareRemoteArmor(manager,race,std::move(appearance),std::move(asset),
                                              skills?*skills:empty,riding,budget,*cancelled);
                });
        }else{
            job.result=std::async(std::launch::async,[manager,file=*request.weaponFile,budget,cancelled=job.cancelled]{
                return PrepareRemoteWeapon(manager,file,budget,*cancelled);
            });
        }
        remoteEquipmentJob.emplace(std::move(job));
    }
    void PublishRemoteEquipment(const std::string& key,std::optional<ActorAsset> armor){
        if(armor)remoteArmorAssets.insert_or_assign(key,std::move(*armor));
        remoteEquipmentRetry.erase(key);
        ++remoteEquipmentLoads;
    }
    bool WantsRemoteEquipment(const m2::net::GameActor& actor)const{
        const auto& job=*remoteEquipmentJob;
        if(job.armorAppearance){
            if(actor.race!=job.armorAppearance->first)return false;
            const auto armor=RemoteArmor(actor);
            return armor!=armorAppearances.end()&&armor->first==*job.armorAppearance;
        }
        const auto weapon=weaponCatalog.find(actor.parts[WeaponPart]);
        return weapon!=weaponCatalog.end()&&job.key.compare(sizeof("weapon_")-1,std::string::npos,weapon->second.key)==0;
    }
    void PruneRemoteArmorAssets(){
        for(auto it=remoteArmorAssets.begin();it!=remoteArmorAssets.end();){
            if(!remoteGearView.HasModel(it->first))it=remoteArmorAssets.erase(it);
            else ++it;
        }
    }
    void AdvanceRemoteEquipmentUpload(const std::vector<RemoteEquipmentRequest>& requests,
                                       std::chrono::steady_clock::time_point now){
        auto& upload=*remoteEquipmentUpload;
        const auto& key=upload.model->Key();
        if(std::none_of(requests.begin(),requests.end(),[&key](const auto& request){return request.key==key;})){
            ++remoteEquipmentDiscarded;
            remoteEquipmentUpload.reset();
            return;
        }
        std::string error;
        const auto progress=StepStreamedModel(ModelUpload::Equipment,remoteGearView,*upload.model,error);
        if(progress==ActorView::UploadProgress::Pending)return;
        try{
            if(progress==ActorView::UploadProgress::Complete)PublishRemoteEquipment(key,std::move(upload.armor));
            else RetryRemoteEquipment(key,now,error);
        }catch(const std::exception& cause){
            RetryRemoteEquipment(key,now,cause.what());
        }
        remoteEquipmentUpload.reset();
    }
    void LoadVisiblePlayerEquipment(){
        if(game.GetState()!=m2::net::GameState::World||!terrainScene.Ready())return;
        if(remotePlayerJob&&!remoteEquipmentUpload)return;
        if(remoteEquipmentJob&&remoteEquipmentJob->result.wait_for(std::chrono::seconds(0))!=std::future_status::ready)
            return;
        ReapCancelledEquipment();
        if((remoteEquipmentJob||remoteEquipmentUpload)&&DeferModelUpload(ModelUpload::Equipment))return;
        std::vector<std::pair<float,const m2::net::GameActor*>> candidates;
        for(auto& item:frameActors){
            const auto& actor=*item.actor;
            const auto vid=actor.vid;
            if(!m2::net::IsPlayerActor(actor)||actor.dead||!playerAssets[actor.race])continue;
            const auto& [pose,x,y,distance]=ActorFramePlacement(item);
            if(distance>5500.f)continue;
            const auto& ground=ActorFrameGround(item);
            if(!ground)continue;
            const auto& asset=*playerAssets[actor.race];
            const m2::world::ActorPickCandidate bounds{vid,{x,-y,*ground},asset.minimum,asset.maximum,pose.rotation,true};
            if(!m2::world::ActorIntersectsFrustum(terrainView.WorldToClip(),bounds))continue;
            candidates.emplace_back(vid==game.Target().requestedVid?-1.f:distance,&actor);
        }
        std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){
            return a.first==b.first?a.second->vid<b.second->vid:a.first<b.first;
        });
        const auto now=std::chrono::steady_clock::now();
        std::vector<RemoteEquipmentRequest> requests;
        std::set<std::string> seen;
        for(const auto& entry:candidates){
            const auto& actor=*entry.second;
            const auto armor=RemoteArmor(actor);
            if(armor!=armorAppearances.end()){
                const bool riding=bool(m2::net::VisibleHorse(actor));
                auto key=RemoteArmorKey(armor->first,riding);
                if(seen.insert(key).second)requests.push_back({std::move(key),actor.race,armor->first,&armor->second,nullptr,riding});
            }
            const auto weapon=weaponCatalog.find(actor.parts[WeaponPart]);
            if(weapon==weaponCatalog.end())continue;
            const auto file=weaponModels.find(weapon->second.key);
            if(file==weaponModels.end())continue;
            auto key=WeaponModelKey(weapon->second);
            if(seen.insert(key).second)requests.push_back({std::move(key),actor.race,std::nullopt,nullptr,&file->second});
        }
        for(const auto& request:requests)remoteGearView.MarkNeeded(request.key);
        if(remoteEquipmentUpload){
            AdvanceRemoteEquipmentUpload(requests,now);
            return;
        }
        std::set<std::string> keep;
        if(remoteEquipmentJob){
            auto job=std::move(*remoteEquipmentJob);
            remoteEquipmentJob.reset();
            if(job.cancelled->load(std::memory_order_relaxed))return;
            const auto pending=std::find_if(requests.begin(),requests.end(),[&job](const auto& request){
                return request.key==job.key;
            });
            if(pending==requests.end()||remoteGearView.HasModel(job.key)){
                ++remoteEquipmentDiscarded;
                return;
            }
            for(auto it=requests.begin();it!=pending;++it){
                if(remoteGearView.HasModel(it->key))keep.insert(it->key);
            }
            try{
                auto result=job.result.get();
                if(result.ready&&result.model.TransferBytes()>StreamedTransferBytesPerTurn){
                    auto model=BeginStreamedModel(ModelUpload::Equipment,remoteGearView,job.key,std::move(result.model),
                                                  result.error,keep,nullptr,result.cutouts);
                    if(model){
                        remoteEquipmentUpload.emplace(RemoteEquipmentUpload{std::move(model),std::move(result.armor)});
                        ++remoteEquipmentSliced;
                    }else RetryRemoteEquipment(job.key,now,result.error);
                }else if(result.ready&&UploadStreamedModel(ModelUpload::Equipment,remoteGearView,job.key,
                                                          std::move(result.model),result.error,keep,nullptr,result.cutouts)){
                    PublishRemoteEquipment(job.key,std::move(result.armor));
                }else RetryRemoteEquipment(job.key,now,result.error);
            }catch(const std::exception& cause){
                RetryRemoteEquipment(job.key,now,cause.what());
            }
            PruneRemoteArmorAssets();
            return;
        }
        for(const auto& request:requests){
            if(remoteGearView.HasModel(request.key)){
                keep.insert(request.key);
                continue;
            }
            const auto retry=remoteEquipmentRetry.find(request.key);
            if(retry!=remoteEquipmentRetry.end()&&now<retry->second)continue;
            const auto budget=remoteGearView.AvailableModelBytes(keep);
            if(!budget)return;
            RequestModelPreparation(ModelUpload::Equipment,[this,request,budget,now]{
                try{
                    StartRemoteEquipment(request,budget);
                }catch(const std::exception& cause){
                    RetryRemoteEquipment(request.key,now,cause.what());
                }
            });
            return;
        }
    }
    static bool SampleRemoteHandFrame(const m2::model::AttachmentPose& track,double seconds,bool loop,
                                      m2::model::FrameSample& frame){
        return m2::model::SampleExternalFrames(track.frames,track.duration,seconds,loop,frame);
    }
    ActorWeaponPose SampleRemoteWeaponPose(const m2::net::GameActor& actor,const ActorFrameMotion& motion,const LocalRenderPose& body){
        if(!m2::net::IsPlayerActor(actor)||!playerAssets[actor.race])return {};
        const auto entry=weaponCatalog.find(actor.parts[WeaponPart]);
        if(entry==weaponCatalog.end())return {};
        auto key=WeaponModelKey(entry->second);
        if(!remoteGearView.HasModel(key))return {};
        const auto& clip=motion.clip;
        const auto found=std::find(RemoteLocomotion.begin(),RemoteLocomotion.end(),clip);
        const auto& skills=RemoteSkills(actor.race);
        const auto skill=skills.find(clip);
        if(found==RemoteLocomotion.end()&&skill==skills.end())return {};
        const auto& track=skill!=skills.end()?skill->second.hands:remoteHands[actor.race][found-RemoteLocomotion.begin()];
        m2::model::FrameSample frame;
        if(!SampleRemoteHandFrame(track,motion.elapsed,motion.loop,frame))return {};
        const auto& previous=motion.previous;
        const m2::model::AttachmentPose* oldTrack=nullptr;m2::model::FrameSample oldFrame;
        if(previous.weight>0){
            const auto oldSkill=skills.find(previous.clip);
            const auto oldMotion=std::find(RemoteLocomotion.begin(),RemoteLocomotion.end(),previous.clip);
            if(oldSkill!=skills.end())oldTrack=&oldSkill->second.hands;
            else if(oldMotion!=RemoteLocomotion.end())oldTrack=&remoteHands[actor.race][oldMotion-RemoteLocomotion.begin()];
            if(oldTrack&&!SampleRemoteHandFrame(*oldTrack,previous.seconds,previous.loop,oldFrame))oldTrack=nullptr;
        }
        ActorWeaponPose result;
        result.key=std::move(key);
        for(unsigned hand=0;hand<track.hands&&hand<result.hands.size();++hand){
            m2::model::Matrix4 matrix;
            if((entry->second.hands&(1u<<hand))&&m2::model::SampleAttachment(track,frame,hand,matrix)){
                m2::model::Matrix4 start;
                if(oldTrack&&m2::model::SampleAttachment(*oldTrack,oldFrame,hand,start))matrix=m2::model::BlendAttachment(start,matrix,1.f-previous.weight);
                result.hands[result.count++]=body.tilt?m2::model::ComposeAttachment(*body.tilt,matrix):matrix;
            }
        }
        return result;
    }
