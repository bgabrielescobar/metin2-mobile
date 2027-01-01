    using Bench=m2::net::WorkshopState;
    unsigned benchSeen=0,benchIndex=0,materialPage=0;
    bool smithMode=false,scrollMode=false,onlyReady=false;
    unsigned scrollIndex=0;
    std::vector<unsigned> BenchScrolls()const{
        std::vector<unsigned> slots;
        for(const auto& [p,item]:game.Inventory().items)
            if(p.window==1&&p.cell<270&&item.count&&m2::net::WorkshopRule(m2::net::ScrollItems,item.vnum))slots.push_back(p.cell);
        return slots;
    }
    unsigned BenchScroll()const{
        if(!scrollMode)return 270;
        const auto slots=BenchScrolls();
        return slots.empty()?270:slots[scrollIndex%slots.size()];
    }
    bool CanMake(const m2::net::Recipe& r)const{
        std::vector<unsigned> slots;
        return game.World().points[11]>=std::int64_t(r.fee)&&m2::net::WorkshopPlan(game.Inventory(),r,slots);
    }
    unsigned WorkshopNpc(bool smith,unsigned gear=0)const{
        unsigned vid=0,best=700;
        for(const auto& [id,a]:game.Actors()){
            if(a.dead||a.type!=1)continue;
            if(smith?(gear?!m2::net::SmithItem(gear,a.race):
                (a.race!=20016&&a.race!=20091&&!m2::net::TowerSmith(a.race)&&(a.race<20044||a.race>20046))):(a.race!=20018&&a.race!=20017&&a.race!=20022&&a.race!=20383))continue;
            const auto d=OreDistance(id);
            if(d<best){best=d;vid=id;}
        }
        return vid;
    }
    std::vector<unsigned> BenchOptions()const{
        std::vector<unsigned> entries;
        const auto& w=game.Workshop();
        if(smithMode){
            const auto slot=BenchScroll();
            const auto* scroll=slot<270?m2::net::WorkshopRule(m2::net::ScrollItems,game.Inventory().items.at({1,std::uint16_t(slot)}).vnum):nullptr;
            for(const auto& [p,item]:game.Inventory().items){
                if(p.window!=1||p.cell>=270||item.count!=1)continue;
                const auto* gear=m2::net::WorkshopRule(m2::net::SmithItems,item.vnum);
                if(gear&&(!scrollMode||(scroll&&scroll->Accepts(*gear))))entries.push_back(p.cell);
            }
        }else if(w.AtCube()){
            for(unsigned i=0;i<std::size(m2::net::Recipes);++i)
                if(m2::net::Recipes[i].npc==w.artisan&&(!onlyReady||CanMake(m2::net::Recipes[i])))entries.push_back(i);
        }
        return entries;
    }
    const m2::net::Recipe* BenchRecipe()const{
        const auto& w=game.Workshop();
        if(w.phase==Bench::Ready||w.Pending()||w.phase==Bench::Success||w.phase==Bench::Failed)return &w.offer;
        const auto options=BenchOptions();
        return !smithMode&&benchIndex<options.size()?&m2::net::Recipes[options[benchIndex]]:nullptr;
    }
    void CheckBenchUi(bool& changed){
        const auto& w=game.Workshop();
        if(w.phase==Bench::Open&&(!fieldOpen||fieldTab!=3)&&WorldToolbarAvailable()){
            OpenChat();fieldOpen=chatOpen;fieldTab=3;smithMode=scrollMode=onlyReady=false;benchIndex=materialPage=0;fieldNotice.clear();
            const auto options=BenchOptions();
            for(unsigned i=0;i<options.size();++i)
                if(CanMake(m2::net::Recipes[options[i]])){benchIndex=i;break;}
            changed=true;
        }
        if(fieldOpen&&fieldTab==3&&(w.phase==Bench::Open||w.phase==Bench::Idle)&&benchIndex>=1&&benchIndex>=BenchOptions().size()){
            benchIndex=materialPage=0;changed=true;
        }
        if(benchSeen!=w.revision){
            benchSeen=w.revision;fieldConfirm.clear();materialPage=0;changed=true;
            if(fieldOpen&&fieldTab==3)fieldNotice.clear();
        }
    }
    bool NextGradeAvailable()const{
        const auto& w=game.Workshop();
        if(!smithMode||scrollMode||w.phase!=Bench::Success||w.Tower()||!w.smithRace)return false;
        const auto* gear=m2::net::FindInventoryItem(game.Inventory(),{1,std::uint16_t(w.slot)});
        return gear&&gear->vnum==w.offer.reward&&gear->count==1&&m2::net::SmithItem(gear->vnum,w.smithRace)
            &&WorkshopNpc(true,gear->vnum)==w.vid;
    }
    void BenchPress(int id){
        const auto& w=game.Workshop();
        if(id==110){
            if(fieldTab==1)game.FieldRequest(m2::net::FieldAction::Close);
            if(fieldTab!=3){fieldTab=3;smithMode=scrollMode=onlyReady=false;benchIndex=materialPage=0;trainingOpen=false;}
            return;
        }
        if(w.Pending())return;
        const auto options=BenchOptions();
        if(id==119||id==111||id==112||id==121){
            game.CancelWorkshop();benchIndex=materialPage=0;
            if(id!=119){smithMode=id!=111;scrollMode=id==121;scrollIndex=0;}
        }else if(id==123&&NextGradeAvailable()){
            const auto& item=game.Inventory().items.at({1,std::uint16_t(w.slot)});
            if(!game.AskSmith(w.vid,w.slot,item))fieldNotice="No se pudo consultar el siguiente nivel.";
        }else if(id==120){
            const auto selected=benchIndex<options.size()?options[benchIndex]:unsigned(std::size(m2::net::Recipes));
            onlyReady=!onlyReady;benchIndex=materialPage=0;
            const auto filtered=BenchOptions();
            const auto pos=std::find(filtered.begin(),filtered.end(),selected);
            if(pos!=filtered.end())benchIndex=unsigned(pos-filtered.begin());
        }else if(id==122){
            ++scrollIndex;benchIndex=materialPage=0;
        }else if(id==113){
            const auto vid=WorkshopNpc(false);
            if(!vid){fieldNotice="Acércate a un artesano.";return;}
            CloseChat();game.ClickNpc(vid);
        }else if(id==114||id==115){
            if(options.empty())return;
            benchIndex=(benchIndex+options.size()+(id==114?-1:1))%options.size();materialPage=0;
        }else if(id==116){
            if(benchIndex>=options.size())return;
            const auto choice=options[benchIndex];
            if(smithMode){
                const auto* item=m2::net::FindInventoryItem(game.Inventory(),{1,std::uint16_t(choice)});
                if(!item||!game.AskSmith(scrollMode?0:WorkshopNpc(true,item->vnum),choice,*item,BenchScroll()))
                    fieldNotice=scrollMode?"Revisa el pergamino y el equipo.":"Busca un herrero compatible.";
            }else if(!game.PrepareCraft(choice))fieldNotice="Revisa materiales, Yang y distancia.";
        }else if(id==117){
            if(!game.ConfirmWorkshop(w.revision))fieldNotice="Revisa el coste, los materiales y la distancia.";
        }else if(id==118){
            const auto* r=BenchRecipe();
            if(r&&r->size)materialPage=(materialPage+1)%((r->size+1)/2);
        }
    }
    template<class Add> void BenchButtons(Add add)const{
        const auto& w=game.Workshop();
        if(!w.Active()){add(111,108,0,3,"Fabricar");add(112,108,1,3,"Herrero");add(121,108,2,3,"Pergaminos");}
        if(w.phase==Bench::Open){add(120,108,0,2,onlyReady?"Ver todas":"Solo disponibles");add(119,108,1,2,"Salir de recetas");}
        if(w.phase==Bench::Idle&&scrollMode&&BenchScrolls().size()>1)add(122,270,0,1,"Cambiar pergamino");
        if(w.Pending())return;
        if(w.phase==Bench::Ready){
            add(119,324,0,2,"Cancelar");
            if(m2::net::WorkshopAffordable(game.Inventory(),w.offer,game.World().points[11]))
                add(117,324,1,2,w.AtCube()?"Fabricar ahora":"Mejorar ahora");
        }else if(w.phase==Bench::Idle||w.phase==Bench::Open){
            const auto entries=BenchOptions();
            if(!smithMode&&!w.AtCube())add(113,324,0,1,"Hablar con el artesano");
            else if(!entries.empty()){
                add(114,324,0,4,"Anterior");add(115,324,3,4,"Siguiente");
                if(smithMode||(benchIndex<entries.size()&&CanMake(m2::net::Recipes[entries[benchIndex]])))
                    add(116,324,1,3,smithMode?"Consultar coste":"Preparar");
            }
        }else if(NextGradeAvailable()){
            add(119,324,0,2,"Volver");add(123,324,1,2,"Consultar siguiente");
        }else add(119,324,0,1,"Volver al taller");
        const auto* recipe=BenchRecipe();
        if(recipe&&(w.phase==Bench::Ready||w.phase==Bench::Open)&&recipe->size>2)add(118,249,3,4,"Más");
    }
    template<class Text> void BenchLabels(Text text)const{
        const auto& w=game.Workshop();
        const auto opts=BenchOptions();
        const auto* r=BenchRecipe();
        if(w.Pending())text(184,"Esperando al servidor...");
        else if(w.phase==Bench::UnsafePrice){
            text(184,"El coste del pergamino no está confirmado.");
            text(222,"Consulta la mejora gratuita con el herrero.");
        }else if(w.phase==Bench::Unconfirmed){
            text(184,"Sin confirmar. Revisa la mochila.");
            if(w.Tower())text(222,"Comprueba si queda un intento en la torre.");
        }else if(w.phase==Bench::Failed||w.phase==Bench::Success){
            if(w.phase==Bench::Success)text(177,"Resultado · "+ItemName(w.offer.reward)+" × "+std::to_string(w.offer.quantity));
            else{
                text(177,"Intento fallido. Revisa la mochila.");
                if(w.WithScroll()){
                    const auto* current=m2::net::FindInventoryItem(game.Inventory(),{1,std::uint16_t(w.slot)});
                    if(current)text(209,"En la casilla · "+ItemName(current->vnum));
                }
            }
            text(242,"Saldo · "+PetGold(game.World().points[11])+" Yang");
            if(w.Tower())text(273,"Intento de la torre utilizado.");
        }
        else if(r){
            const int y=w.phase==Bench::Ready?111:158;
            const auto prefix=w.phase==Bench::Ready?"Confirmar · ":std::to_string(benchIndex+1)+" / "+std::to_string(opts.size())+" · ";
            text(y,prefix+ItemName(r->reward)+" × "+std::to_string(r->quantity));
            text(y+29,PetGold(r->fee)+" Yang · "+std::to_string(r->chance)+" % de éxito");
            if(w.phase==Bench::Ready){
                if(w.WithScroll()){
                    text(171,"Se consume · "+ItemName(w.scroll.vnum));
                    if(r->chance<100)text(197,w.refineType==3?"El equipo conserva su nivel si falla.":"Si falla, el equipo puede bajar de nivel.");
                }else{
                    if(w.Tower())text(171,w.FreeQuest()?"Torre y misión · Se usan ambas oportunidades":"Torre · Un solo intento sin materiales");
                    else if(w.FreeQuest())text(171,"Misión · Un intento gratuito sin materiales");
                    else text(171,game.World().points[11]<std::int64_t(r->fee)?"Falta Yang para continuar.":"Saldo tras confirmar · "+PetGold(game.World().points[11]-r->fee)+" Yang");
                    if(r->chance<100)text(197,w.AtCube()?"Se consumen materiales incluso al fallar.":"Si falla, perderás el equipo.");
                }
                if(!m2::net::WorkshopAffordable(game.Inventory(),*r,game.World().points[11]))
                    text(289,game.World().points[11]<std::int64_t(r->fee)?"Falta Yang":"Faltan materiales");

            }
            if(!r->size)text(225,"Sin materiales adicionales");
            for(unsigned i=0;i<2;i++){
                const auto index=materialPage*2+i;if(index>=r->size)break;
                const auto& m=r->materials[index];
                text(224+30*i,std::to_string(m2::net::WorkshopCount(game.Inventory(),m.vnum))+" / "+std::to_string(m.count)+"  "+ItemName(m.vnum));
            }
            const auto pages=r->size>2?std::to_string(materialPage+1)+"/"+std::to_string((r->size+1)/2)+" · ":std::string{};
            if(w.phase==Bench::Open){
                const auto budget=m2::net::WorkshopBudget(game.Inventory(),*r,game.World().points[11]);
                std::string hint;
                if(budget.missingGold)hint="Faltan "+PetGold(budget.missingGold)+" Yang";
                else if(budget.missingItem)hint="Falta "+std::to_string(budget.missingUnits)+" × "+ItemName(budget.missingItem);
                else if(!CanMake(*r))hint="Revisa las pilas de materiales";
                else hint="Recursos para "+std::to_string(budget.attempts)+(budget.attempts==1?" intento":" intentos");
                text(289,pages+hint);
            }else if(r->size>2&&m2::net::WorkshopAffordable(game.Inventory(),*r,game.World().points[11]))
                text(287,"Materiales · "+std::to_string(materialPage+1)+" / "+std::to_string((r->size+1)/2));
        }else if(smithMode){
            if(scrollMode){
                const auto slot=BenchScroll();
                if(slot==270){text(174,"Guarda un pergamino en la mochila.");return;}
                const auto& scroll=game.Inventory().items.at({1,std::uint16_t(slot)});
                text(163,ItemName(scroll.vnum)+" × "+std::to_string(scroll.count)+" · Casilla "+std::to_string(slot+1));
            }
            if(benchIndex<opts.size()){
                const auto slot=opts[benchIndex];
                const auto& item=game.Inventory().items.at({1,std::uint16_t(slot)});
                if(!scrollMode){
                    const auto vid=WorkshopNpc(true,item.vnum);
                    const auto race=vid?game.Actors().at(vid).race:0;
                    text(163,!vid?"Busca un herrero compatible.":race==20074?"Torre · Armas":race==20075?"Torre · Armaduras":race==20076?"Torre · Joyería":race==20044?"Herrero de armas":race==20045?"Herrero de armaduras":race==20046?"Joyero":race==20091?"Herrero especial":"Herrero cercano");
                }
                if(!scrollMode){
                    const auto vid=WorkshopNpc(true,item.vnum);
                    if(vid&&m2::net::TowerSmith(game.Actors().at(vid).race))text(270,"Requiere la recompensa de la torre.");
                }
                text(199,ItemName(item.vnum)+" · Casilla "+std::to_string(slot+1));
                text(232,"Equipo "+std::to_string(benchIndex+1)+" / "+std::to_string(opts.size()));
            }else text(217,scrollMode?"Sin equipo compatible con este pergamino.":"Guarda equipo mejorable en la mochila.");
        }else if(w.AtCube()){
            text(185,"No hay recetas disponibles.");
            text(225,"Revisa los materiales y el Yang.");
        }else{
            text(174,WorkshopNpc(false)?"Artesano cercano":"Acércate a un artesano de la ciudad.");
            text(219,"Elige la opción de fabricación en el diálogo.");
            text(258,"El taller mostrará las recetas disponibles.");
        }
        text(ChatPanel().h-35,fieldNotice);
    }
