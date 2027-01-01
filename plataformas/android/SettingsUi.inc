    enum class Setting {Hud,Music,Effects,Camera};
    enum class DamageNumberMode {All,CriticalAndReceived,Hidden,Count};
    static constexpr const char* DamageNumberSettingKey="damage-number-mode";
    static constexpr const char* CombatAimSettingKey="combat-aim-assist";
    struct SettingRow {
        const char* key;
        const char* label;
        const char* diagnostic;
        int minimum,maximum;
    };
    static constexpr std::array<SettingRow,4> SettingsRows{{
        {"hud-size-percent","Tamaño del HUD","settings_hud",70,150},
        {"music-volume-percent","Música","settings_music",0,100},
        {"effects-volume-percent","Efectos","settings_effects",0,100},
        {"camera-sensitivity-percent","Sensibilidad de cámara","settings_camera",50,150},
    }};
    static constexpr int CloseSettingsControl=0,WalkSettingsControl=1,LeaveSettingsControl=2,HandSettingsControl=3,HapticSettingsControl=4,TapMoveSettingsControl=5,DamageNumbersSettingsControl=6,CombatAimSettingsControl=7,FirstSettingControl=8;
    static constexpr int SettingsControlCount=FirstSettingControl+int(SettingsRows.size())*2;
    bool settingsOpen=false,leftHanded=false,combatHaptics=false,tapToMove=true,combatAimAssist=true;
    DamageNumberMode damageNumberMode=DamageNumberMode::All;
    // Joystick page: size and position in percent, plus the wide grab zone.
    struct StickSettingRow {const char* key;const char* label;const char* diagnostic;int minimum,maximum,fallback;};
    static constexpr std::array<StickSettingRow,3> StickRows{{
        {"stick-size-percent","Tamaño del joystick","settings_stick_size",60,160,100},
        {"stick-offset-x-percent","Posición horizontal","settings_stick_x",0,100,0},
        {"stick-offset-y-percent","Posición vertical","settings_stick_y",0,100,0},
    }};
    std::array<int,StickRows.size()> stickValues{{100,0,0}};
    bool stickWideZone=true;
    int settingsPage=0;
    static constexpr int GeneralTabControl=100,StickTabControl=101,FirstStickControl=110,
        StickZoneControl=FirstStickControl+int(StickRows.size())*2,StickResetControl=StickZoneControl+1;
    m2::input::TouchStickTuning StickTuning()const{
        return {stickValues[0]/100.f,stickValues[1]*2.2f,stickValues[2]*1.6f,stickWideZone};
    }
    int settingsPressed=-1,settingsFocus=FirstSettingControl;
    std::array<int,SettingsRows.size()> settingsValues{{100,100,100,100}};

    int SettingValue(Setting setting)const{return settingsValues[static_cast<unsigned>(setting)];}
    void LoadSettings(){
        m2::android::JavaCall java(activity);
        if(!java.type)return;
        const auto method=java.env->GetMethodID(java.type,"loadGameSetting","(Ljava/lang/String;I)I");
        if(!method){java.Result("loadGameSetting");return;}
        const auto read=[&](const char* name,int fallback){
            const auto key=java.env->NewStringUTF(name);
            if(!key){java.Result("loadGameSetting");return fallback;}
            const int saved=java.env->CallIntMethod(activity->clazz,method,key,fallback);
            java.env->DeleteLocalRef(key);
            return java.Result("loadGameSetting")?saved:fallback;
        };
        for(unsigned i=0;i<SettingsRows.size();++i){
            const auto& row=SettingsRows[i];
            settingsValues[i]=std::clamp(read(row.key,100),row.minimum,row.maximum);
        }
        camera.SetSensitivity(SettingValue(Setting::Camera)/100.f);
        leftHanded=read("left-handed-controls",0)==1;
        combatHaptics=read("combat-haptics",0)==1;
        privateChime=read("private-chime",1)!=0;
        tapToMove=read("tap-to-move",1)!=0;
        combatAimAssist=read(CombatAimSettingKey,1)!=0;
        for(unsigned i=0;i<StickRows.size();++i)
            stickValues[i]=std::clamp(read(StickRows[i].key,StickRows[i].fallback),StickRows[i].minimum,StickRows[i].maximum);
        stickWideZone=read("stick-wide-zone",1)!=0;
        const int savedDamageMode=read(DamageNumberSettingKey,0);
        damageNumberMode=savedDamageMode>=0&&savedDamageMode<int(DamageNumberMode::Count)?
            DamageNumberMode(savedDamageMode):DamageNumberMode::All;
    }

    void SaveSetting(const char* name,int value){
        m2::android::JavaCall java(activity);
        if(java.type){
            const auto method=java.env->GetMethodID(java.type,"saveGameSetting","(Ljava/lang/String;I)V");
            if(method){
                const auto key=java.env->NewStringUTF(name);
                if(key){
                    java.env->CallVoidMethod(activity->clazz,method,key,value);
                    java.env->DeleteLocalRef(key);
                }
            }
            java.Result("saveGameSetting");
        }
    }

    void ChangeSetting(unsigned index,int delta){
        const auto& row=SettingsRows[index];
        int& current=settingsValues[index];
        const int value=std::clamp(current+delta,row.minimum,row.maximum);
        if(value==current)return;
        current=value;
        if(index==unsigned(Setting::Camera))camera.SetSensitivity(value/100.f);
        SaveSetting(row.key,value);
        Report();WorldReport();
    }

    static Rect SettingsControl(int control){
        if(control==GeneralTabControl)return {258,150,140,42};
        if(control==StickTabControl)return {404,150,140,42};
        if(control>=FirstStickControl&&control<StickZoneControl){
            const int index=control-FirstStickControl;
            return {index%2?704.f:524.f,214.f+(index/2)*50.f,62,46};
        }
        if(control==StickZoneControl)return {524,364,242,46};
        if(control==StickResetControl)return {524,414,242,46};
        if(control==CloseSettingsControl)return {732,148,56,46};
        if(control==WalkSettingsControl)return {258,677,246,52};
        if(control==LeaveSettingsControl)return {520,677,246,52};
        if(control>=HandSettingsControl&&control<=CombatAimSettingsControl)
            return {524,414.f+(control-HandSettingsControl)*50.f,242,46};
        const int index=control-FirstSettingControl;
        return {index%2?704.f:524.f,214.f+(index/2)*50.f,62,46};
    }

    void CloseSettings(){settingsOpen=false;settingsPressed=-1;settingsPage=0;}
    void ChangeStickSetting(unsigned index,int delta){
        const auto& row=StickRows[index];
        const int value=std::clamp(stickValues[index]+delta,row.minimum,row.maximum);
        if(value==stickValues[index])return;
        stickValues[index]=value;SaveSetting(row.key,value);
    }
    void ActivateStickSettings(int control){
        CancelMobileControls();
        if(control==StickZoneControl){stickWideZone=!stickWideZone;SaveSetting("stick-wide-zone",stickWideZone?1:0);}
        else if(control==StickResetControl){
            for(unsigned i=0;i<StickRows.size();++i){stickValues[i]=StickRows[i].fallback;SaveSetting(StickRows[i].key,stickValues[i]);}
            stickWideZone=true;SaveSetting("stick-wide-zone",1);
        }else{
            const int index=control-FirstStickControl;
            ChangeStickSetting(unsigned(index/2),index%2?10:-10);
        }
        Report();WorldReport();
    }
    std::vector<int> VisibleSettingsControls()const{
        std::vector<int> list{GeneralTabControl,StickTabControl,CloseSettingsControl};
        if(settingsPage==1){
            for(int c=FirstStickControl;c<=StickResetControl;++c)list.push_back(c);
            list.push_back(WalkSettingsControl);list.push_back(LeaveSettingsControl);
        }else for(int i=1;i<SettingsControlCount;++i)list.push_back(i);
        return list;
    }

    void OpenSettings(){
        if(game.GetState()!=m2::net::GameState::World)return;
        CancelQuestTravel();CancelMobileControls();CancelCombat();CancelOffensiveApproach();
        CancelNpcApproach();CancelLootApproach();StopMovement();
        settingsOpen=true;settingsFocus=FirstSettingControl;
        Report();WorldReport();
    }

    void ActivateSettings(int control){
        if(control==GeneralTabControl||control==StickTabControl){
            settingsPage=control==StickTabControl?1:0;
            settingsFocus=settingsPage?FirstStickControl:FirstSettingControl;
            Report();WorldReport();return;
        }
        if(control>=FirstStickControl&&control<=StickResetControl){ActivateStickSettings(control);return;}
        switch(control){
        case CloseSettingsControl:CloseSettings();break;
        case WalkSettingsControl:ToggleRun();break;
        case LeaveSettingsControl:CloseSettings();OpenWorldMenu();return;
        case HandSettingsControl:
            CancelMobileControls();
            leftHanded=!leftHanded;
            SaveSetting("left-handed-controls",leftHanded?1:0);
            break;
        case HapticSettingsControl:
            combatHaptics=!combatHaptics;
            SaveSetting("combat-haptics",combatHaptics?1:0);
            break;
        case TapMoveSettingsControl:
            tapToMove=!tapToMove;
            SaveSetting("tap-to-move",tapToMove?1:0);
            break;
        case DamageNumbersSettingsControl:
            damageNumberMode=DamageNumberMode((int(damageNumberMode)+1)%int(DamageNumberMode::Count));
            SaveSetting(DamageNumberSettingKey,int(damageNumberMode));
            break;
        case CombatAimSettingsControl:
            combatAimAssist=!combatAimAssist;
            SaveSetting(CombatAimSettingKey,combatAimAssist?1:0);
            break;
        default:{
            const int index=control-FirstSettingControl;
            ChangeSetting(unsigned(index/2),index%2?10:-10);
            return;
        }
        }
        Report();WorldReport();
    }

    void SettingsInput(int action,float x,float y){
        int control=-1;
        for(int i:VisibleSettingsControls())
            if(Inside(SettingsControl(i),x,y)){control=i;break;}
        if(action==AMOTION_EVENT_ACTION_DOWN){settingsPressed=control;return;}
        if(action==AMOTION_EVENT_ACTION_MOVE){if(control!=settingsPressed)settingsPressed=-1;return;}
        const bool activate=action==AMOTION_EVENT_ACTION_UP&&control>=0&&control==settingsPressed;
        settingsPressed=-1;
        if(activate){settingsFocus=control;ActivateSettings(control);}
    }

    void SettingsKey(int key){
        if(key==AKEYCODE_BACK||key==AKEYCODE_BUTTON_B){ActivateSettings(CloseSettingsControl);return;}
        if(key==AKEYCODE_ENTER||key==AKEYCODE_DPAD_CENTER||key==AKEYCODE_BUTTON_A){
            ActivateSettings(settingsFocus);
            return;
        }
        if(settingsPage==1){
            const auto list=VisibleSettingsControls();
            auto at=std::find(list.begin(),list.end(),settingsFocus);
            const int index=at==list.end()?0:int(at-list.begin());
            if(key==AKEYCODE_TAB||key==AKEYCODE_DPAD_DOWN||key==AKEYCODE_DPAD_RIGHT)settingsFocus=list[(index+1)%list.size()];
            else if(key==AKEYCODE_DPAD_UP||key==AKEYCODE_DPAD_LEFT)settingsFocus=list[(index+list.size()-1)%list.size()];
            return;
        }
        if(key==AKEYCODE_TAB){
            settingsFocus=(settingsFocus+1)%SettingsControlCount;
        }else if(key==AKEYCODE_DPAD_DOWN||key==AKEYCODE_DPAD_UP){
            const int direction=key==AKEYCODE_DPAD_DOWN?1:-1;
            constexpr std::array<int,11> rows{{FirstSettingControl,FirstSettingControl+2,
                FirstSettingControl+4,FirstSettingControl+6,HandSettingsControl,HapticSettingsControl,
                TapMoveSettingsControl,DamageNumbersSettingsControl,CombatAimSettingsControl,WalkSettingsControl,CloseSettingsControl}};
            auto current=settingsFocus;
            if(current>=FirstSettingControl)current-=((current-FirstSettingControl)%2);
            if(current==LeaveSettingsControl)current=WalkSettingsControl;
            const int index=int(std::find(rows.begin(),rows.end(),current)-rows.begin());
            settingsFocus=rows[(index+direction+int(rows.size()))%rows.size()];
        }else if(key==AKEYCODE_DPAD_LEFT||key==AKEYCODE_DPAD_RIGHT){
            const bool right=key==AKEYCODE_DPAD_RIGHT;
            if(settingsFocus>=FirstSettingControl){
                const int index=(settingsFocus-FirstSettingControl)/2;
                settingsFocus=FirstSettingControl+2*index+int(right);
                ActivateSettings(settingsFocus);
            }else if(settingsFocus==WalkSettingsControl||settingsFocus==LeaveSettingsControl){
                settingsFocus=right?LeaveSettingsControl:WalkSettingsControl;
            }
        }
    }

    void DrawSettings(d3dlite::Device& dev)const{
        Board(dev,{232,126,560,625});
        Text(dev,"Ajustes",640,180,.96f);
        const auto button=[&](int control,const char* label){
            NpcButton(dev,SettingsControl(control),label,settingsPressed==control||settingsFocus==control);
        };
        button(CloseSettingsControl,"X");
        NpcButton(dev,SettingsControl(GeneralTabControl),"General",settingsPage==0||settingsPressed==GeneralTabControl);
        NpcButton(dev,SettingsControl(StickTabControl),"Joystick",settingsPage==1||settingsPressed==StickTabControl);
        if(settingsPage==1){
            for(unsigned i=0;i<StickRows.size();++i){
                const int minus=FirstStickControl+int(i)*2;
                const auto box=SettingsControl(minus);
                const std::string label=StickRows[i].label;
                Text(dev,label,258+TextWidth(label,.79f)/2,box.y+30,.79f);
                button(minus,"-");button(minus+1,"+");
                Text(dev,std::to_string(stickValues[i])+" %",645,box.y+30,.76f);
            }
            const auto zone=SettingsControl(StickZoneControl);
            const std::string zoneLabel="Zona de agarre";
            Text(dev,zoneLabel,258+TextWidth(zoneLabel,.79f)/2,zone.y+30,.79f);
            button(StickZoneControl,stickWideZone?"Amplia":"Solo el círculo");
            const auto reset=SettingsControl(StickResetControl);
            const std::string resetLabel="Valores iniciales";
            Text(dev,resetLabel,258+TextWidth(resetLabel,.79f)/2,reset.y+30,.79f);
            button(StickResetControl,"Restablecer");
            const std::string hint=stickWideZone?"Toca en cualquier punto de la zona marcada para mover al personaje.":
                                                 "Solo el círculo del joystick mueve al personaje.";
            const auto lines=WrapNpcText(hint,500,.6f);
            for(unsigned n=0;n<lines.size()&&n<3;++n)Text(dev,lines[n],512,500+n*24,.6f,0xffd8cba8);
            DrawStickPreview(dev);
            button(WalkSettingsControl,runMode?"Caminar":"Correr");
            button(LeaveSettingsControl,"Volver");
            return;
        }
        for(unsigned i=0;i<SettingsRows.size();++i){
            const int minus=FirstSettingControl+int(i)*2;
            const auto box=SettingsControl(minus);
            const std::string label=SettingsRows[i].label;
            Text(dev,label,258+TextWidth(label,.79f)/2,box.y+30,.79f);
            button(minus,"-");button(minus+1,"+");
            const std::string value=settingsValues[i]==0?"Silencio":std::to_string(settingsValues[i])+" %";
            Text(dev,value,645,box.y+30,.76f);
        }
        const auto toggle=[&](int control,const std::string& label,const char* value){
            const auto box=SettingsControl(control);
            Text(dev,label,258+TextWidth(label,.79f)/2,box.y+30,.79f);
            button(control,value);
        };
        toggle(HandSettingsControl,"Controles táctiles",leftHanded?"Modo zurdo":"Modo diestro");
        toggle(HapticSettingsControl,"Vibración de combate",combatHaptics?"Activada":"Desactivada");
        toggle(TapMoveSettingsControl,"Mover al tocar el suelo",tapToMove?"Activado":"Desactivado");
        constexpr std::array<const char*,3> damageChoices{"Todos","Críticos y daño recibido","Ocultos"};
        toggle(DamageNumbersSettingsControl,"Números de daño",damageChoices[unsigned(damageNumberMode)]);
        toggle(CombatAimSettingsControl,"Giro asistido al atacar",combatAimAssist?"Activado":"Desactivado");
        button(WalkSettingsControl,runMode?"Caminar":"Correr");
        button(LeaveSettingsControl,"Volver");
    }

    void SettingsDiagnostics(std::ostringstream& json)const{
        const auto emit=[&](const std::string& name,int control){
            Rect r=settingsOpen?SettingsControl(control):Rect{};
            if(control==LeaveSettingsControl&&WorldTransferView())r=worldBack;
            json<<",\""<<name<<"\":["<<originX+r.x*scale<<','<<originY+r.y*scale<<','
                <<r.w*scale<<','<<r.h*scale<<']';
        };
        emit("settings_close",CloseSettingsControl);
        emit("world_run_toggle",WalkSettingsControl);
        emit("world_back",LeaveSettingsControl);
        emit("settings_hand_toggle",HandSettingsControl);
        emit("settings_haptic_toggle",HapticSettingsControl);
        emit("settings_tap_move_toggle",TapMoveSettingsControl);
        emit("settings_damage_numbers",DamageNumbersSettingsControl);
        emit("settings_combat_aim_toggle",CombatAimSettingsControl);
        for(unsigned i=0;i<SettingsRows.size();++i){
            const std::string key=SettingsRows[i].diagnostic;
            emit(key+"_minus",FirstSettingControl+int(i)*2);
            emit(key+"_plus",FirstSettingControl+int(i)*2+1);
        }
        emit("settings_tab_general",GeneralTabControl);
        emit("settings_tab_stick",StickTabControl);
        for(unsigned i=0;i<StickRows.size();++i){
            const std::string key=StickRows[i].diagnostic;
            emit(key+"_minus",FirstStickControl+int(i)*2);
            emit(key+"_plus",FirstStickControl+int(i)*2+1);
        }
        emit("settings_stick_zone",StickZoneControl);
        emit("settings_stick_reset",StickResetControl);
        json<<",\"settings_page\":"<<settingsPage<<",\"stick_size_percent\":"<<stickValues[0]<<",\"stick_offset_x_percent\":"<<stickValues[1]
            <<",\"stick_offset_y_percent\":"<<stickValues[2]<<",\"stick_wide_zone\":"<<(stickWideZone?"true":"false");
        json<<",\"music_volume_percent\":"<<SettingValue(Setting::Music)
            <<",\"effects_volume_percent\":"<<SettingValue(Setting::Effects)
            <<",\"camera_sensitivity_percent\":"<<SettingValue(Setting::Camera)
            <<",\"left_handed_controls\":"<<(leftHanded?"true":"false")
            <<",\"combat_haptics\":"<<(combatHaptics?"true":"false")
            <<",\"tap_to_move\":"<<(tapToMove?"true":"false")
            <<",\"combat_aim_assist\":"<<(combatAimAssist?"true":"false")
            <<",\"damage_number_mode\":"<<int(damageNumberMode);
    }

