    // Guild ladder: the guilds of fighters with their own mind, sorted by points, and the matches against them.
    std::uint32_t warPick=0,warRosterAsked=0;
    unsigned warStage=0;
    std::uint64_t warSeen=0;
    std::chrono::steady_clock::time_point warRosterAt{};
    static const char* WarDivision(unsigned d){
        static constexpr const char* names[]={"-","Bronce","Hierro","Plata","Oro","Diamante","Leyenda"};
        return names[std::min(d,6u)];
    }
    static std::string WarClock(int seconds){
        char out[16];std::snprintf(out,sizeof(out),"%02d:%02d",std::max(0,seconds)/60,std::max(0,seconds)%60);return out;
    }
    const m2::net::LadderRow* WarRow()const{
        for(const auto& r:game.Ladder().rows)if(r.id==warPick&&r.bot)return &r;
        return nullptr;
    }
    const m2::net::LadderMatch* WarMatch()const{
        for(const auto& m:game.Ladder().matches)if(m.remaining)return &m;
        return nullptr;
    }
    bool WarBusy()const{
        for(const auto& m:game.Ladder().matches)if(m.kind!=2)return true;
        return false;
    }
    void SyncWar(bool& changed){
        using A=m2::net::LadderAction;
        const auto& war=game.Ladder();
        if(!fieldOpen||fieldTab!=5){warStage=0;return;}
        if(warStage==0&&game.LadderRequest(A::Open))warStage=1;
        else if(warStage==1&&game.LadderRequest(A::Rank))warStage=2;
        const bool listed=war.expected&&war.rows.size()==war.expected;
        if(listed&&!WarRow()){
            const m2::net::LadderRow* best=nullptr;
            for(const auto& r:war.rows)if(r.bot&&!r.locked&&(!best||r.division>best->division||(r.division==best->division&&r.points<best->points)))best=&r;
            if(best)warPick=best->id;
        }
        const auto now=std::chrono::steady_clock::now();
        if(warStage==2&&warPick&&!war.rosters.count(warPick)&&(warRosterAsked!=warPick||now>warRosterAt)&&game.LadderRequest(A::Roster,warPick)){
            warRosterAsked=warPick;warRosterAt=now+std::chrono::seconds(3);
        }
        if(warSeen!=war.revision){warSeen=war.revision;changed=true;}
    }
    void LeaveWarTab(){if(fieldTab==5)game.LadderRequest(m2::net::LadderAction::Close);warStage=0;}
    template<class Add> void WarButtons(Add add)const{
        const auto& war=game.Ladder();
        if(!war.rows.empty()){add(151,108,0,5,"<");add(152,108,4,5,">");}
        if(war.hud.kind){add(155,328,0,1,"Salir de la guerra");return;}
        const auto* row=WarRow();const auto* match=WarMatch();
        const bool dare=row&&!row->locked&&war.leader&&!WarBusy();
        const int n=int(dare)+int(match!=nullptr);int col=0;
        if(dare)add(153,328,col++,n,"Desafiar");
        if(match)add(154,328,col,n,match->kind==3?"Entrar a la pelea":match->kind==2?"Entrar a la guerra de imperios":"Entrar a la guerra de clanes");
    }
    std::string WarIdentity(int id)const{
        const auto* match=WarMatch();
        return "war"+std::to_string(warPick)+"/"+std::to_string(id==154&&match?match->id:0);
    }
    void WarPress(int id){
        using A=m2::net::LadderAction;
        const auto& war=game.Ladder();
        if(id==150){
            if(fieldTab==1)game.FieldRequest(m2::net::FieldAction::Close);
            if(fieldTab==3)game.CancelWorkshop();
            trainingOpen=false;trainingQuote.clear();fieldTab=5;warStage=0;return;
        }
        if(id==151||id==152){
            std::vector<std::uint32_t> ids;
            for(const auto& r:war.rows)if(r.bot)ids.push_back(r.id);
            if(ids.empty())return;
            const auto at=std::find(ids.begin(),ids.end(),warPick);
            const auto i=at==ids.end()?0:std::size_t(at-ids.begin());
            warPick=ids[(i+(id==151?ids.size()-1:1))%ids.size()];fieldConfirm.clear();return;
        }
        if(id==153){
            if(fieldConfirm!=fieldTouch){fieldConfirm=fieldTouch;fieldNotice="Cambiará los puntos de tu gremio. Pulsa de nuevo para desafiar.";return;}
            fieldConfirm.clear();
            fieldNotice=game.LadderRequest(A::Challenge,warPick)?"Desafío enviado. Espera el botón Entrar.":"Espera un momento.";return;
        }
        if(id==154){const auto* m=WarMatch();fieldNotice=m&&game.LadderRequest(A::Join,m->id)?"Entrando a la sala...":"Termina lo que estás haciendo y vuelve a intentarlo.";return;}
        if(id==155)fieldNotice=game.LadderRequest(A::Leave)?"Saliendo...":"Espera un momento.";
    }
    template<class Text> void WarLabels(Text text,float width)const{
        static constexpr const char* jobs[]={"Guerrero","Ninja","Sura","Chamán"};
        const auto& war=game.Ladder();
        const auto* row=WarRow();
        if(!row){text(175,"Consultando el ranking de gremios...",26);return;}
        text(116,std::to_string(row->place)+". "+row->name,width*.22f);
        text(138,std::string(WarDivision(row->division))+" · "+std::to_string(row->points)+" puntos · "+std::to_string(row->wins)+" V / "+std::to_string(row->losses)+" D",width*.22f);
        text(166,"Niveles "+std::to_string(row->low)+" a "+std::to_string(row->high)+" · "+(row->locked?std::string("Vence antes a uno de ")+WarDivision(row->division-1):
            war.guild?war.leader?"Disponible":"Desafía el líder de tu gremio":"Necesitas un gremio"),26);
        const auto roster=war.rosters.find(row->id);
        if(roster!=war.rosters.end())for(std::size_t i=0;i<roster->second.size()&&i<8;i+=2){
            std::string line;
            for(std::size_t k=i;k<i+2&&k<roster->second.size();++k){
                const auto& f=roster->second[k];
                line+=(k>i?"   ·   ":"")+f.name+(f.power>=160?" (líder)":"")+", "+jobs[f.job]+" "+std::to_string(f.level);
            }
            text(192+11.f*i,line,26);
        }
        for(const auto& r:war.rows)if(!r.bot&&r.id==war.guild)
            text(284,"Tu gremio: puesto "+std::to_string(r.place)+" · "+std::to_string(r.points)+" puntos · "+std::to_string(r.wins)+" V / "+std::to_string(r.losses)+" D",26);
        if(const auto* m=WarMatch()){
            const std::string title=m->kind==3?"Contra "+m->rival:m->kind==2?"Guerra de imperios":"Guerra de clanes";
            text(306,title+(m->warmup?" · empieza en "+std::to_string(m->warmup)+" s":" · en combate "+std::to_string(m->score[0])+" - "+std::to_string(m->score[1])),26);
        }
    }
    // Replaces the compass during a match. Returns false when there is none.
    bool DrawWarHud(d3dlite::Device& dev,const Rect& box)const{
        const auto& h=game.Ladder().hud;
        if(!h.kind)return false;
        const float center=box.x+box.w/2;
        const auto line=[&](const std::string& value,float y,float size,unsigned color){
            Text(dev,value,center,y,std::min(size,(box.w-20)/std::max(1.f,TextWidth(value))),color);
        };
        const int ours=h.score[std::min(h.team,2u)],theirs=h.kind==2?0:h.score[h.team?0:1];
        line((h.kind==3?h.rival:h.kind==2?std::string("Guerra de imperios"):std::string("Guerra de clanes"))+" · "+WarClock(h.warmup?h.warmup:h.remaining),box.y+18,.60f,0xffffe1a4);
        if(h.recover)line("Vuelves en "+std::to_string(h.recover)+" s",box.y+36,.64f,0xffffaa8d);
        else if(h.warmup)line("Preparaos",box.y+36,.64f,0xffffffff);
        else if(h.kind==2)line(std::to_string(h.score[0])+" / "+std::to_string(h.score[1])+" / "+std::to_string(h.score[2])+" · meta "+std::to_string(h.target),box.y+36,.64f,0xffffffff);
        else line(std::to_string(ours)+" - "+std::to_string(theirs)+" · meta "+std::to_string(h.target),box.y+36,.66f,ours>theirs?0xffa1efbf:ours<theirs?0xffffaa8d:0xffffffff);
        return true;
    }
