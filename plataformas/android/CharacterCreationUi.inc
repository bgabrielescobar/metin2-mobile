    static constexpr Rect createRosterButton{-4000,-4000,0,0};
    static constexpr int CreationNameLimit=64;
    static constexpr std::array<const char*,4> CreationClasses{"Guerrero","Ninja","Sura","Chamán"};
    static constexpr std::array<const char*,3> CreationEmpires{"Shinsoo","Chunjo","Jinno"};
    enum CreationControl {CreationBack=1,CreationName,CreationFirstClass,CreationSex=7,CreationEmpire,CreationSubmit,
                          CreationPrevClass,CreationNextClass,CreationFemale,CreationLast=CreationFemale};
    static constexpr std::array<const char*,4> CreationDescriptions{{
        "Maestro del combate cuerpo a cuerpo. Resiste mucho daño y lucha con espadas y armas de dos manos.",
        "Ágil y letal. Ataca muy rápido con dagas o desde lejos con el arco.",
        "Guerrero de magia oscura. Combina la espada con hechizos que debilitan al enemigo.",
        "Místico y sanador. Protege al grupo con bendiciones y ataca con campanas y abanicos."}};
    // Starting VIT/INT/STR/DEX of each class.
    static constexpr std::array<std::array<unsigned,4>,4> CreationStats{{{4,3,6,3},{3,3,4,6},{3,5,5,3},{4,6,3,3}}};
    bool creationOpen=false,creationPending=false,creationChoosingEmpire=false,createRosterPressed=false;
    bool creationFemale=false;
    unsigned creationClass=0,creationEmpire=1;
    int creationSlot=-1,creationPressed=0,creationFocus=CreationName;
    unsigned creationPreviewRace=8;
    RosterPreview creationPreview;
    std::string creationName,creationMessage;

    int FreeCreationSlot()const{
        const auto& slots=game.Characters();
        const auto free=std::find_if(slots.begin(),slots.end(),[](const auto& character){return !character.id;});
        return free==slots.end()?-1:int(free-slots.begin());
    }
    static unsigned CreationRace(unsigned job,bool female){
        constexpr unsigned rows[4][2]={{0,4},{5,1},{2,6},{7,3}};
        return rows[job][female?1:0];
    }
    bool CanChooseCreationEmpire()const{
        return std::none_of(game.Characters().begin(),game.Characters().end(),[](const auto& slot){return slot.id!=0;});
    }
    void ResetCharacterCreation(){
        creationOpen=creationPending=creationChoosingEmpire=createRosterPressed=false;
        creationPressed=0;
        creationPreview.view.Destroy();
        creationPreviewRace=8;
        creationName.clear();creationMessage.clear();
        if(editing==m2::input::Field::CharacterName){
            editing=m2::input::Field::None;
            m2::input::Clear(activity);
        }
    }
    void OpenCharacterCreation(){
        if(game.GetState()!=m2::net::GameState::Roster||EntryBusy()||FreeCreationSlot()<0)return;
        ResetCharacterCreation();
        creationOpen=true;
        creationClass=1;creationFemale=false;creationEmpire=std::max(1u,unsigned(game.Empire()));creationFocus=CreationName;
        Report();
    }
    void QueueCharacterCreation(){
        if(game.CreateCharacter(static_cast<std::uint8_t>(creationSlot),creationName,
                                static_cast<std::uint16_t>(CreationRace(creationClass,creationFemale)))){
            creationPending=true;creationMessage="Creando personaje...";
        }else{
            creationPending=false;creationMessage="No se pudo solicitar la creación.";
        }
    }
    void SubmitCharacterCreation(){
        if(!creationOpen||creationPending||game.GetState()!=m2::net::GameState::Roster)return;
        if(creationName.size()<2||creationName.size()>CreationNameLimit||
           !std::all_of(creationName.begin(),creationName.end(),[](unsigned char c){
               return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9');
           })){
            creationMessage="Escribe de 2 a 64 letras o números.";
            return;
        }
        creationSlot=FreeCreationSlot();
        if(creationSlot<0){creationMessage="No hay espacios libres.";return;}
        // Empty accounts receive a random suggestion, not a persisted empire.
        if(CanChooseCreationEmpire()){
            if(!game.ChooseEmpire(static_cast<std::uint8_t>(creationEmpire))){
                creationMessage="No se pudo elegir el reino.";return;
            }
            creationPending=creationChoosingEmpire=true;
            creationMessage="Eligiendo reino...";
        }else QueueCharacterCreation();
    }
    void SyncCharacterCreation(){
        if(!creationOpen||!creationPending||game.GetState()==m2::net::GameState::ManagingCharacter)return;
        creationPending=false;
        if(game.GetState()!=m2::net::GameState::Roster){
            creationMessage=game.Message();return;
        }
        if(creationChoosingEmpire){
            creationChoosingEmpire=false;
            if(game.Code()=="EMPIRE_SELECTED"&&game.Empire()==creationEmpire)QueueCharacterCreation();
            else creationMessage=game.Message();
            return;
        }
        if(game.Code()=="CHARACTER_CREATED"&&creationSlot>=0&&game.Characters()[creationSlot].id){
            const auto created=creationSlot;
            ResetCharacterCreation();
            PrepareRosterLayout();
            previousPreviewSlot=-1;
            selectedSlot=created;focus=created;
            selectionStarted=selectionChanged=PresentationClock::now();
            GameReport();Report();
        }else creationMessage=game.Message();
    }
    float CreationTop()const{
        const float keyboardTop=imeVisible&&scale>0?(height-imeBottom-originY)/scale:768.f;
        return std::clamp(keyboardTop-168.f,20.f,135.f);
    }
    // Board of createcharacterwindow.py (208x329), scaled for touch.
    Rect CreationBoard()const{
        float left=0,top=0,width=1024;
        if(scale>0){const auto safe=HudSafeArea();left=(safe[0]-originX)/scale;top=(safe[1]-originY)/scale;width=(safe[2]-safe[0])/scale;}
        constexpr float s=1.45f;
        float by=top+172;
        if(imeVisible&&scale>0){
            // Keep the name field above the keyboard.
            const float keyboardTop=(height-imeBottom-originY)/scale;
            by=std::min(by,keyboardTop-12-(216+26)*s);
        }
        return {left+width*65.f/800.f,by,208*s,329*s};
    }
    Rect CharacterCreationBox(int control)const{
        const auto b=CreationBoard();constexpr float s=1.45f;
        const auto at=[&](float x,float y,float w,float h){return Rect{b.x+x*s,b.y+y*s,w*s,h*s};};
        switch(control){
        case CreationName:return at(60,212,135,26);
        case CreationSex:return at(60,245,64,21);
        case CreationFemale:return at(130,245,64,21);
        case CreationEmpire:return at(60,271,134,21);
        case CreationSubmit:return at(11,296,88,21);
        case CreationBack:return at(109,296,88,21);
        case CreationPrevClass:case CreationNextClass:{
            float left=0,top=0,width=1024,height=768;
            if(scale>0){const auto safe=HudSafeArea();left=(safe[0]-originX)/scale;top=(safe[1]-originY)/scale;width=(safe[2]-safe[0])/scale;height=(safe[3]-safe[1])/scale;}
            const float ay=top+height*505.f/600.f;
            return control==CreationPrevClass?Rect{left+width*(450.f-66.f)/800.f,ay,192,43}:Rect{left+width*(580.f-22.f)/800.f,ay,192,43};
        }
        default:return {};
        }
    }
    bool CreationControlEnabled(int control)const{
        if(creationPending)return false;
        if(control==CreationBack)return !imeVisible;
        if(game.GetState()!=m2::net::GameState::Roster)return false;
        if(imeVisible)return control==CreationName;
        if(control>=CreationFirstClass&&control<CreationSex)return false;
        return control!=CreationEmpire||CanChooseCreationEmpire();
    }
    void ActivateCharacterCreation(int control){
        if(!CreationControlEnabled(control))return;
        creationMessage.clear();
        if(control==CreationBack)ResetCharacterCreation();
        else if(control==CreationName){
            if(m2::input::Show(activity,m2::input::Field::CharacterName,creationName,false,CreationNameLimit))
                editing=m2::input::Field::CharacterName;
        }else if(control==CreationSex)creationFemale=false;
        else if(control==CreationFemale)creationFemale=true;
        else if(control==CreationPrevClass)creationClass=(creationClass+3)%4;
        else if(control==CreationNextClass)creationClass=(creationClass+1)%4;
        else if(control==CreationEmpire)creationEmpire=creationEmpire%3+1;
        else if(control==CreationSubmit)SubmitCharacterCreation();
        else creationClass=unsigned(control-CreationFirstClass);
        Report();
    }
    void CharacterCreationTouch(int action,float x,float y){
        int hit=0;
        for(int i=CreationBack;i<=CreationLast;++i){
            if(CreationControlEnabled(i)&&Inside(CharacterCreationBox(i),x,y)){hit=i;break;}
        }
        if(action==AMOTION_EVENT_ACTION_DOWN)creationPressed=hit;
        else if(action==AMOTION_EVENT_ACTION_MOVE){if(hit!=creationPressed)creationPressed=0;}
        else{
            const int pressed=creationPressed;creationPressed=0;
            if(action==AMOTION_EVENT_ACTION_UP&&hit&&hit==pressed){creationFocus=hit;ActivateCharacterCreation(hit);}
        }
    }
    void CharacterCreationKey(int key){
        if(key==AKEYCODE_BUTTON_B){if(!creationPending)ResetCharacterCreation();return;}
        if(key==AKEYCODE_ENTER||key==AKEYCODE_BUTTON_A||key==AKEYCODE_DPAD_CENTER){
            ActivateCharacterCreation(creationFocus);return;
        }
        int direction=0;
        if(key==AKEYCODE_TAB||key==AKEYCODE_DPAD_DOWN||key==AKEYCODE_DPAD_RIGHT)direction=1;
        else if(key==AKEYCODE_DPAD_UP||key==AKEYCODE_DPAD_LEFT)direction=-1;
        if(!direction)return;
        static constexpr int order[]={CreationName,CreationSex,CreationFemale,CreationEmpire,
                                     CreationSubmit,CreationBack,CreationPrevClass,CreationNextClass};
        const int count=int(std::size(order));
        int pos=0;
        while(pos<count&&order[pos]!=creationFocus)++pos;
        for(int i=0;i<count;++i){
            pos=(pos+direction+count)%count;
            creationFocus=order[pos];
            if(CreationControlEnabled(creationFocus))break;
        }
        Report();
    }
    void CreationDiagnostics(std::ostringstream& out)const{
        out<<",\"creation_open\":"<<(creationOpen?"true":"false");
        if(!creationOpen)return;
        out<<",\"creation_race\":"<<CreationRace(creationClass,creationFemale)
           <<",\"creation_empire\":"<<creationEmpire<<",\"creation_focus\":"<<creationFocus
           <<",\"creation_length\":"<<creationName.size();
        const auto box=[&](const char* key,int id){
            const auto b=CharacterCreationBox(id);
            out<<",\"create_"<<key<<"\":["<<originX+b.x*scale<<','<<originY+b.y*scale
               <<','<<b.w*scale<<','<<b.h*scale<<']';
        };
        box("name",CreationName);box("male",CreationSex);box("female",CreationFemale);
        box("empire",CreationEmpire);box("submit",CreationSubmit);box("cancel",CreationBack);
        box("prev",CreationPrevClass);box("next",CreationNextClass);
    }
    void DrawCharacterCreation(d3dlite::Device& dev){
        const auto b=CreationBoard();constexpr float s=1.45f;
        const auto at=[&](float x,float y,float w,float h){return Rect{b.x+x*s,b.y+y*s,w*s,h*s};};
        const auto label=[&](const std::string& text,float x,float y){
            Text(dev,text,b.x+x*s+TextWidth(text,.62f)/2,b.y+y*s+12*s,.62f,0xffe5cb9b);
        };
        const auto pressed=[&](int control){return creationPressed==control||creationFocus==control;};
        const auto race=CreationRace(creationClass,creationFemale);
        if(!imeVisible){
            if(const auto* art=FindSprite(ClassKey(creationClass)))Blit(dev,*art,{b.x-24,b.y-160,282,161});
            if(creationPreviewRace!=race){
                creationPreview.view.Destroy();
                creationPreviewRace=race;
                m2::net::GameCharacter character;character.job=static_cast<std::uint8_t>(race);
                LoadRosterPreview(creationPreview,character);
            }
            float left=0,width=1024,top=0;
            if(scale>0){const auto safe=HudSafeArea();left=(safe[0]-originX)/scale;top=(safe[1]-originY)/scale;width=(safe[2]-safe[0])/scale;}
            DrawRosterModel(dev,creationPreview,left+width*.66f,top+612,420,420,1.f,Seconds(selectionStarted));
        }
        ThinBoard(dev,b);
        // Class description (text_board).
        const Sprite solid{{0,1,1},0,0,1,1};
        const auto text=at(8,10,189,122);
        Blit(dev,solid,text,0xb0000000);
        Blit(dev,solid,{text.x,text.y,text.w,1},0xff8c7a5c);Blit(dev,solid,{text.x,text.y+text.h-1,text.w,1},0xff8c7a5c);
        Blit(dev,solid,{text.x,text.y,1,text.h},0xff8c7a5c);Blit(dev,solid,{text.x+text.w-1,text.y,1,text.h},0xff8c7a5c);
        Text(dev,CreationClasses[creationClass],text.x+text.w/2,text.y+30,.78f,0xfff5d790);
        const auto lines=WrapNpcText(CreationDescriptions[creationClass],text.w-20,.56f);
        for(unsigned n=0;n<lines.size()&&n<5;++n)Text(dev,lines[n],text.x+text.w/2,text.y+58+n*22,.56f,0xffe8dcc4);
        // Starting stats.
        const std::array<std::pair<const char*,const char*>,4> rows{{{"Vit","gauge_red"},{"Int","gauge_blue"},{"Fue","gauge_pink"},{"Des","gauge_purple"}}};
        for(unsigned i=0;i<4;++i){
            const float y=138+19.f*i;
            label(rows[i].first,15,y);
            OriginalGauge(dev,at(45,y+4,110,7),CreationStats[creationClass][i]/6.f,rows[i].second);
            ParamSlot(dev,"00",at(160,y-1,34,16),std::to_string(CreationStats[creationClass][i]));
        }
        // Name.
        label("Nombre",15,216);
        const auto name=CharacterCreationBox(CreationName);
        if(const auto* slot=FindSprite("param_slot_04"))Blit(dev,*slot,name,pressed(CreationName)?0xffffe0a0:0xffffffff);
        const std::string shown=creationName.empty()?"Toca para escribir":creationName;
        const float size=std::min(.66f,(name.w-12)/std::max(1.f,TextWidth(shown)));
        Text(dev,shown,name.x+name.w/2,name.y+name.h/2+8.5f*size,size,creationName.empty()?0xffa89a80:0xffffffff);
        if(imeVisible)return;
        // Gender and empire.
        label("Sexo",15,247);
        OriginalButton(dev,"middle",CharacterCreationBox(CreationSex),"Hombre",!creationFemale||creationPressed==CreationSex);
        OriginalButton(dev,"middle",CharacterCreationBox(CreationFemale),"Mujer",creationFemale||creationPressed==CreationFemale);
        label("Reino",15,273);
        if(CanChooseCreationEmpire())PillButton(dev,CharacterCreationBox(CreationEmpire),CreationEmpires[creationEmpire-1],pressed(CreationEmpire));
        else ParamSlot(dev,"04",CharacterCreationBox(CreationEmpire),CreationEmpires[std::clamp(int(game.Empire()),1,3)-1]);
        OriginalButton(dev,"large",CharacterCreationBox(CreationSubmit),creationPending?"Creando...":"Crear",pressed(CreationSubmit),CreationControlEnabled(CreationSubmit));
        OriginalButton(dev,"large",CharacterCreationBox(CreationBack),"Cancelar",pressed(CreationBack),CreationControlEnabled(CreationBack));
        DrawSprite(dev,creationPressed==CreationPrevClass?"select_prev_down":"select_prev",CharacterCreationBox(CreationPrevClass));
        DrawSprite(dev,creationPressed==CreationNextClass?"select_next_down":"select_next",CharacterCreationBox(CreationNextClass));
        if(!creationPending&&CreationControlEnabled(creationFocus)){
            const auto marker=CharacterCreationBox(creationFocus);
            Blit(dev,solid,{marker.x+3,marker.y+marker.h+1,marker.w-6,2},0xffedcd8c);
        }
        if(!creationMessage.empty())Text(dev,creationMessage,b.x+b.w/2,b.y+b.h+26,.64f,0xffffbd8d);
    }
