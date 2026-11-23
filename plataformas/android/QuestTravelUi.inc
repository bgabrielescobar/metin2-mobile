    bool questTravel=false,questSegment=false,questStopPressed=false;
    std::size_t questWaypoint=0;
    std::uint32_t questValidatedToken=0;
    bool questTravelJournalSeen=false;
    std::int32_t questTravelHp=0;
    std::vector<double> questRouteTail;
    LocatedGroundMarker questWaypointMarker;
    unsigned questMarkerDraws=0;
    bool questMarkerVisible=false;
    std::string questTravelGoal,questTravelNotice;
    std::chrono::steady_clock::time_point questSegmentDeadline{},questTravelNoticeUntil{};

    void StartQuestTravel(const m2::net::QuestDestination& destination){
        if(!game.StartQuestRoute(destination.index))return;
        questTravel=true;
        questSegment=false;
        questWaypoint=0;
        questRouteTail.clear();
        questValidatedToken=0;
        questTravelJournalSeen=true;
        questTravelHp=game.World().points[5];
        questTravelGoal=destination.name;
        questTravelNotice.clear();
        CloseJournal(false);
    }
    void CancelQuestTravel(std::string message={}){
        if(!questTravel)return;
        questTravel=questSegment=questStopPressed=false;
        questRouteTail.clear();
        game.StopQuestRoute();
        StopMovement();
        ShowQuestTravelNotice(std::move(message));
        WorldReport();
    }
    void ShowQuestTravelNotice(std::string message){
        movementMessage=message;
        questTravelNotice=std::move(message);
        questTravelNoticeUntil=std::chrono::steady_clock::now()+std::chrono::seconds(7);
    }

    void HandleQuestObstacle(const m2::net::QuestWaypoint& waypoint){
        StopMovement();
        questSegment=false;
        questWaypoint=0;
        questRouteTail.clear();
        // Send a sample near the player and inside the server's 600-unit window.
        const double dx=double(waypoint.x)-GlobalX(),dy=double(waypoint.y)-GlobalY();
        const double fraction=std::min(1.,120./std::max(1.,std::hypot(dx,dy)));
        const m2::net::QuestWaypoint obstacle{GlobalX()+int(std::lround(dx*fraction)),GlobalY()+int(std::lround(dy*fraction))};
        if(!game.ReplanQuestRoute(obstacle))CancelQuestTravel("Recorrido detenido por un obstáculo.");
    }
    void TrackQuestRoute(const std::vector<m2::net::QuestWaypoint>& points){
        questRouteTail.assign(points.size(),0.);
        for(std::size_t next=points.size();next>1;--next){
            const auto& a=points[next-2];
            const auto& b=points[next-1];
            questRouteTail[next-2]=questRouteTail[next-1]+std::hypot(double(b.x)-a.x,double(b.y)-a.y);
        }
    }
    const m2::net::QuestWaypoint* CurrentQuestWaypoint()const{
        const auto& state=game.QuestRoute();
        if(!questTravel||state.phase!=m2::net::QuestRoutePhase::Ready||questWaypoint>=state.points.size())return nullptr;
        return &state.points[questWaypoint];
    }
    std::optional<double> QuestTravelRemaining()const{
        const auto* next=CurrentQuestWaypoint();
        if(!next||questWaypoint>=questRouteTail.size())return std::nullopt;
        return questRouteTail[questWaypoint]+std::hypot(double(next->x)-GlobalX(),double(next->y)-GlobalY());
    }
    const m2::net::QuestWaypoint* DisplayedQuestWaypoint()const{
        if(!questSegment||!WorldToolbarAvailable()||chatOpen)return nullptr;
        return CurrentQuestWaypoint();
    }
    std::string QuestWaypointDirection()const{
        if(questMarkerVisible)return {};
        const auto* point=DisplayedQuestWaypoint();
        if(!point)return {};
        const float dx=float(double(point->x)-GlobalX()),dy=float(double(point->y)-GlobalY());
        return CameraDirectionLabel(camera.DirectionTo(dx,dy));
    }
    void DrawQuestWaypointMarker(d3dlite::Device& dev,const m2::world::CollisionVec& cameraEye){
        const auto* point=DisplayedQuestWaypoint();
        if(!point){
            questWaypointMarker.location.reset();
            return;
        }
        questMarkerVisible=DrawLocatedGroundMarker(dev,cameraEye,questWaypointMarker,point->x,point->y,{64,96},0xeaffc670);
        if(questMarkerVisible)++questMarkerDraws;
    }
    void UpdateQuestTravel(){
        if(!questTravel)return;
        const auto& state=game.QuestRoute();
        using m2::net::QuestRoutePhase;
        if(state.phase==QuestRoutePhase::Failed){CancelQuestTravel(state.message);return;}
        if(state.phase==QuestRoutePhase::Resuming&&game.WorldTransfer().pending)return;
        const auto hp=game.World().points[5];
        if(hp<questTravelHp || game.Combat().dead || game.Combat().stunned){
            CancelQuestTravel("Recorrido detenido por combate.");
            return;
        }
        questTravelHp=hp;
        const bool questInJournal=game.Quests().entries.count(state.quest)!=0;
        if(questInJournal)questTravelJournalSeen=true;
        if(page!=4 || game.GetState()!=m2::net::GameState::World || !movementCellValid || (questTravelJournalSeen&&!questInJournal) ||
           NpcModal() || ItemOverlay() || WorldActionModal() || skillsOpen || characterOpen || journalOpen || state.phase==QuestRoutePhase::Idle){
            CancelQuestTravel();
            return;
        }
        if(state.phase!=QuestRoutePhase::Ready)return;
        if(questValidatedToken!=state.token){
            if(state.portal&&(!IsShinsooQuestPortal(state.map,state.goalMap)||
               !m2::world::MapTerrain::SupportsPosition(TerrainReader(),GlobalX(),GlobalY(),state.map)||
               !m2::world::MapTerrain::SupportsPosition(TerrainReader(),state.goalPosition.x,state.goalPosition.y,state.goalMap))){
                CancelQuestTravel("El recorrido pasa por un mapa que todavía no está incluido.");
                return;
            }
            questValidatedToken=state.token;
        }
        if(questRouteTail.empty())TrackQuestRoute(state.points);
        const auto distance=[&](const m2::net::QuestWaypoint& point){
            return std::hypot(double(point.x)-GlobalX(),double(point.y)-GlobalY());
        };
        if(questSegment){
            if(moving && std::chrono::steady_clock::now()<questSegmentDeadline)return;
            if(distance(state.points[questWaypoint])>50){HandleQuestObstacle(state.points[questWaypoint]);return;}
            if(moving)StopMovement();
            questSegment=false;
        }
        while(questWaypoint<state.points.size() && distance(state.points[questWaypoint])<=50)++questWaypoint;
        if(questWaypoint==state.points.size()){
            questRouteTail.clear();
            if(state.portal){
                game.FinishQuestRoute();
                WorldReport();
                return;
            }
            const auto target=state.targetVid;
            questTravel=false;
            game.FinishQuestRoute();
            ShowQuestTravelNotice("Llegaste al objetivo de la misión.");
            const auto actor=game.Actors().find(target);
            if(actor!=game.Actors().end() && actor->second.type==1 && !actor->second.dead &&
               std::hypot(double(actor->second.x)-GlobalX(),double(actor->second.y)-GlobalY())<=400)
                game.SendTarget(target);
            WorldReport();
            return;
        }
        const auto point=state.points[questWaypoint];
        if(distance(point)>1100){CancelQuestTravel("La ruta ya no coincide con tu posición.");return;}
        const auto& center=terrainScene.Center();
        if(!StartRoute({float(double(point.x)-center.baseX),float(double(point.y)-center.baseY)})){
            HandleQuestObstacle(point);
            return;
        }
        questSegment=true;
        questSegmentDeadline=std::chrono::steady_clock::now()+std::chrono::seconds(12);
    }
    static bool IsShinsooQuestPortal(int from,int to){return (from==1&&to==3)||(from==3&&to==1);}

    Rect QuestTravelStopRect()const{return {638,MenuBarTop()-52,136,42};}
    void DrawQuestTravel(d3dlite::Device& dev){
        const auto stop=QuestTravelStopRect();
        if(!questTravel){
            if(questTravelNotice.empty()||std::chrono::steady_clock::now()>=questTravelNoticeUntil)return;
            ThinBoard(dev,{250,stop.y-4,530,50});
            Text(dev,questTravelNotice,515,stop.y+27,std::min(.67f,494.f/std::max(1.f,TextWidth(questTravelNotice))));
            return;
        }
        const auto goal=game.QuestRoute().goal.empty()?questTravelGoal:game.QuestRoute().goal;
        ThinBoard(dev,{250,stop.y-4,530,50});
        const auto& state=game.QuestRoute();
        using m2::net::QuestRoutePhase;
        std::string text="Calculando ruta...";
        if(state.phase==QuestRoutePhase::AwaitingPortal||game.WorldTransfer().pending)text="Cruzando el portal...";
        else if(state.phase==QuestRoutePhase::Resuming)text="Retomando la ruta...";
        else if(state.phase==QuestRoutePhase::Ready)text=state.portal?"Hacia el portal":goal.empty()?"Siguiendo la ruta":"Hacia "+goal;
        else if(!state.goal.empty())text="Actualizando ruta...";
        const auto remaining=QuestTravelRemaining();
        Text(dev,text,445,stop.y+(remaining?15:27),std::min(.67f,370.f/std::max(1.f,TextWidth(text))));
        if(remaining){
            auto progress="Faltan "+FormatRouteDistance(*remaining);
            const auto direction=QuestWaypointDirection();
            if(!direction.empty())progress+=" · "+direction;
            Text(dev,progress,445,stop.y+34,std::min(.60f,370.f/std::max(1.f,TextWidth(progress))),0xffffd080);
        }
        NpcButton(dev,stop,"Detener",questStopPressed);
    }
