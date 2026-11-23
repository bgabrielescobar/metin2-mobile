    bool characterOpen=false,characterMenuPressed=false;
    int characterPressed=-1,characterFocus=-1;

    // One "Personaje" button opens a 700x560 window with two tabs:
    // Estado (attributes and stats) and Habilidades (skills).
    Rect CharacterButtonRect()const {return SkillsButtonRect();}
    Rect MenuWindowRect()const {
        const auto safe=HudSafeArea();
        float cx=512,cy=384;
        if(scale>0){cx=((safe[0]+safe[2])/2-originX)/scale;cy=((safe[1]+safe[3])/2-originY)/scale;}
        return {cx-350,cy-280,700,560};
    }
    Rect CharacterPanelRect()const {return MenuWindowRect();}
    Rect MenuTabRect(unsigned tab)const {
        const auto r=MenuWindowRect();
        return tab==0?Rect{r.x+24,r.y+16,172,48}:tab==1?Rect{r.x+204,r.y+16,196,48}:Rect{r.x+408,r.y+16,172,48};
    }
    Rect MenuCloseRect()const {const auto r=MenuWindowRect();return {r.x+r.w-66,r.y+14,52,52};}
    Rect CharacterControlRect(int id)const {
        const auto r=MenuWindowRect();
        if(id==4)return MenuCloseRect();
        if(id==5)return MenuTabRect(2);
        if(id==6)return MenuTabRect(0);
        if(id==7)return MenuTabRect(1);
        return {r.x+272,r.y+246+id*58.f,50,50};
    }
    void DrawMenuTabs(d3dlite::Device& dev,unsigned active,bool pressedState,bool pressedSkills,bool pressedClose,bool pressedQuests=false)const{
        const auto r=MenuWindowRect();
        const Sprite solid{{0,1,1},0,0,1,1};
        UiPanel(dev,r,20);
        TabButton(dev,MenuTabRect(0),"Estado",pressedState,active==0,true,.74f);
        TabButton(dev,MenuTabRect(1),"Habilidades",pressedSkills,active==1,true,.74f);
        TabButton(dev,MenuTabRect(2),"Misiones",pressedQuests,active==2,true,.74f);
        RoundButton(dev,MenuCloseRect(),"X",pressedClose);
        Blit(dev,solid,{r.x+20,r.y+74,r.w-40,1.5f},0x90b39560);
    }
    void OpenCharacter() {
        if(skillsOpen)CloseSkills();
        if(!game.World().pointsReady||DeathModal()||NpcModal()||ItemOverlay()||lootOpen)return;
        CancelMobileControls();
        CancelCombat();
        CancelNpcApproach();
        CancelLootApproach();
        StopMovement();
        characterOpen=true;
        characterFocus=4;
        WorldReport();
        Report();
    }
    void CloseCharacter() {
        characterOpen=false;
        CancelMobileControls();
        WorldReport();
        Report();
    }
    void ActivateCharacterControl(int id) {
        if(id==4){CloseCharacter();return;}
        if(id==5){OpenJournal(true);return;}
        if(id==6)return;
        if(id==7){characterOpen=false;OpenSkills();return;}
        if(id>=0 && id<4){
            game.UpgradeAttribute(static_cast<m2::net::CharacterAttribute>(id));
            WorldReport();
        }
    }
    void CharacterInput(int action,float x,float y) {
        int id=-1;
        if(Inside(CharacterControlRect(4),x,y))id=4;
        else if(Inside(CharacterControlRect(5),x,y))id=5;
        else if(Inside(CharacterControlRect(7),x,y))id=7;
        else if(Inside(CharacterControlRect(6),x,y))id=6;
        else if(game.CanUpgradeAttribute()){
            for(int i=0;i<4;++i)if(Inside(CharacterControlRect(i),x,y)){id=i;break;}
        }
        if(action==AMOTION_EVENT_ACTION_DOWN){characterFocus=-1;characterPressed=id;}
        else if(action==AMOTION_EVENT_ACTION_MOVE){if(id!=characterPressed)characterPressed=-1;}
        else {
            const int pressed=characterPressed;
            characterPressed=-1;
            if(action==AMOTION_EVENT_ACTION_UP&&id==pressed)ActivateCharacterControl(id);
        }
    }
    void CharacterKey(int key) {
        if(key==AKEYCODE_C){CloseCharacter();return;}
        if(key==AKEYCODE_ENTER||key==AKEYCODE_DPAD_CENTER||key==AKEYCODE_BUTTON_A){
            ActivateCharacterControl(characterFocus<0?4:characterFocus);
            return;
        }
        const bool next=key==AKEYCODE_TAB||key==AKEYCODE_DPAD_DOWN;
        const bool previous=key==AKEYCODE_DPAD_UP;
        if(!next&&!previous)return;
        if(!game.CanUpgradeAttribute())characterFocus=characterFocus==4?5:4;
        else if(characterFocus<0)characterFocus=next?0:5;
        else characterFocus=(characterFocus+(next?1:5))%6;
    }
    void DrawCharacter(d3dlite::Device& dev) {
        if(game.World().pointsReady&&!DeathModal()&&!NpcModal()&&!ItemOverlay()&&!lootOpen)
            MenuIconButton(dev,CharacterButtonRect(),"menu_character","Personaje",characterMenuPressed||skillMenuPressed,characterOpen||skillsOpen||journalOpen);
        if(!characterOpen)return;
        const auto& world=game.World();
        const auto& hud=game.PlayerHud();
        const auto& points=world.points;
        const auto r=MenuWindowRect();
        DrawMenuTabs(dev,0,characterPressed==6,characterPressed==7,characterPressed==4,characterPressed==5);
        const auto left=[&](const std::string& text,float x,float baseline,float size,std::uint32_t color=0xffffe9bc){
            Text(dev,text,x+TextWidth(text,size)/2,baseline,size,color);
        };
        // Identity: portrait, name, class and level, EXP.
        const Rect portrait{r.x+28,r.y+90,96,96};
        if(world.race<8)DrawSprite(dev,"face"+std::to_string(world.race),{portrait.x+8,portrait.y+8,80,80});
        DrawSprite(dev,"character_portrait_frame",portrait);
        constexpr std::array<const char*,8> classes{{"Guerrero","Ninja","Sura","Chamán","Guerrera","Ninja","Sura","Chamán"}};
        left(world.name,r.x+138,r.y+120,std::min(.86f,190.f/std::max(1.f,TextWidth(world.name))),0xfffff0d0);
        left(std::string(world.race<8?classes[world.race]:"")+" · Nivel "+std::to_string(hud.level),r.x+138,r.y+150,.62f,0xffe5cb9b);
        if(hudArtReady){
            const Rect exp{r.x+138,r.y+164,192,18};
            HudBar(dev,exp,hud.experienceFill,0xffe6b33a);
            std::ostringstream percent;percent.setf(std::ios::fixed);percent.precision(2);percent<<hud.experienceFill*100;
            HudValueText(dev,"EXP "+percent.str()+"%",exp,.5f);
        }
        // Attributes with large "+" buttons.
        const auto available=points[m2::net::UnspentAttributePoint];
        UiField(dev,{r.x+24,r.y+200,310,34},available>0);
        Text(dev,"Puntos disponibles: "+std::to_string(available),r.x+179,r.y+224,.62f,available>0?0xffffe2a0:0xffd8cba8);
        constexpr std::array<const char*,4> attributeLabels{"Vitalidad","Inteligencia","Fuerza","Destreza"};
        constexpr std::array<const char*,4> attributeShort{"VIT","INT","STR","DEX"};
        const bool enabled=game.CanUpgradeAttribute();
        for(int i=0;i<4;++i){
            const auto plus=CharacterControlRect(i);
            const float rowY=plus.y;
            UiPanel(dev,{r.x+24,rowY,310,50},10,0xa0080605,0x60b39560);
            left(attributeLabels[i],r.x+38,rowY+24,.62f,0xfff0e2c4);
            left(attributeShort[i],r.x+38,rowY+43,.44f,0xffa89a80);
            const std::string value=std::to_string(points[m2::net::CharacterAttributePoints[i]]);
            UiField(dev,{r.x+176,rowY+9,84,32},false);
            Text(dev,value,r.x+218,rowY+33,.72f,0xffffffff);
            RoundButton(dev,plus,"+",characterPressed==i,enabled,characterFocus==i);
        }
        using m2::net::AttributeUpgrade;
        const auto status=game.AttributeUpgradeState();
        const char* statusText=status==AttributeUpgrade::Pending?"Esperando confirmación...":
            status==AttributeUpgrade::Unconfirmed?"El servidor no confirmó la mejora":status==AttributeUpgrade::Confirmed?"Punto asignado":"Límite base: 250";
        left(statusText,r.x+28,r.y+r.h-34,.54f,0xffd8cba8);
        // Stats card.
        const Rect card{r.x+352,r.y+90,324,394};
        UiPanel(dev,card,14,0xc0080605,0x80b39560);
        Text(dev,"Estado del personaje",card.x+card.w/2,card.y+30,.66f,0xfff5d790);
        const auto joined=[&](unsigned current,unsigned maximum){return std::to_string(points[current])+" / "+std::to_string(points[maximum]);};
        const std::array<std::pair<const char*,std::string>,9> stats{{
            {"Vida",joined(5,6)},{"Maná",joined(7,8)},{"Grado de ataque",std::to_string(points[18])},
            {"Defensa",std::to_string(std::int64_t(points[16])+points[20])},{"Vel. movimiento",std::to_string(points[19])},
            {"Vel. ataque",std::to_string(points[17])},{"Vel. magia",std::to_string(points[21])},
            {"Ataque mágico",std::to_string(points[22])},{"Defensa mágica",std::to_string(points[23])}}};
        const Sprite solid{{0,1,1},0,0,1,1};
        for(unsigned i=0;i<stats.size();++i){
            const float y=card.y+46+i*37.f;
            (void)solid;
            left(stats[i].first,card.x+20,y+24,.6f,0xffe5cb9b);
            UiField(dev,{card.x+card.w-142,y+3,124,30},false);
            Text(dev,stats[i].second,card.x+card.w-80,y+24,.6f,0xfffff4dc);
        }
    }
    void CharacterDiagnostics(std::ostringstream& json,bool geometry)const {
        if(geometry){
            const auto write=[&](const std::string& key,Rect r){
                json<<",\""<<key<<"\":["<<originX+r.x*scale<<','<<originY+r.y*scale<<','<<r.w*scale<<','<<r.h*scale<<']';
            };
            write("character_button",CharacterButtonRect());
            write("character_close",CharacterControlRect(4));
            write("character_quests",CharacterControlRect(5));
            write("character_tab_state",CharacterControlRect(6));
            write("character_tab_skills",CharacterControlRect(7));
            const auto tracker=PinnedQuestRect();
            if(tracker.w>0)write("quest_tracker_hud",tracker);
            for(unsigned i=0;i<unsigned(JournalFilter::Count);++i)write("journal_filter_"+std::to_string(i),JournalFilterRect(i));
            if(journalOpen){
                bool firstObjective=true;
                unsigned pinIndex=0;
                VisitJournalActions([&](JournalAction action,Rect r){
                    if(action.control==JournalControl::Objectives&&firstObjective){write("journal_first_objective",r);firstObjective=false;}
                    if(action.control==JournalControl::Back)write("journal_back",r);
                    if(action.control==JournalControl::Pin)write("journal_pin_"+std::to_string(pinIndex++),r);
                });
            }
            for(int i=0;i<4;++i)write("character_plus_"+std::to_string(i),CharacterControlRect(i));
            return;
        }
        const auto& points=game.World().points;
        const auto counts=JournalCounts();
        json<<",\"character_open\":"<<(characterOpen?"true":"false")
            <<",\"journal_open\":"<<(journalOpen?"true":"false")
            <<",\"journal_objectives\":"<<(journalObjectives?"true":"false")
            <<",\"journal_filter\":"<<unsigned(journalFilter)
            <<",\"journal_page\":"<<JournalPage()
            <<",\"quest_count\":"<<counts[0]<<",\"quest_active_count\":"<<counts[1]<<",\"quest_letter_count\":"<<counts[2]
            <<",\"pinned_quest_id\":"<<pinnedQuest<<",\"quest_tracker_visible\":"<<(PinnedQuestRect().w>0?"true":"false")
            <<",\"journal_objective_quest_id\":"<<game.QuestRoute().quest
            <<",\"journal_objective_destinations\":"<<game.QuestRoute().destinations.size()
            <<",\"journal_from_tracker\":"<<(journalFromTracker?"true":"false")
            <<",\"character_upgrade\":"<<int(game.AttributeUpgradeState())
            <<",\"character_stat_points\":"<<points[m2::net::UnspentAttributePoint]<<",\"character_attributes\":[";
        for(unsigned i=0;i<m2::net::CharacterAttributePoints.size();++i){
            if(i)json<<',';
            json<<points[m2::net::CharacterAttributePoints[i]];
        }
        json<<']';
    }
