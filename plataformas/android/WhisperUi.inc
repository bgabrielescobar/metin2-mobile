bool privateOpen=false,privateChime=true;
    unsigned privateChimes=0;
    Rect ChimeBox()const{
        const auto b=ChatPanel();
        return {b.x+242,b.y+9,b.w-415,36};
    }
    std::string privatePeer,privateBody,privateNotice;
    std::uint64_t privateLatest=0;
    std::map<std::string,std::uint64_t> privateRead;
    unsigned privateScroll=0;
    bool EditingPrivate()const{
        return editing>=m2::input::Field::GuildName||editing==m2::input::Field::WhisperPeer||editing==m2::input::Field::WhisperBody;
    }
    static bool SameContact(const std::string& a,const std::string& b){
        const auto lower=[](unsigned char c){return c>='A'&&c<='Z'?c+32:int(c);};
        return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin(),
            [&](unsigned char x,unsigned char y){return lower(x)==lower(y);});
    }
    std::vector<std::string> PrivateContacts()const{
        std::vector<std::string> result;
        const auto& lines=game.Whispers();
        for(auto it=lines.rbegin();it!=lines.rend();++it){
            if(std::none_of(result.begin(),result.end(),[&](const auto& name){return SameContact(name,it->peer);}))result.push_back(it->peer);
        }
        return result;
    }
    unsigned PrivateUnread()const{
        unsigned n=0;
        for(const auto& line:game.Whispers()){
            const auto i=privateRead.find(line.peer);
            if(!line.outgoing&&(i==privateRead.end()||i->second<line.sequence))++n;
        }
        return n;
    }
    void ReadPrivate(){
        if(privateOpen&&!socialOpen&&!privateScroll&&!privatePeer.empty()&&!EditingPrivate()){
            for(const auto& line:game.Whispers())if(SameContact(line.peer,privatePeer))privateRead[line.peer]=line.sequence;
        }
    }
    bool SyncPrivate(){
        const auto& messages=game.Whispers();
        const auto seq=messages.empty()?0:messages.back().sequence;
        if(seq==privateLatest)return false;
        // Only incoming player messages. A network batch plays one chime.
        if(privateChime&&seq>privateLatest&&std::any_of(messages.rbegin(),messages.rend(),[&](const auto& line){
            return line.sequence>privateLatest&&!line.outgoing&&line.type==0;
        })){++privateChimes;PlayGameSound(999);}
        privateLatest=seq;
        for(auto i=privateRead.begin();i!=privateRead.end();){
            if(std::none_of(messages.begin(),messages.end(),[&](const auto& line){return line.peer==i->first;}))
                i=privateRead.erase(i);
            else ++i;
        }
        ReadPrivate();
        return true;
    }
    void ResetPrivate(){
        ResetMarket();guildDraft.clear();guildPromptSeen=false;tradeSeen=0;privateOpen=false;privatePeer.clear();privateBody.clear();privateNotice.clear();
        privateLatest=privateScroll=0;privateRead.clear();
    }
    Rect PrivateBox(int id)const{
        const auto b=ChatPanel();
        const float bottom=b.y+b.h;
        switch(id){
        case 20:return {b.x+279,b.y+8,std::min(154.f,b.w-445.f),34};
        case 21:return {b.x+72,b.y+58,b.w-246,40};
        case 22:return {b.x+16,bottom-55,b.w-143,40};
        case 23:return {b.x+b.w-117,bottom-55,101,40};
        case 24:return {b.x+16,b.y+58,48,40};
        case 25:return {b.x+b.w-166,b.y+58,48,40};
        case 26:return {b.x+b.w-110,b.y+58,94,40};
        case 27:return {b.x+16,b.y+9,108,36};
        case 28:return {b.x+b.w-165,b.y+9,48,34};
        default:return {b.x+b.w-111,b.y+9,48,34};
        }
    }
    void PrivateDiagnostics(std::ostringstream& json)const{
        json<<",\"private_chime\":"<<(privateChime?"true":"false")<<",\"private_chimes\":"<<privateChimes;
        json<<",\"private_open\":"<<(privateOpen?"true":"false")<<",\"private_unread\":"<<PrivateUnread()
            <<",\"private_messages\":"<<game.Whispers().size()<<",\"private_peer_bytes\":"<<privatePeer.size()
            <<",\"private_body_bytes\":"<<privateBody.size();
        json<<",\"private_friends\":"<<game.Social().friends.size()<<",\"private_requests\":"<<game.Social().requests.size()
            <<",\"private_social_open\":"<<(socialOpen?"true":"false");
        json<<",\"private_guild_id\":"<<game.Social().guildId<<",\"private_invite\":"<<game.Social().invitation
            <<",\"private_members\":"<<game.Social().members.size()<<",\"private_trade_open\":"<<(game.Trade().peer?"true":"false")
            <<",\"private_trade_gold\":"<<game.Trade().gold[1]<<",\"private_trade_items\":"<<game.Trade().items[1].size();
        json<<",\"private_stack_count\":"<<TradeSelectionCount();
        json<<",\"private_trade_units\":"<<tradeUnits<<",\"private_split_pending\":"<<(splitCell>=0?"true":"false")
            <<",\"private_offered_count\":"<<(game.Trade().items[0].empty()?0:unsigned(game.Trade().items[0].begin()->second.count));
        json<<",\"private_review_pages\":"<<ReviewPages()<<",\"private_review_page\":"<<reviewPage<<",\"private_review_confirm\":"<<(tradeConfirm?"true":"false");
        json<<",\"private_trade_yang\":"<<game.Trade().gold[0]<<",\"private_yang_digits\":"<<yangDraft.size()
            <<",\"private_storage_size\":"<<game.Market().capacity<<",\"private_stored\":"<<game.Market().stored.size()
            <<",\"private_key_prompt\":"<<(game.Market().password?"true":"false")
            <<",\"private_selling\":"<<(game.Market().signs.count(game.World().vid)?"true":"false");
        if(scale<=0||page!=4)return;
        const auto rect=[&](const char* key,Rect b){
            json<<",\"private_"<<key<<"\":["<<originX+b.x*scale<<','<<originY+b.y*scale<<','<<b.w*scale<<','<<b.h*scale<<']';
        };
        rect("chat",ChatButton());
        if(WarEntryLetter())rect("war_entry",WarEntryRect());
        const auto& dialogue=game.NpcInteraction().dialogue;
        if(dialogue.visible&&!dialogue.unsupported&&dialogue.choices.size()==2&&npcPage==0)
            rect("war_option",DialogueChoiceRect(0));
        if(!chatOpen||partyChannel||partyOpen)return;
        if(!privateOpen&&!fieldOpen){
            rect("channel",ChatBox(-1));rect("map_input",ChatBox(2));rect("map_send",ChatBox(3));
            rect("time",ChatBox(8));rect("size",ChatBox(9));
        }
        rect("tab",PrivateBox(20));rect("close",ChatBox(1));
        if(privateOpen){
            rect("chime_button",ChimeBox());rect("grade_down",CommerceBox(43));rect("grade_up",CommerceBox(44));rect("grade_apply",CommerceBox(45));
            for(int id=46;id<=76;++id){auto key="market"+std::to_string(id);rect(key.c_str(),CommerceBox(id));}
            rect("trade_ok",CommerceBox(49));rect("trade_cancel",CommerceBox(50));rect("trade_tab",CommerceBox(41));rect("guild_next",SocialBox(35));
            rect("social",SocialBox(30));rect("add",SocialBox(40));rect("accept",SocialBox(38));rect("remove",SocialBox(37));rect("guild",SocialBox(33));
            rect("peer",PrivateBox(21));rect("body",PrivateBox(22));rect("send",PrivateBox(23));
            rect("new",PrivateBox(26));rect("map",PrivateBox(27));rect("next",PrivateBox(25));
        }
    }
    int PrivateControl(float x,float y)const{
        if(Inside(ChatBox(1),x,y))return 1;
        if(socialOpen)return SocialControl(x,y);
        if(!EditingPrivate()&&Inside(SocialBox(30),x,y))return 30;
        if(EditingPrivate()){
            if(editing==m2::input::Field::WhisperBody&&Inside(PrivateBox(23),x,y))return 23;
            return 0;
        }
        if(Inside(ChimeBox(),x,y))return -2;
        for(int i=21;i<=29;++i)if(Inside(PrivateBox(i),x,y))return i;
        return 0;
    }
    void SendPrivate(){
        if(!privateOpen||!chatOpen)return;
        if(privateBody.size()>254)privateNotice="Acorta el mensaje";
        else if(game.SendWhisper(privatePeer,privateBody)){
            privateBody.clear();privateNotice.clear();privateScroll=0;
            if(EditingPrivate()){m2::input::Hide(activity);editing=m2::input::Field::None;}
        }else privateNotice="Revisa el nombre y el mensaje o espera un momento";
        Report();
    }
    void PrivateAction(int id){
        privateNotice.clear();
        if(id==20){
            if(editing==m2::input::Field::Chat||partyChannel)return;
            privateOpen=true;privateScroll=0;
            if(privateBody.empty()){
                const auto& lines=game.Whispers();
                for(auto i=lines.rbegin();i!=lines.rend();++i){
                    const auto old=privateRead.find(i->peer);
                    if(!i->outgoing&&(old==privateRead.end()||old->second<i->sequence)){privatePeer=i->peer;break;}
                }
            }
        }else if(id==27){privateOpen=false;ReadLatestChat();}
        else if(id==23){
            if(editing==m2::input::Field::WhisperBody)m2::input::Commit(activity);
            else SendPrivate();
        }else if(id==28)privateScroll=std::min(1000u,privateScroll+3);
        else if(id==29)privateScroll=privateScroll>3?privateScroll-3:0;
        else if(id!=22&&!privateBody.empty())privateNotice="Borra o envía el borrador antes de cambiar de contacto";
        else if(id==21||id==22){
            if(id==22&&privatePeer.empty()){privateNotice="Escribe primero el nombre del personaje";return;}
            const auto field=id==21?m2::input::Field::WhisperPeer:m2::input::Field::WhisperBody;
            if(m2::input::Show(activity,field,id==21?privatePeer:privateBody,false,id==21?64:128))editing=field;
            privateScroll=0;
        }else if(id==26){privatePeer.clear();privateScroll=0;}
        else{
            const auto contacts=PrivateContacts();
            if(!contacts.empty()){
                const auto it=std::find_if(contacts.begin(),contacts.end(),[&](const auto& name){return SameContact(name,privatePeer);});
                const int count=int(contacts.size());
                privatePeer=contacts[it==contacts.end()?0:(int(it-contacts.begin())+count+(id==24?-1:1))%count];
                privateScroll=0;
            }
        }
        ReadPrivate();
    }
    void DrawPrivate(d3dlite::Device& dev){
        const auto b=ChatPanel();
        if(socialOpen){DrawSocial(dev);return;}
        ThinBoard(dev,b);
        NpcButton(dev,SocialBox(30),SocialAlert()?"Social (!)":"Social",chatPressed==30);
        auto button=[&](int id,const char* text){NpcButton(dev,PrivateBox(id),text,chatPressed==id);};
        button(27,shoutChannel?"Grito":"Mapa");button(28,"Ant.");button(29,"Sig.");
        NpcButton(dev,ChatBox(1),"X",chatPressed==1);
        const auto unread=PrivateUnread();
        const auto title=unread?"Privados ("+std::to_string(unread)+")":"Privados";
        NpcButton(dev,ChimeBox(),title+(privateChime?" · Sonido sí":" · Sonido no"),chatPressed==-2);
        const auto name=PrivateBox(21),body=PrivateBox(22);
        if(b.h>170){
            button(24,"<");button(25,">");button(26,"Nuevo");
            ThinBoard(dev,name);
            ChatText(dev,privatePeer.empty()?"Nombre del personaje":privatePeer,name.x+10,name.y+27,name.w-20,0xffffdc9c);
        }
        if(b.h<=170&&editing==m2::input::Field::WhisperPeer){
            ThinBoard(dev,body);ChatText(dev,privatePeer,body.x+8,body.y+26,body.w-16,0xffffdc9c);return;
        }
        ThinBoard(dev,body);button(23,"Enviar");
        ChatText(dev,privateBody.empty()?"Mensaje privado":privateBody,body.x+8,body.y+26,body.w-16,0xffeee5d3);
        if(b.h<=200)return;
        std::vector<std::pair<std::string,std::uint32_t>> rows;
        for(const auto& line:game.Whispers()){
            if(!SameContact(line.peer,privatePeer))continue;
            const bool error=line.type>=1&&line.type<=4;
            const auto prefix=error?"":line.outgoing?"Tú: ":line.type==5?"[GM] "+line.peer+": ":line.peer+": ";
            for(auto& text:WrapChat(prefix+line.text,b.w-48))
                rows.emplace_back(std::move(text),error?0xffff9e8b:line.outgoing?0xffb0dafa:0xfff2dcb2);
        }
        const float bottom=body.y-16-(privateNotice.empty()?0:24);
        const unsigned visible=unsigned(std::max(1.f,(bottom-b.y-99)/22));
        privateScroll=std::min(privateScroll,rows.size()>visible?unsigned(rows.size()-visible):0u);
        float y=bottom;
        for(int i=int(rows.size())-int(privateScroll)-1;i>=0&&y>b.y+113;--i,y-=22)
            ChatText(dev,rows[i].first,b.x+22,y,b.w-44,rows[i].second);
        if(rows.empty()&&!EditingPrivate())Text(dev,privatePeer.empty()?"Toca el campo de nombre para empezar":"Sin mensajes en esta sesión",b.x+b.w/2,b.y+b.h*.55f,.7f,0xffc9b99c);
        if(!privateNotice.empty())ChatText(dev,privateNotice,b.x+18,body.y-12,b.w-36,0xffffb07a);
    }
