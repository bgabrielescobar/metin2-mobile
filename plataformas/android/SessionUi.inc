    std::string LoginServer()const {
        return endpoint.address+":"+std::to_string(endpoint.port)+"/"+std::to_string(gameEndpoint.port);
    }

    Rect QuickLoginRect(int control)const {
        if(control==1)return {318,530,388,39};
        if(control==2)return {318,571,266,38};
        return {592,571,114,38};
    }

    int QuickLoginControl(float x,float y)const {
        if(page!=2||imeVisible||auth.Busy())return 0;
        if(Inside(QuickLoginRect(1),x,y))return 1;
        if(!savedLogin.empty())for(int control:{2,3})if(Inside(QuickLoginRect(control),x,y))return control;
        return 0;
    }

    void ForgetSavedLogin() {
        if(m2::input::ForgetLogin(activity)){savedLogin.clear();savedLoginStatus.clear();quickLoginFocus=0;}
        else authMessage="No se pudo quitar el acceso guardado.";
    }

    void ActivateQuickLogin(int control) {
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
        if(control==2||!WorldMenuSeconds()){LeaveSelection();return;}
        CloseWorldMenu();
        Report();WorldReport();
    }

    Rect WorldMenuRect(int control)const {
        return {control==1?318.f:526.f,416,180,42};
    }

    void WorldMenuInput(int action,float x,float y) {
        const int control=Inside(WorldMenuRect(1),x,y)?1:Inside(WorldMenuRect(2),x,y)?2:0;
        if(action==AMOTION_EVENT_ACTION_DOWN){++taps;worldMenuPressed=control;}
        else if(action==AMOTION_EVENT_ACTION_MOVE){if(control!=worldMenuPressed)worldMenuPressed=0;}
        else {
            const bool activate=action==AMOTION_EVENT_ACTION_UP&&control&&control==worldMenuPressed;
            worldMenuPressed=0;
            if(activate)ActivateWorldMenu(control);
        }
    }

    void DrawWorldMenu(d3dlite::Device& dev)const {
        const Sprite shade{{0,1,1},0,0,1,1};
        Blit(dev,shade,{0,0,CanvasWidth,CanvasHeight},0x80000000);
        Board(dev,{278,292,468,192});
        Text(dev,"Menú de partida",512,336,.95f);
        Text(dev,"Desconexión en "+std::to_string(WorldMenuSeconds())+" s",512,385,.8f);
        NpcButton(dev,WorldMenuRect(1),"Regresar al juego",worldMenuFocus==1||worldMenuPressed==1);
        NpcButton(dev,WorldMenuRect(2),"Salir ahora",worldMenuFocus==2||worldMenuPressed==2);
    }

    void SessionControls(std::ostringstream& json)const {
        const auto emit=[&](const char* name,Rect r){json<<",\""<<name<<"\":["<<originX+r.x*scale<<','<<originY+r.y*scale<<','<<r.w*scale<<','<<r.h*scale<<']';};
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
