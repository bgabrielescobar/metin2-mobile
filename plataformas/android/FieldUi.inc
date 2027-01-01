    bool trainingOpen=false;
    unsigned trainingSlot=0;
    std::string trainingQuote;
    static const char* PetAbility(unsigned role,unsigned slot){
        static constexpr const char* labels[][4]={
            {"Instinto feroz","Zarpazo","Desgarro","Frenesí"},
            {"Armonía","Aliento guerrero","Escudo de vínculo","Ritmo vital"},
            {"Piel férrea","Provocar","Guardia","Interponer"},
            {"Manantial","Luz vital","Renovación","Purificar"},
            {"Acechador","Lazo de escarcha","Exponer","Ruptura"}
        };
        return labels[role][slot];
    }
    std::string TrainingIdentity()const{
        const auto& f=game.Field();const auto& p=f.pets[petChoice];
        return std::to_string(petChoice)+"/"+std::to_string(trainingSlot)+"/"+std::to_string(p.ranks[trainingSlot])+
            "/"+std::to_string(p.points)+"/"+std::to_string(f.essence)+"/"+std::to_string(game.World().points[11]);
    }
    static std::string PetGold(std::int64_t amount){
        auto s=std::to_string(amount);
        for(int i=int(s.size())-3;i>0;i-=3)s.insert(i,".");
        return s;
    }
    bool fieldOpen=false;
    unsigned fieldTab=0,petChoice=0;
    std::string fieldNotice,fieldTouch,fieldConfirm;
    std::uint64_t fieldSeen=0,fieldChat=0;
    unsigned fieldMountSeen=0,fieldInventorySeen=0,lastDig=0;
    std::chrono::steady_clock::time_point miningUntil{};
    int MiningSeconds()const{
        auto left=std::chrono::duration_cast<std::chrono::milliseconds>(miningUntil-std::chrono::steady_clock::now()).count();
        return left>0?int((left+999)/1000):0;
    }
