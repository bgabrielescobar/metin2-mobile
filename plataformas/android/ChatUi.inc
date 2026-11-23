    bool chatOpen=false,chatShowTime=true,chatExpanded=false;
    int chatPressed=0;
    bool chatTrackingHistory=false,chatScrollingHistory=false;
    float chatScrollX=0,chatScrollY=0;
    std::uint64_t chatHistoryEnd=0,chatSeen=0,chatReported=0;
    std::string chatDraft,chatStatus;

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
        const float h=std::min(available,std::clamp(available-24.f,116.f,chatExpanded?500.f:248.f));
        return {((safe[0]+safe[2])/2-originX)/scale-w/2,top+(bottom-top-h)/2,w,h};
    }
    Rect ChatBox(int action)const{
        const auto r=ChatPanel();
        if(action==1)return {r.x+r.w-48,r.y+8,36,34};
        if(action==2)return {r.x+16,r.y+r.h-51,r.w-127,36};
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
        if(chatOpen&&!chatHistoryEnd)chatSeen=latest;
        if(latest==chatReported)return false;
        chatReported=latest;
        return true;
    }
    void ChatDiagnostics(std::ostringstream& json)const{
        json<<",\"chat_open\":"<<(chatOpen?"true":"false")
            <<",\"chat_show_time\":"<<(chatShowTime?"true":"false")
            <<",\"chat_expanded\":"<<(chatExpanded?"true":"false")
            <<",\"chat_unread\":"<<UnreadChat()<<",\"chat_history_end\":"<<chatHistoryEnd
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
        if(editing==m2::input::Field::Chat){m2::input::Hide(activity);editing=m2::input::Field::None;}
        chatOpen=false;CancelChatGesture();
    }
    void SendChat(){
        if(!chatOpen)return;
        if(!game.SendLocalChat(chatDraft)){
            const auto first=chatDraft.find_first_not_of(' ');
            chatStatus=first==std::string::npos?"Escribe un mensaje":chatDraft[first]=='/'?
                "Escribe un mensaje para el mapa":"Espera un momento para volver a enviar";
            return;
        }
        chatDraft.clear();chatStatus.clear();ReadLatestChat();
        m2::input::Hide(activity);
        editing=m2::input::Field::None;
    }
    int ChatControl(float x,float y)const{
        for(int action:{1,2,3,4,5,7,8,9})if((action!=7||chatHistoryEnd)&&Inside(ChatBox(action),x,y))return action;
        return 0;
    }
    void ChatInput(int action,float x,float y){
        if(action==AMOTION_EVENT_ACTION_CANCEL){CancelChatGesture();return;}
        const int control=chatOpen?ChatControl(x,y):Inside(ChatButton(),x,y)?6:0;
        if(action==AMOTION_EVENT_ACTION_DOWN){
            CancelChatGesture();
            if(chatOpen&&!control&&Inside(ChatHistoryRect(),x,y)){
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
        switch(chosen){
        case 1:CloseChat();break;
        case 2:EditChat();break;
        case 3:if(editing==m2::input::Field::Chat)m2::input::Commit(activity);else SendChat();break;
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
        if(!chatOpen){
            if(WorldToolbarAvailable()){
                const auto unread=UnreadChat();
                const auto label=unread?"Chat ("+std::to_string(unread)+")":"Chat";
                NpcButton(dev,ChatButton(),label,chatPressed==6);
            }
            return;
        }
        const auto panel=ChatPanel(),input=ChatBox(2),resize=ChatBox(9);
        ThinBoard(dev,panel);
        const float titleLeft=resize.x+resize.w+9;
        const float titleRight=ChatBox(7).x-9;
        if(titleRight>titleLeft){
            constexpr auto title="Chat del mapa";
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
        NpcButton(dev,ChatBox(3),"Enviar",chatPressed==3);
        ThinBoard(dev,input);
        ChatText(dev,chatDraft.empty()?"Escribe un mensaje":chatDraft,input.x+9,input.y+25,input.w-18,0xffffffff);
        const auto& lines=game.ChatLines();
        const auto end=ChatHistoryEnd();
        const float timeWidth=chatShowTime?58.f:0.f;
        const float messageWidth=panel.w-36-timeWidth;
        float y=input.y-(chatStatus.empty()?9.f:28.f);
        for(auto index=end;index>0&&y>=panel.y+61;--index){
            const auto& row=lines[index-1];
            const auto wrapped=WrapChat(row.text,messageWidth);
            for(auto line=wrapped.rbegin();line!=wrapped.rend()&&y>=panel.y+61;++line,y-=20.f){
                if(chatShowTime&&line+1==wrapped.rend())
                    ChatText(dev,ChatTimestamp(row.receivedAt),panel.x+18,y,timeWidth-8,0xffc9bda9);
                ChatText(dev,*line,panel.x+18+timeWidth,y,messageWidth,row.channel==0?0xfff1eadc:0xffffcd7c);
            }
        }
        if(!chatStatus.empty())ChatText(dev,chatStatus,panel.x+18,input.y-8,panel.w-36,0xffffcd7c);
    }
