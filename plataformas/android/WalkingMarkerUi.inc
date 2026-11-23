    static constexpr unsigned WalkMarkerSegments=24;
    using WalkMarkerClock=std::chrono::steady_clock;
    struct GroundRouteMarker {
        std::array<m2::world::CollisionVec,WalkMarkerSegments*2> ring{};
        m2::world::CollisionVec center{};
    };
    struct LocatedGroundMarker {
        GroundRouteMarker geometry;
        std::optional<std::array<std::int32_t,4>> location;
    };
    GroundRouteMarker walkMarker;
    bool walkMarkerActive=false;
    WalkMarkerClock::time_point walkMarkerStarted{};
    // Original EFFECT_PICK art: rotating ring, radial burst and bouncing chevrons.
    Sprite clickRing{},clickBurst{},clickArrow{};
    bool clickArtReady=false;
    void PrepareClickArt(d3dlite::Device& dev){
        clickArtReady=false;
        const auto load=[&](const char* name,Sprite& out){
            std::vector<std::uint8_t> bytes;DecodedTexture decoded;std::string failure;
            if(!AssetBytes(std::string("clickfx/")+name,bytes,failure,256*1024)||
               !DecodeTexture(bytes.data(),bytes.size(),decoded,failure,256*256*4)||!decoded.width||!decoded.height){
                __android_log_print(ANDROID_LOG_WARN,"M2Click","original click art unavailable: %s %s",name,failure.c_str());
                return false;
            }
            out={textures[std::string("clickfx-")+name]=Upload(dev,decoded),0,0,1,1};
            return true;
        };
        clickArtReady=load("click_select.dds",clickRing)&&load("yy.dds",clickBurst)&&load("vclick.dds",clickArrow);
    }
    // A textured quad lying on the ground around a local terrain point.
    bool GroundQuad(d3dlite::Device& dev,const Sprite& sprite,float cx,float cy,float z,float radius,float angle,std::uint32_t color)const{
        const auto& projection=terrainView.WorldToClip();
        const float c=std::cos(angle),s=std::sin(angle);
        constexpr float corners[4][2]{{-1,-1},{1,-1},{-1,1},{1,1}};
        std::array<Vertex,4> quad{};
        for(unsigned i=0;i<4;++i){
            const float dx=corners[i][0]*radius,dy=corners[i][1]*radius;
            const float wx=cx+dx*c-dy*s,wy=cy+dx*s+dy*c;
            float sx=0,sy=0;
            if(!m2::world::ProjectTerrain(projection,wx,-wy,z,sx,sy))return false;
            quad[i]={sx*width,sy*height,0,1,color,i%2?sprite.r:sprite.l,i<2?sprite.t:sprite.b};
        }
        dev.SetTexture(0,sprite.texture.id);
        dev.DrawPrimitiveUP(d3dlite::D3DPT_TRIANGLESTRIP,2,quad.data(),sizeof(Vertex));
        return true;
    }
    WalkMarkerClock::time_point walkMarkerArrived{};
    unsigned walkMarkerDraws=0;
    std::vector<float> directRouteTail;
    bool directRouteStopPressed=false;

    static std::string FormatRouteDistance(double units){
        const auto tenths=std::llround(units/10.);
        return std::to_string(tenths/10)+","+std::to_string(tenths%10)+" m";
    }

    void TrackDirectRoute(){
        directRouteTail.assign(route.size(),0);
        for(std::size_t next=route.size();next>1;--next){
            const auto& a=route[next-2];
            const auto& b=route[next-1];
            directRouteTail[next-2]=directRouteTail[next-1]+std::hypot(b.x-a.x,b.y-a.y);
        }
    }
    float DirectRouteRemaining()const{
        if(routeIndex>=directRouteTail.size()||routeIndex>=route.size())return 0;
        const auto& next=route[routeIndex];
        return directRouteTail[routeIndex]+std::hypot(next.x-localPosition.x,next.y-localPosition.y);
    }
    Rect DirectRouteButton()const{return {416,MenuBarTop()-48,192,42};}
    bool ShowDirectRoute()const{
        return moving&&routeIndex<directRouteTail.size()&&WorldToolbarAvailable()&&!chatOpen;
    }
    bool HitDirectRoute(float x,float y)const{
        return ShowDirectRoute()&&Inside(DirectRouteButton(),x,y);
    }
    void CancelDirectRoute(){
        StopMovement();
        worldWalkTest={};worldSeamTest={};walkSearchAttempted=seamSearchAttempted=false;
        WorldReport();Report();
    }
    void DrawDirectRoute(d3dlite::Device& dev)const{
        if(!ShowDirectRoute())return;
        const auto label="Detener · "+FormatRouteDistance(DirectRouteRemaining());
        NpcButton(dev,DirectRouteButton(),label,directRouteStopPressed);
    }

    void ClearWalkMarker(){
        walkMarkerActive=false;
        walkMarkerArrived={};
    }
    bool BuildGroundRouteMarker(GroundRouteMarker& marker,m2::world::TerrainPoint destination,
                                const std::array<float,2>& radii)const{
        float ground=0;
        if(!WorldHeight(destination.x,destination.y,ground))return false;
        marker.center={destination.x,-destination.y,ground+20};
        for(unsigned i=0;i<WalkMarkerSegments;++i){
            const float theta=6.283185307f*i/WalkMarkerSegments;
            for(unsigned j=0;j<radii.size();++j){
                const float x=destination.x+radii[j]*std::cos(theta);
                const float y=destination.y+radii[j]*std::sin(theta);
                float z=ground;
                if(!WorldHeight(x,y,z))z=ground;
                marker.ring[i*2+j]={x,-y,z+9};
            }
        }
        return true;
    }
    void StartWalkMarker(m2::world::TerrainPoint destination){
        ClearWalkMarker();
        walkMarkerStarted=WalkMarkerClock::now();
        walkMarkerActive=BuildGroundRouteMarker(walkMarker,destination,{79,108});
    }
    void EndWalkMarker(bool arrived){
        directRouteTail.clear();
        targetApproach={};
        directRouteStopPressed=false;
        if(arrived&&walkMarkerActive){
            walkMarkerActive=false;
            walkMarkerArrived=WalkMarkerClock::now();
        }else ClearWalkMarker();
    }
    void DrawWalkMarker(d3dlite::Device& dev,const m2::world::CollisionVec& cameraEye){
        constexpr float fadeDuration=.72f;
        float opacity=1;
        if(!walkMarkerActive){
            if(walkMarkerArrived==WalkMarkerClock::time_point{})return;
            const float age=std::chrono::duration<float>(WalkMarkerClock::now()-walkMarkerArrived).count();
            if(age>=fadeDuration){ClearWalkMarker();return;}
            opacity=1-age/fadeDuration;
        }
        if(clickArtReady&&scale>0){
            if(WorldRayBlocked(cameraEye,walkMarker.center))return;
            const float cx=walkMarker.center[0],cy=-walkMarker.center[1],z=walkMarker.center[2]-14.f;
            const float age=std::chrono::duration<float>(WalkMarkerClock::now()-walkMarkerStarted).count();
            // Drop-in: ease-out-back from 30 % to full size.
            const float t=std::min(1.f,age/.28f)-1.f;
            const float grow=.3f+.7f*(1.f+2.70158f*t*t*t+1.70158f*t*t);
            float ringRadius=62.f*grow,burstRadius=78.f*grow;
            std::uint32_t ringTint=0x0066e6d1,burstTint=0x00a8f0e2;
            if(!walkMarkerActive){
                // Arrival: the ring opens and fades in gold.
                const float done=1-opacity;
                ringRadius*=1.f+.8f*done;burstRadius*=1.f+.5f*done;
                ringTint=0x00ffdf8b;burstTint=0x00ffe6b0;
            }
            const float pulse=.75f+.25f*std::sin(age*6.f);
            AdditiveBlend(dev,true);
            bool drawn=GroundQuad(dev,clickBurst,cx,cy,z,burstRadius,-age*.9f,(std::uint32_t(150*opacity*pulse)<<24)|burstTint);
            drawn|=GroundQuad(dev,clickRing,cx,cy,z+1,ringRadius,age*2.2f,(std::uint32_t(235*opacity)<<24)|ringTint);
            AdditiveBlend(dev,false);
            if(walkMarkerActive){
                float sx=0,sy=0;
                const float bounce=std::abs(std::sin(age*4.2f));
                if(m2::world::ProjectTerrain(terrainView.WorldToClip(),cx,-cy,z+64.f+bounce*22.f,sx,sy)){
                    const float px=(sx*width-originX)/scale,py=(sy*height-originY)/scale,size=30.f*grow;
                    Blit(dev,clickArrow,{px-size/2,py-size/2,size,size},0xe6ffffff);
                }
            }
            if(drawn)++walkMarkerDraws;
            return;
        }
        const std::uint32_t shade=(std::uint32_t(225*opacity)<<24)|(walkMarkerActive?0x0066e6d1:0x00ffdf8b);
        if(DrawGroundRouteMarker(dev,cameraEye,walkMarker,shade))++walkMarkerDraws;
    }
    bool DrawGroundRouteMarker(d3dlite::Device& dev,const m2::world::CollisionVec& cameraEye,
                               const GroundRouteMarker& marker,std::uint32_t shade)const{
        float centerX=0,centerY=0;
        const auto& projection=terrainView.WorldToClip();
        if(!m2::world::ProjectTerrain(projection,marker.center[0],marker.center[1],marker.center[2],centerX,centerY))return false;
        if(WorldRayBlocked(cameraEye,marker.center))return false;

        std::array<Vertex,WalkMarkerSegments*2> points{};
        std::array<bool,WalkMarkerSegments*2> visible{};
        for(unsigned i=0;i<marker.ring.size();++i){
            const auto& p=marker.ring[i];
            float x=0,y=0;
            visible[i]=m2::world::ProjectTerrain(projection,p[0],p[1],p[2],x,y);
            points[i]={x*width,y*height,0,1,shade,0,0};
        }
        std::array<Vertex,WalkMarkerSegments*6> triangles{};
        unsigned used=0;
        for(unsigned i=0;i<WalkMarkerSegments;++i){
            const unsigned a=i*2,b=((i+1)%WalkMarkerSegments)*2;
            if(!visible[a]||!visible[a+1]||!visible[b]||!visible[b+1])continue;
            for(const auto k:{a,a+1,b,b,a+1,b+1})triangles[used++]=points[k];
        }
        if(!used)return false;
        dev.SetTexture(0,0);
        dev.DrawPrimitiveUP(d3dlite::D3DPT_TRIANGLELIST,used/3,triangles.data(),sizeof(Vertex));
        return true;
    }
    bool DrawLocatedGroundMarker(d3dlite::Device& dev,const m2::world::CollisionVec& cameraEye,
                                 LocatedGroundMarker& marker,std::int32_t x,std::int32_t y,
                                 const std::array<float,2>& radii,std::uint32_t shade)const{
        const auto& cell=terrainScene.Center();
        const std::array<std::int32_t,4> location{x,y,cell.baseX,cell.baseY};
        if(marker.location!=location){
            marker.location.reset();
            const m2::world::TerrainPoint local{float(double(x)-cell.baseX),float(double(y)-cell.baseY)};
            if(!BuildGroundRouteMarker(marker.geometry,local,radii))return false;
            marker.location=location;
        }
        return DrawGroundRouteMarker(dev,cameraEye,marker.geometry,shade);
    }

    LocatedGroundMarker combatTargetMarker;

    void DrawCombatTargetMarker(d3dlite::Device& dev,const m2::world::CollisionVec& cameraEye){
        const auto* target=SelectedActor();
        if(!target||!m2::net::IsCombatTargetType(target->type)||chatOpen)return;

        // Use the position of the model submitted this frame, including movement interpolation.
        const auto picked=std::find_if(pickCandidates.begin(),pickCandidates.end(),[&](const auto& candidate){
            return candidate.id==target->vid;
        });
        if(picked==pickCandidates.end())return;

        const auto& cell=terrainScene.Center();
        const auto& position=picked->position;
        const auto x=std::int32_t(std::lround(double(cell.baseX)+position[0]));
        const auto y=std::int32_t(std::lround(double(cell.baseY)-position[1]));
        DrawLocatedGroundMarker(dev,cameraEye,combatTargetMarker,x,y,{90,123},0xfaff7467);
    }
