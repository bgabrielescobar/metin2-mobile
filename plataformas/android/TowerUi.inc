    unsigned towerSearchStep[10]{};
    int towerNearestRoom=-1;
    int reportedTowerRoom=-1;
    static const char* TowerSmithName(unsigned race){
        return race==20074?"Herrero de armas":race==20075?"Herrero de armaduras":"Joyero";
    }
    unsigned TowerVisible(int room)const{
        if(room<1||room>9)return 0;
        unsigned count=0;
        for(const auto& [id,a]:game.Actors())
            if(!a.dead&&m2::net::IsCombatTargetType(a.type)&&int(m2::net::TowerRoom(a.x,a.y))==room)++count;
        return count;
    }
    int TowerFloor()const{
        if(!terrainScene.Ready())return -1;
        const auto& map=terrainScene.Center().mapName;
        if(map=="metin2_map_milgyo")return 0;
        if(map!="metin2_map_deviltower1")return -1;
        const int floor=m2::net::TowerRoom(GlobalX(),GlobalY());
        return floor?floor:-1;
    }
    unsigned TowerFocus(int room)const{
        if(room<0||room>9)return 0;
        const bool key=(room==5||room==8)&&m2::net::WorkshopCount(game.Inventory(),m2::net::TowerStages[room].object);
        unsigned best=0,rank=99,dist=0;
        for(const auto& [vid,a]:game.Actors()){
            if(a.dead||!a.race||!m2::net::IsSelectableActorType(a.type))continue;
            if(room&&int(m2::net::TowerRoom(a.x,a.y))!=room)continue;
            const unsigned priority=m2::net::TowerPriority(room,a.race,m2::net::IsCombatTargetType(a.type),towerNearestRoom==room,key);
            if(priority==99||priority>rank)continue;
            const auto d=OreDistance(vid);
            if(priority==rank&&d>=dist)continue;
            best=vid;dist=d;rank=priority;
        }
        return best;
    }
    unsigned TowerObject(int room)const{
        if(room==7&&m2::net::WorkshopCount(game.Inventory(),30302))return 30302;
        return room>0&&room<=9?m2::net::TowerStages[room].object:0;
    }
    unsigned TowerDrop(int room)const{
        if(room!=5&&room!=7&&room!=8)return 0;
        unsigned best=0,rank=99;
        double distance=0;
        for(const auto& [vid,item]:game.GroundItems().items){
            const auto value=m2::net::TowerLootPriority(room,item.vnum);
            if(value==99||value>rank||LootIsReserved(item)||int(m2::net::TowerRoom(item.x,item.y))!=room)continue;
            const double d=std::hypot(double(item.x)-GlobalX(),double(item.y)-GlobalY());
            if(d>LootSearchRadius||(value==rank&&d>=distance))continue;
            best=vid;rank=value;distance=d;
        }
        return best;
    }
    std::string TowerIdentity(int id)const{
        const auto room=TowerFloor();
        if(id==140)return std::to_string(room)+"/drop/"+std::to_string(TowerDrop(room));
        if(id==137||id==138||id==130)return std::to_string(id)+"/"+std::to_string(room);
        return std::to_string(id)+"/"+std::to_string(room)+"/"+std::to_string(TowerFocus(room))+"/"+
            std::to_string(game.Inventory().revision)+"/"+std::to_string(TowerObject(room));
    }
    template<class Add> void TowerButtons(Add add)const{
        const int room=TowerFloor();if(room<0)return;
        const unsigned vid=TowerFocus(room);
        if(vid){
            const auto& actor=game.Actors().at(vid);
            if(actor.type==1){
                if(OreDistance(vid)>350)add(131,322,0,1,"Acercarse");
                else if(room==6&&m2::net::TowerSmith(actor.race)){
                    add(139,322,0,2,"Abrir Taller");
                    add(132,322,1,2,m2::net::TowerAscentAllowed(game.World().points[1])?"Hablar":"Hablar y salir");
                }else if(room==0)add(132,322,0,1,"Hablar");
                else if(m2::net::TowerKey(room,actor.race,TowerObject(room))&&m2::net::WorkshopCount(game.Inventory(),TowerObject(room)))
                    add(133,322,0,1,"Entregar una llave");
            }else if(!m2::net::TowerTargetInRange(actor.x-GlobalX(),actor.y-GlobalY())){
                add(131,322,0,1,"Acercarse al objetivo");
            }else{
                add(131,322,0,2,"Acercarse");add(134,322,1,2,"Seleccionar");
            }
        }else if(room<=1)add(135,322,0,1,room?"Ir hacia la piedra":"Ir al guardián");
        const auto drop=TowerDrop(room);
        const bool usable=room==7&&m2::net::WorkshopCount(game.Inventory(),TowerObject(room));
        if(drop){
            const auto item=game.GroundItems().items.at(drop).vnum;
            add(140,266,0,usable?2:1,item==30302?"Recoger mapa":item==30300?"Recoger cofre":"Recoger llave");
        }else if(room>=2&&!usable){
            const bool toggle=room==3||room==5||room==6||room==8||room==9;
            add(137,266,0,toggle?2:1,"Buscar · Zona "+std::to_string(1+towerSearchStep[room])+" / "+std::to_string(m2::net::TowerZoneCount(room)));
            if(toggle)add(138,266,1,2,towerNearestRoom==room?"Priorizar misión":"Enemigo cercano");
        }
        if(usable)
            add(136,266,drop?1:0,drop?2:1,TowerObject(room)==30302?"Usar el mapa":"Abrir un cofre");
    }
    template<class Text> void TowerLabels(Text text)const{
        const int room=TowerFloor();
        if(room<0){text(142,"Has salido de la Torre.");return;}
        const auto& stage=m2::net::TowerStages[room];
        text(118,(room?"Torre · Piso "+std::to_string(room)+" / 9 · ":std::string("Torre Demoníaca · "))+stage.title);
        const auto vid=TowerFocus(room);
        const bool smith=room==6&&vid&&m2::net::TowerSmith(game.Actors().at(vid).race);
        const auto level=game.World().points[1];
        if(smith){
            text(154,"Rey vencido · Aprovecha el Taller antes de salir.");
            text(184,m2::net::TowerAscentAllowed(level)?"Habla con el herrero para subir al piso 7.":
                "Nivel "+std::to_string(level)+" / 75 · El diálogo te devuelve al templo.");
        }else if(room==7){
            const auto maps=m2::net::WorkshopCount(game.Inventory(),30302);
            const auto boxes=m2::net::WorkshopCount(game.Inventory(),30300);
            const auto drop=TowerDrop(room);
            const auto ground=drop?game.GroundItems().items.at(drop).vnum:0u;
            text(154,maps?"Usa el mapa verdadero para subir al piso 8.":ground==30302?"Mapa verdadero en el suelo. Recógelo.":boxes?"Abre un cofre y busca el mapa en el suelo.":ground==30300?"Recoge el cofre y ábrelo en la Torre.":stage.goal);
            text(184,"Cofres "+std::to_string(boxes)+" · Mapas "+std::to_string(maps)+" · El mapa no siempre aparece.");
        }else{
            text(154,stage.goal);text(184,stage.hint);
        }
        if(vid){
            const auto& actor=game.Actors().at(vid);
            const std::string name=room==0?"Guardián":m2::net::TowerSmith(actor.race)?TowerSmithName(actor.race):
                room==5&&actor.race==1062?"Enemigo de llave":actor.race==1091?"Rey Demonio":actor.race==1092?"Rey orgulloso":actor.race==1093?"Segador":actor.race==20073?"Sello":actor.race==20366?"Monumento":actor.type==2?"Piedra":"Enemigo";
            std::string info=name+" · "+std::to_string((OreDistance(vid)+99)/100)+" m";
            if(room==5||room==8)info+=" · Llaves "+std::to_string(m2::net::WorkshopCount(game.Inventory(),stage.object));
            else if(room>=2&&!smith)info+=" · Hostiles visibles "+std::to_string(TowerVisible(room));
            text(222,info);
        }else text(222,room>=2?"Sin objetivo a la vista. Busca en otra zona.":"Objetivo fuera de vista.");
        text(ChatPanel().h-35,fieldNotice);
    }
    void TowerPress(int id){
        const int room=TowerFloor();if(room<0)return;
        if(id==130){
            if(fieldTab==1)game.FieldRequest(m2::net::FieldAction::Close);
            if(fieldTab==3)game.CancelWorkshop();
            fieldTab=4;trainingOpen=false;fieldConfirm.clear();return;
        }
        if(fieldTab!=4)return;
        const auto vid=TowerFocus(room);
        if(id==140){
            fieldConfirm.clear();
            const auto drop=TowerDrop(room);
            if(drop&&RequestLoot(drop))CloseChat();
            else fieldNotice="No se pudo recoger. Revisa la distancia.";
            return;
        }
        if(id==138){
            towerNearestRoom=towerNearestRoom==room?-1:room;
            fieldConfirm.clear();return;
        }
        if(id==137&&room>=2){
            auto& step=towerSearchStep[room];
            const auto p=m2::net::TowerZone(room,step);
            step=(step+1)%m2::net::TowerZoneCount(room);
            if(StartRoute({100.f*p.x,100.f*p.y},true))CloseChat();
            else fieldNotice="Ruta bloqueada. Prueba la siguiente zona.";
            return;
        }
        if(id==131&&vid){WalkToFieldActor(vid);return;}
        if(id==135&&room<=1){
            if(StartRoute({room?19500.f:53200.f,room?69000.f:59800.f},true))CloseChat();
            else fieldNotice="No hay ruta. Acércate y vuelve a intentar.";
            return;
        }
        if(room==6&&vid&&m2::net::TowerSmith(game.Actors().at(vid).race)&&OreDistance(vid)<=350){
            if(id==139){
                fieldConfirm.clear();fieldNotice.clear();
                BenchPress(110);BenchPress(112);return;
            }
            if(id==132&&!m2::net::TowerAscentAllowed(game.World().points[1])){
                if(fieldConfirm!=fieldTouch){
                    fieldConfirm=fieldTouch;fieldNotice="Pulsa otra vez para hablar y volver al templo.";return;
                }
                fieldConfirm.clear();
            }
        }
        if(id==132&&vid&&(room==0||room==6)&&OreDistance(vid)<=350){
            CloseChat();game.ClickNpc(vid);return;
        }
        if(id==134&&vid){
            if(game.Target().requestedVid==vid||game.SendTarget(vid))CloseChat();
            else fieldNotice="No se pudo seleccionar al objetivo.";
            return;
        }
        if(id!=133&&id!=136)return;
        const auto object=TowerObject(room);
        if(!object||game.Inventory().action.pending)return;
        if(fieldConfirm!=fieldTouch){
            fieldConfirm=fieldTouch;fieldNotice="Pulsa de nuevo para usar una unidad.";return;
        }
        fieldConfirm.clear();
        for(const auto& [p,item]:game.Inventory().items){
            if(p.window!=1||p.cell>=270||item.vnum!=object||!item.count)continue;
            const bool sent=id==136?room==7&&game.UseItem(p,item):
                vid&&OreDistance(vid)<=350&&game.GiveTowerKey(vid,p.cell,item);
            if(sent)CloseChat();else fieldNotice="Revisa la distancia y el inventario.";
            return;
        }
    }
