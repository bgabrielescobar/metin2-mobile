// Original thin boards and buttons; the server owns life and ground rewards.
    bool DeathModal()const {return game.GetState()==m2::net::GameState::World&&(game.Combat().dead||game.World().points[5]<=0||game.Revival().pending);}
    bool WorldActionModal()const {return DeathModal()||lootOpen;}
    Rect LootButtonRect()const {auto r=InventoryButtonRect();r.x-=MenuButtonSize+MenuButtonGap;return r;}
    Rect LootRect()const {return {232,152,560,484};}
    Rect LootCloseRect()const {const auto r=LootRect();return {r.x+r.w-48,r.y+4,44,44};}
    Rect LootRowRect(unsigned row)const {const auto r=LootRect();return {r.x+24,r.y+76+row*58.f,r.w-48,52};}
    Rect LootPageRect(unsigned side)const {const auto r=LootRect();return {r.x+24+side*(r.w-224),r.y+r.h-60,176,42};}
    Rect LootHistoryButtonRect()const {const auto r=LootRect();return {r.x+24,r.y+9,124,40};}
    Rect NearestLootButtonRect()const {const auto r=LootRect();return {r.x+r.w-180,r.y+9,124,40};}
    Rect LootFilterButtonRect()const {const auto r=LootRect();return {r.x+r.w/2-86,r.y+43,172,30};}
    // Both revive actions share one row. Keep logout separate from the respawn choices.
    Rect RevivePanel()const{return {252,257,520,254};}
    Rect ReviveRect(unsigned slot)const{
        const auto p=RevivePanel();
        if(slot==2)return {p.x+(p.w-202)/2,p.y+182,202,44};
        const float width=(p.w-80)/2;
        return {p.x+32+slot*(width+16),p.y+111,width,52};
    }
    std::uint32_t timeoutsAtDeath=0;
    bool lootHistoryOpen=false,lootAvailableOnly=false;
    unsigned lootHistoryPage=0;
    std::uint32_t lootButtonApproach=0;
    LocatedGroundMarker lootApproachMarker;
    bool lootMarkerVisible=false;
    unsigned lootMarkerDraws=0;
    unsigned LootPageCount()const {
        const auto count=lootHistoryOpen?game.GroundItems().recentRewards.size():lootRows.size();
        return std::max(1u,unsigned((count+4)/5));
    }
    unsigned& CurrentLootPage(){return lootHistoryOpen?lootHistoryPage:lootPage;}
    unsigned CurrentLootPage()const{return lootHistoryOpen?lootHistoryPage:lootPage;}
    std::chrono::steady_clock::time_point lootReceiptStarted{};
    static constexpr double LootSearchRadius=2000.;
    static bool LootIsReserved(const m2::net::GroundItem& item){
        return item.ownership==m2::net::GroundOwnership::Other;
    }
    const char* LootButtonLabel()const{
        if(pendingLoot)return "Detener";
        return game.GroundItems().pending?"Recogiendo...":"Recoger";
    }
    const m2::net::GroundItem* ApproachedLoot()const{
        if(!pendingLoot)return nullptr;
        const auto& items=game.GroundItems().items;
        const auto found=items.find(pendingLoot);
        return found!=items.end()&&!LootIsReserved(found->second)?&found->second:nullptr;
    }
    std::string LootApproachNotice()const{
        const auto* item=ApproachedLoot();
        if(!item)return {};
        const auto name=item->vnum==1?"Yang":ItemName(item->vnum);
        return "Hacia "+name+" · "+FormatRouteDistance(std::hypot(double(item->x)-GlobalX(),double(item->y)-GlobalY()));
    }
    void DrawLootApproachMarker(d3dlite::Device& dev,const m2::world::CollisionVec& cameraEye){
        const auto* item=ApproachedLoot();
        if(!item||!WorldToolbarAvailable()||chatOpen){
            lootApproachMarker.location.reset();
            return;
        }
        lootMarkerVisible=DrawLocatedGroundMarker(dev,cameraEye,lootApproachMarker,item->x,item->y,{57,83},0xeaa9e978);
        if(lootMarkerVisible)++lootMarkerDraws;
    }
    std::string LootReceiptNotice()const{
        if(lootReceiptStarted==std::chrono::steady_clock::time_point{}||
           std::chrono::steady_clock::now()-lootReceiptStarted>std::chrono::seconds(3))return {};
        const auto& receipt=game.GroundItems().lastReward;
        if(!receipt.vid)return {};
        const auto name=receipt.vnum==1?"Yang":ItemName(receipt.vnum);
        if(!receipt.amount)return "Recogiste "+name;
        if(receipt.vnum==1)return "+"+std::to_string(receipt.amount)+" Yang";
        return "Recogiste "+name+" x"+std::to_string(receipt.amount);
    }
    void CancelLootApproach(){
        if(!pendingLoot)return;
        pendingLoot=0;
        if(movementMessage=="Acercándose al objeto")movementMessage.clear();
        StopMovement();
    }
    void StopLootApproach(){
        if(!pendingLoot)return;
        CancelLootApproach();
        movementMessage="Acercamiento detenido";
        WorldReport();
        Report();
    }
    void ActivateLootButton(std::uint32_t approachOnPress){
        if(approachOnPress){
            if(pendingLoot==approachOnPress)StopLootApproach();
        }else if(!pendingLoot)OpenLoot();
    }
    void CloseLoot(){lootOpen=lootHistoryOpen=false;actionPressed=0;lootPressedVid=0;WorldReport();Report();}
    void RefreshLoot(){
        lootRows.clear();std::vector<std::pair<double,std::uint32_t>> nearby;
        for(const auto& row:game.GroundItems().items){const auto& item=row.second;
            if(lootAvailableOnly&&LootIsReserved(item))continue;
            const double distance=std::hypot(double(item.x)-GlobalX(),double(item.y)-GlobalY());
            if(distance<=LootSearchRadius)nearby.emplace_back(distance,item.vid);}
        std::sort(nearby.begin(),nearby.end());for(const auto& row:nearby)lootRows.push_back(row.second);
        lootPage=std::min(lootPage,LootPageCount()-1);
        actionPressed=0;lootPressedVid=0;
    }
    void OpenLoot(){
        if(DeathModal()||NpcModal()||ItemOverlay())return;
        CancelMobileControls();
        CancelCombat();CancelNpcApproach();CancelLootApproach();StopMovement();camera.CancelGesture();
        lootOpen=true;lootHistoryOpen=false;lootPage=lootHistoryPage=0;actionFocus=0;lootMessage.clear();RefreshLoot();WorldReport();Report();
    }
    void ToggleLootHistory(){
        lootHistoryOpen=!lootHistoryOpen;
        lootHistoryPage=actionFocus=actionPressed=0;
        lootPressedVid=0;
        if(!lootHistoryOpen)RefreshLoot();
        WorldReport();Report();
    }
    void ToggleLootFilter(){
        lootAvailableOnly=!lootAvailableOnly;
        lootPage=0;
        lootMessage.clear();
        RefreshLoot();
        const auto controls=WorldActionFocus();
        actionFocus=unsigned(std::find(controls.begin(),controls.end(),8)-controls.begin());
    }
    std::uint32_t NearestLootVid()const{
        const auto x=GlobalX(),y=GlobalY();
        double best=LootSearchRadius;
        std::uint32_t nearest=0;
        for(const auto& [vid,item]:game.GroundItems().items){
            if(LootIsReserved(item))continue;
            const auto distance=std::hypot(double(item.x)-x,double(item.y)-y);
            if(distance<=best&&(!nearest||distance<best)){
                best=distance;
                nearest=vid;
            }
        }
        return nearest;
    }
    bool RequestLoot(std::uint32_t vid){
        const auto found=game.GroundItems().items.find(vid);
        if(found==game.GroundItems().items.end()||DeathModal())return false;
        if(game.GroundItems().pending||game.Inventory().action.pending){
            lootMessage="Espera a que termine la acción en curso";
            return false;
        }
        const auto& item=found->second;
        if(LootIsReserved(item)){lootMessage="Reservado para otro jugador";return false;}
        CancelCombat();CancelNpcApproach();CancelLootApproach();StopMovement();
        if(std::hypot(double(item.x)-GlobalX(),double(item.y)-GlobalY())<=225){
            if(!game.PickUpItem(vid)){lootMessage="Espera un momento y vuelve a intentarlo";return false;}
        }else{
            const auto& center=terrainScene.Center();const m2::world::TerrainPoint target{float(item.x-center.baseX),float(item.y-center.baseY)};
            const float angle=std::atan2(localPosition.y-target.y,localPosition.x-target.x);bool routed=false;
            for(unsigned i=0;i<8&&!routed;++i){const float a=angle+i*.785398163f;routed=StartRoute({target.x+175*std::cos(a),target.y+175*std::sin(a)});}
            if(!routed){lootMessage="No hay un camino hasta el objeto";return false;}
            pendingLoot=vid;lootApproachStarted=std::chrono::steady_clock::now();
        }
        lootOpen=false;lootMessage.clear();movementMessage=pendingLoot?"Acercándose al objeto":"Recogiendo...";WorldReport();Report();return true;
    }
    void UpdateWorldActions(){
        if(page!=4||game.GetState()!=m2::net::GameState::World)return;
        const bool dead=DeathModal();
        if(dead&&!wasDeathModal){timeoutsAtDeath=game.Revival().timeouts;CancelMobileControls();CancelCombat();CancelNpcApproach();CancelLootApproach();StopMovement();camera.CancelGesture();
            StopInventorySearch();
            lootOpen=lootHistoryOpen=inventoryOpen=inventoryComparing=false;itemConfirm=0;actionFocus=actionPressed=0;lootPressedVid=0;
            groundPressed=settingsButtonPressed=worldBackPressed=targetClosePressed=talkPressed=attackPressed=false;Report();}
        if(wasDeathModal&&!dead){movementMessage="Has revivido";actionPressed=0;Report();}
        wasDeathModal=dead;
        const auto& ground=game.GroundItems();const auto& revival=game.Revival();
        if(groundUiRevision!=ground.revision){groundUiRevision=ground.revision;if(lootOpen&&!lootHistoryOpen)RefreshLoot();
            if(ground.rewardsObserved!=seenLootRewards){
                seenLootRewards=ground.rewardsObserved;
                lootReceiptStarted=std::chrono::steady_clock::now();
                if(movementMessage=="Recogiendo...")movementMessage.clear();
            }
            if(ground.timeouts!=seenLootTimeouts){seenLootTimeouts=ground.timeouts;movementMessage="No se confirmó la recogida; inténtalo de nuevo";}
            WorldReport();Report();}
        if(revivalUiRevision!=revival.revision){revivalUiRevision=revival.revision;WorldReport();Report();}
        if(!pendingLoot)return;
        const auto found=ground.items.find(pendingLoot);
        if(dead||game.Combat().stunned||NpcModal()||ItemOverlay()||found==ground.items.end()||LootIsReserved(found->second)||
           std::chrono::steady_clock::now()-lootApproachStarted>std::chrono::seconds(15)){
            CancelLootApproach();movementMessage="Recogida cancelada";WorldReport();return;}
        if(std::hypot(double(found->second.x)-GlobalX(),double(found->second.y)-GlobalY())<=205){
            const auto vid=pendingLoot;pendingLoot=0;StopMovement();movementMessage=game.PickUpItem(vid)?"Recogiendo...":"Espera y pulsa Recoger de nuevo";WorldReport();Report();
        }else if(!moving){CancelLootApproach();movementMessage="Acércate un poco más al objeto";WorldReport();}
    }
    std::uint32_t LootVid(int control)const {
        const unsigned index=lootPage*5+unsigned(control-10);return !lootHistoryOpen&&control>=10&&control<15&&index<lootRows.size()?lootRows[index]:0;
    }
    int WorldActionControl(float x,float y)const {
        if(DeathModal()){
            if(Inside(ReviveRect(2),x,y))return 2;
            if(!game.Revival().pending){
                if(Inside(ReviveRect(0),x,y))return 1;
                if(Inside(ReviveRect(1),x,y))return 9;
            }
            return 0;
        }
        if(!lootOpen)return 0;
        if(Inside(LootCloseRect(),x,y))return 3;
        if(Inside(LootHistoryButtonRect(),x,y))return 6;
        if(!lootHistoryOpen&&Inside(NearestLootButtonRect(),x,y))return 7;
        if(!lootHistoryOpen&&Inside(LootFilterButtonRect(),x,y))return 8;
        if(CurrentLootPage()&&Inside(LootPageRect(0),x,y))return 4;
        if(CurrentLootPage()+1<LootPageCount()&&Inside(LootPageRect(1),x,y))return 5;
        for(unsigned i=0;i<5;++i)if(LootVid(10+i)&&Inside(LootRowRect(i),x,y))return 10+i;
        return 0;
    }
    void ActivateWorldAction(int control,std::uint32_t vid=0){
        if(DeathModal()){
            if(control==2){LeaveSelection();return;}
            if(!game.Revival().pending){
                if(control==1)game.ReviveHere();
                else if(control==9)game.ReviveAtTown();
            }
        }else if(lootOpen){
            if(control==3){CloseLoot();return;}
            if(control==6){ToggleLootHistory();return;}
            if(control==8&&!lootHistoryOpen)ToggleLootFilter();
            else if(control==7&&!lootHistoryOpen){
                const auto nearest=NearestLootVid();
                if(!nearest)lootMessage="No hay botín disponible cerca";
                else if(RequestLoot(nearest))return;
            }
            else if(control==4&&CurrentLootPage()){--CurrentLootPage();actionFocus=0;}
            else if(control==5&&CurrentLootPage()+1<LootPageCount()){++CurrentLootPage();actionFocus=0;}
            else if(vid&&vid==LootVid(control))RequestLoot(vid);
        }
        WorldReport();Report();
    }
    std::vector<int> WorldActionFocus()const {
        if(DeathModal())return {1,9,2};std::vector<int> result;
        for(unsigned i=0;i<5;++i)if(LootVid(10+i))result.push_back(10+i);
        if(!lootHistoryOpen){result.push_back(7);result.push_back(8);}
        if(CurrentLootPage())result.push_back(4);
        if(CurrentLootPage()+1<LootPageCount())result.push_back(5);
        result.push_back(6);result.push_back(3);return result;
    }
    void WorldActionKey(int key){
        const auto controls=WorldActionFocus();actionFocus%=controls.size();
        if(key==AKEYCODE_TAB||key==AKEYCODE_DPAD_RIGHT||key==AKEYCODE_DPAD_DOWN)actionFocus=(actionFocus+1)%controls.size();
        if(key==AKEYCODE_DPAD_LEFT||key==AKEYCODE_DPAD_UP)actionFocus=(actionFocus+controls.size()-1)%controls.size();
        if(key==AKEYCODE_ENTER||key==AKEYCODE_DPAD_CENTER||key==AKEYCODE_BUTTON_A){const auto control=controls[actionFocus];ActivateWorldAction(control,LootVid(control));}
    }
    void DrawLootHistoryRows(d3dlite::Device& dev){
        const auto& rewards=game.GroundItems().recentRewards;
        if(rewards.empty())Text(dev,"Todavía no has recogido botín en este mapa",512,LootRect().y+172,.62f);
        for(unsigned i=0;i<5;++i){
            const auto index=lootHistoryPage*5+i;
            if(index>=rewards.size())break;
            const auto& reward=rewards[rewards.size()-1-index];
            const auto row=LootRowRect(i);
            ThinBoard(dev,row);
            const auto name=reward.vnum==1?"Yang":ItemName(reward.vnum);
            const float font=std::min(.66f,292.f/std::max(1.f,TextWidth(name)));
            Text(dev,name,row.x+164,row.y+34,font);
            const auto amount=reward.amount?(reward.vnum==1?"+":"x")+std::to_string(reward.amount):"Cantidad sin confirmar";
            Text(dev,amount,row.x+row.w-107,row.y+34,.56f,0xffffd080);
        }
    }
    void DrawWorldActions(d3dlite::Device& dev){
        if(DeathModal()){
            const auto p=RevivePanel();
            const float center=p.x+p.w*.5f;
            const auto& request=game.Revival();
            const bool arena=game.Social().ArenaWar(terrainScene.Center().mapName)!=nullptr;
            const bool retry=request.timeouts>timeoutsAtDeath;
            ThinBoard(dev,p);
            Text(dev,"Has caído",center,p.y+43,.85f,0xffffdd9b);
            const char* hint=request.pending?"Esperando al servidor...":retry?"Sin respuesta. Puedes volver a intentarlo.":
                arena?"Elige dónde volver al combate.":"Elige dónde quieres revivir.";
            Text(dev,hint,center,p.y+80,.54f,retry&&!request.pending?0xffffba93:0xffeee0ca);
            NpcButton(dev,ReviveRect(0),request.pending&&!request.atTown?"Esperando...":"Revivir aquí",actionFocus==0);
            NpcButton(dev,ReviveRect(1),request.pending&&request.atTown?"Esperando...":
                      arena?"En la base":"En la aldea",actionFocus==1);
            NpcButton(dev,ReviveRect(2),"Volver al acceso",actionFocus==2);
            return;
        }
        if(!lootOpen)return;const auto r=LootRect();ThinBoard(dev,r);
        Text(dev,lootHistoryOpen?"Botín recogido":"Objetos cercanos",512,r.y+34,.8f);
        const auto close=LootCloseRect();DrawSprite(dev,"target_close",{close.x+12,close.y+12,20,20});
        const auto controls=WorldActionFocus();const auto focused=controls[actionFocus%controls.size()];
        NpcButton(dev,LootHistoryButtonRect(),lootHistoryOpen?"Cercanos":"Historial",focused==6);
        if(lootHistoryOpen){
            Text(dev,"Recogidas confirmadas en este mapa",512,r.y+61,.48f);
            DrawLootHistoryRows(dev);
        }
        else{
            NpcButton(dev,NearestLootButtonRect(),"Más cercano",focused==7||actionPressed==7);
            NpcButton(dev,LootFilterButtonRect(),lootAvailableOnly?"Ver todos":"Solo disponibles",focused==8||actionPressed==8);
            if(lootRows.empty())Text(dev,lootAvailableOnly?"No hay botín disponible cerca":"No hay objetos en el suelo cerca de ti",512,r.y+172,.62f);
            for(unsigned i=0;i<5;++i){
                const auto found=game.GroundItems().items.find(LootVid(10+i));
                if(found==game.GroundItems().items.end())continue;
                const auto& item=found->second;
                const auto row=LootRowRect(i);
                const auto metres=unsigned(std::lround(std::hypot(double(item.x)-GlobalX(),double(item.y)-GlobalY())/100));
                const auto name=item.vnum==1?"Yang":ItemName(item.vnum);
                ThinBoard(dev,row);
                const float labelWidth=row.w-208;
                float fontSize=.62f;
                if(TextWidth(name,fontSize)>labelWidth)fontSize*=labelWidth/TextWidth(name,fontSize);
                Text(dev,name,row.x+16+labelWidth/2,row.y+24,fontSize);
                Text(dev,std::to_string(metres)+" m",row.x+16+labelWidth/2,row.y+43,.43f);
                NpcButton(dev,{row.x+row.w-188,row.y+5,176,42},LootIsReserved(item)?"Reservado":"Recoger",focused==int(10+i));
            }
        }
        const auto pageLabel="Página "+std::to_string(CurrentLootPage()+1)+" / "+std::to_string(LootPageCount());
        Text(dev,lootHistoryOpen||lootMessage.empty()?pageLabel:lootMessage,512,r.y+r.h-74,.46f);
        if(CurrentLootPage())NpcButton(dev,LootPageRect(0),"Anterior",focused==4);
        if(CurrentLootPage()+1<LootPageCount())NpcButton(dev,LootPageRect(1),"Siguiente",focused==5);
    }
    void WorldActionControls(std::ostringstream& json)const {
        const auto emit=[&](const char* name,Rect r){json<<",\""<<name<<"\":["<<originX+r.x*scale<<','<<originY+r.y*scale<<','<<r.w*scale<<','<<r.h*scale<<']';};
        emit("world_loot",LootButtonRect());emit("loot_first",LootRowRect(0));emit("loot_close",LootCloseRect());emit("revive_here",ReviveRect(0));emit("revive_town",ReviveRect(1));emit("revive_exit",ReviveRect(2));
        emit("loot_history",LootHistoryButtonRect());
        emit("loot_nearest",NearestLootButtonRect());
        emit("loot_filter",LootFilterButtonRect());
    }
    void WorldActionDiagnostics(std::ostringstream& json)const {
        const auto& g=game.GroundItems();const auto& r=game.Revival();
        json<<",\"ground_items\":"<<g.items.size()<<",\"ground_added\":"<<g.added<<",\"ground_removed\":"<<g.removed<<",\"ground_ownership_updates\":"<<g.ownershipUpdates
            <<",\"ground_dropped\":"<<g.dropped<<",\"pickup_pending\":"<<(g.pending?"true":"false")<<",\"pickup_queued\":"<<g.requestsQueued<<",\"pickup_sent\":"<<g.requestsSent
            <<",\"pickup_rewards_observed\":"<<g.rewardsObserved<<",\"pickup_timeouts\":"<<g.timeouts<<",\"pickup_invalidated\":"<<g.invalidated
            <<",\"pickup_receipt_vnum\":"<<g.lastReward.vnum<<",\"pickup_receipt_amount\":"<<g.lastReward.amount
            <<",\"loot_open\":"<<(lootOpen?"true":"false")<<",\"loot_approaching\":"<<(pendingLoot?"true":"false")<<",\"loot_rows\":"<<lootRows.size()
            <<",\"loot_history_open\":"<<(lootOpen&&lootHistoryOpen?"true":"false")<<",\"loot_history_count\":"<<g.recentRewards.size()
            <<",\"loot_available_only\":"<<(lootAvailableOnly?"true":"false")
            <<",\"loot_marker_visible\":"<<(lootMarkerVisible?"true":"false")<<",\"loot_marker_draws\":"<<lootMarkerDraws
            <<",\"death_modal\":"<<(DeathModal()?"true":"false")<<",\"own_death_packets\":"<<game.Combat().ownDeathPackets<<",\"death_phases\":"<<game.Combat().deathPhases<<",\"revival_pending\":"<<(r.pending?"true":"false")<<",\"revival_queued\":"<<r.requestsQueued
            <<",\"revival_town\":"<<(r.atTown?"true":"false")<<",\"revival_sent\":"<<r.requestsSent<<",\"revival_close_commands\":"<<r.closeCommands<<",\"revival_confirmed\":"<<r.confirmed<<",\"revival_timeouts\":"<<r.timeouts;
    }