#include "WorkshopUi.inc"
#include "TowerUi.inc"
#include "WarUi.inc"
    void SyncField(bool& changed){
        CheckBenchUi(changed);SyncWar(changed);
        const auto& f=game.Field();
        if(!trainingQuote.empty()&&trainingQuote!=TrainingIdentity()){
            trainingQuote.clear();fieldNotice="Los datos cambiaron. Revisa el coste.";changed=true;
        }
        if(lastDig!=f.digSequence){
            lastDig=f.digSequence;
            miningUntil=std::chrono::steady_clock::now()+std::chrono::seconds(2*f.swings);
        }
        if(fieldSeen!=f.revision||fieldMountSeen!=game.World().mountVnum||fieldInventorySeen!=game.Inventory().revision){
            fieldSeen=f.revision;fieldMountSeen=game.World().mountVnum;fieldInventorySeen=game.Inventory().revision;
            if(fieldOpen)changed=true;
        }
    }
    unsigned VeinProduct(unsigned vid)const{
        const auto it=game.Actors().find(vid);
        return it==game.Actors().end()?0:m2::net::RawOre(it->second.race);
    }
    unsigned OreDistance(unsigned vid)const{
        const auto found=game.Actors().find(vid);
        if(found==game.Actors().end())return 0;
        return unsigned(std::ceil(std::hypot(double(found->second.x)-GlobalX(),double(found->second.y)-GlobalY())));
    }
    void WalkToFieldActor(unsigned vid){
        const auto found=game.Actors().find(vid);
        if(found==game.Actors().end())return;
        const auto& a=found->second;
        const float x=float(a.x-terrainScene.Center().baseX),y=float(a.y-terrainScene.Center().baseY);
        const float angle=std::atan2(localPosition.y-y,localPosition.x-x);
        for(int i=0;i<8;++i){
            const float t=angle+(i%2?1.f:-1.f)*float((i+1)/2)*.78539816f;
            if(StartRoute({x+210*std::cos(t),y+210*std::sin(t)},true)){CloseChat();return;}
        }
        fieldNotice="No hay ruta. Acércate desde otro lado.";
    }
    Rect FieldButton()const{
        auto b=PartyButton();b.x-=132;b.w=124;return b;
    }
    struct FieldControlData {int id;Rect box;std::string title;};
    std::uint32_t NearbyOre()const{
        double distance=6001;
        std::uint32_t result=0;
        for(const auto& entry:game.Actors()){
            const auto& a=entry.second;
            if(a.dead||!m2::net::IsVein(a.race))continue;
            const double d=std::hypot(double(a.x)-GlobalX(),double(a.y)-GlobalY());
            if(d<distance){distance=d;result=entry.first;}
        }
        return result;
    }
    std::vector<FieldControlData> FieldControls()const{
        const auto b=ChatPanel();
        const auto& f=game.Field();
        std::vector<FieldControlData> result{{1,ChatBox(1),"X"}};
        auto add=[&](int id,int row,int col,int n,const std::string& title){
            const float w=(b.w-40)/n;
            result.push_back({id,{b.x+20+col*w,b.y+row, w-6,44},title});
        };
        if(b.h<424)return result;
        constexpr int tabs=5;
        add(81,56,0,tabs,"Monturas");add(82,56,1,tabs,"Mascotas");add(83,56,2,tabs,"Oficios");add(110,56,3,tabs,"Taller");
        if(!game.Workshop().Pending()){if(TowerFloor()>=0)add(130,56,4,tabs,"Torre");else add(150,56,4,tabs,"Guerras");}
        if(fieldTab==5){WarButtons(add);return result;}
        if(fieldTab==4){TowerButtons(add);return result;}
        if(fieldTab==3){BenchButtons(add);return result;}
        if(fieldTab==0){
            add(84,185,0,1,game.World().mountVnum?"Desmontar":"Montar");
            add(85,242,0,2,"Alimentar caballo");add(86,242,1,2,"Enviar al establo");
        }else if(fieldTab==1){
            if(trainingOpen&&f.unlocked){
                const auto& pet=f.pets[petChoice];
                add(104,148,0,5,"<");add(105,148,4,5,">");
                const bool toggle=trainingQuote.empty()&&f.CanToggleAuto(petChoice,trainingSlot);
                const int columns=toggle?3:2;
                add(106,330,0,columns,trainingQuote.empty()?"Volver":"Cancelar");
                if(toggle)add(108,330,1,columns,pet.automatic&(1<<trainingSlot)?"Auto · Sí":"Auto · No");
                if(f.CanTrain(petChoice,trainingSlot,pet.ranks[trainingSlot],game.World().points[11]))
                    add(107,330,columns-1,columns,trainingQuote.empty()?"Mejorar":"Confirmar gasto");
                return result;
            }
            add(87,114,0,5,"<");add(88,114,4,5,">");
            if(!f.synced)add(89,232,0,1,"Consultar colección");
            else if(!f.unlocked){
                if(f.accepted||game.World().points[1]>=40)
                    add(90,232,0,1,!f.accepted?"Aceptar misión":f.bossMask==31?"Reclamar las cinco":"Entrar a las pruebas");
            }else{
                add(91,223,0,3,f.active==int(petChoice)?"Guardar":"Invocar");
                if(f.active==int(petChoice)){
                    add(92,223,1,3,"Seguir");add(93,223,2,3,"Atacar");
                    for(int i=0;i<3;++i)if(f.pets[petChoice].ranks[i+1])add(94+i,275,i,3,PetAbility(petChoice,i+1));
                }
                add(103,328,0,2,"Entrenar");
            }
            if(f.accepted||f.unlocked)add(97,328,f.unlocked?1:0,f.unlocked?2:1,"Regresar de las pruebas");
        }else{
            using F=m2::net::FieldState::Fishing;
            const m2::net::ProfessionKit kit(game.Inventory());
            const auto vein=NearbyOre();
            const auto tool=[&](int id,int y,unsigned slot,const std::string& verb){
                if(slot<270){
                    const auto& item=game.Inventory().items.at({1,std::uint16_t(slot)});
                    add(id,y,0,1,verb+ItemName(item.vnum)+(id==101?" × "+std::to_string(item.count):""));
                }
            };
            if(f.fishing==F::Bite||f.fishing==F::Waiting){
                add(98,184,0,1,f.fishing==F::Bite?"¡Recoger ahora!":"Retirar caña");
            }else if(!MiningSeconds()){
                if(!m2::net::IsRod(kit.held))tool(100,184,kit.rod,"Equipar ");
                else if(!kit.baited)tool(101,184,kit.bait,"Poner cebo · ");
                else add(98,184,0,1,"Lanzar caña");
                if(!m2::net::IsPick(kit.held))tool(102,315,kit.pick,"Equipar ");
                else if(vein)add(99,315,0,1,OreDistance(vein)>300?"Acercarse a la veta":"Extraer mineral");
            }
        }
        return result;
    }
    int FieldControl(float x,float y)const{
        for(const auto& c:FieldControls())if(Inside(c.box,x,y))return c.id;
        return 0;
    }
    std::string FieldIdentity(int id)const{
        for(const auto& c:FieldControls())if(c.id==id)
            return c.title+(id>=150?WarIdentity(id):id>=130?TowerIdentity(id):id>=110?std::to_string(game.Workshop().revision)+"/"+std::to_string(game.Inventory().revision)+"/"+std::to_string(benchIndex)+"/"+std::to_string(WorkshopNpc(smithMode))+"/"+std::to_string(BenchScroll())+"/"+std::to_string(game.World().points[11]):"")+std::to_string(petChoice)+"/"+std::to_string(id==99?NearbyOre():id==93?game.Target().vid:game.World().mountVnum)
                +"/"+std::to_string(id>=100&&id<=102?game.Inventory().revision:0)+(id==107||id==108?TrainingIdentity():"");
        return {};
    }
    void FieldPress(int id){
        using A=m2::net::FieldAction;
        if(id==80){
            OpenChat();fieldOpen=chatOpen;fieldTab=0;fieldConfirm.clear();fieldNotice.clear();fieldChat=LatestChat();return;
        }
        if(fieldTouch.empty()||fieldTouch!=FieldIdentity(id))return;
        const auto& f=game.Field();
        fieldNotice.clear();fieldChat=LatestChat();
        if(id>=150){WarPress(id);return;}
        if(id>=81&&id<=130)LeaveWarTab();
        if(id>=130){TowerPress(id);return;}
        if(id>=110){BenchPress(id);return;}
        if(fieldTab==3&&id>=81&&id<=83)game.CancelWorkshop();
        const bool confirm=(id==84&&!game.World().mountVnum)||id==85||id==90||id==97;
        if(confirm&&fieldConfirm!=fieldTouch){
            fieldConfirm=fieldTouch;
            fieldNotice=id==84?"Puede usar un sello. Pulsa de nuevo para montar.":id==85?"Consume alimento. Pulsa de nuevo.":"Pulsa de nuevo para confirmar.";
            return;
        }
        fieldConfirm.clear();
        if(id==107){
            const auto identity=TrainingIdentity();
            if(trainingQuote!=identity){trainingQuote=identity;fieldNotice="Se gastarán los recursos indicados.";return;}
            trainingQuote.clear();
            fieldNotice=game.TrainPet(petChoice,trainingSlot,f.pets[petChoice].ranks[trainingSlot])
                ?"Solicitud enviada. Comprueba el rango.":"Espera o revisa los requisitos.";
            return;
        }
        if(id==106){trainingOpen=!trainingQuote.empty();trainingQuote.clear();return;}
        trainingQuote.clear();
        if(id==103){trainingOpen=true;trainingSlot=0;return;}
        if(id==104||id==105){trainingSlot=(trainingSlot+(id==104?3:1))%4;return;}
        if(id>=100&&id<=102){
            const auto& inv=game.Inventory();
            const m2::net::ProfessionKit kit(inv);
            const auto slot=id==100?kit.rod:id==101?kit.bait:kit.pick;
            const m2::net::ItemPosition pos{1,std::uint16_t(slot)};
            const auto* item=m2::net::FindInventoryItem(inv,pos);
            if(!item||slot>=270||!game.UseItem(pos,*item))fieldNotice="Espera y revisa el inventario.";
            return;
        }
        if(id>=81&&id<=83){
            trainingOpen=false;
            if(fieldTab==1&&id!=82)game.FieldRequest(A::Close);
            fieldTab=id-81;
            if(id!=82)return;
        }
        if(id==87||id==88){petChoice=(petChoice+(id==87?4:1))%5;return;}
        A action=A::Sync;
        unsigned arg=0;
        switch(id){
        case 84:action=A::Ride;break;
        case 85:action=A::Feed;break;
        case 86:action=A::SendBack;break;
        case 90:action=!f.accepted?A::Accept:f.bossMask==31?A::Claim:A::Trial;break;
        case 91:action=f.active==int(petChoice)?A::Hide:A::Summon;arg=petChoice;break;
        case 92:action=A::Follow;break;
        case 93:action=A::Attack;break;
        case 94:case 95:case 96:action=A::Skill;arg=id-93;break;
        case 108:
            if(!f.CanToggleAuto(petChoice,trainingSlot))return;
            action=A::TogglePetAuto;arg=trainingSlot;break;
        case 97:action=A::Return;break;
        case 98:action=A::Fish;arg=unsigned(std::lround(heading/5.f)+72)%72;break;
        case 99:action=A::Mine;arg=NearbyOre();if(OreDistance(arg)>300){WalkToFieldActor(arg);return;}break;
        }
        if(!game.FieldRequest(action,arg))fieldNotice="Revisa el objetivo, el equipo o espera un momento.";
        else if(action!=A::Sync)fieldNotice="Solicitud enviada";
    }
    void DrawField(d3dlite::Device& dev){
        const auto b=ChatPanel();ThinBoard(dev,b);
        const auto& f=game.Field();
        auto text=[&](float y,const std::string& s,float margin=26){
            ChatText(dev,s,b.x+margin,b.y+y,b.w-2*margin,0xffffda99);
        };
        text(16,"Aventura");
        for(const auto& c:FieldControls())NpcButton(dev,c.box,c.title,chatPressed==c.id||c.id==(fieldTab==5?150:fieldTab==4?130:fieldTab==3?110:81+int(fieldTab))||(fieldTab==3&&c.id==(scrollMode?121:smithMode?112:111)));
        if(b.h<424){text(70,"Amplía la pantalla para continuar");return;}
        if(fieldTab==5){
            WarLabels(text,b.w);const auto& lines=game.ChatLines();
            text(b.h-35,!lines.empty()&&lines.back().sequence>fieldChat&&lines.back().channel==1?lines.back().text:fieldNotice);return;
        }
        if(fieldTab==4){TowerLabels(text);return;}
        if(fieldTab==3){BenchLabels(text);return;}
        if(fieldTab==0){
            text(120,game.World().mountVnum?"Montura activa · "+std::to_string(game.World().mountVnum):"A pie · Llama a tu caballo o lleva un sello.");
            text(317,"El caballo necesita el alimento de su nivel.");
        }else if(fieldTab==1){
            static const char* names[]={"Colmillo","Brisa","Bastión","Aurora","Umbría"};
            const auto& pet=f.pets[petChoice];
            if(trainingOpen&&f.unlocked){
                const auto rank=pet.ranks[trainingSlot];
                const auto cost=f.UpgradeCost(rank);
                constexpr unsigned levels[]={1,5,20,40};
                text(111,std::string(names[petChoice])+" · Nivel "+std::to_string(pet.level)+" · EXP "+std::to_string(pet.experience)+" / "+std::to_string(pet.next));
                text(160,PetAbility(petChoice,trainingSlot),b.w*.25f);
                constexpr int energy[][3]={{20,30,40},{20,30,40},{20,30,40},{20,30,35},{20,30,35}};
                text(201,std::string(trainingSlot?"Activa":"Pasiva")+" · Rango "+std::to_string(rank)+" / 5"+
                    (!rank?" · Nivel "+std::to_string(levels[trainingSlot]):rank==5?" · Máximo":" · Siguiente "+std::to_string(rank+1))+
                    (trainingSlot?" · "+std::to_string(energy[petChoice][trainingSlot-1])+" energía":""));
                text(231,"Tienes "+PetGold(game.World().points[11])+" Yang · "+std::to_string(f.essence)+" esencias");
                text(260,"Puntos "+std::to_string(pet.points)+(cost.level?" · Nivel necesario "+std::to_string(cost.level):""));
                if(cost.gold)text(289,"Coste "+PetGold(cost.gold)+" Yang · "+std::to_string(cost.essence)+(cost.essence==1?" esencia":" esencias")+" · 1 punto");
                const auto& lines=game.ChatLines();
                text(b.h-35,!lines.empty()&&lines.back().sequence>fieldChat&&lines.back().channel==1?lines.back().text:fieldNotice);
                return;
            }
            text(126,std::string(names[petChoice])+(f.active==int(petChoice)?" · Activo":""),b.w*.27f);
            if(!f.synced)text(175,"Esperando la colección del servidor");
            else if(!f.unlocked){
                unsigned done=0;for(int mask=f.bossMask;mask;mask>>=1)done+=mask&1;
                text(175,f.accepted?"Pruebas superadas · "+std::to_string(done)+" / 5":"La misión se desbloquea al nivel 40.");
            }else text(175,"Nivel "+std::to_string(pet.level)+"    Vida "+std::to_string(pet.hp)+" / "+std::to_string(pet.maxHp)+"    Energía "+std::to_string(pet.energy));
        }else{
            using F=m2::net::FieldState::Fishing;
            const m2::net::ProfessionKit kit(game.Inventory());
            const bool rod=m2::net::IsRod(kit.held),pick=m2::net::IsPick(kit.held);
            text(115,rod?"Pesca · "+ItemName(kit.held)+" · Práctica "+std::to_string(kit.practice):"Pesca · Equipa una caña junto al agua");
            const std::string baitStock=" · Cebos en mochila "+std::to_string(kit.baitTotal);
            text(145,f.fishing==F::Waiting?"Espera a que pique"+baitStock:f.fishing==F::Bite?"¡Ha picado!":
                 !rod?(kit.rod==270?"Consigue una caña en el pescador":"Caña disponible en la mochila"):
                 kit.baited?"Cebo preparado"+baitStock:kit.bait==270?"Consigue cebo en el pescador":"Falta poner cebo"+baitStock);
            const auto vein=NearbyOre();
            text(245,pick?"Minería · "+ItemName(kit.held)+" · Práctica "+std::to_string(kit.practice):"Minería · Equipa un pico");
            const int remaining=MiningSeconds();
            text(275,remaining?"Extracción · unos "+std::to_string(remaining)+" s · "+std::to_string(f.swings)+" golpes":
                 !pick&&kit.pick==270?"Consigue un pico en el leñador":vein?std::to_string((OreDistance(vein)+99)/100)+" m · "+ItemName(VeinProduct(vein)):"No se detectan vetas cercanas");
            if(pick&&f.digSequence&&!remaining)text(365,"Si cayó mineral, usa Recoger junto a la veta.");
            else if(f.fishing==F::Success)text(365,f.fish?"Captura · "+ItemName(f.fish):"Captura lograda");
            else if(f.fishing==F::Failed)text(365,"El pez escapó");
        }
        const auto& lines=game.ChatLines();
        text(b.h-35,!lines.empty()&&lines.back().sequence>fieldChat&&lines.back().channel==1?lines.back().text:fieldNotice);
    }
