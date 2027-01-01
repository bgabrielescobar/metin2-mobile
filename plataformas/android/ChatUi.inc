    bool chatOpen=false,chatShowTime=true,chatExpanded=false;
    bool shoutChannel=false;
    std::string shoutDraft;
    int chatPressed=0;
    void ToggleShout(){
        if(partyChannel||editing==m2::input::Field::Chat)return;
        warConfirm.clear();chatStatus.clear();
        shoutChannel=!shoutChannel;chatDraft.swap(shoutDraft);
    }
    bool chatTrackingHistory=false,chatScrollingHistory=false;
    float chatScrollX=0,chatScrollY=0;
    std::uint64_t chatHistoryEnd=0,chatSeen=0,chatReported=0;
    std::string chatDraft,chatStatus,warConfirm;
    std::chrono::steady_clock::time_point warDeadline{};
    std::uint64_t warVersion=0;
    std::string warIntent;
    std::uint32_t warGuild=0;
    bool WarConfirmReady()const{
        const auto& s=game.Social();
        return !partyChannel&&!warConfirm.empty()&&warConfirm==chatDraft&&warGuild==s.guildId&&
            warVersion==s.warRevision&&std::chrono::steady_clock::now()<warDeadline&&warIntent==s.WarAction(chatDraft);
    }

    bool WorldToolbarAvailable()const{
        return page==4&&game.GetState()==m2::net::GameState::World&&!WorldMenuOpen()&&!settingsOpen&&
               !WorldActionModal()&&!NpcModal()&&!ItemOverlay()&&!journalOpen&&!characterOpen&&!skillsOpen;
    }
    Rect ChatButton()const{
        const auto safe=HudSafeArea();
        return {(safe[2]-originX)/scale-122,(safe[1]-originY)/scale+18,104,42};
    }
    Rect ChatPanel()const{
        const auto safe=HudSafeArea();
        const float top=(safe[1]-originY)/scale;
        const float bottom=(std::min(safe[3],float(height-imeBottom))-originY)/scale;
        const float w=std::min(chatExpanded?820.f:640.f,(safe[2]-safe[0])/scale-24.f);
        const float available=std::max(0.f,bottom-top);
        const float h=std::min(available,std::clamp(available-24.f,116.f,(fieldOpen||privateOpen||chatExpanded)?500.f:248.f));
        return {((safe[0]+safe[2])/2-originX)/scale-w/2,top+(bottom-top-h)/2,w,h};
    }
    Rect ChatBox(int action)const{
        const auto r=ChatPanel();
        if(action==1)return {r.x+r.w-48,r.y+8,36,34};
        if(action==-1)return {r.x+16,r.y+r.h-51,94,36};
        if(action==2){
            const float shift=partyChannel?0.f:101.f;
            return {r.x+16+shift,r.y+r.h-51,r.w-127-shift,36};
        }
        if(action==3)return {r.x+r.w-103,r.y+r.h-51,87,36};
        if(action==7)return {r.x+r.w-154,r.y+8,100,34};
        if(action==8)return {r.x+102,r.y+8,72,34};
        if(action==9)return {r.x+180,r.y+8,88,34};
        return {r.x+12+44.f*(action-4),r.y+8,40,34};
    }
    Rect ChatHistoryRect()const{
        const auto panel=ChatPanel();
        return {panel.x+12,panel.y+46,panel.w-24,panel.h-101};
    }
    void CancelChatGesture(){
        chatPressed=0;
        chatTrackingHistory=chatScrollingHistory=false;
    }
    void ToggleChatSize(){
        CancelChatGesture();
        chatExpanded=!chatExpanded;
    }
    std::uint64_t LatestChat()const{
        const auto& lines=game.ChatLines();
        return lines.empty()?0:lines.back().sequence;
    }
    std::size_t UnreadChat()const{
        const auto& lines=game.ChatLines();
        const auto first=std::upper_bound(lines.begin(),lines.end(),chatSeen,
            [](std::uint64_t seen,const auto& line){return seen<line.sequence;});
        return std::size_t(lines.end()-first);
    }
    void ReadLatestChat(){
        chatHistoryEnd=0;
        chatSeen=LatestChat();
    }
    bool SyncChat(){
        const auto latest=LatestChat();
        if(chatOpen&&!fieldOpen&&!partyOpen&&!privateOpen&&!chatHistoryEnd)chatSeen=latest;
        if(latest==chatReported)return false;
        chatReported=latest;
        return true;
    }
    void ChatDiagnostics(std::ostringstream& json)const{
        PartyDiagnostics(json);PrivateDiagnostics(json);
        const auto& bench=game.Workshop();
        const auto towerDrop=fieldOpen&&fieldTab==4?TowerDrop(TowerFloor()):0u;
        json<<",\"tower_drop\":"<<(towerDrop?game.GroundItems().items.at(towerDrop).vnum:0)
            <<",\"tower_boxes\":"<<(fieldOpen&&fieldTab==4?m2::net::WorkshopCount(game.Inventory(),30300):0)
            <<",\"tower_maps\":"<<(fieldOpen&&fieldTab==4?m2::net::WorkshopCount(game.Inventory(),30302):0);
        const auto towerVid=fieldOpen&&fieldTab==4?TowerFocus(TowerFloor()):0u;
        json<<",\"tower_room\":"<<TowerFloor()<<",\"tower_focus\":"<<towerVid
            <<",\"tower_race\":"<<(towerVid?game.Actors().at(towerVid).race:0)
            <<",\"tower_distance\":"<<(towerVid?OreDistance(towerVid):0)
            <<",\"tower_visible\":"<<(fieldOpen&&fieldTab==4?TowerVisible(TowerFloor()):0);
        if(fieldOpen&&fieldTab==3&&bench.phase==Bench::Open){
            if(const auto* recipe=BenchRecipe()){
                const auto budget=m2::net::WorkshopBudget(game.Inventory(),*recipe,game.World().points[11]);
                json<<",\"workshop_selected\":"<<recipe->reward<<",\"workshop_attempts\":"<<budget.attempts
                    <<",\"workshop_missing\":"<<budget.missingUnits<<",\"workshop_missing_yang\":"<<budget.missingGold;
            }
        }
        json<<",\"workshop_phase\":"<<int(bench.phase)<<",\"workshop_result\":"<<bench.offer.reward
            <<",\"workshop_fee\":"<<bench.offer.fee<<",\"workshop_chance\":"<<bench.offer.chance
            <<",\"workshop_type\":"<<bench.refineType<<",\"workshop_race\":"<<bench.smithRace
            <<",\"workshop_materials\":"<<bench.offer.size<<",\"workshop_free\":"<<(bench.FreeQuest()?"true":"false")
            <<",\"workshop_npc\":"<<bench.artisan<<",\"workshop_smith\":"<<WorkshopNpc(true)
            <<",\"workshop_artisan\":"<<WorkshopNpc(false);
        if(fieldOpen){
            const auto& pet=game.Field().pets[petChoice];
            json<<",\"field_training\":"<<int(trainingOpen)<<",\"field_slot\":"<<trainingSlot
                <<",\"field_rank\":"<<pet.ranks[trainingSlot]<<",\"field_points\":"<<pet.points
                <<",\"field_essence\":"<<game.Field().essence<<",\"field_gold\":"<<game.World().points[11]
                <<",\"field_auto\":"<<pet.automatic
                <<",\"field_ore_product\":"<<VeinProduct(NearbyOre())
                <<",\"field_quote\":"<<int(!trainingQuote.empty());
            const m2::net::ProfessionKit kit(game.Inventory());
            unsigned caught=0;
            for(const auto& entry:game.Inventory().items)
                if(entry.first.window==1&&entry.first.cell<270&&entry.second.vnum==game.Field().fish) caught+=entry.second.count;
            json<<",\"field_held\":"<<kit.held<<",\"field_baited\":"<<int(kit.baited)
                <<",\"field_bait_total\":"<<kit.baitTotal<<",\"field_bait_count\":"<<kit.baitCount<<",\"field_caught\":"<<caught
                <<",\"field_fish\":"<<game.Field().fish<<",\"field_ore_distance\":"<<OreDistance(NearbyOre())
                <<",\"field_digs\":"<<game.Field().digSequence;
        }
        json<<",\"ladder_rows\":"<<game.Ladder().rows.size()<<",\"ladder_pick\":"<<warPick<<",\"ladder_match\":"<<(WarMatch()?WarMatch()->id:0)
            <<",\"war_kind\":"<<game.Ladder().hud.kind<<",\"war_warmup\":"<<game.Ladder().hud.warmup;
        json<<",\"field_open\":"<<(fieldOpen?"true":"false")<<",\"field_tab\":"<<fieldTab
            <<",\"field_synced\":"<<(game.Field().synced?"true":"false")<<",\"field_pet\":"<<game.Field().active
            <<",\"field_accepted\":"<<(game.Field().accepted?"true":"false")<<",\"field_mount\":"<<game.World().mountVnum
            <<",\"field_fishing\":"<<int(game.Field().fishing)<<",\"field_swings\":"<<game.Field().swings;
        auto rect=[&](int id,Rect b){json<<",\"field_"<<id<<"\":["<<originX+b.x*scale<<','<<originY+b.y*scale<<','<<b.w*scale<<','<<b.h*scale<<']';};
        if(scale>0&&page==4&&game.NpcInteraction().dialogue.visible){
            const auto& d=game.NpcInteraction().dialogue;
            json<<",\"quest_prompt\":"<<int(d.prompt)<<",\"quest_answer_bytes\":"<<questDraft.size()
                <<",\"quest_editing\":"<<int(EditingQuest())<<",\"quest_chosen_cell\":"<<questCell;
            auto promptRect=[&](const std::string& name,Rect box){
                json<<",\"quest_"<<name<<"\":["<<originX+box.x*scale<<','<<originY+box.y*scale<<','<<box.w*scale<<','<<box.h*scale<<']';
            };
            promptRect("dismiss",NpcCloseRect());promptRect("continue",NpcNextRect());
            for(unsigned i=0;i<6&&npcPage*6+i<d.choices.size();++i)
                promptRect("choice_"+std::to_string(i),DialogueChoiceRect(i));
            if(d.prompt==Prompt::Text)promptRect("write",QuestEntryRect());
            if(d.prompt!=Prompt::None)promptRect("submit",QuestSendRect());
        }
        if(scale>0&&page==4){rect(80,FieldButton());if(fieldOpen)for(const auto& c:FieldControls())rect(c.id,c.box);}
        json<<",\"chat_open\":"<<(chatOpen?"true":"false")
            <<",\"chat_show_time\":"<<(chatShowTime?"true":"false")
            <<",\"chat_expanded\":"<<(chatExpanded?"true":"false")
            <<",\"chat_unread\":"<<UnreadChat()<<",\"chat_history_end\":"<<chatHistoryEnd
            <<",\"chat_draft_bytes\":"<<chatDraft.size()
            <<",\"chat_shout_mode\":"<<(shoutChannel&&!partyChannel?"true":"false")
            <<",\"chat_shout_wait\":"<<game.ShoutCooldownSeconds()
            <<",\"chat_shout_lines\":"<<std::count_if(game.ChatLines().begin(),game.ChatLines().end(),[](const auto& line){return line.channel==6;})
            <<",\"chat_guild_lines\":"<<std::count_if(game.ChatLines().begin(),game.ChatLines().end(),[](const auto& line){return line.channel==4;})
            <<",\"chat_map_lines\":"<<std::count_if(game.ChatLines().begin(),game.ChatLines().end(),[](const auto& line){return line.channel==0;})
            <<",\"chat_message_count\":"<<game.ChatLines().size();
    }
    std::size_t ChatHistoryEnd()const{
        const auto& lines=game.ChatLines();
        if(lines.empty()||!chatHistoryEnd)return lines.size();
        const auto after=std::upper_bound(lines.begin(),lines.end(),chatHistoryEnd,
            [](std::uint64_t end,const auto& line){return end<line.sequence;});
        return std::max<std::size_t>(1,after-lines.begin());
    }
    bool ScrollChatHistory(int messages){
        const auto& lines=game.ChatLines();
        if(lines.empty()||!messages)return false;
        const auto previous=chatHistoryEnd;
        const int count=int(lines.size());
        const int next=std::clamp(int(ChatHistoryEnd())+messages,1,count);
        if(next==count)ReadLatestChat();
        else chatHistoryEnd=lines[next-1].sequence;
        return previous!=chatHistoryEnd;
    }
    void PageChat(bool older){ScrollChatHistory(older?-3:3);}
    void DragChatHistory(float x,float y){
        if(!std::isfinite(x)||!std::isfinite(y)){CancelChatGesture();return;}
        constexpr float step=28.f;
        const float dy=y-chatScrollY;
        if(!chatScrollingHistory){
            const float dx=std::abs(x-chatScrollX);
            if(dx>=step&&dx>std::abs(dy)){CancelChatGesture();return;}
            if(std::abs(dy)<step)return;
            chatScrollingHistory=true;
        }
        const int steps=int(std::clamp(dy/step,-60.f,60.f));
        if(!steps)return;
        chatScrollY+=steps*step;
        if(ScrollChatHistory(-steps))Report();
    }
    void EditChat(){
        warConfirm.clear();chatStatus.clear();
        if(m2::input::Show(activity,m2::input::Field::Chat,chatDraft,false,128))editing=m2::input::Field::Chat;
    }
    void OpenChat(){
        if(!WorldToolbarAvailable())return;
        CancelMobileControls();
        CancelCombat();
        CancelQuestTravel();
        CancelNpcApproach();
        CancelLootApproach();
        StopMovement();
        chatOpen=true;CancelChatGesture();chatStatus.clear();
        if(!chatHistoryEnd)ReadLatestChat();
    }
    void CloseChat(){
        warConfirm.clear();
        if(fieldOpen&&fieldTab==3)game.CancelWorkshop();
        if(fieldOpen&&fieldTab==1)game.FieldRequest(m2::net::FieldAction::Close);
        if(fieldOpen)LeaveWarTab();
        trainingOpen=false;trainingSlot=petChoice=0;trainingQuote.clear();
        fieldOpen=false;fieldConfirm.clear();fieldTouch.clear();
        if(EditingPrivate()){m2::input::Hide(activity);editing=m2::input::Field::None;}
        Erase(storageKey);marketConfirm.clear();yangDraft.clear();
        if(game.Market().capacity||game.Market().password)game.CloseStorage();
        tradeTab=false;tradeConfirm=0;gradePid=0;foundConfirm.clear();socialOpen=false;removeConfirm.clear();socialTouch.clear();privateOpen=false;
        if(partyChannel){chatDraft.swap(partyDraft);partyChannel=false;}
        partyOpen=partyConfirm=false;partyChoice=0;
        if(editing==m2::input::Field::Chat){m2::input::Hide(activity);editing=m2::input::Field::None;}
        if(shoutChannel){chatDraft.swap(shoutDraft);shoutChannel=false;}
        chatOpen=false;CancelChatGesture();
    }
    std::size_t GuildMessageStart()const{
        const auto first=chatDraft.find_first_not_of(' ');
        if(first==std::string::npos)return first;
        if(chatDraft[first]=='%')return first+1;
        if(chatDraft.compare(first,3,"/g ")==0||chatDraft.compare(first,3,"/G ")==0)return first+3;
        return std::string::npos;
    }
    std::size_t ShoutStart()const{
        const auto i=chatDraft.find_first_not_of(' ');
        return i!=std::string::npos&&chatDraft[i]=='!'?i+1:std::string::npos;
    }
    void SendChat(bool tapped=false){
        if(!chatOpen||partyOpen||privateOpen)return;
        const auto& s=game.Social();
        const auto shout=ShoutStart();
        if(shout!=std::string::npos||(shoutChannel&&!partyChannel)){
            warConfirm.clear();
            if(partyChannel){chatStatus="Abre el chat del mapa para gritar";return;}
            const auto start=chatDraft.find_first_not_of(' ',shout==std::string::npos?0:shout);
            if(start==std::string::npos||chatDraft[start]=='/'){chatStatus="Escribe un mensaje para gritar";return;}
            if(game.World().points[1]<3){chatStatus="Necesitas nivel 3 para gritar";return;}
            if(game.ShoutCooldownSeconds()){chatStatus.clear();return;}
            if(!game.SendShoutChat(chatDraft.substr(start))){chatStatus="No enviado. Revisa el texto o espera un momento";return;}
            chatDraft.clear();chatStatus.clear();ReadLatestChat();
            m2::input::Hide(activity);editing=m2::input::Field::None;
            return;
        }
        const auto guild=GuildMessageStart();
        if(guild!=std::string::npos){
            warConfirm.clear();
            if(partyChannel){chatStatus="Abre el chat del mapa para escribir al gremio";return;}
            if(!s.guildId){chatStatus="No perteneces a un gremio";return;}
            const auto start=chatDraft.find_first_not_of(' ',guild);
            if(start==std::string::npos||chatDraft[start]=='/'){chatStatus="Escribe un mensaje para el gremio";return;}
            if(!game.SendGuildChat(chatDraft.substr(start))){chatStatus="No enviado. Inténtalo de nuevo";return;}
            chatDraft.clear();chatStatus.clear();ReadLatestChat();
            m2::input::Hide(activity);editing=m2::input::Field::None;
            return;
        }
        const auto action=partyChannel?std::string{}:s.WarAction(chatDraft);
        if(!action.empty()&&(!tapped||!WarConfirmReady())){
            warConfirm=chatDraft;warGuild=s.guildId;warVersion=s.warRevision;
            warIntent=action;warDeadline=std::chrono::steady_clock::now()+std::chrono::seconds(12);
            chatStatus=action+" · Pulsa Confirmar";
            m2::input::Hide(activity);editing=m2::input::Field::None;
            return;
        }
        warConfirm.clear();
        if(!action.empty()?!game.SendGuildWarCommand(chatDraft):
            !(partyChannel?game.SendPartyChat(chatDraft):game.SendLocalChat(chatDraft))){
            const auto first=chatDraft.find_first_not_of(' ');
            chatStatus=!action.empty()?"Espera un momento para volver a enviar":
                !partyChannel&&s.leader&&(chatDraft.find("/war ")==0||chatDraft.find("/nowar ")==0)?
                "Revisa el rival, el modo y el estado de guerra":first==std::string::npos?"Escribe un mensaje":chatDraft[first]=='/'?
                "Escribe un mensaje para el mapa":"Espera un momento para volver a enviar";
            return;
        }
        chatDraft.clear();chatStatus.clear();ReadLatestChat();
        m2::input::Hide(activity);
        editing=m2::input::Field::None;
    }
    int ChatControl(float x,float y)const{
        if(fieldOpen)return FieldControl(x,y);
        if(privateOpen)return PrivateControl(x,y);
        if(!partyChannel&&Inside(PrivateBox(20),x,y))return 20;
        if(!partyChannel&&Inside(ChatBox(-1),x,y))return -1;
        for(int action:{1,2,3,4,5,7,8,9})if((action!=7||chatHistoryEnd)&&Inside(ChatBox(action),x,y))return action;
        return 0;
    }
    void ChatInput(int action,float x,float y){
        if(action==AMOTION_EVENT_ACTION_CANCEL){CancelChatGesture();return;}
        const int control=partyOpen?PartyControl(x,y):chatOpen?ChatControl(x,y):Inside(FieldButton(),x,y)?80:Inside(PartyButton(),x,y)?10:Inside(ChatButton(),x,y)?6:0;
        if(action==AMOTION_EVENT_ACTION_DOWN){
            CancelChatGesture();
            if(fieldOpen){fieldTouch=FieldIdentity(control);chatPressed=control;return;}
            partyTouchId=PartyTouchIdentity(control);
            socialTouch=SocialIdentity(control);
            if(chatOpen&&!partyOpen&&!privateOpen&&!control&&Inside(ChatHistoryRect(),x,y)){
                chatTrackingHistory=true;
                chatScrollX=x;chatScrollY=y;
            }else chatPressed=control;
            return;
        }
        if(chatTrackingHistory){
            if(action==AMOTION_EVENT_ACTION_MOVE||action==AMOTION_EVENT_ACTION_UP)DragChatHistory(x,y);
            if(action!=AMOTION_EVENT_ACTION_MOVE)CancelChatGesture();
            return;
        }
        if(action==AMOTION_EVENT_ACTION_MOVE){if(chatPressed!=control)chatPressed=0;return;}
        const auto chosen=chatPressed;
        chatPressed=0;
        if(action!=AMOTION_EVENT_ACTION_UP||!chosen||control!=chosen)return;
        if(chosen==80||(fieldOpen&&chosen>=81)){FieldPress(chosen);Report();return;}
        if(chosen>=30){SocialAction(chosen);Report();return;}
        if(chosen>=20){PrivateAction(chosen);Report();return;}
        if(chosen>=10){
            if(partyTouchId==PartyTouchIdentity(chosen))PartyAction(chosen);
            Report();return;
        }
        switch(chosen){
        case -1:ToggleShout();break;
        case -2:privateChime=!privateChime;SaveSetting("private-chime",privateChime?1:0);break;
        case 1:CloseChat();break;
        case 2:EditChat();break;
        case 3:if(editing==m2::input::Field::Chat)m2::input::Commit(activity);else SendChat(true);break;
        case 4:PageChat(true);break;
        case 5:PageChat(false);break;
        case 6:OpenChat();break;
        case 7:ReadLatestChat();break;
        case 8:chatShowTime=!chatShowTime;break;
        case 9:ToggleChatSize();break;
        }
        Report();
    }
    static constexpr float ChatFontSize=.66f;
    std::size_t ChatFit(const std::string& text,float limit)const{
        float used=0;
        std::size_t end=0;
        while(end<text.size()){
            auto next=end+1;
            while(next<text.size()&&(static_cast<unsigned char>(text[next])&0xc0)==0x80)++next;
            const auto width=TextWidth(text.substr(end,next-end),ChatFontSize);
            if(used+width>limit)break;
            used+=width;end=next;
        }
        return end;
    }
    void ChatText(d3dlite::Device& dev,std::string text,float x,float y,float maxWidth,std::uint32_t color)const{
        if(TextWidth(text,ChatFontSize)>maxWidth){
            text.resize(ChatFit(text,maxWidth-TextWidth("...",ChatFontSize)));text+="...";
        }
        Text(dev,text,x+TextWidth(text,ChatFontSize)/2,y,ChatFontSize,color);
    }
    std::vector<std::string> WrapChat(std::string text,float width)const{
        std::vector<std::string> rows;
        while(!text.empty()){
            auto count=ChatFit(text,width);
            if(!count)break;
            if(count<text.size()){
                const auto space=text.rfind(' ',count);
                if(space!=std::string::npos&&space>0)count=space;
            }
            rows.push_back(text.substr(0,count));
            text.erase(0,count);
            text.erase(0,text.find_first_not_of(' '));
        }
        return rows;
    }
    static std::string ChatTimestamp(std::time_t receivedAt){
        std::tm local{};
        if(receivedAt<=0||!localtime_r(&receivedAt,&local))return {};
        char text[6]{};
        return std::strftime(text,sizeof(text),"%H:%M",&local)?text:"";
    }
    void DrawChat(d3dlite::Device& dev){
        if(fieldOpen){DrawField(dev);return;}
        if(partyOpen){DrawParty(dev);return;}
        if(privateOpen){DrawPrivate(dev);return;}
        if(!chatOpen){
            if(WorldToolbarAvailable()){
                const auto& p=game.Party();
                const std::string group=p.inviter?"¡Invitación!":p.members.empty()?"Grupo":"Grupo ("+std::to_string(p.members.size())+")";
                NpcButton(dev,FieldButton(),"Aventura",chatPressed==80);
                NpcButton(dev,PartyButton(),group,chatPressed==10||p.inviter!=0);
                const auto unread=UnreadChat();
                const auto label=SocialAlert()?"Social (!)":PrivateUnread()?"Privado ("+std::to_string(PrivateUnread())+")":unread?"Chat ("+std::to_string(unread)+")":"Chat";
                NpcButton(dev,ChatButton(),label,chatPressed==6);
            }
            return;
        }
        const auto panel=ChatPanel(),input=ChatBox(2),resize=ChatBox(9);
        ThinBoard(dev,panel);
        const float titleLeft=resize.x+resize.w+9;
        const float titleRight=ChatBox(7).x-9;
        if(!partyChannel){
            const auto n=PrivateUnread();
            NpcButton(dev,PrivateBox(20),SocialAlert()?"Privados (!)":n?"Privados ("+std::to_string(n)+")":"Privados",chatPressed==20);
        }else if(titleRight>titleLeft){
            const auto title=partyChannel?"Chat de grupo":"Chat del mapa";
            const float titleSize=std::min(.78f,(titleRight-titleLeft)/std::max(1.f,TextWidth(title)));
            Text(dev,title,(titleLeft+titleRight)/2,panel.y+31,titleSize);
        }
        NpcButton(dev,ChatBox(1),"X",chatPressed==1);
        NpcButton(dev,ChatBox(4),"<",chatPressed==4);
        NpcButton(dev,ChatBox(5),">",chatPressed==5);
        NpcButton(dev,ChatBox(8),"Hora",chatShowTime||chatPressed==8);
        NpcButton(dev,resize,chatExpanded?"Reducir":"Ampliar",chatPressed==9);
        if(chatHistoryEnd){
            const auto unread=UnreadChat();
            const auto label=unread?"Nuevos ("+std::to_string(unread)+")":"Últimos";
            NpcButton(dev,ChatBox(7),label,chatPressed==7);
        }
        const bool shouting=!partyChannel&&(shoutChannel||ShoutStart()!=std::string::npos);
        const auto wait=shouting?game.ShoutCooldownSeconds():0u;
        if(!partyChannel)NpcButton(dev,ChatBox(-1),shoutChannel?"Grito":"Mapa",shoutChannel||chatPressed==-1);
        const std::string send=wait?std::to_string(wait)+" s":shouting?"Gritar":WarConfirmReady()?"Confirmar":
            GuildMessageStart()!=std::string::npos?"Gremio":"Enviar";
        NpcButton(dev,ChatBox(3),send,chatPressed==3);
        ThinBoard(dev,input);
        ChatText(dev,chatDraft.empty()?(partyChannel?"Escribe un mensaje":shoutChannel?"Grito entre mapas":game.Social().guildId?"Mensaje local · /g gremio":"Mensaje local · ! grito"):chatDraft,input.x+9,input.y+25,input.w-18,0xffffffff);
        const auto& lines=game.ChatLines();
        const auto end=ChatHistoryEnd();
        const float timeWidth=chatShowTime?58.f:0.f;
        const float messageWidth=panel.w-36-timeWidth;
        float y=input.y-(chatStatus.empty()?9.f:28.f);
        for(auto index=end;index>0&&y>=panel.y+61;--index){
            const auto& row=lines[index-1];
            if(partyChannel&&row.channel!=3)continue;
            const auto wrapped=WrapChat(row.channel==3?"[Grupo] "+row.text:row.channel==4?"[Gremio] "+row.text:row.channel==6?"[Grito] "+row.text:row.text,messageWidth);
            for(auto line=wrapped.rbegin();line!=wrapped.rend()&&y>=panel.y+61;++line,y-=20.f){
                if(chatShowTime&&line+1==wrapped.rend())
                    ChatText(dev,ChatTimestamp(row.receivedAt),panel.x+18,y,timeWidth-8,0xffc9bda9);
                ChatText(dev,*line,panel.x+18+timeWidth,y,messageWidth,row.channel==0?0xfff1eadc:row.channel==4?0xffa6eac3:row.channel==6?0xff96d7ff:0xffffcd7c);
            }
        }
        if(!chatStatus.empty())ChatText(dev,!warConfirm.empty()&&!WarConfirmReady()?"Vuelve a enviar para revisar":chatStatus,panel.x+18,input.y-8,panel.w-36,0xffffcd7c);
    }
