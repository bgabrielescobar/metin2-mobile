    WorkshopState workshop;
    using W=WorkshopState;
    Clock::time_point workshopDeadline{},workshopStarted{};
    std::vector<unsigned> craftSlots;
    unsigned craftIndex=0;
    void WorkshopPhase(W::Phase phase){
        workshop.phase=phase;++workshop.revision;
        workshopStarted=Clock::now();workshopDeadline=workshopStarted+std::chrono::seconds(10);
    }
    bool NearWorkshop(unsigned vid,unsigned race)const{
        const auto it=actors.find(vid);
        if(it==actors.end()||it->second.dead||it->second.type!=1||it->second.race!=race)return false;
        const auto x=movement.hasRequestedPosition?movement.lastRequestedX:world.x;
        const auto y=movement.hasRequestedPosition?movement.lastRequestedY:world.y;
        return std::hypot(double(it->second.x)-x,double(it->second.y)-y)<700;
    }
    bool GiveTowerKey(unsigned vid,unsigned slot,const InventoryItem& expected){
        if(workshop.Active()||!MarketReady()||!ItemReady()||slot>=270||slot>=inventory.capacity)return false;
        const auto npcIt=actors.find(vid);
        if(npcIt==actors.end()||!NearWorkshop(vid,npcIt->second.race))return false;
        const auto& actor=npcIt->second;
        if(!TowerKey(TowerRoom(actor.x,actor.y),actor.race,expected.vnum))return false;
        ItemPosition pos{1,std::uint16_t(slot)};
        const auto* item=FindInventoryItem(inventory,pos);
        if(!item||!item->count||!(*item==expected))return false;
        unsigned char p[12]={};Write16(p,0x0507);Write16(p+2,sizeof p);Write32(p+4,vid);
        p[8]=1;Write16(p+9,slot);p[11]=1;
        itemFrom=pos;itemSnapshot=*item;inventory.sale.valid=false;
        return QueueItem(p,sizeof p,ItemAction::Use);
    }
    bool SmithPacket(unsigned type){
        unsigned char p[7]={};Write16(p,0x050c);Write16(p+2,sizeof p);Write16(p+4,workshop.slot);p[6]=type;
        return Queue(p,sizeof p);
    }
    void CloseWorkshop(W::Phase result=W::Idle){
        if(workshop.AtCube())MarketSend("/cube close");
        else if(workshop.phase==W::Quote||workshop.phase==W::Ready||workshop.phase==W::Improving)SmithPacket(255);
        workshop.artisan=0;craftSlots.clear();WorkshopPhase(result);
    }
    void CubeAdd(){
        if(workshop.inventoryRevision!=inventory.revision||craftIndex>=craftSlots.size()||
           !MarketSend("/cube add "+std::to_string(craftIndex)+" "+std::to_string(craftSlots[craftIndex])))
            CloseWorkshop(W::Unconfirmed);
    }
    void CubeCommand(std::string_view cmd){
        if(workshop.phase==W::Improving&&cmd.substr(0,13)=="RefineFailed "){
            CloseWorkshop(W::Failed);return;
        }
        if(cmd.substr(0,5)!="cube ")return;
        std::istringstream in{std::string(cmd.substr(5))};std::string op;in>>op;
        unsigned value=0,n=0;
        if(op=="open"){
            if(!(in>>value)||!NearWorkshop(activeNpc,value)||workshop.Active()||
               std::none_of(std::begin(Recipes),std::end(Recipes),[&](const auto& r){return r.npc==value;})){
                MarketSend("/cube close");return;
            }
            workshop.scrollSlot=270;workshop.refineType=workshop.smithRace=0;workshop.original={};workshop.vid=activeNpc;workshop.artisan=value;workshop.offer={};WorkshopPhase(W::Open);
        }else if(op=="close"&&workshop.AtCube()){
            workshop.artisan=0;WorkshopPhase(workshop.Pending()?W::Unconfirmed:W::Idle);
        }else if(op=="info"&&workshop.phase==W::Adding&&in>>value){
            if(++craftIndex<craftSlots.size())CubeAdd();
            else if(value==workshop.offer.fee&&inventory.revision==workshop.inventoryRevision)WorkshopPhase(W::Ready);
            else CloseWorkshop(W::Unconfirmed);
        }else if(workshop.phase==W::Crafting){
            if(op=="fail")CloseWorkshop(W::Failed);
            else if(op=="success"&&in>>value>>n)
                CloseWorkshop(value==workshop.offer.reward&&n==workshop.offer.quantity?W::Success:W::Unconfirmed);
        }
    }
    bool PrepareCraft(unsigned recipe){
        if(workshop.phase!=W::Open||recipe>=std::size(Recipes)||!MarketReady()||!NearWorkshop(workshop.vid,workshop.artisan))return false;
        const auto& r=Recipes[recipe];
        if(r.npc!=workshop.artisan||world.points[11]<std::int64_t(r.fee)||!WorkshopPlan(inventory,r,craftSlots))return false;
        workshop.offer=r;workshop.inventoryRevision=inventory.revision;craftIndex=0;
        WorkshopPhase(W::Adding);CubeAdd();return workshop.phase==W::Adding;
    }
    bool AskSmith(unsigned vid,unsigned slot,const InventoryItem& expected,unsigned scrollSlot){
        if(workshop.Active()||!MarketReady()||slot>=270||scrollSlot>270||slot==scrollSlot)return false;
        const auto* gear=WorkshopRule(SmithItems,expected.vnum);
        const auto* item=FindInventoryItem(inventory,{1,std::uint16_t(slot)});
        if(!gear||!item||!(*item==expected)||item->count!=1)return false;
        if(scrollSlot<270){
            const auto* scroll=FindInventoryItem(inventory,{1,std::uint16_t(scrollSlot)});
            if(!scroll||!scroll->count)return false;
            const auto* rule=WorkshopRule(ScrollItems,scroll->vnum);
            if(!rule||!rule->Accepts(*gear))return false;
            unsigned char p[10]={};Write16(p,0x0506);Write16(p+2,sizeof p);
            p[4]=1;Write16(p+5,scrollSlot);p[7]=1;Write16(p+8,slot);
            if(!Queue(p,sizeof p))return false;
            workshop.scroll=*scroll;workshop.refineType=rule->Type();workshop.smithRace=0;
        }else{
            const auto it=actors.find(vid);
            if(it==actors.end()||!SmithItem(item->vnum,it->second.race)||!NearWorkshop(vid,it->second.race))return false;
            unsigned char p[12]={};Write16(p,0x0507);Write16(p+2,sizeof p);Write32(p+4,vid);
            p[8]=1;Write16(p+9,slot);p[11]=1;
            if(!Queue(p,sizeof p))return false;
            workshop.scroll={};workshop.smithRace=it->second.race;workshop.refineType=TowerSmith(workshop.smithRace)?4:0;
        }
        workshop.scrollSlot=scrollSlot;
        workshop.vid=vid;workshop.slot=slot;workshop.original=expected;workshop.offer={};
        workshop.inventoryRevision=inventory.revision;WorkshopPhase(W::Quote);return true;
    }
    void SmithQuote(const unsigned char* p,std::size_t size){
        if(workshop.phase!=W::Quote)return;
        if(size!=64||p[4]!=workshop.refineType||Read16(p+5)!=workshop.slot||Read32(p+7)!=workshop.original.vnum||
           !Read32(p+11)||p[15]>5||Signed32(p+16)<0||Read32(p+20)>100||inventory.revision!=workshop.inventoryRevision){
            CloseWorkshop(W::Unconfirmed);return;
        }
        Recipe r{workshop.smithRace,Read32(p+11),1,Read32(p+20),Read32(p+16),p[15]};
        const auto* gear=WorkshopRule(SmithItems,workshop.original.vnum);
        if(!gear||!SmithTerms(r,*gear,workshop.WithScroll())){
            CloseWorkshop(workshop.WithScroll()&&!r.fee?W::UnsafePrice:W::Unconfirmed);return;
        }
        if(workshop.WithScroll()){
            const auto* rule=WorkshopRule(ScrollItems,workshop.scroll.vnum);
            if(!rule){CloseWorkshop(W::Unconfirmed);return;}
            r.chance=rule->Chance(r.chance,gear->grade);
        }
        for(unsigned i=0;i<r.size;i++){
            r.materials[i]={Read32(p+24+8*i),Read32(p+28+8*i)};
            if(!r.materials[i].vnum||!r.materials[i].count||r.materials[i].count>65535){CloseWorkshop(W::Unconfirmed);return;}
        }
        workshop.offer=r;WorkshopPhase(W::Ready);
    }
    bool ConfirmWorkshop(unsigned revision){
        const auto& r=workshop.offer;
        if(workshop.phase!=W::Ready||revision!=workshop.revision||!MarketReady()||
           workshop.inventoryRevision!=inventory.revision||(!workshop.WithScroll()&&!NearWorkshop(workshop.vid,r.npc))||
           !WorkshopAffordable(inventory,r,world.points[11]))return false;
        if(workshop.AtCube()){
            if(!MarketSend("/cube make"))return false;
            WorkshopPhase(W::Crafting);
        }else{
            const auto* item=FindInventoryItem(inventory,{1,std::uint16_t(workshop.slot)});
            if(workshop.WithScroll()){
                const auto* scroll=FindInventoryItem(inventory,{1,std::uint16_t(workshop.scrollSlot)});
                if(!scroll||!(*scroll==workshop.scroll))return false;
            }
            if(!item||!(*item==workshop.original)||!SmithPacket(workshop.refineType))return false;
            WorkshopPhase(W::Improving);
        }
        return true;
    }
    void CheckWorkshop(){
        if(!workshop.Active())return;
        const auto now=Clock::now();
        if(workshop.phase==W::Improving&&now-workshopStarted>std::chrono::milliseconds(600)){
            const auto* item=FindInventoryItem(inventory,{1,std::uint16_t(workshop.slot)});
            if(item&&item->vnum==workshop.offer.reward){CloseWorkshop(W::Success);return;}
            if(!item&&inventory.revision!=workshop.inventoryRevision){CloseWorkshop(W::Failed);return;}
        }
        if((workshop.Pending()&&now>workshopDeadline)||
           (workshop.phase==W::Ready&&inventory.revision!=workshop.inventoryRevision)||
           (!workshop.WithScroll()&&!NearWorkshop(workshop.vid,workshop.AtCube()?workshop.artisan:workshop.smithRace)))
            CloseWorkshop(W::Unconfirmed);
    }
