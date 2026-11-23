    GameQuestRoute questRoute;
    std::uint32_t nextQuestRouteToken=0;
    Clock::time_point questRouteDeadline{};
    unsigned questRouteRetries=0,questResumeAttempts=0;
    Clock::time_point questResumeAt{};

    std::uint32_t NextQuestRouteToken(){
        if(!++nextQuestRouteToken)++nextQuestRouteToken;
        return nextQuestRouteToken;
    }

    bool SendQuestRouteCommand(const std::string& command){
        if(state!=GameState::World || !cipher.active || command.size()>96)return false;
        std::vector<unsigned char> packet(6+command.size(),0);
        Write16(packet.data(),0x0601);
        Write16(packet.data()+2,static_cast<std::uint16_t>(packet.size()));
        std::memcpy(packet.data()+5,command.data(),command.size());
        return Queue(packet.data(),packet.size());
    }
    void AwaitQuestRoute(QuestRoutePhase phase){
        questRoute.phase=phase;
        questRouteDeadline=Clock::now()+std::chrono::seconds(8);
    }
    bool ListQuestDestinations(std::uint16_t id){
        const auto quest=quests.entries.find(id);
        if(quest==quests.entries.end() || !quest->second.hasInfo || questRoute.token)return false;
        if(!SendQuestRouteCommand("/ruta quest "+std::to_string(id)))return false;
        questRoute={};
        questRoute.quest=id;
        AwaitQuestRoute(QuestRoutePhase::Fetching);
        return true;
    }
    bool StartQuestRoute(unsigned destination){
        if(questRoute.phase!=QuestRoutePhase::Choices || combat.dead || combat.stunned || world.points[5]<=0 ||
           npc.dialogue.visible || npc.awaitingReply || npc.answerPending || npc.shop.open || skills.pending ||
           SkillCastMs() || ground.pending || revival.pending || !quests.entries.count(questRoute.quest))return false;
        const auto found=std::find_if(questRoute.destinations.begin(),questRoute.destinations.end(),
                                     [&](const auto& choice){return choice.index==destination;});
        if(found==questRoute.destinations.end())return false;
        const auto routeToken=NextQuestRouteToken();
        if(!SendQuestRouteCommand("/ruta go "+std::to_string(questRoute.quest)+" "+std::to_string(destination)+" "+std::to_string(routeToken)))return false;
        questRoute.token=routeToken;
        questRoute.goalMap=found->map;
        questRoute.goalKind=found->kind;
        questRouteRetries=questResumeAttempts=0;
        AwaitQuestRoute(QuestRoutePhase::Waiting);
        return true;
    }
    bool ReplanQuestRoute(QuestWaypoint obstacle){
        if(questRoute.phase!=QuestRoutePhase::Ready || questRouteRetries>=3 || obstacle.x<0 || obstacle.y<0)return false;
        if(!SendQuestRouteCommand("/ruta blocked "+std::to_string(questRoute.token)+" "+std::to_string(obstacle.x)+" "+std::to_string(obstacle.y)))return false;
        ++questRouteRetries;
        questRoute.points.clear();
        AwaitQuestRoute(QuestRoutePhase::Waiting);
        return true;
    }
    void StopQuestRoute(){
        const bool started=questRoute.token!=0;
        questRoute={};
        if(started)SendQuestRouteCommand("/ruta stop");
    }
    void FinishQuestRoute(){
        if(questRoute.phase!=QuestRoutePhase::Ready)return;
        const auto token=questRoute.token;
        if(questRoute.portal){
            questRoute.phase=QuestRoutePhase::AwaitingPortal;
            questRouteDeadline=Clock::now()+std::chrono::seconds(12);
        }else questRoute={};
        SendQuestRouteCommand("/ruta arrived "+std::to_string(token));
    }
    void RejectQuestRoute(std::string message,bool notify){
        const bool started=questRoute.token!=0;
        questRoute.token=0;
        questRoute.points.clear();
        questRoute.phase=QuestRoutePhase::Failed;
        questRoute.message=std::move(message);
        if(started && notify)SendQuestRouteCommand("/ruta stop");
    }
    GameQuestRoute TakeQuestPortalRoute(){
        if(!questRoute.portal||questRoute.points.empty()||
           (questRoute.phase!=QuestRoutePhase::Ready&&questRoute.phase!=QuestRoutePhase::AwaitingPortal))return {};
        const auto& end=questRoute.points.back();
        const auto x=movement.hasRequestedPosition?movement.lastRequestedX:world.x;
        const auto y=movement.hasRequestedPosition?movement.lastRequestedY:world.y;
        if(std::hypot(double(x)-end.x,double(y)-end.y)>900.)return {};
        questRoute.points.clear();
        questRoute.destinations.clear();
        questRoute.targetVid=0;
        questRoute.phase=QuestRoutePhase::Resuming;
        questResumeAttempts=questRouteRetries=0;
        questResumeAt={};
        return std::move(questRoute);
    }
    void ScheduleQuestResume(){
        questResumeAt=Clock::now()+std::chrono::seconds(1);
        questRoute.phase=QuestRoutePhase::Resuming;
    }
    void ResumeQuestRoute(){
        if(state!=GameState::World||transfer.pending||Clock::now()<questResumeAt)return;
        if(questResumeAttempts>=8){
            RejectQuestRoute("No se pudo retomar la misión después del portal.",true);
            return;
        }
        const auto token=NextQuestRouteToken();
        const std::string command="/ruta resume "+std::to_string(questRoute.quest)+" "+std::to_string(questRoute.goalVnum)+
            " "+std::to_string(questRoute.goalMap)+" "+std::to_string(questRoute.goalKind)+" "+std::to_string(token);
        if(!SendQuestRouteCommand(command)){
            RejectQuestRoute("No se pudo retomar la misión después del portal.",true);
            return;
        }
        questRoute.token=token;
        ++questResumeAttempts;
        AwaitQuestRoute(QuestRoutePhase::Waiting);
    }
    void CheckQuestRoute(){
        switch(questRoute.phase){
            case QuestRoutePhase::Fetching:case QuestRoutePhase::Waiting:case QuestRoutePhase::Receiving:
                if(Clock::now()>=questRouteDeadline)RejectQuestRoute("El servidor no completó la ruta. Vuelve a intentarlo.",true);
                break;
            case QuestRoutePhase::AwaitingPortal:
                if(Clock::now()>=questRouteDeadline)RejectQuestRoute("No se pudo cruzar el portal.",true);
                break;
            case QuestRoutePhase::Resuming:ResumeQuestRoute();break;
            default:break;
        }
    }
    static bool RouteText(const std::string& encoded,std::string& text){
        if(encoded.empty()||encoded.size()>768||encoded.size()%2)return false;
        const auto nibble=[](char c){
            if(c>='0'&&c<='9')return c-'0';
            if(c>='a'&&c<='f')return c-'a'+10;
            return -1;
        };
        text.clear();
        if(encoded=="00")return true;
        for(std::size_t i=0;i<encoded.size();i+=2){
            const int high=nibble(encoded[i]),low=nibble(encoded[i+1]);
            if(high<0 || low<0 || high*16+low<32 || high*16+low==127)return false;
            text.push_back(static_cast<char>(high*16+low));
        }
        return true;
    }
    void ReadQuestRouteCommand(const std::string& text){
        if(text.rfind("QuestNav",0)!=0 || questRoute.phase==QuestRoutePhase::Idle ||
           questRoute.phase==QuestRoutePhase::Failed || text.size()>1024)return;
        std::istringstream input(text);
        std::string command,encoded;
        input>>command;
        const auto end=[&]{return input.eof() || (input>>std::ws).eof();};
        const auto malformed=[&]{RejectQuestRoute("El servidor envió una ruta incompleta.",true);};
        unsigned id=0;
        if(command=="QuestNavRetry"){
            if(input>>id && end() && id==questRoute.token && questResumeAttempts && questRoute.phase==QuestRoutePhase::Waiting)
                ScheduleQuestResume();
        }else if(command=="QuestNavStatus"){
            std::string message;
            if(input>>encoded && end() && RouteText(encoded,message) && !message.empty())RejectQuestRoute(std::move(message),true);
        }else if(command=="QuestNavChoices"){
            if(!(input>>id) || id!=questRoute.quest || questRoute.token)return;
            if(!(input>>encoded) || !end() || !RouteText(encoded,questRoute.title)){malformed();return;}
            questRoute.destinations.clear();
            questRoute.phase=QuestRoutePhase::Choices;
        }else if(command=="QuestNavChoice"){
            if(!(input>>id) || id!=questRoute.quest || questRoute.phase!=QuestRoutePhase::Choices)return;
            QuestDestination choice;
            std::string map;
            if(!(input>>choice.index>>choice.kind>>choice.map>>encoded>>map) || !end() || choice.index!=questRoute.destinations.size() ||
               choice.index>=256 || choice.kind<0 || choice.kind>2 || choice.map<=0 ||
               !RouteText(encoded,choice.name) || !RouteText(map,choice.mapName)){malformed();return;}
            questRoute.destinations.push_back(std::move(choice));
        }else if(command=="QuestNavBegin"){
            if(!(input>>id) || id!=questRoute.token || questRoute.phase!=QuestRoutePhase::Waiting)return;
            unsigned quest=0,vid=0;
            int map=0,goalMap=0,mob=0,kind=0,x=0,y=0,portal=0;
            if(!(input>>quest>>map>>goalMap>>mob>>kind>>x>>y>>portal>>vid>>encoded) || !end() || quest!=questRoute.quest ||
               map<=0 || goalMap<=0 || mob<0 || kind<0 || kind>2 || x<0 || y<0 || (portal!=0&&portal!=1) || !RouteText(encoded,questRoute.goal)){
                malformed();return;
            }
            if(goalMap!=questRoute.goalMap || kind!=questRoute.goalKind || (questRoute.map && mob!=questRoute.goalVnum) ||
               (questRoute.map && kind==2 && (x!=questRoute.goalPosition.x||y!=questRoute.goalPosition.y)) ||
               (questRoute.map && !questResumeAttempts && map!=questRoute.map) ||
               (portal!=0)!=(map!=goalMap) || (portal && transferPorts.empty())){
                RejectQuestRoute("El servidor cambió el destino de la ruta. Elige el objetivo de nuevo.",true);
                return;
            }
            questResumeAttempts=0;
            questRoute.map=map;
            questRoute.goalVnum=mob;
            questRoute.goalPosition={x,y};
            questRoute.portal=portal!=0;
            questRoute.targetVid=!portal&&kind==0?vid:0;
            questRoute.points.clear();
            AwaitQuestRoute(QuestRoutePhase::Receiving);
        }else if(command=="QuestNavPoint" || command=="QuestNavReady"){
            if(!(input>>id) || id!=questRoute.token || questRoute.phase!=QuestRoutePhase::Receiving)return;
            if(command=="QuestNavPoint"){
                QuestWaypoint point;
                if(!(input>>point.x>>point.y) || !end() || point.x<0 || point.y<0 || questRoute.points.size()>=384){malformed();return;}
                questRoute.points.push_back(point);
            }else{
                unsigned count=0;
                if(!(input>>count) || !end() || count==0 || count!=questRoute.points.size()){malformed();return;}
                questRoute.phase=QuestRoutePhase::Ready;
            }
        }
    }
