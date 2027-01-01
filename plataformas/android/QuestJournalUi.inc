    bool journalOpen=false,journalFromCharacter=false,journalObjectives=false;
    unsigned journalPage=0,journalFocus=0;
    unsigned journalListPage=0;
    std::uint16_t pinnedQuest=0;
    bool pinnedQuestObserved=false;
    bool pinnedQuestPressed=false,journalFromTracker=false;
    enum class JournalFilter : std::uint16_t { All, Active, Letters, Count };
    JournalFilter journalFilter=JournalFilter::All;
    enum class JournalControl { None, Close, Filter, Previous, Next, Pin, Letter, Details, Objectives, Go, Back };
    struct JournalAction {
        JournalControl control=JournalControl::None;
        std::uint16_t id=0;
        bool operator==(const JournalAction& rhs)const{return control==rhs.control && id==rhs.id;}
    };
    JournalAction journalPressed;
    static constexpr unsigned QuestsPerPage=5;

    const m2::net::GameQuest* PinnedQuest()const{
        if(!pinnedQuest)return nullptr;
        const auto& entries=game.Quests().entries;
        const auto found=entries.find(pinnedQuest);
        return found!=entries.end()&&found->second.hasInfo?&found->second:nullptr;
    }
    void SyncPinnedQuest(){
        if(!pinnedQuest||game.GetState()!=m2::net::GameState::World)return;
        if(PinnedQuest())pinnedQuestObserved=true;
        else if(pinnedQuestObserved){pinnedQuest=0;pinnedQuestObserved=false;WorldReport();}
    }
    static std::string QuestTitle(std::uint16_t id,const m2::net::GameQuest& quest){
        const auto& title=quest.letterTitle.empty()?quest.title:quest.letterTitle;
        return title.empty()?"Misión "+std::to_string(id):title;
    }
    static std::string QuestProgress(const m2::net::GameQuest& quest,std::chrono::steady_clock::time_point now){
        std::string progress;
        if(!quest.counterName.empty())progress=quest.counterName+" "+std::to_string(quest.counter);
        if(!quest.clockName.empty()&&quest.clockEnd.time_since_epoch().count()){
            const auto remaining=std::max<std::int64_t>(0,std::chrono::duration_cast<std::chrono::seconds>(quest.clockEnd-now).count());
            if(!progress.empty())progress+=" · ";
            progress+=remaining?quest.clockName+" "+std::to_string(remaining/60)+" min "+std::to_string(remaining%60)+" s":"Tiempo agotado";
        }
        return progress;
    }
    Rect PinnedQuestRect()const{
        if(scale<=0||!game.PlayerHud().ready||!WorldToolbarAvailable()||chatOpen||!PinnedQuest())return {};
        const auto top=SkillsButtonRect();
        const auto safe=HudSafeArea();
        const float right=std::min((safe[2]-originX)/scale-12,TargetRect().x-10);
        const float w=std::min(350.f,right-top.x);
        if(w<120)return {};
        const auto* quest=PinnedQuest();
        const bool hasProgress=!quest->counterName.empty()||(!quest->clockName.empty()&&quest->clockEnd.time_since_epoch().count());
        return {top.x,top.y+top.h+8,w,hasProgress?64.f:44.f};
    }
    bool PinnedQuestShortcutAvailable()const{
        return !questTravel&&!game.QuestRoute().token&&PinnedQuestRect().w>0;
    }
    bool HitPinnedQuestShortcut(float x,float y)const{
        return PinnedQuestShortcutAvailable()&&Inside(PinnedQuestRect(),x,y);
    }
    void DrawPinnedQuest(d3dlite::Device& dev){
        const auto box=PinnedQuestRect();
        if(box.w<=0)return;
        const auto& quest=*PinnedQuest();
        ThinBoard(dev,box);
        const bool shortcut=PinnedQuestShortcutAvailable();
        const float buttonWidth=shortcut?(box.w>=232?94.f:32.f):0.f;
        const float textWidth=box.w-34-buttonWidth;
        ChatText(dev,QuestTitle(pinnedQuest,quest),box.x+17,box.y+28,textWidth,0xffffd080);
        const auto progress=QuestProgress(quest,std::chrono::steady_clock::now());
        if(!progress.empty())ChatText(dev,progress,box.x+17,box.y+49,textWidth,0xfff9ebce);
        if(shortcut)NpcButton(dev,{box.x+box.w-buttonWidth-6,box.y+(box.h-34)/2,buttonWidth,34},
                              box.w>=232?"Objetivos":">",pinnedQuestPressed);
    }

    // The 620x470 journal design sits below the window tabs.
    Rect JournalBox(float x,float y,float w,float h)const {
        const auto panel=CharacterPanelRect();
        const float unit=std::min(panel.w/620,(panel.h-74)/470);
        const float left=panel.x+(panel.w-620*unit)/2,top=panel.y+64;
        return {left+x*unit,top+y*unit,w*unit,h*unit};
    }
    int journalTabPressed=-1;
    Rect JournalFilterRect(unsigned index)const{return JournalBox(22+194*index,50,188,44);}
    bool MatchesJournalFilter(const m2::net::GameQuest& quest)const{
        if(journalFilter==JournalFilter::Active)return quest.hasInfo;
        if(journalFilter==JournalFilter::Letters)return !quest.letterTitle.empty();
        return true;
    }
    std::array<unsigned,3> JournalCounts()const{
        const auto& entries=game.Quests().entries;
        std::array<unsigned,3> counts{unsigned(entries.size()),0,0};
        for(const auto& entry:entries){
            if(entry.second.hasInfo)++counts[1];
            if(!entry.second.letterTitle.empty())++counts[2];
        }
        return counts;
    }
    unsigned JournalPages()const {
        const auto count=journalObjectives?game.QuestRoute().destinations.size():JournalCounts()[unsigned(journalFilter)];
        return std::max(1u,unsigned((count+QuestsPerPage-1)/QuestsPerPage));
    }
    unsigned JournalPage()const{return std::min(journalPage,JournalPages()-1);}

    void OpenJournal(bool fromCharacter) {
        if(skillsOpen)CloseSkills();
        if(game.GetState()!=m2::net::GameState::World||DeathModal()||NpcModal()||ItemOverlay()||lootOpen)return;
        CancelQuestTravel();
        OpenJournalPanel(fromCharacter,false);
    }
    void OpenPinnedQuestObjectives(){
        if(PinnedQuestShortcutAvailable()&&game.ListQuestDestinations(pinnedQuest))OpenJournalPanel(false,true);
    }
    void OpenJournalPanel(bool fromCharacter,bool fromTracker){
        CancelMobileControls();
        CancelCombat();
        CancelNpcApproach();
        CancelLootApproach();
        StopMovement();
        characterOpen=false;
        journalFromCharacter=fromCharacter;
        journalFromTracker=fromTracker;
        journalOpen=true;
        journalObjectives=fromTracker;
        journalPage=journalFocus=0;
        journalPressed={};
        WorldReport();
        Report();
    }
    void CloseJournal(bool returnToCharacter) {
        journalOpen=false;
        journalObjectives=false;
        journalFromTracker=false;
        if(!questTravel)game.StopQuestRoute();
        characterOpen=returnToCharacter&&journalFromCharacter;
        journalFromCharacter=false;
        CancelMobileControls();
        if(characterOpen)characterFocus=5;
        WorldReport();
        Report();
    }
    template<typename Visit>
    void VisitJournalEntries(Visit visit)const {
        const unsigned start=JournalPage()*QuestsPerPage;
        unsigned matching=0;
        for(const auto& [id,quest]:game.Quests().entries){
            if(!MatchesJournalFilter(quest))continue;
            if(matching++<start)continue;
            visit(id,quest,104.f+(matching-start-1)*60.f);
            if(matching==start+QuestsPerPage)break;
        }
    }
    template<typename Visit>
    void VisitQuestDestinations(Visit visit)const {
        const auto& choices=game.QuestRoute().destinations;
        for(unsigned row=0;row<QuestsPerPage;++row){
            const auto index=JournalPage()*QuestsPerPage+row;
            if(index>=choices.size())break;
            visit(choices[index],76.f+row*63.f);
        }
    }
    template<typename Visit>
    void VisitJournalActions(Visit visit)const {
        visit(JournalAction{JournalControl::Close},MenuCloseRect());
        if(journalObjectives){
            visit(JournalAction{JournalControl::Back},JournalBox(22,407,115,42));
            if(game.QuestRoute().phase==m2::net::QuestRoutePhase::Choices)
                VisitQuestDestinations([&](const m2::net::QuestDestination& choice,float y){
                    visit(JournalAction{JournalControl::Go,static_cast<std::uint16_t>(choice.index)},JournalBox(454,y+8,142,42));
                });
        }else{
            for(std::uint16_t filter=0;filter<unsigned(JournalFilter::Count);++filter)
                visit(JournalAction{JournalControl::Filter,filter},JournalFilterRect(filter));
            VisitJournalEntries([&](std::uint16_t id,const m2::net::GameQuest& quest,float y){
                if(quest.hasInfo)visit(JournalAction{JournalControl::Pin,id},JournalBox(24,y+8,64,42));
                if(!quest.letterTitle.empty())visit(JournalAction{JournalControl::Letter,id},JournalBox(307,y+8,78,42));
                if(quest.hasInfo){
                    visit(JournalAction{JournalControl::Details,id},JournalBox(391,y+8,95,42));
                    visit(JournalAction{JournalControl::Objectives,id},JournalBox(492,y+8,105,42));
                }
            });
        }
        if(JournalPage()>0)visit(JournalAction{JournalControl::Previous},JournalBox(journalObjectives?145:22,407,124,42));
        if(JournalPage()+1<JournalPages())visit(JournalAction{JournalControl::Next},JournalBox(454,407,144,42));
    }
    void BackFromObjectives(){
        if(journalFromTracker){CloseJournal(false);return;}
        journalObjectives=false;
        journalPage=journalListPage;
        journalFocus=0;
        game.StopQuestRoute();
        WorldReport();
        Report();
    }
    void ActivateJournalAction(JournalAction action) {
        switch(action.control){
            case JournalControl::Close:CloseJournal(false);return;
            case JournalControl::Filter:
                if(journalFilter!=JournalFilter(action.id)){
                    journalFilter=JournalFilter(action.id);
                    journalPage=0;
                }
                break;
            case JournalControl::Previous:journalPage=JournalPage()-1;journalFocus=0;break;
            case JournalControl::Next:journalPage=JournalPage()+1;journalFocus=0;break;
            case JournalControl::Back:BackFromObjectives();return;
            case JournalControl::Pin:{
                const auto& entries=game.Quests().entries;
                const auto found=entries.find(action.id);
                if(found==entries.end()||!found->second.hasInfo)return;
                pinnedQuest=pinnedQuest==action.id?0:action.id;
                pinnedQuestObserved=pinnedQuest!=0;
                break;
            }
            case JournalControl::Objectives:
                if(game.ListQuestDestinations(action.id)){
                    journalListPage=JournalPage();
                    journalObjectives=true;
                    journalPage=journalFocus=0;
                }
                break;
            case JournalControl::Go:{
                const auto& choices=game.QuestRoute().destinations;
                if(action.id<choices.size())StartQuestTravel(choices[action.id]);
                break;
            }
            case JournalControl::Letter:
            case JournalControl::Details:
                if(game.OpenQuest(action.id,action.control==JournalControl::Details))CloseJournal(false);
                return;
            case JournalControl::None:return;
        }
        WorldReport();
        Report();
    }
    void JournalInput(int action,float x,float y) {
        int tab=-1;
        for(int i=0;i<2;++i)if(Inside(MenuTabRect(unsigned(i)),x,y))tab=i;
        if(action==AMOTION_EVENT_ACTION_DOWN)journalTabPressed=tab;
        else if(action==AMOTION_EVENT_ACTION_MOVE){if(tab!=journalTabPressed)journalTabPressed=-1;}
        else{
            const int pressedTab=journalTabPressed;journalTabPressed=-1;
            if(action==AMOTION_EVENT_ACTION_UP&&tab>=0&&tab==pressedTab){
                CloseJournal(false);
                if(tab==0)OpenCharacter();else OpenSkills();
                return;
            }
        }
        if(tab>=0)return;
        JournalAction chosen;
        VisitJournalActions([&](JournalAction candidate,Rect r){if(Inside(r,x,y))chosen=candidate;});
        if(action==AMOTION_EVENT_ACTION_DOWN)journalPressed=chosen;
        else if(action==AMOTION_EVENT_ACTION_MOVE){if(!(journalPressed==chosen))journalPressed={};}
        else {
            const auto pressed=journalPressed;
            journalPressed={};
            if(action==AMOTION_EVENT_ACTION_UP && pressed==chosen)ActivateJournalAction(chosen);
        }
    }
    void JournalKey(int key) {
        if(key==AKEYCODE_F9){CloseJournal(true);return;}
        std::vector<JournalAction> actions;
        VisitJournalActions([&](JournalAction action,Rect){actions.push_back(action);});
        journalFocus=std::min(journalFocus,unsigned(actions.size()-1));
        if(key==AKEYCODE_TAB||key==AKEYCODE_DPAD_DOWN)journalFocus=(journalFocus+1)%actions.size();
        else if(key==AKEYCODE_DPAD_UP)journalFocus=(journalFocus+actions.size()-1)%actions.size();
        else if(key==AKEYCODE_ENTER||key==AKEYCODE_DPAD_CENTER||key==AKEYCODE_BUTTON_A)ActivateJournalAction(actions[journalFocus]);
    }
    void DrawJournal(d3dlite::Device& dev) {
        if(!journalOpen)return;
        const auto panel=CharacterPanelRect();
        const float unit=panel.w/620;
        if(unit<=0)return;
        const auto label=[&](const std::string& value,float x,float y,float w,float font){
            const auto text=JournalBox(x,y,w,0);
            const auto fitted=std::min(font*unit,text.w/std::max(1.f,TextWidth(value)));
            Text(dev,value,text.x+text.w/2,text.y,fitted);
        };
        (void)unit;
        DrawMenuTabs(dev,2,journalTabPressed==0,journalTabPressed==1,journalPressed==JournalAction{JournalControl::Close},false);
        const auto counts=JournalCounts();
        if(!journalObjectives&&!counts[unsigned(journalFilter)]){
            const char* empty[]={"No tienes misiones activas ni cartas.","No tienes misiones activas.","No tienes cartas disponibles."};
            const auto seal=JournalBox(277,132,66,66);
            Medal(dev,seal,0);
            Insignia(dev,JournalBox(291,146,38,38),6);
            label(empty[unsigned(journalFilter)],40,231,540,.78f);
            Ornament(dev,panel.x+panel.w/2,JournalBox(0,254,0,0).y,275);
        }

        const auto now=std::chrono::steady_clock::now();
        if(journalObjectives){
            const auto& state=game.QuestRoute();
            using m2::net::QuestRoutePhase;
            if(!state.title.empty())label(state.title,40,65,540,.65f);
            if(state.phase==QuestRoutePhase::Fetching)label("Buscando objetivos...",40,243,540,.72f);
            if(state.phase==QuestRoutePhase::Failed)label(state.message,30,243,560,.72f);
            if(state.phase==QuestRoutePhase::Choices)VisitQuestDestinations([&](const m2::net::QuestDestination& choice,float y){
                ThinBoard(dev,JournalBox(17,y,586,59));
                DrawSprite(dev,"quest_slot",JournalBox(26,y+10,38,38));
                label(choice.name.empty()?"Objetivo":choice.name,73,y+24,372,.72f);
                const std::string kind=choice.kind==0?"NPC":choice.kind==1?"Monstruos":"Lugar";
                label(kind+" · "+choice.mapName,73,y+45,372,.57f);
            });
        }else VisitJournalEntries([&](std::uint16_t id,const m2::net::GameQuest& quest,float y){
            ThinBoard(dev,JournalBox(17,y,586,55));
            if(!quest.hasInfo)DrawSprite(dev,"quest_letter",JournalBox(26,y+10,38,38));
            label(QuestTitle(id,quest),94,y+24,205,.70f);
            const auto progress=QuestProgress(quest,now);
            if(!progress.empty())label(progress,94,y+45,205,.55f);
        });
        unsigned index=0;
        VisitJournalActions([&](JournalAction action,Rect r){
            const bool selected=journalPressed==action || journalFocus==index;
            ++index;
            switch(action.control){
                case JournalControl::Close:break;
                case JournalControl::Filter:{
                    constexpr const char* names[]={"Todas","Activas","Cartas"};
                    const bool active=unsigned(journalFilter)==action.id;
                    const auto title=std::string(names[action.id])+" ("+std::to_string(counts[action.id])+")";
                    DrawSprite(dev,selected||active?"button_over":"button",r);
                    const auto fitted=std::min(.70f*unit,(r.w-16*unit)/std::max(1.f,TextWidth(title)));
                    Text(dev,title,r.x+r.w/2,r.y+r.h*.68f,fitted,active?0xffffd080:0xfff9ebce);
                    break;
                }
                case JournalControl::Previous:NpcButton(dev,r,"Anterior",selected);break;
                case JournalControl::Next:NpcButton(dev,r,"Siguiente",selected);break;
                case JournalControl::Pin:NpcButton(dev,r,action.id==pinnedQuest?"Quitar":"Fijar",selected);break;
                case JournalControl::Letter:NpcButton(dev,r,"Carta",selected);break;
                case JournalControl::Details:NpcButton(dev,r,"Detalles",selected);break;
                case JournalControl::Objectives:NpcButton(dev,r,"Objetivos",selected);break;
                case JournalControl::Go:NpcButton(dev,r,"Ir al objetivo",selected);break;
                case JournalControl::Back:NpcButton(dev,r,journalFromTracker?"Volver":"Misiones",selected);break;
                case JournalControl::None:break;
            }
        });
        if(JournalPages()>1)label("Página "+std::to_string(JournalPage()+1)+" / "+std::to_string(JournalPages()),271,435,174,.62f);
    }
