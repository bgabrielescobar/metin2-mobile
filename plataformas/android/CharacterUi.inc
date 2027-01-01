    bool characterOpen=false,characterMenuPressed=false;
    int characterPressed=-1,characterFocus=-1;

    // Shared frame for Estado, Habilidades and Misiones.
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
        UiPanel(dev,r,20);
        const bool pressed[]={pressedState,pressedSkills,pressedQuests};
        const char* names[]={"Estado","Habilidades","Misiones"};
        constexpr unsigned marks[]={5,3,6};
        for(unsigned i=0;i<3;++i){
            const auto box=MenuTabRect(i);
            EnamelBar(dev,box,pressed[i]?Enamel::Red:active==i?Enamel::Active:Enamel::Bronze);
            const float size=.72f;
            const float x=box.x+(box.w-TextWidth(names[i],size)-38)/2;
            Insignia(dev,{x,box.y+9,30,30},marks[i]);
            Text(dev,names[i],x+38+TextWidth(names[i],size)/2,box.y+30,size,
                 active==i?0xfffff3d0:0xffe9d8b9);
        }
        RoundButton(dev,MenuCloseRect(),"X",pressedClose);
        Ornament(dev,r.x+r.w/2,r.y+76,496);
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
        // Identity and experience. The portrait uses the selected race's live art.
        JadePanel(dev,{r.x+22,r.y+89,314,106},true);
        const Rect portrait{r.x+31,r.y+96,92,92};
        Medal(dev,portrait,0);
        if(world.race<8)ControlDisc(dev,sprites.at("face"+std::to_string(world.race)),
                                  {portrait.x+15,portrait.y+15,62,62},0xffffffff);
        constexpr std::array<const char*,8> classes{{"Guerrero","Ninja","Sura","Chamán","Guerrera","Ninja","Sura","Chamán"}};
        left(world.name,r.x+131,r.y+121,std::min(.88f,192.f/std::max(1.f,TextWidth(world.name))),0xffffe6ab);
        left(std::string(world.race<8?classes[world.race]:"")+" · Nivel "+std::to_string(hud.level),r.x+131,r.y+148,.61f,0xffa7e7d2);
        const Rect exp{r.x+128,r.y+157,194,24};
        JewelGauge(dev,exp,Resource::Experience,hud.experienceFill);
        std::ostringstream percent;percent.setf(std::ios::fixed);percent.precision(2);percent<<hud.experienceFill*100;
        HudValueText(dev,"EXP "+percent.str()+"%",exp,.49f);

        const auto available=points[m2::net::UnspentAttributePoint];
        left("Atributos",r.x+29,r.y+228,.73f,0xffffd58f);
        EnamelBar(dev,{r.x+167,r.y+201,166,36},available>0?Enamel::Active:Enamel::Field);
        Text(dev,"Puntos libres  "+std::to_string(available),r.x+250,r.y+225,.58f,available>0?0xffffedc3:0xffbcb49f);
        constexpr std::array<const char*,4> attributeLabels{"Vitalidad","Inteligencia","Fuerza","Destreza"};
        constexpr std::array<const char*,4> attributeShort{"VIT","INT","STR","DEX"};
        constexpr unsigned marks[]={0,1,3,4};
        const bool enabled=game.CanUpgradeAttribute();
        for(int i=0;i<4;++i){
            const auto plus=CharacterControlRect(i);
            const float y=plus.y;
            EnamelBar(dev,{r.x+24,y,308,50},Enamel::Field);
            Insignia(dev,{r.x+37,y+9,32,32},marks[i]);
            left(attributeLabels[i],r.x+78,y+24,.64f,0xfff0e2c4);
            left(attributeShort[i],r.x+78,y+42,.45f,0xffb7996b);
            const auto value=std::to_string(points[m2::net::CharacterAttributePoints[i]]);
            Text(dev,value,r.x+230,y+32,.8f,0xffffe6b0);
            const bool highlight=enabled&&(characterPressed==i||characterFocus==i);
            EnamelBar(dev,{plus.x+3,y+5,42,40},highlight?Enamel::Red:enabled?Enamel::Active:Enamel::Bronze,
                      enabled?0xffffffff:0xff858585);
            Insignia(dev,{plus.x+11,y+12,26,26},7,enabled?0xffffffff:0xffa7a7a7);
        }
        using m2::net::AttributeUpgrade;
        const auto status=game.AttributeUpgradeState();
        const char* statusText=status==AttributeUpgrade::Pending?"Esperando confirmación...":
            status==AttributeUpgrade::Unconfirmed?"El servidor no confirmó la mejora":status==AttributeUpgrade::Confirmed?"Punto asignado":"Límite base de atributo  250";
        EnamelBar(dev,{r.x+25,r.y+491,308,37},Enamel::Field);
        Text(dev,statusText,r.x+178,r.y+516,std::min(.57f,300.f/std::max(1.f,TextWidth(statusText))),0xffe0ceae);

        const Rect card{r.x+350,r.y+89,328,440};
        JadePanel(dev,card,true);
        Text(dev,"Estado de combate",card.x+164,card.y+34,.78f,0xffffd28a);
        Ornament(dev,card.x+164,card.y+50,242);
        const auto joined=[&](unsigned current,unsigned maximum){return std::to_string(points[current])+" / "+std::to_string(points[maximum]);};
        for(unsigned i=0;i<2;++i){
            const unsigned p=5+i*2;
            const Rect gauge{card.x+17,card.y+63+i*39.f,294,34};
            JewelGauge(dev,gauge,i?Resource::Mana:Resource::Life,points[p+1]>0?double(points[p])/points[p+1]:0.);
            HudValueText(dev,(i?"Maná  ":"Vida  ")+joined(p,p+1),gauge,.62f);
        }
        const std::array<std::pair<const char*,std::string>,7> stats{{
            {"Grado de ataque",std::to_string(points[18])},
            {"Defensa",std::to_string(std::int64_t(points[16])+points[20])},{"Vel. movimiento",std::to_string(points[19])},
            {"Vel. ataque",std::to_string(points[17])},{"Vel. magia",std::to_string(points[21])},
            {"Ataque mágico",std::to_string(points[22])},{"Defensa mágica",std::to_string(points[23])}}};
        for(unsigned i=0;i<stats.size();++i){
            const float y=card.y+145+i*38.f;
            if(i%2==0)Blit(dev,Jade(560,450,448,84),{card.x+14,y,300,37},0x90ffffff);
            left(stats[i].first,card.x+29,y+25,.64f,0xffe0d3b9);
            const auto& value=stats[i].second;
            const float size=std::min(.7f,85.f/std::max(1.f,TextWidth(value)));
            Text(dev,value,card.x+297-TextWidth(value,size)/2,y+25,size,0xff9eead4);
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
