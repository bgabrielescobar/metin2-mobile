    static constexpr unsigned ArmorPart=0,WeaponPart=1;
    static constexpr std::array<const char*,3> RemoteLocomotion{"idle","walk","run"};
    std::map<std::string,ActorAsset> remoteArmorAssets;
    std::map<std::string,std::chrono::steady_clock::time_point> remoteEquipmentRetry;
    std::array<std::array<m2::model::AttachmentPose,3>,8> remoteHands;
    std::array<bool,8> remoteHandsChecked{};
    struct RemoteSkillClip {
        m2::model::BoneAnimation bones;
        m2::model::AttachmentPose hands;
        bool buff=false;
    };
    std::array<std::map<std::string,RemoteSkillClip>,8> remoteSkillClips;

    void ResetRemoteEquipment(){
        remoteGearView.Destroy();
        remoteArmorAssets.clear();
        remoteEquipmentRetry.clear();
        remoteHands={};
        remoteHandsChecked={};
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
    std::string RemoteArmorKey(const std::pair<unsigned,unsigned>& appearance)const{
        return "armor_"+std::to_string(appearance.first)+"_"+std::to_string(appearance.second);
    }
    std::string RemoteWeaponKey(const WeaponEntry& weapon)const{return "weapon_"+weapon.key;}

    void ReadRemoteHands(unsigned race){
        if(remoteHandsChecked[race])return;
        remoteHandsChecked[race]=true;
        for(unsigned i=0;i<RemoteLocomotion.size();++i){
            std::vector<std::uint8_t> bytes;
            std::string error;
            m2::model::AttachmentPose track;
            const auto path="weapons/race"+std::to_string(race)+"/"+RemoteLocomotion[i]+".m2attach";
            const auto& reference=playerAssets[race]->locomotion[i];
            if(AssetBytes(path,bytes,error,128032)&&m2::model::DecodeAttachment(bytes.data(),bytes.size(),track,error)&&
               track.frames==reference.frames&&std::abs(track.duration-reference.duration)<.00001f&&
               std::abs(track.fps-reference.fps)<.00001f)remoteHands[race][i]=std::move(track);
        }
    }
    void ReadRemoteSkillClips(unsigned race){
        const auto job=race%4;
        auto& clips=remoteSkillClips[race];
        const auto load=[&](const char* name,const char* folder,double duration,bool buff){
            if(!name||clips.count(name))return;
            RemoteSkillClip clip;
            std::string error;
            if(!ReadBattleClip(race,name,folder,duration,clip.bones,clip.hands,error))return;
            clip.buff=buff;
            clips.emplace(name,std::move(clip));
        };
        const auto* classFolder=OriginalClassSkillFolder(job);
        if(m2::input::IsNinjaSwordRace(race)){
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
    }
    bool ReadRemoteSkinnedModel(unsigned race,const ArmorAppearance& appearance,ActorAsset& asset,
                                ActorView::Clips& clips,std::size_t& clipsWithoutBuffs,std::string& error){
        m2::model::SkinMesh skin;
        if(!ReadArmorMesh(appearance,skin,error))return false;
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
            if(!AssetBytes(path,bytes,error,32*1024*1024)||!m2::model::DecodeBoneAnimation(bytes.data(),bytes.size(),bones,error)||
               !BakeArmorClip(appearance,skin,bones,data,error))return false;
            const auto& reference=asset.locomotion[i];
            if(data.frameCount!=reference.frames||std::abs(data.duration-reference.duration)>.00001f||
               std::abs(data.fps-reference.fps)>.00001f){error="La armadura y el modelo usan tiempos distintos";return false;}
            includeBounds(data);
            clips.emplace_back(clip,std::move(data));
        }
        for(bool buffs:{false,true}){
            for(const auto& [name,clip]:remoteSkillClips[race]){
                if(clip.buff!=buffs)continue;
                m2::model::ModelData data;
                std::string optionalError;
                if(!BakeArmorClip(appearance,skin,clip.bones,data,optionalError))continue;
                includeBounds(data);
                clips.emplace_back(name,std::move(data));
            }
            if(!buffs)clipsWithoutBuffs=clips.size();
        }
        return true;
    }
    bool LoadRemoteArmor(unsigned race,const ArmorAppearance& appearance,const std::string& key,
                         const std::set<std::string>& keep,std::string& error){
        ActorAsset asset=*playerAssets[race];
        ActorView::Clips clips;
        std::size_t clipsWithoutBuffs=0;
        if(!ReadRemoteSkinnedModel(race,appearance,asset,clips,clipsWithoutBuffs,error))return false;
        const auto textures=CharacterTextures();
        const auto upload=[&]{return remoteGearView.AddModel(key,clips,textures,error,0,appearance.cutouts,&keep);};
        bool loaded=upload();
        if(!loaded&&clips.size()>clipsWithoutBuffs){
            clips.resize(clipsWithoutBuffs);
            loaded=upload();
        }
        if(!loaded&&clips.size()>RemoteLocomotion.size()){
            clips.resize(RemoteLocomotion.size());
            loaded=upload();
        }
        if(!loaded)return false;
        remoteArmorAssets.emplace(key,std::move(asset));
        return true;
    }
    bool LoadRemoteWeapon(const WeaponEntry& weapon,const std::string& key,const std::set<std::string>& keep,std::string& error){
        ActorView::Clips clips;
        clips.emplace_back("idle",m2::model::ModelData{});
        return ReadWeaponMesh(weapon.key,clips.front().second,error)&&remoteGearView.AddModel(key,clips,WeaponTextures(),error,0,{},&keep);
    }
    void LoadVisiblePlayerEquipment(){
        if(game.GetState()!=m2::net::GameState::World||!terrainScene.Ready())return;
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
        std::set<std::string> keep;
        for(const auto& entry:candidates){
            const auto& actor=*entry.second;
            const auto armor=RemoteArmor(actor);
            const auto weapon=weaponCatalog.find(actor.parts[WeaponPart]);
            const auto armorKey=armor!=armorAppearances.end()?RemoteArmorKey(armor->first):std::string{};
            const auto weaponKey=weapon!=weaponCatalog.end()?RemoteWeaponKey(weapon->second):std::string{};
            if(!weaponKey.empty()&&remoteGearView.HasModel(weaponKey)){
                keep.insert(weaponKey);
                ReadRemoteHands(actor.race);
            }
            if(!armorKey.empty()&&remoteGearView.HasModel(armorKey))keep.insert(armorKey);
            const auto missing=[&](const std::string& key){
                const auto retry=remoteEquipmentRetry.find(key);
                return !key.empty()&&!remoteGearView.HasModel(key)&&(retry==remoteEquipmentRetry.end()||now>=retry->second);
            };
            const bool loadArmor=missing(armorKey);
            if(!loadArmor&&!missing(weaponKey))continue;
            const auto& key=loadArmor?armorKey:weaponKey;
            std::string error;
            const bool loaded=loadArmor?LoadRemoteArmor(actor.race,armor->second,key,keep,error):LoadRemoteWeapon(weapon->second,key,keep,error);
            if(loaded)remoteEquipmentRetry.erase(key);
            else{
                if(remoteEquipmentRetry.size()>=128)remoteEquipmentRetry.clear();
                remoteEquipmentRetry[key]=now+std::chrono::seconds(2);
            }
            for(auto it=remoteArmorAssets.begin();it!=remoteArmorAssets.end();){
                if(!remoteGearView.HasModel(it->first))it=remoteArmorAssets.erase(it);
                else ++it;
            }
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
        auto key=RemoteWeaponKey(entry->second);
        if(!remoteGearView.HasModel(key))return {};
        const auto& clip=motion.clip;
        const auto found=std::find(RemoteLocomotion.begin(),RemoteLocomotion.end(),clip);
        const auto& skills=remoteSkillClips[actor.race];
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
