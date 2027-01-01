    std::string LoginServer()const {
        return endpoint.address+":"+std::to_string(endpoint.port)+"/"+std::to_string(gameEndpoint.port);
    }

    Rect ChannelRect()const{return {342,656,340,68};}
    void SwitchChannel(){
        if(!secondChannel||page!=2||imeVisible||auth.Busy()||game.Connected())return;
        const bool nextIsTwo=gameEndpoint.port==11011;
        gameEndpoint.port=nextIsTwo?11021:11011;
        game.EnableWorldTransfers(nextIsTwo?std::vector<std::uint16_t>{11021,11022,11023,11991}:
                                           std::vector<std::uint16_t>{11011,11012,11013,11991});
        Erase(password);Erase(pendingSavedPassword);
        usingSavedLogin=false;saveLoginChecked=false;
        savedLogin=m2::input::SavedLoginUser(activity,LoginServer());
        quickLoginFocus=quickLoginPressed=0;
        authMessage.clear();savedLoginStatus.clear();
        GameReport();Report();
    }

    Rect QuickLoginRect(int control)const {
        if(control==1)return {318,530,388,39};
        if(control==2)return {318,571,266,38};
        return {592,571,114,38};
    }

    int QuickLoginControl(float x,float y)const {
        if(page!=2||imeVisible||auth.Busy())return 0;
        if(secondChannel&&Inside(ChannelRect(),x,y))return 4;
        if(Inside(QuickLoginRect(1),x,y))return 1;
        if(!savedLogin.empty())for(int control:{2,3})if(Inside(QuickLoginRect(control),x,y))return control;
        return 0;
    }

    void ForgetSavedLogin() {
        if(m2::input::ForgetLogin(activity)){savedLogin.clear();savedLoginStatus.clear();quickLoginFocus=0;}
        else authMessage="No se pudo quitar el acceso guardado.";
    }

    void ActivateQuickLogin(int control) {
        if(control==4){SwitchChannel();return;}
        if(control==1){saveLoginChecked=!saveLoginChecked;savedLoginStatus.clear();}
        else if(control==2&&!savedLogin.empty()){
            if(m2::input::ReadSavedLogin(activity,LoginServer(),savedLogin,password)){
                username=savedLogin;
                StartAuth(true);
            }else authMessage="No se pudo abrir el acceso guardado. Escribe tu contraseña.";
        }else if(control==3)ForgetSavedLogin();
        Report();
    }

    void DrawQuickLogin(d3dlite::Device& dev)const {
        if(secondChannel)NpcButton(dev,ChannelRect(),gameEndpoint.port==11011?"Canal 1   >   Cambiar al 2":"Canal 2   >   Cambiar al 1",quickLoginPressed==4);
        ThinBoard(dev,{304,522,416,savedLogin.empty()?54.f:99.f});
        const Rect check{330,537,25,25};
        DrawSprite(dev,"slot",check);
        if(saveLoginChecked)DrawSprite(dev,"quick_check",check);
        Text(dev,"Guardar acceso en este teléfono",524,555,.77f,quickLoginFocus==1?0xffffd682:0xffeeeeee);
        if(!savedLogin.empty()){
            NpcButton(dev,QuickLoginRect(2),"Entrar como "+savedLogin,quickLoginFocus==2||quickLoginPressed==2);
            NpcButton(dev,QuickLoginRect(3),"Olvidar",quickLoginFocus==3||quickLoginPressed==3);
        }
    }

    bool WorldMenuOpen()const{return worldMenu.IsOpen();}
    int WorldMenuSeconds()const{return worldMenu.SecondsRemaining();}

    void CloseWorldMenu() {
        worldMenu.Close();worldMenuPressed=0;worldMenuFocus=1;reportedMenuSeconds=0;
    }

    void OpenWorldMenu() {
        if(WorldMenuOpen())return;
        if(game.GetState()!=m2::net::GameState::World||!game.Connected()){LeaveSelection();return;}
        CancelQuestTravel();CancelMobileControls();CancelCombat();
        game.CancelOffensiveSkill();CancelNpcApproach();CancelLootApproach();StopMovement();
        worldMenu.Open();
        reportedMenuSeconds=m2::input::LeaveCountdown::DurationSeconds;
        Report();WorldReport();
    }

    void ActivateWorldMenu(int control) {
        if(control==3&&secondChannel&&WorldMenuOpen()&&WorldMenuSeconds()>0){
            LeaveSelection();SwitchChannel();return;
        }
        if(control==2||!WorldMenuSeconds()){LeaveSelection();return;}
        CloseWorldMenu();
        Report();WorldReport();
    }

    Rect WorldMenuRect(int control)const {
        if(control==3)return {318,472,388,62};
        return {control==1?318.f:526.f,416,180,42};
    }

    void WorldMenuInput(int action,float x,float y) {
        const int control=Inside(WorldMenuRect(1),x,y)?1:Inside(WorldMenuRect(2),x,y)?2:secondChannel&&Inside(WorldMenuRect(3),x,y)?3:0;
        if(action==AMOTION_EVENT_ACTION_DOWN){++taps;worldMenuPressed=control;}
        else if(action==AMOTION_EVENT_ACTION_MOVE){if(control!=worldMenuPressed)worldMenuPressed=0;}
        else {
            const bool activate=action==AMOTION_EVENT_ACTION_UP&&control&&control==worldMenuPressed;
            worldMenuPressed=0;
            if(activate)ActivateWorldMenu(control);
        }
    }

    void DrawWorldMenu(d3dlite::Device& dev)const {
        Blit(dev,Jade(920,20,64,64),{-originX/scale,-originY/scale,width/scale,height/scale});
        Vignette(dev,.76f);
        Board(dev,{278,292,468,secondChannel?266.f:192.f});
        if(secondChannel)NpcButton(dev,WorldMenuRect(3),gameEndpoint.port==11011?"Salir y elegir canal 2":"Salir y elegir canal 1",worldMenuFocus==3||worldMenuPressed==3);
        Blit(dev,Jade(0,440,440,100),{340,253,344,78});
        Text(dev,"Menú de partida",512,348,1.03f,0xffffdc91);
        Text(dev,"Desconexión en "+std::to_string(WorldMenuSeconds())+" s",512,385,.8f);
        NpcButton(dev,WorldMenuRect(1),"Regresar al juego",worldMenuFocus==1||worldMenuPressed==1);
        NpcButton(dev,WorldMenuRect(2),"Salir ahora",worldMenuFocus==2||worldMenuPressed==2);
    }

    void SessionControls(std::ostringstream& json)const {
        const auto emit=[&](const char* name,Rect r){json<<",\""<<name<<"\":["<<originX+r.x*scale<<','<<originY+r.y*scale<<','<<r.w*scale<<','<<r.h*scale<<']';};
        if(secondChannel){
            emit("login_channel",ChannelRect());
            emit("world_menu_channel",WorldMenuRect(3));
            json<<",\"selected_channel\":"<<(gameEndpoint.port==11021?2:1);
        }
        emit("login_remember",QuickLoginRect(1));
        emit("login_quick",QuickLoginRect(2));
        emit("login_forget",QuickLoginRect(3));
        emit("world_menu_resume",WorldMenuRect(1));
        emit("world_menu_exit",WorldMenuRect(2));
        json<<",\"login_remember_checked\":"<<(saveLoginChecked?"true":"false")
            <<",\"login_saved_available\":"<<(!savedLogin.empty()?"true":"false")
            <<",\"world_menu_open\":"<<(WorldMenuOpen()?"true":"false")
            <<",\"world_menu_seconds\":"<<WorldMenuSeconds();
    }
