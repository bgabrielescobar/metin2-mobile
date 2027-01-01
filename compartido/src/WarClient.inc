    // Guild wars and the ladder of guilds with their own mind (server: WarSystems.cpp and GuildLadder.cpp).
    LadderState war;
    Clock::time_point lastWar{};
    static bool WarName(std::string& name){
        if(name.empty()||name.size()>64)return false;
        for(auto& c:name){if(c=='_')c=' ';if(static_cast<unsigned char>(c)<32)return false;}
        return true;
    }
    void WarCommand(std::string_view cmd){
        if(cmd.substr(0,3)!="War"||cmd.size()>240)return;
        std::istringstream in{std::string(cmd)};
        std::string name,text;
        in>>name;
        long long v[14]{};
        const auto read=[&](int count){for(int i=0;i<count;++i)if(!(in>>v[i])||v[i]<-2000000000LL||v[i]>4000000000LL)return false;return true;};
        if(name=="WarState"){
            if(!read(2)||v[0]<0)return;
            war.guild=std::uint32_t(v[0]);war.leader=v[1]==1;
        }else if(name=="WarRoundsClear"){
            war.matches.clear();war.titles.clear();
        }else if(name=="WarRoundName"){
            if(!read(2)||!(in>>text)||!WarName(text)||war.titles.size()>=8)return;
            war.titles[std::uint32_t(v[0])]=text;
        }else if(name=="WarRoundRow"){
            if(!read(9)||v[0]<=0||v[1]<1||v[1]>3||v[4]<0||v[5]<0||war.matches.size()>=8)return;
            LadderMatch m;m.id=std::uint32_t(v[0]);m.kind=unsigned(v[1]);m.warmup=unsigned(v[4]);m.remaining=unsigned(v[5]);
            for(int i=0;i<3;++i)m.score[i]=int(v[6+i]);
            const auto title=war.titles.find(m.id);if(title!=war.titles.end())m.rival=title->second;
            war.matches.push_back(m);
        }else if(name=="WarRankClear"){
            if(!read(4)||v[1]<0||v[1]>6||v[3]<0||v[3]>200)return;
            war.guild=std::uint32_t(v[0]);war.cleared=unsigned(v[1]);war.target=unsigned(v[2]);war.expected=unsigned(v[3]);war.rows.clear();
        }else if(name=="WarRankRow"){
            if(!read(10)||!(in>>text)||!WarName(text)||v[1]<0||v[1]>1||v[2]<=0||v[3]<1||v[3]>6||war.rows.size()>=war.expected)return;
            war.rows.push_back({unsigned(v[0]),v[1]==1,std::uint32_t(v[2]),unsigned(v[3]),int(v[4]),int(v[5]),int(v[6]),int(v[7]),int(v[8]),v[9]!=0,text});
        }else if(name=="WarRosterClear"){
            if(!read(1)||v[0]<=0||(war.rosters.size()>=64&&!war.rosters.count(std::uint32_t(v[0]))))return;
            war.rosters[std::uint32_t(v[0])].clear();
        }else if(name=="WarRosterRow"){
            if(!read(1)||!(in>>text)||!WarName(text))return;
            const auto roster=war.rosters.find(std::uint32_t(v[0]));
            if(roster==war.rosters.end()||roster->second.size()>=16||!read(5)||v[0]<0||v[0]>3||v[1]<1||v[1]>1000||v[2]<0||v[2]>4)return;
            roster->second.push_back({text,unsigned(v[0]),unsigned(v[1]),unsigned(v[2]),int(v[3]),int(v[4])});
        }else if(name=="WarHUD"){
            if(!read(10)||v[0]<0||v[0]>3)return;
            auto& h=war.hud;h.kind=unsigned(v[0]);h.team=unsigned(v[1]);h.lives=unsigned(v[2]);for(int i=0;i<3;++i)h.score[i]=int(v[3+i]);
            h.target=int(v[6]);h.remaining=int(v[7]);h.warmup=int(v[8]);h.recover=int(v[9]);
            if(!h.kind)h.rival.clear();
        }else if(name=="WarRival"){
            if(!read(1)||v[0]<1||v[0]>6||!(in>>text)||!WarName(text))return;
            war.hud.division=unsigned(v[0]);war.hud.rival=text;
        }else return;
        ++war.revision;
    }
    bool LadderRequest(LadderAction action,std::uint32_t id){
        using A=LadderAction;
        if(action==A::Close)return MarketSend("/guerras close");
        const auto now=Clock::now();
        if(!SocialReady()||now-lastWar<std::chrono::milliseconds(300))return false;
        std::string cmd="/guerras ";
        switch(action){
        case A::Open:cmd+="open";break;
        case A::Rank:cmd+="rank";break;
        case A::Leave:if(!war.hud.kind)return false;cmd+="leave";break;
        case A::Roster:if(!id)return false;cmd+="roster "+std::to_string(id);break;
        case A::Join:
            if(!MarketReady()||war.hud.kind||std::none_of(war.matches.begin(),war.matches.end(),[&](const auto& m){return m.id==id;}))return false;
            cmd+="join "+std::to_string(id);break;
        case A::Challenge:{
            const auto row=std::find_if(war.rows.begin(),war.rows.end(),[&](const auto& r){return r.bot&&r.id==id;});
            if(!war.leader||row==war.rows.end()||row->locked)return false;
            cmd+="challenge "+std::to_string(id);break;
        }
        default:return false;
        }
        if(!MarketSend(cmd))return false;
        lastWar=now;return true;
    }
