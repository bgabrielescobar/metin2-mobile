bool partyOpen=false,partyChannel=false,partyConfirm=false;
    std::uint32_t partySeenRevision=0,partyChoice=0,partyTouchId=0;
    std::string partyNotice,partyDraft;
    std::size_t partyCountSeen=0;
    Rect PartyButton()const{
        const auto c=ChatButton();
        return {c.x-122,c.y,114,c.h};
    }
    Rect PartyBoard()const{
        const auto safe=HudSafeArea();
        const float w=std::min(580.f,(safe[2]-safe[0])/scale-24.f);
        const float h=std::min(492.f,(safe[3]-safe[1])/scale-24.f);
        return {((safe[0]+safe[2])/2-originX)/scale-w/2,((safe[1]+safe[3])/2-originY)/scale-h/2,w,h};
    }
    Rect PartyBox(int n)const{
        const auto r=PartyBoard();
        switch(n){
        case 11:return {r.x+r.w-60,r.y+10,46,40};
        case 12:case 13:return {r.x+r.w/2+(n==12?-196.f:8.f),r.y+r.h/2+20,188,52};
        case 14:return {r.x+16,r.y+r.h-119,52,44};
        case 15:return {r.x+r.w-246,r.y+r.h-119,52,44};
        case 16:return {r.x+r.w-182,r.y+r.h-119,166,44};
        case 17:return {r.x+16,r.y+r.h-60,200,44};
        default:return {r.x+r.w-216,r.y+r.h-60,200,44};
        }
    }
    bool PartyCandidate(const m2::net::GameActor& actor)const{
        if(!m2::net::IsPlayerActor(actor)||actor.dead||actor.name.empty()||
           actor.vid==game.World().vid||actor.empire!=game.World().empire)return false;
        for(const auto& e:game.Party().members)if(e.second.vid==actor.vid||e.second.name==actor.name)return false;
        return true;
    }
    void ChoosePartyCandidate(int step){
        std::vector<std::uint32_t> ids;
        for(const auto& a:game.Actors())if(PartyCandidate(a.second))ids.push_back(a.first);
        if(ids.empty()){partyChoice=0;return;}
        const auto i=std::find(ids.begin(),ids.end(),partyChoice);
        partyChoice=i==ids.end()?ids.front():ids[(int(i-ids.begin())+step+int(ids.size()))%int(ids.size())];
    }
    bool PartyCanInvite()const{
        const auto& p=game.Party();
        return p.members.empty()||(p.Leader()&&p.members.size()<8);
    }
    bool SyncParty(){
        const auto& p=game.Party();
        bool changed=partySeenRevision!=p.revision;
        partySeenRevision=p.revision;
        if(p.members.size()!=partyCountSeen){
            partyCountSeen=p.members.size();partyConfirm=false;partyNotice.clear();
            if(p.members.empty()){
                if(partyChannel)CloseChat();
                partyDraft.clear();
            }
            changed=true;
        }
        if(partyOpen&&PartyCanInvite()&&!p.inviter){
            const auto a=game.Actors().find(partyChoice);
            if(a==game.Actors().end()||!PartyCandidate(a->second)){
                const auto before=partyChoice;ChoosePartyCandidate(0);changed|=before!=partyChoice;
            }
        }
        return changed;
    }
    int PartyControl(float x,float y)const{
        if(Inside(PartyBox(11),x,y))return 11;
        if(game.Party().inviter||partyConfirm){
            for(int n:{12,13})if(Inside(PartyBox(n),x,y))return n;
            return 0;
        }
        if(PartyCanInvite()&&partyChoice)for(int n:{14,15,16})if(Inside(PartyBox(n),x,y))return n;
        if(game.Party().members.count(game.Party().self))for(int n:{17,18})if(Inside(PartyBox(n),x,y))return n;
        return 0;
    }
    std::uint32_t PartyTouchIdentity(int n)const{
        if(n==16)return partyChoice;
        if(n==12||n==13)return partyConfirm?game.Party().self:game.Party().inviter;
        return 0;
    }
    void PartyAction(int n){
        const auto& p=game.Party();
        if(n==10){OpenChat();partyOpen=chatOpen;partyNotice.clear();ChoosePartyCandidate(0);}
        else if(n==11)CloseChat();
        else if(n==12||n==13){
            if(partyConfirm){
                partyConfirm=false;
                if(n==12)partyNotice=game.LeaveParty()?"Solicitud enviada":"No se pudo salir";
            }else if(p.inviter){
                partyNotice=game.AnswerParty(p.inviter,n==12)?(n==12?"Esperando al servidor":"Invitación rechazada"):"Invitación vencida";
            }
        }else if(n==14||n==15){ChoosePartyCandidate(n==14?-1:1);partyNotice.clear();}
        else if(n==16)partyNotice=game.InviteParty(partyChoice)?"Invitación enviada":"No se pudo invitar";
        else if(n==17){partyOpen=false;partyChannel=true;chatDraft.swap(partyDraft);ReadLatestChat();}
        else if(n==18)partyConfirm=true;
    }
    void PartyDiagnostics(std::ostringstream& json)const{
        const auto& p=game.Party();
        json<<",\"party_open\":"<<(partyOpen?"true":"false")<<",\"party_count\":"<<p.members.size()
            <<",\"party_pending\":"<<(p.inviter?"true":"false")<<",\"party_candidate\":"<<(partyChoice?"true":"false")
            <<",\"party_leader\":"<<(p.Leader()?"true":"false")<<",\"party_channel\":"<<(partyChannel?"true":"false");
        const auto rect=[&](const char* name,Rect b){
            json<<",\"party_"<<name<<"\":["<<originX+b.x*scale<<','<<originY+b.y*scale<<','<<b.w*scale<<','<<b.h*scale<<']';
        };
        if(scale<=0||page!=4)return;
        rect("button",PartyButton());
        if(partyOpen){
            unsigned nearby=0;
            for(const auto& entry:game.Actors())if(PartyCandidate(entry.second))++nearby;
            json<<",\"party_nearby\":"<<nearby<<",\"party_confirm\":"<<(partyConfirm?"true":"false");
            rect("close",PartyBox(11));rect("yes",PartyBox(12));rect("no",PartyBox(13));
            rect("invite",PartyBox(16));rect("chat",PartyBox(17));rect("leave",PartyBox(18));
        }
        if(partyChannel){rect("edit",ChatBox(2));rect("send",ChatBox(3));rect("back",ChatBox(1));}
    }
    void DrawParty(d3dlite::Device& dev){
        const auto r=PartyBoard();
        const auto& p=game.Party();
        const float cx=r.x+r.w/2;
        ThinBoard(dev,r);
        auto button=[&](int id,const std::string& label){NpcButton(dev,PartyBox(id),label,chatPressed==id);};
        button(11,"X");
        Text(dev,"Grupo",cx,r.y+38,1.f,0xffffdc96);
        if(p.inviter||partyConfirm){
            const auto a=game.Actors().find(p.inviter);
            const std::string who=a==game.Actors().end()||a->second.name.empty()?"Un jugador":a->second.name;
            const std::string question=partyConfirm?(p.Leader()?"¿Disolver el grupo?":"¿Salir del grupo?"):who+" te invita a su grupo";
            Text(dev,question,cx,r.y+r.h/2-26,std::min(.9f,(r.w-36)/std::max(1.f,TextWidth(question))));
            button(12,partyConfirm?"Confirmar":"Aceptar");button(13,partyConfirm?"Cancelar":"Rechazar");
            return;
        }
        const float dy=(r.h-224)/8.f;
        unsigned row=0;
        for(const auto& e:p.members){
            const auto& m=e.second;
            const float y=r.y+80+dy*row++;
            const auto name=m.name.empty()?"Sin conexión":m.name;
            ChatText(dev,name+(e.first==p.self?" (tú)":""),r.x+24,y,r.w-240,0xfff4e8d0);
            if(m.role==1)Text(dev,"Líder",r.x+r.w-163,y,.66f,0xffefc476);
            Text(dev,m.hp<=100?std::to_string(m.hp)+" %":"—",r.x+r.w-66,y,.7f,0xffa6dc99);
        }
        if(p.members.empty())Text(dev,"Invita a un jugador cercano de tu reino",cx,r.y+r.h*.39f,.78f);
        if(PartyCanInvite()){
            const auto a=game.Actors().find(partyChoice);
            if(a!=game.Actors().end()){
                button(14,"<");button(15,">");button(16,"Invitar");
                ChatText(dev,a->second.name,r.x+80,r.y+r.h-90,r.w-334,0xffffdc96);
            }else Text(dev,"Sin jugadores disponibles cerca",cx,r.y+r.h-90,.72f);
        }
        if(!partyNotice.empty())Text(dev,partyNotice,cx,r.y+r.h-137,.68f,0xffefc476);
        if(p.members.count(p.self)){button(17,"Chat de grupo");button(18,p.Leader()?"Disolver grupo":"Salir del grupo");}
    }
