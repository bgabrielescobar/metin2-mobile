    EffectView guildFlagView;
    std::array<std::vector<m2::effects::EffectMesh>,3> guildFlags;
    std::array<bool,3> flagFailed{};
    std::string flagError;
    unsigned groundFlagsDrawn=0,carriersDrawn=0;
    void ResetGuildFlags(){
        guildFlagView.Destroy();
        for(auto& parts:guildFlags)parts.clear();
        flagFailed={};flagError.clear();groundFlagsDrawn=carriersDrawn=0;
    }
    bool LoadGuildFlag(unsigned index){
        constexpr const char* files[]={"flag_red.mde","flag_blue.mde","flag_yellow.mde"};
        std::vector<std::uint8_t> bytes;
        if(!guildFlagView.Ready()){
            std::vector<m2::assets::DecodedTexture> images(1);
            if(!AssetBytes("effects/guild/guild_flag.dds",bytes,flagError,128*1024)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),images[0],flagError,2*1024*1024)||
               !guildFlagView.Load(images,flagError))return false;
        }
        auto& parts=guildFlags[index];
        if(!AssetBytes(std::string("effects/guild/")+files[index],bytes,flagError,2*1024*1024)||
           !m2::effects::DecodeEffectMeshParts(bytes.data(),bytes.size(),parts,flagError))return false;
        return parts.size()==2&&parts[0].frames.size()==81&&parts[1].frames.size()==81;
    }
    void DrawGuildFlag(unsigned color,std::array<float,3> origin,float angle,bool carried){
        if(!color||color>3)return;
        const unsigned index=color-1;
        auto& parts=guildFlags[index];
        if(flagFailed[index])return;
        if(parts.empty()&&!LoadGuildFlag(index)){flagFailed[index]=true;return;}
        const float radians=angle*.01745329252f,c=std::cos(radians),s=std::sin(radians);
        const m2::model::Matrix4 world{c,s,0,0,-s,c,0,0,0,0,1,0,origin[0],origin[1],origin[2],1};
        const auto frame=static_cast<std::uint64_t>(frameActorSeconds*50)%81;
        const std::array<float,3> offset{0,carried?50.f:0.f,carried?100.f:0.f};
        const std::vector<m2::effects::EffectMeshInstance> meshes{
            {&parts[0].frames[frame],offset},{&parts[1].frames[frame],offset}};
        if(guildFlagView.DrawMeshes(meshes,0,terrainView.WorldToClip(),world,width,height,
                                   false,ParticleSourceBlend::Color,false,true)){
            if(carried)++carriersDrawn;else ++groundFlagsDrawn;
        }
    }
    void DrawGuildFlags(){
        groundFlagsDrawn=carriersDrawn=0;
        const auto& cell=terrainScene.Center();
        if(cell.mapName!="metin2_map_t4"){
            if(guildFlagView.Ready())ResetGuildFlags();
            return;
        }
        if(!game.Combat().dead)DrawGuildFlag(game.World().carryingWarFlag,ActorPosition(),heading,true);
        for(const auto& entry:game.Actors()){
            const auto& actor=entry.second;
            if(actor.dead||actor.vid==game.World().vid)continue;
            const bool ground=actor.race>=20035&&actor.race<=20037;
            const unsigned color=ground?actor.race-20034u:
                (m2::net::IsPlayerActor(actor)?m2::net::WarFlagIndex(actor.affects[1]):0u);
            if(!color)continue;
            const auto pose=game.SampleActor(actor);
            const float x=pose.x-cell.baseX,y=pose.y-cell.baseY;
            float z=0;
            if(WorldHeight(x,y,z))DrawGuildFlag(color,{x,-y,z},ground?0.f:pose.rotation,!ground);
            if(groundFlagsDrawn+carriersDrawn>=6)break;
        }
    }

    // Only at spawn. Keep normal obstruction handling during movement and gestures.
    void FrameFlagBase(){
        if(cameraFrame.time_since_epoch().count()||camera.Revision()||camera.Active()||
           terrainScene.Center().mapName!="metin2_map_t4")return;
        const m2::world::CollisionVec focus{localPosition.x,-localPosition.y,localHeight+80};
        const float initial=camera.Pose().yaw;
        float best=initial,clearance=-1;
        for(float turn:{0.f,45.f,-45.f,90.f,-90.f,135.f,-135.f,180.f}){
            camera.SetInitialYaw(initial+turn);
            auto eye=camera.EyeOffset();
            float ground=0;
            if(WorldHeight(focus[0]+eye[0],-focus[1]-eye[1],ground))eye[2]=std::max(eye[2],ground-focus[2]+120);
            const m2::world::CollisionVec end{focus[0]+eye[0],focus[1]+eye[1],focus[2]+eye[2]};
            m2::world::CollisionHit hit;
            float fraction=1;
            if(worldCollision.Sweep(focus,end,50,hit))fraction=hit.fraction;
            if(treeCollision.Sweep(focus,end,50,hit))fraction=std::min(fraction,hit.fraction);
            if(fraction>clearance){best=camera.Pose().yaw;clearance=fraction;}
            if(fraction>=.99f)break;
        }
        camera.SetInitialYaw(best);
    }
