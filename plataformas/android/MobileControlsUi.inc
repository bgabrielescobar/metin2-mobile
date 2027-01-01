// Native touch controls using the original taskbar atlas, anchored to safe edges.
    m2::input::TouchControlsLayout MobileLayout()const {
        const float left=std::max(safeContent.left,systemInsets[0]);
        const float top=std::max(safeContent.top,systemInsets[1]);
        const float right=std::min(safeContent.right,width-systemInsets[2]);
        const float bottom=std::min(safeContent.bottom,height-systemInsets[3]);
        std::array<bool,m2::input::MaxSkillShortcuts> learned{};
        for(unsigned slot=0;slot<learned.size();++slot)learned[slot]=SkillShortcutVisible(slot);
        return m2::input::MakeTouchControlsLayout(left,top,right,bottom,scale,learned,leftHanded,StickTuning());
    }
    Rect LogicalBox(const m2::input::TouchBox& r)const{return {(r.x-originX)/scale,(r.y-originY)/scale,r.w/scale,r.h/scale};}
    Rect AttackRect()const{return LogicalBox(MobileLayout().attack);}
    bool AttackHit(float x,float y)const {
        return ShowMobileControls()&&MobileLayout().attack.ContainsDisc(originX+x*scale,originY+y*scale);
    }
    bool MobileUiHit(float x,float y)const {
        if(!ShowMobileControls())return false;
        const auto l=MobileLayout();const float px=originX+x*scale,py=originY+y*scale;
        if(std::hypot(px-l.stick.x,py-l.stick.y)<=l.stick.r||
           l.attack.ContainsDisc(px,py)||l.target.ContainsDisc(px,py))return true;
        for(unsigned i=0;i<l.skills.size();++i)
            if(l.skillEnabled[i]&&l.skills[i].ContainsDisc(px,py))return true;
        return false;
    }
    void CancelWorldPresses(){duelNoticePressed=0;skillMenuPressed=characterMenuPressed=questStopPressed=cameraCenterPressed=directRouteStopPressed=false;pinnedQuestPressed=false;characterPressed=quickPotionPressed=-1;journalPressed={};groundPressed=worldBackPressed=settingsButtonPressed=targetClosePressed=targetNextPressed=targetLookPressed=targetDuelPressed=targetApproachPressed=talkPressed=attackPressed=lootButtonPressed=false;lootButtonApproach=0;inventoryPressed=0;}
    void SuspendManualMovement(){if(manualDriving){manualDriving=false;StopMovement();}}
    void CancelMobileControls(bool clearPresses=true){touchControls.Cancel();SuspendManualMovement();camera.CancelGesture();if(clearPresses)CancelWorldPresses();}
    bool ManualEligible(bool melee=false)const {
        return page==4&&!settingsOpen&&!chatOpen&&!skillsOpen&&!game.SkillCastMs()&&!game.Skills().pending&&game.GetState()==m2::net::GameState::World&&characterView.Ready()&&terrainScene.Ready()&&movementCellValid&&
            !game.Combat().dead&&!game.Combat().stunned&&game.World().points[5]>0&&!WorldActionModal()&&!ItemOverlay()&&!NpcModal()&&
            !(melee?game.Inventory().action.BlocksMelee():game.Inventory().action.pending)&&!game.GroundItems().pending&&!game.Revival().pending;
    }
    void BeginStickInput(){
        CancelDarkAuraAim();
        // A second thumb can steer the next swing without resetting the
        // current attack pose or turning the held attack into a walk.
        if(touchControls.AttackHeld()&&(strike.Active()||bowAttack.Active()))return;
        CancelQuestTravel();
        if(!touchControls.AttackHeld())CancelCombat();
        CancelNpcApproach();CancelLootApproach();StopMovement();manualDriving=false;
        CancelWorldPresses();movementMessage.clear();WorldReport();Report();
    }
    bool UpdateManualMovement(float delta,std::chrono::steady_clock::time_point now){
        const auto axis=touchControls.Axis();const float strength=std::hypot(axis[0],axis[1]);
        if(!ManualEligible()||!touchControls.StickHeld()||strength<=.0001f||strike.Active()||touchControls.AttackHeld()){
            SuspendManualMovement();return false;}
        if(!manualDriving){CancelCombat();CancelNpcApproach();CancelLootApproach();StopMovement();manualDriving=true;manualBlocked=false;}
        if(!(game.Movement().hasWalkingRequest&&game.Movement().walkingRequested==!runMode)&&!game.SetWalking(!runMode))return true;
        const auto direction=m2::input::CameraRelativeAxis(axis,camera.ViewPose().yaw);
        const float speedFactor=std::clamp(game.World().points[19]/100.f,0.f,3.f);
        const float travel=std::min(90.f,LocalMovementDistance(delta,speedFactor));
        float nx=localPosition.x+direction[0]*travel,ny=localPosition.y+direction[1]*travel,z=0;
        const auto& center=terrainScene.Center();
        unsigned wall=0;
        const auto free=[&](float x,float y){return terrainScene.Walkable(x,y)&&CollisionStepFree(localPosition,{x,y},&wall);};
        if(!EnsureScene(center.baseX+std::int32_t(std::lround(nx)),center.baseY+std::int32_t(std::lround(ny)))){StopMovement();return true;}
        if(!m2::input::AnalogStepFree(localPosition.x,localPosition.y,nx,ny,free)){
            if(wall){++manualWallContacts;manualWallProperty=wall;}
            // Slide along a free wall axis; never cut through its corner.
            bool found=false;
            if(std::abs(direction[0])>=std::abs(direction[1])){
                if(m2::input::WallSlideAxis(direction[0],direction[1],nx-localPosition.x)&&m2::input::AnalogStepFree(localPosition.x,localPosition.y,nx,localPosition.y,free)){ny=localPosition.y;found=true;}
                else if(m2::input::WallSlideAxis(direction[1],direction[0],ny-localPosition.y)&&m2::input::AnalogStepFree(localPosition.x,localPosition.y,localPosition.x,ny,free)){nx=localPosition.x;found=true;}
            }else{
                if(m2::input::WallSlideAxis(direction[1],direction[0],ny-localPosition.y)&&m2::input::AnalogStepFree(localPosition.x,localPosition.y,localPosition.x,ny,free)){nx=localPosition.x;found=true;}
                else if(m2::input::WallSlideAxis(direction[0],direction[1],nx-localPosition.x)&&m2::input::AnalogStepFree(localPosition.x,localPosition.y,nx,localPosition.y,free)){ny=localPosition.y;found=true;}
            }
            if(!found){if(!manualBlocked){++manualBlocks;manualBlocked=true;}StopMovement();return true;}
        }
        if(!WorldHeight(nx,ny,z)){StopMovement();return true;}
        const float dx=nx-localPosition.x,dy=ny-localPosition.y,distance=std::hypot(dx,dy);
        if(distance>.001f){
            heading=std::atan2(dx,dy)*180.f/3.141592654f;if(heading<0)heading+=360;
            if(!moving){moving=true;route.clear();routeIndex=0;ApplyLocalLocomotion();
                if(game.SendMove(GlobalX(),GlobalY(),heading))lastMovePacket=now;}
            localPosition={nx,ny};localHeight=z;predictedDistance+=distance;manualDistance+=distance;++manualSteps;manualBlocked=false;
            if(now-lastMovePacket>=std::chrono::milliseconds(125)&&game.SendMove(GlobalX(),GlobalY(),heading))lastMovePacket=now;
        }
        modelSeconds+=delta*(moving?speedFactor*strength:1.f);return true;
    }
    std::vector<std::uint32_t> NearbyEnemies()const {
        std::vector<std::pair<float,std::uint32_t>> list;
        for(const auto& row:game.Actors()){const auto& a=row.second;if(!m2::net::IsCombatTargetType(a.type)||a.dead||!actorRaces.count(a.race))continue;
            const auto pose=game.SampleActor(a);const float distance=std::hypot(pose.x-GlobalX(),pose.y-GlobalY());
            if(distance<=1800)list.emplace_back(distance,a.vid);}
        std::sort(list.begin(),list.end());std::vector<std::uint32_t> result;for(const auto& row:list)result.push_back(row.second);return result;
    }
    bool EnemyVisibleInFrame(std::uint32_t vid)const{
        const auto picked=std::find_if(pickCandidates.begin(),pickCandidates.end(),[vid](const auto& candidate){
            return candidate.id==vid;
        });
        if(picked==pickCandidates.end())return false;

        m2::world::ActorScreenBounds bounds;
        if(!m2::world::ProjectActorBounds(terrainView.WorldToClip(),*picked,bounds))return false;
        auto center=picked->position;
        center[2]+=(picked->minimum[2]+picked->maximum[2])*.5f;
        return !WorldRayBlocked(frameCameraEye,center);
    }
    bool CycleEnemy(bool visibleOnly=false){
        if(!ManualEligible())return false;
        auto list=NearbyEnemies();
        if(visibleOnly){
            list.erase(std::remove_if(list.begin(),list.end(),[this](auto vid){return !EnemyVisibleInFrame(vid);}),list.end());
        }
        constexpr char noVisible[]="No hay otro enemigo a la vista";
        constexpr char noNearby[]="No hay otro enemigo cerca";
        constexpr char noneNearby[]="No hay enemigos cerca";
        if(list.empty()){
            movementMessage=visibleOnly?noVisible:noneNearby;
            WorldReport();
            return false;
        }
        const auto current=std::find(list.begin(),list.end(),game.Target().requestedVid);
        const auto id=current==list.end()||std::next(current)==list.end()?list.front():*std::next(current);
        if(id==game.Target().requestedVid){
            movementMessage=visibleOnly?noVisible:noNearby;
            WorldReport();
            return false;
        }
        CancelCombat();CancelNpcApproach();CancelLootApproach();
        const bool queued=game.SendTarget(id);
        if(queued&&(movementMessage==noVisible||movementMessage==noNearby||movementMessage==noneNearby)){
            movementMessage.clear();
        }
        WorldReport();Report();return queued;
    }
    void ControlDisc(d3dlite::Device& dev,const Sprite& s,Rect rect,std::uint32_t color)const {
        std::array<Vertex,48*3> vertices;
        const auto point=[&](float u,float v){return Vertex{originX+(rect.x+rect.w*u)*scale,originY+(rect.y+rect.h*v)*scale,0,1,color,s.l+(s.r-s.l)*u,s.t+(s.b-s.t)*v};};
        constexpr float step=6.283185307f/48;
        for(unsigned i=0;i<48;++i){const float a=i*step,b=(i+1)*step;
            vertices[i*3]=point(.5f,.5f);vertices[i*3+1]=point(.5f+.5f*std::cos(a),.5f+.5f*std::sin(a));vertices[i*3+2]=point(.5f+.5f*std::cos(b),.5f+.5f*std::sin(b));}
        dev.SetTexture(0,s.texture.id);dev.DrawPrimitiveUP(d3dlite::D3DPT_TRIANGLELIST,48,vertices.data(),sizeof(Vertex));
    }
    void RoundControl(d3dlite::Device& dev,const std::string& icon,Rect frame,std::uint32_t tint,bool pressed=false)const {
        if(icon=="touch_attack"||icon=="touch_attack_down"){
            Medal(dev,frame,4,pressed?0xffe4c5a0:0xffffffff);
            return;
        }
        Medal(dev,frame,pressed?1:0);
        const float pad=frame.w*(pressed?.21f:.155f);
        if(const auto* s=FindSprite(icon))ControlDisc(dev,*s,{frame.x+pad,frame.y+pad,frame.w-2*pad,frame.h-2*pad},tint);
    }
    // Round world menu buttons: original taskbar icon inside the metal orb,
    // with a short readable label underneath.
    static constexpr float MenuButtonSize=64,MenuLabelHeight=20,MenuButtonGap=18;
    float MenuBarTop()const{
        float bottom=768;
        if(scale>0)bottom=std::min(bottom,(HudSafeArea()[3]-originY)/scale);
        return bottom-MenuButtonSize-MenuLabelHeight-6;
    }
    Rect SettingsButtonRect()const{auto r=InventoryButtonRect();r.x+=MenuButtonSize+MenuButtonGap;return r;}
    bool WorldMenuButtonsVisible()const{return !DeathModal()&&!NpcModal()&&!ItemOverlay()&&!lootOpen;}
    void MenuIconButton(d3dlite::Device& dev,Rect hit,const std::string& icon,const std::string& label,bool pressed,bool active=false)const{
        const Rect disc{hit.x,hit.y,hit.w,hit.w};
        // A warm rim marks the window or action that is currently open.
        if(active)ControlDisc(dev,sprites.at("stick_ring"),{disc.x-4,disc.y-4,disc.w+8,disc.h+8},0xb0ffc860);
        if(icon=="menu_character"&&game.World().race<8){
            Medal(dev,disc,active||pressed?1:0);
            Insignia(dev,{disc.x+13,disc.y+13,disc.w-26,disc.h-26},5);
        }else RoundControl(dev,icon,disc,pressed?0xffd8d8d8:active?0xffffeab0:0xffffffff,pressed);
        float size=.54f;
        const float maxWidth=hit.w+MenuButtonGap-2;
        const float width=TextWidth(label,size);
        if(width>maxWidth)size*=maxWidth/width;
        const float labelWidth=TextWidth(label,size);
        Blit(dev,Jade(560,450,448,84),{disc.x+disc.w/2-labelWidth/2-7,disc.y+disc.h,labelWidth+14,MenuLabelHeight},0xeaffffff);
        Text(dev,label,disc.x+disc.w/2,disc.y+disc.h+MenuLabelHeight-5,size,active?0xffffd27a:0xfff3e3bd);
    }
    // Joystick preview inside the settings page, to the scale of the screen.
    void DrawStickPreview(d3dlite::Device& dev)const{
        const auto l=MobileLayout();
        if(l.stick.r<=0)return;
        const Sprite solid{{0,1,1},0,0,1,1};
        if(l.stickZone.w>0){
            const auto zone=LogicalBox(l.stickZone);
            Blit(dev,solid,zone,0x2cffd27a);
        }
        const float cx=(l.stick.x-originX)/scale,cy=(l.stick.y-originY)/scale,r=l.stick.r/scale;
        Medal(dev,{cx-r,cy-r,2*r,2*r},2,0xd0ffffff);
    }
    bool ShowMobileControls()const {
        return characterView.Ready()&&terrainScene.Ready()&&!settingsOpen&&!chatOpen&&!DeathModal()&&!NpcModal()&&!ItemOverlay()&&!lootOpen&&!skillsOpen;
    }
    void DrawMobileControls(d3dlite::Device& dev){
        if(!ShowMobileControls())return;
        const auto l=MobileLayout();
        const bool held=touchControls.StickHeld();
        // The stick follows the finger that grabbed it (floating joystick).
        const auto origin=touchControls.StickOrigin();
        const float cx=((held?origin[0]:l.stick.x)-originX)/scale,cy=((held?origin[1]:l.stick.y)-originY)/scale,r=l.stick.r/scale;
        Medal(dev,{cx-r,cy-r,2*r,2*r},2,held?0xffffffff:0xcaffffff);
        const auto axis=touchControls.Axis();const float tx=cx+axis[0]*r*.58f,ty=cy+axis[1]*r*.58f,knob=r*.35f;
        Medal(dev,{tx-knob,ty-knob,2*knob,2*knob},3,held?0xffffffff:0xeeffffff);
        const bool attackHeld=touchControls.AttackHeld(),targetHeld=touchControls.TargetHeld();
        RoundControl(dev,attackHeld?"touch_attack_down":"touch_attack",LogicalBox(l.attack),
                     0xffffffff,attackHeld);
        if(strike.Active()){
            const auto r=LogicalBox(l.attack);
            const unsigned step=strike.Step()+1,total=m2::input::ComboLength(strikeStyle);
            const auto color=step==total?0xffffd27a:(strike.Buffered()?0xffd3e7aa:0xffffffff);
            Text(dev,std::to_string(step)+" / "+std::to_string(total),r.x+r.w/2,r.y+r.h*.86f,.59f,color);
        }
        RoundControl(dev,targetHeld?"touch_target_down":"touch_target",LogicalBox(l.target),0xffffffff,targetHeld);
    }
    void MobileControlsReport(std::ostringstream& json,bool geometry)const {
        if(geometry){const auto l=MobileLayout();json<<",\"touch_stick\":["<<l.stick.x<<','<<l.stick.y<<','<<l.stick.r<<']'
            <<",\"touch_attack\":["<<l.attack.x<<','<<l.attack.y<<','<<l.attack.w<<','<<l.attack.h<<']'
            <<",\"touch_target\":["<<l.target.x<<','<<l.target.y<<','<<l.target.w<<','<<l.target.h<<']';return;}
        const auto axis=touchControls.Axis();json<<",\"stick_held\":"<<(touchControls.StickHeld()?"true":"false")<<",\"stick_driving\":"<<(manualDriving?"true":"false")
            <<",\"stick_axis\":["<<axis[0]<<','<<axis[1]<<"],\"stick_gestures\":"<<touchControls.StickGestures()<<",\"stick_steps\":"<<manualSteps<<",\"stick_distance\":"<<manualDistance
            <<",\"stick_blocks\":"<<manualBlocks<<",\"stick_wall_contacts\":"<<manualWallContacts<<",\"stick_wall_property\":"<<manualWallProperty<<",\"touch_attack_clicks\":"<<touchControls.AttackClicks()<<",\"touch_target_clicks\":"<<touchControls.TargetClicks()
            <<",\"touch_invalid_sequences\":"<<touchControls.InvalidSequences()<<",\"touch_attack_pending\":false,\"touch_attack_held\":"<<(touchControls.AttackHeld()?"true":"false");
    }
