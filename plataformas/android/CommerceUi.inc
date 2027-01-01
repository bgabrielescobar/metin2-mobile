bool tradeTab=false;
    std::uint64_t tradeSeen=0,tradeConfirm=0;
    std::string guildDraft,foundConfirm;
    unsigned tradeIndex=0,gradeDraft=0;
    std::uint32_t gradePid=0;
    bool guildPromptSeen=false;
    unsigned GuildPid()const{
        const auto& list=game.Social().members;
        if(!guildTab||list.empty())return 0;
        auto it=list.begin();std::advance(it,socialIndex%list.size());return it->first;
    }
    bool CanGrade()const{
        auto id=GuildPid();
        return id&&game.Social().leader&&game.Social().members.at(id).grade!=1;
    }
    void SyncCommerce(bool& changed){
        const auto& t=game.Trade();
        SyncMarket(changed);
        SyncTradeStack(changed);
        if(tradeSeen!=t.revision){
            reviewPage=reviewMax=0;yangDraft.clear();
            tradeSeen=t.revision;tradeConfirm=0;changed=true;
            if(!t.peer&&tradeTab)privateNotice="Intercambio cerrado. Revisa tu inventario.";
        }
        const auto& s=game.Social();
        if(!s.canFound)guildPromptSeen=false;
        if(!WorldToolbarAvailable()||EditingPrivate()||partyOpen||partyChannel||editing!=m2::input::Field::None)return;
        if((s.invitation&&!chatOpen)||(t.peer&&!tradeTab&&!chatOpen)||(s.canFound&&!guildPromptSeen&&!t.peer)){
            if(!chatOpen)OpenChat();
            privateOpen=socialOpen=true;tradeTab=t.peer!=0;guildTab=!tradeTab;
            if(guildTab&&s.canFound)guildPromptSeen=true;
            privateNotice.clear();changed=true;
        }
    }
    Rect CommerceBox(int id)const{
        const auto b=ChatPanel();
        if(id==41)return {b.x+438,b.y+8,121,38};
        if(id==42)return {b.x+32,b.y+72,b.w-64,46};
        if(id==43||id==44)return {b.x+b.w/2+(id==43?-154.f:6.f),b.y+256,148,42};
        if(id==45)return {b.x+32,b.y+307,b.w-64,43};
        return MarketBox(id);
    }
    std::string CommerceIdentity(int id)const{
        if(id>=43&&id<=45)return std::to_string(GuildPid());
        if(id>=46)return MarketIdentity();
        return {};
    }
    int CommerceControl(float x,float y)const{
        const auto hit=[&](int i){return Inside(CommerceBox(i),x,y);};
        if(hit(41))return 41;
        if(tradeTab)return MarketControl(x,y);
        else if(guildTab&&game.Social().canFound&&hit(42))return 42;
        else if(gradePid&&gradePid==GuildPid()&&CanGrade()){
            for(int i=43;i<=45;++i)if(hit(i))return i;
        }
        return 0;
    }
    void CommerceAction(int id){
        if(id!=49)tradeConfirm=0;
        if(id==41){tradeTab=true;guildTab=false;tradeIndex=0;marketConfirm.clear();}
        else if(id==42){
            foundConfirm.clear();
            if(m2::input::Show(activity,m2::input::Field::GuildName,guildDraft,false,12))editing=m2::input::Field::GuildName;
        }else if(id==43||id==44)gradeDraft=std::clamp(gradeDraft+(id==43?-1:1),2u,15u);
        else if(id==45){
            privateNotice=game.SetGuildGrade(gradePid,gradeDraft)?"Cambio solicitado":"Revisa el rango y los permisos";gradePid=0;
        }else MarketAction(id);
    }
