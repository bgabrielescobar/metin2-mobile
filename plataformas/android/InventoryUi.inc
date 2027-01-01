// Methods of GameResources::Impl: authoritative inventory, using original art.
    bool ItemOverlay()const{return inventoryOpen||itemConfirm!=0;}
    Rect InventoryButtonRect()const{return {512-MenuButtonSize/2,MenuBarTop(),MenuButtonSize,MenuButtonSize+MenuLabelHeight};}
    // Touch layout: 860x700 window, equipment and actions on the left, the
    // 5x9 grid (56 px cells) with large page tabs on the right.
    static constexpr float InventoryW=860,InventoryH=700,InventoryCell=56,EquipmentScale=1.72f;
    Rect InventoryRect()const{
        const auto safe=HudSafeArea();
        float cx=512,cy=384;
        if(scale>0){cx=((safe[0]+safe[2])/2-originX)/scale;cy=((safe[1]+safe[3])/2-originY)/scale;}
        return {cx-InventoryW/2,std::max(cy-InventoryH/2,scale>0?(safe[1]-originY)/scale+4:0.f),InventoryW,InventoryH};
    }
    Rect InventoryCloseRect()const {const auto r=InventoryRect();return {r.x+r.w-64,r.y+10,52,52};}
    Rect InventoryGridOrigin()const {const auto r=InventoryRect();return {r.x+428+(408-5*InventoryCell)/2,r.y+128,5*InventoryCell,9*InventoryCell};}
    Rect InventoryCellRect(unsigned cell)const {const auto g=InventoryGridOrigin();return {g.x+(cell%45%5)*InventoryCell,g.y+(cell%45/5)*InventoryCell,InventoryCell,InventoryCell};}
    Rect InventoryPageRect(unsigned page)const {const auto r=InventoryRect();return {r.x+430+page*68.f,r.y+72,62,46};}
    Rect InventoryActionRect(unsigned n)const {const auto r=InventoryRect();return {r.x+24+(n%3)*128.f,r.y+594+(n/3)*52.f,120,44};}
    Rect EquipmentTabRect()const {const auto r=InventoryRect();return {r.x+24,r.y+72,186,46};}
    Rect InventoryInfoRect()const {const auto r=InventoryRect();return {r.x+24,r.y+464,380,100};}
    Rect EquipmentAreaRect()const {const auto r=InventoryRect();return {r.x+24,r.y+124,380,334};}
    std::vector<std::pair<unsigned,Rect>> EquipmentRects()const {
        const auto area=EquipmentAreaRect();std::vector<std::pair<unsigned,Rect>> result;
        if(equipmentPage){
            const float cell=60,x0=area.x+(area.w-4*cell)/2,y0=area.y+8;unsigned n=0;
            for(unsigned i=11;i<32;++i)if(i!=23){result.push_back({270+i,{x0+(n%4)*cell+2,y0+(n/4)*cell+2,cell-4,cell-4}});++n;}
        }else{
            const float k=EquipmentScale,x0=area.x+(area.w-156*k)/2,y0=area.y+(area.h-188*k)/2;
            struct Slot {unsigned index;float x,y,h;};for(const auto& slot:std::vector<Slot>{{0,39,37,64},{1,39,2,32},{2,39,145,32},{3,75,67,32},{4,3,3,96},{5,114,67,32},{6,114,35,32},{7,2,145,32},{8,75,145,32},{9,114,2,32},{10,75,35,32},{23,39,106,32}})
                result.push_back({270+slot.index,{x0+slot.x*k,y0+slot.y*k,32*k,slot.h*k}});
        }
        return result;
    }
    const m2::net::InventoryItem* SelectedInventoryItem()const{return inventorySelected<0?nullptr:m2::net::FindInventoryItem(game.Inventory(),{1,std::uint16_t(inventorySelected)});}
    unsigned SelectedUseKind()const {const auto* item=SelectedInventoryItem();if(!item||inventorySelected>=270)return 0;
        if(m2::net::IsAutoElixir(item->vnum))return 6;
        const auto found=itemLabels.find(item->vnum);return found==itemLabels.end()?0:found->second.use;}
    bool VitalsCovered(int point,int maximum,int recovery)const{
        const auto& points=game.World().points;
        return points[maximum]>0&&std::int64_t(points[point])+std::max(0,points[recovery])>=points[maximum];
    }
    bool ConsumableAvailable(std::uint32_t vnum){
        const auto found=itemLabels.find(vnum);if(found==itemLabels.end()||(!found->second.use&&!m2::net::IsAutoElixir(vnum)))return false;
        if(m2::net::IsAutoElixir(vnum)){
            const auto* selected=SelectedInventoryItem();
            if(!selected||selected->vnum!=vnum||!m2::net::ValidElixir(*selected)||
               (!selected->sockets[0]&&selected->sockets[1]>=selected->sockets[2])){
                inventoryMessage="Elixir sin carga disponible";return false;
            }
        }
        const auto& meta=found->second;const auto& points=game.World().points;
        if(points[1]<int(meta.level)){inventoryMessage="Requiere nivel "+std::to_string(meta.level);return false;}
        if(NpcModal()){inventoryMessage="Cierra la tienda o el diálogo antes de usar objetos";return false;}
        const bool fullHp=VitalsCovered(5,6,35),fullSp=VitalsCovered(7,8,36);
        if((meta.use==2&&fullHp)||(meta.use==3&&fullSp)||(meta.use==4&&fullHp&&fullSp)){
            inventoryMessage=meta.use==2?"Tu vida ya está llena o recuperándose":meta.use==3?"Tu maná ya está lleno o recuperándose":"Tu vida y maná ya están llenos o recuperándose";return false;}
        return true;
    }
    int InventoryItemAt(unsigned cell)const {
        if(cell>=270)return -1;const auto& inv=game.Inventory();
        for(const auto& row:inv.items)if(row.first.window==1&&row.first.cell<270){const auto at=row.first.cell;
            if(at%5==cell%5&&at/45==cell/45&&cell>=at&&cell<at+ItemSize(row.second.vnum)*5)return int(at);}
        return -1;
    }
    int EmptyInventoryCell(unsigned size)const {
        for(unsigned i=0;i<game.Inventory().capacity;++i){const unsigned last=i+5*(size-1);
            if(last>=game.Inventory().capacity||last/45!=i/45)continue;bool free=true;
            for(unsigned n=0;n<size;++n)if(InventoryItemAt(i+5*n)>=0)free=false;if(free)return int(i);}
        return -1;
    }
    static constexpr std::array<unsigned,15> EquipmentSlots{{0,1,2,3,4,5,6,7,10,9,20,11,19,20,23}};
    int EmptyEquipmentCell(std::uint32_t vnum)const {
        const auto found=itemLabels.find(vnum);if(found==itemLabels.end())return -1;
        for(unsigned bit=0;bit<EquipmentSlots.size();++bit)if(found->second.wear&(1u<<bit)){
            const unsigned slot=270+EquipmentSlots[bit];if(!m2::net::FindInventoryItem(game.Inventory(),{1,std::uint16_t(slot)}))return int(slot);
            if(bit==7&&!m2::net::FindInventoryItem(game.Inventory(),{1,278}))return 278;}
        return -1;
    }
    std::map<unsigned,m2::net::InventoryItem> saleMarks;
    bool SellingAtShop()const{return game.NpcInteraction().shop.open&&inventoryOpen;}
    void MarkForSale(){
        const auto* item=SelectedInventoryItem();
        if(!item||inventorySelected<0||inventorySelected>=256||(item->antiFlags&(1u<<8))){
            inventoryMessage="Elige un objeto vendible en las primeras 256 casillas";return;
        }
        if(!saleMarks.erase(inventorySelected)){
            if(saleMarks.size()>=8){inventoryMessage="Máximo de 8 pilas por venta";return;}
            saleMarks.emplace(inventorySelected,*item);
        }
        inventoryMessage=saleMarks.empty()?"Sin marcas":"Solo se venderán las pilas marcadas";
    }
    bool MarkedItemsCurrent()const{
        for(const auto& row:saleMarks){
            const auto* item=m2::net::FindInventoryItem(game.Inventory(),{1,std::uint16_t(row.first)});
            if(!item||!(*item==row.second))return false;
        }
        return true;
    }
    void OpenInventory(){if(DeathModal())return;saleMarks.clear();CancelMobileControls();CancelLootApproach();lootOpen=false;CancelCombat();CancelNpcApproach();StopMovement();camera.CancelGesture();inventoryOpen=true;inventoryComparing=false;itemConfirm=itemConfirmFocus=0;inventoryCursor=inventoryPage*45;inventoryKeyboardFocus=false;inventoryMoveMode=false;inventoryMessage.clear();inventoryPressed=0;Report();WorldReport();}
    void CloseInventoryOverlay(){if(inventoryComparing)inventoryComparing=false;else if(itemConfirm){itemConfirm=0;inventoryAwaitQuote=false;}else{saleMarks.clear();inventoryAwaitQuote=false;StopInventorySearch();inventoryOpen=false;inventoryMoveMode=false;}inventoryDrag={};inventoryPressed=0;Report();WorldReport();}
    void BeginBuyConfirmation(){
        const auto& shop=game.NpcInteraction().shop;if(game.Inventory().action.pending||!shop.open||shopTab>=shop.tabs.size()||shopSelected<0)return;
        const auto& item=shop.tabs[shopTab].items[shopSelected];if(!item.vnum)return;
        if(shop.tabs[shopTab].currency!=0){inventoryMessage="Esta moneda especial todavía no está disponible";return;}
        confirmSlot=shopTab*40+shopSelected;confirmVnum=item.vnum;confirmPrice=item.price;itemConfirm=1;itemConfirmFocus=0;Report();WorldReport();
    }
    void SyncInventoryUi(){
        if(page!=4||game.GetState()!=m2::net::GameState::World)return;
        const auto now=std::chrono::steady_clock::now();const auto& inv=game.Inventory();
        if(!inv.ready&&!inv.action.pending&&now-lastInventorySync>std::chrono::seconds(1)){lastInventorySync=now;game.SyncInventory();}
        SyncQuickPotions();SyncPendingDrop();
        if(!SellingAtShop()){
            saleMarks.clear();inventoryAwaitQuote=false;
            if(itemConfirm==2)itemConfirm=0;
        }
        if(inventoryUiRevision==inv.revision)return;inventoryUiRevision=inv.revision;
        if(!saleMarks.empty()&&!MarkedItemsCurrent()){
            saleMarks.clear();inventoryAwaitQuote=false;
            if(itemConfirm==2)itemConfirm=0;
            if(inv.action.kind!=m2::net::ItemAction::Sale)inventoryMessage="Inventario actualizado. Revisa la selección";
        }
        if(inventoryAwaitQuote&&!inv.action.pending){inventoryAwaitQuote=false;if(inv.action.kind==m2::net::ItemAction::Quote&&inv.sale.valid){itemConfirm=2;itemConfirmFocus=0;confirmSlot=inv.sale.token;confirmVnum=!saleMarks.empty()?saleMarks.begin()->second.vnum:SelectedInventoryItem()?SelectedInventoryItem()->vnum:0;confirmPrice=inv.sale.total;}}
        if(!inv.action.pending&&inventorySelected>=0&&!inventoryMoveMode){
            const auto* item=SelectedInventoryItem();
            if(!item||(inventorySelected<270&&!MatchesInventoryFilter(*item)))inventorySelected=-1;
        }
        if(inventoryComparing&&!ComparableWearMask())inventoryComparing=false;
        WorldReport();Report();
    }
    int InventoryControl(float x,float y)const {
        if(inventoryComparing)return Inside(ComparisonCloseRect(),x,y)?7:0;
        if(itemConfirm){if(Inside({312,418,176,42},x,y))return 1;if(Inside({536,418,176,42},x,y))return 2;return 0;}
        if(Inside(InventoryCloseRect(),x,y))return 3;
        if(game.Inventory().action.pending)return 0;
        if(Inside(InventorySearchRect(),x,y))return 9;
        if(!inventorySearch.empty()&&Inside(InventorySearchClearRect(),x,y))return 5;
        if(EditingInventorySearch())return 0;
        if(Inside(InventoryFilterRect(),x,y))return 8;
        if(ComparableWearMask()&&Inside(ComparisonButtonRect(),x,y))return 6;
        for(unsigned i=0;i<6;++i){if(Inside(InventoryPageRect(i),x,y))return 10+i;if(Inside(InventoryActionRect(i),x,y))return 20+i;}
        if(Inside(EquipmentTabRect(),x,y))return 4;
        for(unsigned i=inventoryPage*45;i<(inventoryPage+1)*45;++i)if(Inside(InventoryCellRect(i),x,y))return 100+i;
        for(const auto& slot:EquipmentRects())if(Inside(slot.second,x,y))return 100+slot.first;
        return 0;
    }
    void ActivateInventory(int control){
        auto& inv=game.Inventory();bool requested=false;
        if(inventoryComparing){if(control==7)CloseInventoryOverlay();return;}
        if(control==6&&ComparableWearMask()){
            inventoryMoveMode=false;inventoryComparing=true;
            Report();WorldReport();return;
        }
        if(itemConfirm){if(control==2){CloseInventoryOverlay();return;}if(control!=1||inv.action.pending)return;
            if(itemConfirm==1)requested=game.BuyShopItem(confirmSlot,confirmVnum,confirmPrice);
            else if(itemConfirm==2)requested=game.ConfirmSale(confirmSlot);
            else if(itemConfirm==3&&confirmPrice==inv.nextPrice)requested=game.ExpandInventory(confirmSlot);
            else if(itemConfirm==4){if(!ConsumableAvailable(confirmVnum)){itemConfirm=0;Report();WorldReport();return;}
                requested=game.UseItem({1,std::uint16_t(confirmSlot)},confirmItem);}
            itemConfirm=0;inventoryMessage=requested?"":"No se pudo enviar: revisa el objeto, el Yang y el estado del servidor";
        }else if(control==3||control==25){CloseInventoryOverlay();return;}
        else if(control==4){equipmentPage=1-equipmentPage;inventorySelected=-1;}
        else if(control==5){StopInventorySearch();SetInventorySearch({});}
        else if(control==8)CycleInventoryFilter();
        else if(control==9)EditInventorySearch();
        else if(control>=10&&control<16){
            inventoryPage=control-10;
            if(InventoryFilterActive()&&!inventoryMoveMode&&inventorySelected>=0&&
               inventorySelected<270&&unsigned(inventorySelected)/45!=inventoryPage)inventorySelected=-1;
        }
        else if(control>=100&&control<402){const unsigned cell=control-100;
            if(inventoryMoveMode&&cell<270){const auto* source=SelectedInventoryItem();if(source&&InventoryItemAt(cell)<0)requested=game.MoveItem({1,std::uint16_t(inventorySelected)},{1,std::uint16_t(cell)});
                inventoryMoveMode=false;inventoryMessage=requested?"":"Ese destino no está disponible";
            }else{inventorySelected=cell<270?FilteredInventoryItemAt(cell):m2::net::FindInventoryItem(inv,{1,std::uint16_t(cell)})?int(cell):-1;inventoryMessage.clear();}
        }else if(control==20&&SellingAtShop()){MarkForSale();}
        else if(control==21&&SellingAtShop()){saleMarks.clear();inventoryMessage="Selección borrada";}
        else if(control==22&&SellingAtShop()&&!saleMarks.empty()){
            std::vector<m2::net::ItemPosition> rows;
            for(const auto& row:saleMarks)rows.push_back({1,std::uint16_t(row.first)});
            requested=MarkedItemsCurrent()&&game.QuoteBatchSale(rows);
            inventoryAwaitQuote=requested;inventoryMessage=requested?"":"Revisa los objetos marcados";
        }
        else if(control==20&&SelectedUseKind()){const auto* item=SelectedInventoryItem();if(item&&ConsumableAvailable(item->vnum)){
                confirmSlot=unsigned(inventorySelected);confirmItem=*item;confirmVnum=item->vnum;confirmPrice=0;itemConfirm=4;itemConfirmFocus=0;inventoryMessage.clear();}}
        else if(control==20){const auto* item=SelectedInventoryItem();if(item){const int destination=inventorySelected>=270?EmptyInventoryCell(ItemSize(item->vnum)):EmptyEquipmentCell(item->vnum);
                if(destination>=0)requested=game.MoveItem({1,std::uint16_t(inventorySelected)},{1,std::uint16_t(destination)});
                inventoryMessage=requested?"":"Cierra la tienda y comprueba que haya una ranura libre y compatible";}}
        else if(control==21){inventoryMoveMode=inventorySelected>=0&&inventorySelected<270;inventoryMessage=inventoryMoveMode?"Elige una casilla vacía de destino":"Selecciona primero un objeto de la mochila";}
        else if(control==22){if(inventorySelected>=256){inventoryMessage="Para vender, mueve el objeto a una de las primeras cinco páginas";}
            else if(inventorySelected>=0){requested=game.QuoteSale({1,std::uint16_t(inventorySelected)});inventoryAwaitQuote=requested;inventoryMessage=requested?"":"Abre una tienda y selecciona un objeto que puedas vender";}}
        else if(control==23&&!saleMarks.empty()){inventoryMessage="Borra las marcas antes de ordenar";}
        else if(control==23){requested=game.SortInventory();inventoryMessage=requested?"":"El inventario todavía no está disponible";}
        else if(control==24){if(inv.ready&&inv.rank<9){itemConfirm=3;itemConfirmFocus=0;confirmSlot=inv.rank;confirmVnum=0;confirmPrice=inv.nextPrice;}}
        Report();WorldReport();
    }
    // Touch drag and drop: hold an item, slide it, and release it on a free
    // cell (any page tab turns the page) or on the equipment panel.
    struct InventoryDrag {
        int source=-1;
        unsigned grabRow=0;
        float startX=0,startY=0,x=0,y=0;
        bool active=false;
        int hoverPage=-1;
        std::chrono::steady_clock::time_point hoverSince{};
    } inventoryDrag;
    // A drop already sent to the server: drawn at its destination until confirmed.
    struct PendingDrop {int source=-1,destination=-1;std::uint32_t vnum=0;} pendingDrop;
    static constexpr auto DragPageDwell=std::chrono::milliseconds(320);
    unsigned inventoryDrops=0,inventoryDropRejects=0;
    int DragSourceAt(unsigned cell)const{
        if(cell<270){
            if(cell>=game.Inventory().capacity)return -1;
            return FilteredInventoryItemAt(cell);
        }
        return m2::net::FindInventoryItem(game.Inventory(),{1,std::uint16_t(cell)})?int(cell):-1;
    }
    bool InventorySpaceFree(int destination,unsigned size,int ignore)const{
        if(destination<0)return false;
        for(unsigned n=0;n<size;++n){
            const unsigned cell=unsigned(destination)+5*n;
            if(cell>=game.Inventory().capacity||cell>=270||cell/45!=unsigned(destination)/45)return false;
            const int owner=InventoryItemAt(cell);
            if(owner>=0&&owner!=ignore)return false;
        }
        return true;
    }
    Rect EquipmentDropRect()const{return EquipmentAreaRect();}
    struct DragTarget {enum Kind {None,Cell,Equipment} kind=None;int destination=-1,slot=-1;bool valid=false;};
    // Equipment slot an item belongs to, occupied or not.
    int EquipmentSlotFor(std::uint32_t vnum)const{
        const auto found=itemLabels.find(vnum);if(found==itemLabels.end())return -1;
        for(unsigned bit=0;bit<EquipmentSlots.size();++bit)if(found->second.wear&(1u<<bit))return int(270+EquipmentSlots[bit]);
        return -1;
    }
    DragTarget InventoryDragTarget()const{
        DragTarget target;
        if(!inventoryDrag.active)return target;
        const auto* item=m2::net::FindInventoryItem(game.Inventory(),{1,std::uint16_t(inventoryDrag.source)});
        if(!item)return target;
        // The cell under the finger is the drop target.
        const float px=inventoryDrag.x,py=inventoryDrag.y;
        if(Inside(EquipmentDropRect(),px,py)){
            target.kind=DragTarget::Equipment;
            if(inventoryDrag.source<270){
                target.destination=EmptyEquipmentCell(item->vnum);
                // An occupied slot is swapped by the server, as a right click on PC.
                target.slot=target.destination;
                if(target.destination<0){
                    const auto meta=itemLabels.find(item->vnum);
                    if(meta!=itemLabels.end()&&meta->second.wear&&!meta->second.use){
                        target.destination=SwapEquipmentDestination;
                        target.slot=EquipmentSlotFor(item->vnum);
                    }
                }
                target.valid=target.destination>=0;
            }
            return target;
        }
        for(unsigned i=inventoryPage*45;i<(inventoryPage+1)*45;++i){
            if(!Inside(InventoryCellRect(i),px,py))continue;
            target.kind=DragTarget::Cell;
            const int top=int(i)-5*int(inventoryDrag.grabRow);
            if(top<0||unsigned(top)/45!=inventoryPage)return target;
            target.destination=top;
            target.valid=top!=inventoryDrag.source&&InventorySpaceFree(top,ItemSize(item->vnum),inventoryDrag.source);
            return target;
        }
        return target;
    }
    static constexpr int SwapEquipmentDestination=10000;
    void DropDraggedItem(){
        const auto target=InventoryDragTarget();
        const int source=inventoryDrag.source;
        if(target.kind==DragTarget::None||target.destination==source||
           (target.kind==DragTarget::Equipment&&source>=270)){inventoryMessage.clear();return;}
        bool requested=false;
        const auto* item=m2::net::FindInventoryItem(game.Inventory(),{1,std::uint16_t(source)});
        if(target.valid&&item&&target.destination==SwapEquipmentDestination)
            requested=game.UseItem({1,std::uint16_t(source)},*item);
        else if(target.valid)requested=game.MoveItem({1,std::uint16_t(source)},{1,std::uint16_t(target.destination)});
        if(requested){
            ++inventoryDrops;inventorySelected=-1;inventoryMessage.clear();
            if(item&&target.destination!=SwapEquipmentDestination)pendingDrop={source,target.destination,item->vnum};
            return;
        }
        ++inventoryDropRejects;
        if(target.kind==DragTarget::Equipment)inventoryMessage="Ese objeto no se puede equipar o su ranura está ocupada";
        else inventoryMessage=game.NpcInteraction().shop.open?"Cierra la tienda para mover objetos":"No hay espacio libre en esa posición";
    }
    void InventoryTouch(int action,float x,float y){
        if(action==AMOTION_EVENT_ACTION_DOWN){
            ++taps;inventoryKeyboardFocus=false;inventoryPressed=InventoryControl(x,y);
            inventoryDrag={};
            if(inventoryOpen&&!inventoryComparing&&!itemConfirm&&!game.Inventory().action.pending&&inventoryPressed>=100){
                const unsigned cell=unsigned(inventoryPressed-100);
                const int source=DragSourceAt(cell);
                if(source>=0){
                    inventoryDrag.source=source;
                    inventoryDrag.grabRow=cell<270?(cell-unsigned(source))/5:0;
                    inventoryDrag.startX=inventoryDrag.x=x;inventoryDrag.startY=inventoryDrag.y=y;
                }
            }
        }else if(action==AMOTION_EVENT_ACTION_MOVE){
            if(inventoryDrag.source>=0){
                inventoryDrag.x=x;inventoryDrag.y=y;
                if(!inventoryDrag.active&&std::hypot(x-inventoryDrag.startX,y-inventoryDrag.startY)>14){
                    inventoryDrag.active=true;inventoryPressed=0;inventoryMoveMode=false;
                    inventorySelected=inventoryDrag.source;inventoryMessage.clear();
                    Report();WorldReport();
                }
                if(inventoryDrag.active){
                    // Holding over a page tab for a moment turns the page.
                    int hover=-1;
                    for(unsigned i=0;i<6;++i)if(Inside(InventoryPageRect(i),x,y))hover=int(i);
                    const auto now=std::chrono::steady_clock::now();
                    if(hover!=inventoryDrag.hoverPage){inventoryDrag.hoverPage=hover;inventoryDrag.hoverSince=now;}
                    else if(hover>=0&&unsigned(hover)!=inventoryPage&&now-inventoryDrag.hoverSince>=DragPageDwell){inventoryPage=unsigned(hover);Report();}
                    return;
                }
            }
            if(InventoryControl(x,y)!=inventoryPressed)inventoryPressed=0;
        }else if(action==AMOTION_EVENT_ACTION_UP){
            if(inventoryDrag.active){
                inventoryDrag.x=x;inventoryDrag.y=y;
                DropDraggedItem();
                inventoryDrag={};inventoryPressed=0;Report();WorldReport();return;
            }
            inventoryDrag={};
            const int control=inventoryPressed;inventoryPressed=0;
            if(control&&InventoryControl(x,y)==control)ActivateInventory(control);
        }else{inventoryDrag={};inventoryPressed=0;}
    }
    void DrawInventoryDrag(d3dlite::Device& dev)const{
        if(!inventoryDrag.active)return;
        const auto* item=m2::net::FindInventoryItem(game.Inventory(),{1,std::uint16_t(inventoryDrag.source)});
        if(!item)return;
        const unsigned size=ItemSize(item->vnum);
        const auto target=InventoryDragTarget();
        const Sprite solid{{0,1,1},0,0,1,1};
        // The icon follows the finger (half transparent so the target shows through).
        const float unit=InventoryCell;
        const Rect cell{inventoryDrag.x-unit/2,inventoryDrag.y-unit/2-inventoryDrag.grabRow*unit,unit,unit};
        Blit(dev,solid,{cell.x-3,cell.y-3,unit+6,unit*size+6},0x50000000);
        InventoryIcon(dev,*item,cell,unit);
        // The target outline is drawn over the icon so it is never hidden.
        const std::uint32_t frame=target.valid?0xf05cff7a:0xf0ff5a50,fill=target.valid?0x305cff7a:0x30ff5050;
        const auto outline=[&](Rect r,bool filled=true){
            if(filled)Blit(dev,solid,{r.x+2,r.y+2,r.w-4,r.h-4},fill);
            Blit(dev,solid,{r.x,r.y,r.w,3},frame);Blit(dev,solid,{r.x,r.y+r.h-3,r.w,3},frame);
            Blit(dev,solid,{r.x,r.y,3,r.h},frame);Blit(dev,solid,{r.x+r.w-3,r.y,3,r.h},frame);
        };
        if(target.kind==DragTarget::Cell&&target.destination>=0){
            const auto first=InventoryCellRect(unsigned(target.destination));
            unsigned rows=0;
            for(unsigned n=0;n<size;++n)if((unsigned(target.destination)+5*n)/45==inventoryPage&&unsigned(target.destination)+5*n<270)++rows;
            outline({first.x,first.y,first.w,first.h*rows});
        }else if(target.kind==DragTarget::Equipment){
            // Only the slot's frame: the equipment and its icons stay visible.
            for(const auto& slot:EquipmentRects())if(int(slot.first)==target.slot)outline(slot.second,false);
            const std::string hint=target.valid?(target.destination==SwapEquipmentDestination?"Cambiar equipo":"Equipar"):"No se puede equipar";
            const float hw=TextWidth(hint,.56f)+20;
            const Rect tip{inventoryDrag.x-hw/2,inventoryDrag.y-InventoryCell*.5f-inventoryDrag.grabRow*InventoryCell-38,hw,30};
            UiField(dev,tip,false);
            Text(dev,hint,tip.x+tip.w/2,tip.y+21,.56f,target.valid?0xffa8f0a0:0xffff9a8a);
        }
    }
    void SyncPendingDrop(){
        if(pendingDrop.source>=0&&!game.Inventory().action.pending)pendingDrop={};
    }
    bool HiddenBySource(unsigned cell)const{
        return (inventoryDrag.active&&int(cell)==inventoryDrag.source)||(pendingDrop.source>=0&&int(cell)==pendingDrop.source);
    }
    void DrawPendingDrop(d3dlite::Device& dev)const{
        if(pendingDrop.source<0||pendingDrop.destination<0||pendingDrop.destination>=270||unsigned(pendingDrop.destination)/45!=inventoryPage)return;
        m2::net::InventoryItem ghost{};ghost.vnum=pendingDrop.vnum;ghost.count=1;
        InventoryIcon(dev,ghost,InventoryCellRect(unsigned(pendingDrop.destination)),InventoryCell,false);
    }
    void InventoryKey(int key){
        if(inventoryComparing){
            if(key==AKEYCODE_ENTER||key==AKEYCODE_DPAD_CENTER||key==AKEYCODE_BUTTON_B)CloseInventoryOverlay();
            return;
        }
        if(itemConfirm){if(key==AKEYCODE_TAB||key==AKEYCODE_DPAD_LEFT||key==AKEYCODE_DPAD_RIGHT)itemConfirmFocus=1-itemConfirmFocus;
            if(key==AKEYCODE_ENTER||key==AKEYCODE_DPAD_CENTER)ActivateInventory(itemConfirmFocus?2:1);return;}
        if(SellingAtShop()&&!EditingInventorySearch()&&!game.Inventory().action.pending&&(key==AKEYCODE_V||key==AKEYCODE_BUTTON_R1)){ActivateInventory(22);return;}
        if(key==AKEYCODE_SEARCH||key==AKEYCODE_SLASH||key==AKEYCODE_BUTTON_X){if(!game.Inventory().action.pending)ActivateInventory(9);return;}
        if(EditingInventorySearch())return;
        if(key==AKEYCODE_FORWARD_DEL&&!inventorySearch.empty()&&!game.Inventory().action.pending){ActivateInventory(5);return;}
        if(key==AKEYCODE_TAB){inventoryPage=(inventoryPage+1)%6;inventoryCursor=inventoryPage*45;inventoryKeyboardFocus=true;if(!inventoryMoveMode)inventorySelected=FilteredInventoryItemAt(inventoryCursor);Report();return;}
        if(key==AKEYCODE_F||key==AKEYCODE_BUTTON_Y){if(!game.Inventory().action.pending)ActivateInventory(8);return;}
        int step=key==AKEYCODE_DPAD_LEFT?-1:key==AKEYCODE_DPAD_RIGHT?1:key==AKEYCODE_DPAD_UP?-5:key==AKEYCODE_DPAD_DOWN?5:0;
        if(step){inventoryCursor=(inventoryCursor+step+270)%270;inventoryPage=inventoryCursor/45;inventoryKeyboardFocus=true;
            if(!inventoryMoveMode)inventorySelected=FilteredInventoryItemAt(inventoryCursor);WorldReport();Report();}
        if(key==AKEYCODE_ENTER||key==AKEYCODE_DPAD_CENTER)ActivateInventory(inventoryMoveMode?100+inventoryCursor:20);
    }
    void PrepareInventoryIcons(d3dlite::Device& dev){
        std::vector<std::uint32_t> wanted;for(const auto& row:game.Inventory().items)if(row.first.window==1&&
            ((row.first.cell/45==inventoryPage&&row.first.cell<270)||(row.first.cell>=270&&row.first.cell<302)||
             (inventoryDrag.active&&int(row.first.cell)==inventoryDrag.source)))wanted.push_back(row.second.vnum);
        if(pendingDrop.vnum)wanted.push_back(pendingDrop.vnum);
        std::sort(wanted.begin(),wanted.end());wanted.erase(std::unique(wanted.begin(),wanted.end()),wanted.end());
        if(inventoryAtlas.id&&wanted==inventoryIconIds)return;inventoryIconIds=wanted;inventoryIcons.clear();
        DecodedTexture atlas;atlas.width=512;atlas.height=1024;atlas.rgba.assign(512*1024*4,0);unsigned index=0;
        for(auto vnum:wanted){const auto meta=itemLabels.find(vnum);if(meta==itemLabels.end()||meta->second.icon.empty())continue;
            std::vector<unsigned char> bytes;DecodedTexture decoded;std::string failure;
            if(!icons.Read(meta->second.icon,bytes,&failure)||!DecodeTexture(bytes.data(),bytes.size(),decoded,failure,128*384*4)||!decoded.width||!decoded.height||decoded.width>128||decoded.height>384)continue;
            const unsigned x=index%16*32,y=index/16*96;const float ratio=std::min(32.f/decoded.width,96.f/decoded.height);
            const unsigned w=std::max(1u,unsigned(decoded.width*ratio)),h=std::max(1u,unsigned(decoded.height*ratio));
            for(unsigned py=0;py<h;++py)for(unsigned px=0;px<w;++px){const auto src=(py*decoded.height/h*decoded.width+px*decoded.width/w)*4;std::copy_n(decoded.rgba.data()+src,4,atlas.rgba.data()+((y+py)*512+x+px)*4);}
            inventoryIcons[vnum]={Texture{0,512,1024},float(x)/512,float(y)/1024,float(x+w)/512,float(y+h)/1024};++index;}
        if(inventoryAtlas.id){if(!dev.UpdateTextureRGBA(inventoryAtlas.id,512,1024,atlas.rgba.data()))throw std::runtime_error("No se pudo actualizar el inventario");}
        else inventoryAtlas=Upload(dev,atlas);for(auto& item:inventoryIcons)item.second.texture=inventoryAtlas;
    }
    void InventoryIcon(d3dlite::Device& dev,const m2::net::InventoryItem& item,Rect cell,float unit,bool highlighted=true)const {
        const auto icon=inventoryIcons.find(item.vnum);if(icon!=inventoryIcons.end()){const auto& s=icon->second;Blit(dev,s,{cell.x,cell.y,unit*(s.r-s.l)*512/32,unit*(s.b-s.t)*1024/32},highlighted?0xffffffff:0x558e8e8e);}
        if(item.count>1)Text(dev,std::to_string(item.count),cell.x+unit*.72f,cell.y+unit-4,.48f,highlighted?0xffffe9bc:0x887e776d);
    }
    void DrawInventory(d3dlite::Device& dev){
        if(!ItemOverlay())return;const auto& inv=game.Inventory();
        if(inventoryOpen){const auto r=InventoryRect();PrepareInventoryIcons(dev);
            UiPanel(dev,r,20);
            Text(dev,"Inventario",r.x+24+TextWidth("Inventario",.86f)/2,r.y+48,.86f,0xfff5d790);
            RoundButton(dev,InventoryCloseRect(),"X",inventoryPressed==3);
            const auto search=InventorySearchRect();
            UiField(dev,search,EditingInventorySearch()||inventoryPressed==9);
            ChatText(dev,inventorySearch.empty()?"Buscar objeto":inventorySearch,search.x+14,search.y+30,search.w-28,
                     inventorySearch.empty()?0xffa89a80:0xfff8e7c2);
            if(!inventorySearch.empty())PillButton(dev,InventorySearchClearRect(),"Borrar",inventoryPressed==5);
            PillButton(dev,EquipmentTabRect(),equipmentPage?"Equipo especial":"Equipo",inventoryPressed==4,true);
            PillButton(dev,InventoryFilterRect(),std::string("Ver: ")+InventoryFilterName(),inventoryPressed==8,InventoryFilterActive());
            const auto counts=InventoryFilterActive()?InventoryFilterPages():std::array<unsigned,6>{};
            for(unsigned i=0;i<6;++i){
                const auto rect=InventoryPageRect(i);
                const bool locked=i*45>=inv.capacity;
                TabButton(dev,rect,std::to_string(i+1),inventoryPressed==10+int(i),inventoryPage==i,!locked,.72f);
                if(counts[i])
                    Text(dev,std::to_string(counts[i]),rect.x+rect.w-10,rect.y+14,.42f,0xffffd27a);
            }
            // Equipment.
            const auto area=EquipmentAreaRect();
            UiPanel(dev,area,14,0xc0080605,0x80b39560);
            if(!equipmentPage){
                const float k=EquipmentScale;
                DrawSprite(dev,"equipment",{area.x+(area.w-156*k)/2,area.y+(area.h-188*k)/2,156*k,188*k});
            }
            for(const auto& slot:EquipmentRects()){if(equipmentPage)DrawSprite(dev,"slot",slot.second);const auto* item=m2::net::FindInventoryItem(inv,{1,std::uint16_t(slot.first)});
                if(int(slot.first)==inventorySelected)DrawSprite(dev,"slot",slot.second,0xffffd080);
                if(item)InventoryIcon(dev,*item,slot.second,32*EquipmentScale,!HiddenBySource(slot.first));}
            // Grid.
            const auto grid=InventoryGridOrigin();
            UiPanel(dev,{grid.x-8,grid.y-8,grid.w+16,grid.h+16},12,0xc0080605,0x80b39560);
            for(unsigned cell=inventoryPage*45;cell<(inventoryPage+1)*45;++cell){const auto rect=InventoryCellRect(cell);const bool locked=cell>=inv.capacity;
                DrawSprite(dev,"slot",rect,inventoryKeyboardFocus&&int(cell)==inventoryCursor?0xffffd080:locked?0xff4a4a4a:int(cell)==inventorySelected?0xffffd080:0xffffffff);
                if(locked)Text(dev,"-",rect.x+rect.w/2,rect.y+rect.h/2+8,.60f,0xff777777);}
            for(const auto& row:inv.items)if(row.first.window==1&&row.first.cell<270&&row.first.cell/45==inventoryPage)
                InventoryIcon(dev,row.second,InventoryCellRect(row.first.cell),InventoryCell,MatchesInventoryFilter(row.second)&&!HiddenBySource(row.first.cell));
            for(const auto& mark:saleMarks)if(mark.first/45==inventoryPage){
                const auto box=InventoryCellRect(mark.first);
                // Small corner badge leaves the icon and lower-right count visible.
                UiField(dev,{box.x+1,box.y+1,17,17},false);
                Text(dev,"+",box.x+9.5f,box.y+9.5f,.61f,0xffffdf72);
            }
            DrawPendingDrop(dev);
            {const std::string yang=std::to_string(game.World().points[11])+" Yang";
             const float yw=TextWidth(yang,.66f);
             UiField(dev,{grid.x+grid.w/2-yw/2-36,r.y+r.h-44,yw+60,30},false);
             DrawSprite(dev,"money_icon",{grid.x+grid.w/2-yw/2-28,r.y+r.h-37,16,16});
             Text(dev,yang,grid.x+grid.w/2+6,r.y+r.h-23,.66f,0xffffdf8a);}
            // Selected item card.
            const auto info=InventoryInfoRect();
            UiPanel(dev,info,12,0xc0080605,0x80b39560);
            if(const auto* item=SelectedInventoryItem()){const float wrap=ComparableWearMask()?info.w-170:info.w-28;
                const auto lines=WrapNpcText(ItemName(item->vnum),wrap,.68f);
                for(unsigned n=0;n<lines.size()&&n<2;++n)Text(dev,lines[n],info.x+14+TextWidth(lines[n],.68f)/2,info.y+30+n*24,.68f,0xfffff0d0);
                std::string detail="Cantidad: "+std::to_string(item->count);
                if(m2::net::ValidElixir(*item)){
                    detail=item->sockets[0]?"Activo":"Inactivo";
                    detail+=" · "+std::to_string(m2::net::ElixirRemaining(*item))+" % restante";
                }
                Text(dev,detail,info.x+14+TextWidth(detail,.58f)/2,info.y+info.h-22,.58f,0xffd8cba8);}
            else if(InventoryFilterActive()&&!counts[inventoryPage])
                Text(dev,"Sin coincidencias en esta página",info.x+info.w/2,info.y+44,.6f);
            else Text(dev,"Toca un objeto para verlo o mantén y arrastra para moverlo",info.x+info.w/2,info.y+44,
                      std::min(.52f,(info.w-24)/std::max(1.f,TextWidth("Toca un objeto para verlo o mantén y arrastra para moverlo"))),0xffa89a80);
            if(ComparableWearMask())PillButton(dev,ComparisonButtonRect(),"Comparar",inventoryPressed==6);
            const auto& message=inventoryMessage.empty()?inv.action.message:inventoryMessage;
            if(!message.empty()){
                const float size=std::min(.5f,(info.w-24)/std::max(1.f,TextWidth(message)));
                Text(dev,message,info.x+info.w/2,r.y+584,size,0xffffcf9a);
            }
            // Actions.
            if(SellingAtShop()){
                const bool marked=inventorySelected>=0&&saleMarks.count(inventorySelected);
                PillButton(dev,InventoryActionRect(0),marked?"Quitar":"Marcar",inventoryPressed==20,marked,inventorySelected>=0&&inventorySelected<256);
                PillButton(dev,InventoryActionRect(1),"Limpiar",inventoryPressed==21,false,!saleMarks.empty());
                PillButton(dev,InventoryActionRect(2),saleMarks.empty()?std::string("Vender"):"Vender ("+std::to_string(saleMarks.size())+")",inventoryPressed==22,false,!saleMarks.empty()||inventorySelected>=0);
            }else{
            PillButton(dev,InventoryActionRect(0),inventorySelected>=270?"Desequipar":SelectedUseKind()==6?(SelectedInventoryItem()->sockets[0]?"Desactivar":"Activar"):SelectedUseKind()==1?"Abrir":SelectedUseKind()?"Usar":"Equipar",inventoryPressed==20,false,inventorySelected>=0);
            PillButton(dev,InventoryActionRect(1),inventoryMoveMode?"Destino...":"Mover",inventoryPressed==21,inventoryMoveMode,inventorySelected>=0&&inventorySelected<270);
            PillButton(dev,InventoryActionRect(2),"Vender",inventoryPressed==22,false,inventorySelected>=0);
            }
            PillButton(dev,InventoryActionRect(3),"Ordenar",inventoryPressed==23,false,saleMarks.empty());
            PillButton(dev,InventoryActionRect(4),inv.rank<9?"Ampliar":"Máximo",inventoryPressed==24,false,inv.rank<9);
            PillButton(dev,InventoryActionRect(5),"Cerrar",inventoryPressed==25);
            DrawInventoryDrag(dev);
        }
        if(inventoryComparing)DrawInventoryComparison(dev);
        if(itemConfirm==2&&!saleMarks.empty()){
            const float top=263.f-25.f*float(saleMarks.size());
            Board(dev,{240,top,544,490-top});
            Text(dev,"Confirmar venta",512,top+35,.80f);
            unsigned index=0;
            for(const auto& row:saleMarks){
                const auto& item=row.second;
                const auto label=std::to_string(row.first+1)+"   "+ItemName(item.vnum)+"   x"+std::to_string(item.count);
                Text(dev,label,512,top+78+25*index++,std::min(.63f,472.f/std::max(1.f,TextWidth(label))));
            }
            Text(dev,std::to_string(inv.sale.stacks)+(inv.sale.stacks==1?" pila":" pilas")+"    /    "+std::to_string(inv.sale.units)+(inv.sale.units==1?" unidad":" unidades"),512,352,.57f);
            Text(dev,"Recibirás "+std::to_string(confirmPrice)+" Yang",512,388,.78f,0xffffd66a);
            NpcButton(dev,{312,418,176,42},"Confirmar",itemConfirmFocus==0);
            NpcButton(dev,{536,418,176,42},"Cancelar",itemConfirmFocus==1);
        }else if(itemConfirm){Board(dev,{272,250,480,240});Text(dev,itemConfirm==1?"Confirmar compra":itemConfirm==2?"Confirmar venta":itemConfirm==4?"Usar objeto":"Ampliar inventario",512,289,.80f);
            const auto label=itemConfirm==3?"20 casillas permanentes":ItemName(confirmVnum);const auto lines=WrapNpcText(label,432,.69f);
            for(unsigned n=0;n<lines.size()&&n<2;++n)Text(dev,lines[n],512,326+n*25,.69f);
            Text(dev,itemConfirm==4?(m2::net::IsAutoElixir(confirmVnum)?(confirmItem.sockets[0]?"Desactivar recuperación automática":"Activar recuperación automática"):"Se consumirá una unidad"):std::string(itemConfirm==2?"Recibirás ":"Coste: ")+std::to_string(confirmPrice)+" Yang",512,388,.78f,0xffffd66a);
            NpcButton(dev,{312,418,176,42},inv.action.pending?"Esperando...":"Confirmar",itemConfirmFocus==0);NpcButton(dev,{536,418,176,42},"Cancelar",itemConfirmFocus==1);}
    }
    void InventoryControls(std::ostringstream& json)const {
        WorldActionControls(json);
        const auto emit=[&](const char* name,Rect r){json<<",\""<<name<<"\":["<<originX+r.x*scale<<','<<originY+r.y*scale<<','<<r.w*scale<<','<<r.h*scale<<']';};
        emit("world_inventory",InventoryButtonRect());emit("inventory_grid",InventoryCellRect(inventoryPage*45));emit("inventory_close",InventoryCloseRect());
        emit("inventory_compare",ComparisonButtonRect());emit("inventory_compare_close",ComparisonCloseRect());
        emit("inventory_filter",InventoryFilterRect());
        emit("inventory_search",InventorySearchRect());emit("inventory_search_clear",InventorySearchClearRect());
        for(unsigned n=0;n<6;++n)emit(("inventory_action_"+std::to_string(n)).c_str(),InventoryActionRect(n));
        emit("item_confirm",{312,418,176,42});emit("item_cancel",{536,418,176,42});emit("shop_buy",NpcNextRect());emit("shop_inventory",NpcPrevRect());
        for(const auto& slot:EquipmentRects())if(slot.first==273)emit("inventory_equipment_wrist",slot.second);
        for(const auto& slot:EquipmentRects())if(slot.first==274)emit("inventory_equipment_weapon",slot.second);
        for(const auto& slot:EquipmentRects())if(slot.first==270)emit("inventory_equipment_armor",slot.second);
    }
    void InventoryDiagnostics(std::ostringstream& json)const {
        const auto& inv=game.Inventory();json<<",\"inventory_open\":"<<(inventoryOpen?"true":"false")<<",\"inventory_page\":"<<inventoryPage<<",\"inventory_selected\":"<<inventorySelected
            <<",\"inventory_compare_open\":"<<(inventoryComparing?"true":"false")
            <<",\"inventory_filter\":"<<unsigned(inventoryFilter)
            <<",\"inventory_search_bytes\":"<<inventorySearch.size()<<",\"inventory_search_editing\":"<<(EditingInventorySearch()?"true":"false")
            <<",\"sale_marks\":"<<saleMarks.size()<<",\"sale_stacks\":"<<inv.sale.stacks<<",\"sale_units\":"<<inv.sale.units<<",\"item_confirmation\":"<<itemConfirm<<",\"inventory_drag_active\":"<<(inventoryDrag.active?"true":"false")<<",\"inventory_drops\":"<<inventoryDrops<<",\"inventory_drop_rejects\":"<<inventoryDropRejects<<",\"inventory_ready\":"<<(inv.ready?"true":"false")<<",\"inventory_capacity\":"<<inv.capacity<<",\"inventory_rank\":"<<inv.rank
            <<",\"inventory_hp\":"<<game.World().points[5]<<",\"inventory_max_hp\":"<<game.World().points[6]
            <<",\"inventory_sp\":"<<game.World().points[7]<<",\"inventory_max_sp\":"<<game.World().points[8]<<",\"inventory_move_speed\":"<<game.World().points[19]
            <<",\"inventory_yang\":"<<game.World().points[11]<<",\"inventory_stacks\":"<<inv.items.size()<<",\"inventory_revision\":"<<inv.revision
            <<",\"inventory_sets\":"<<inv.sets<<",\"inventory_updates\":"<<inv.updates<<",\"inventory_deletes\":"<<inv.deletes<<",\"inventory_icons\":"<<inventoryIcons.size()
            <<",\"inventory_action_pending\":"<<(inv.action.pending?"true":"false")<<",\"inventory_action_kind\":"<<unsigned(inv.action.kind)<<",\"inventory_actions_sent\":"<<inv.action.sent
            <<",\"inventory_actions_completed\":"<<inv.action.completed<<",\"inventory_actions_rejected\":"<<inv.action.rejected<<",\"inventory_action_timeouts\":"<<inv.action.timeouts
            <<",\"sale_quote_ready\":"<<(inv.sale.valid?"true":"false")<<",\"sale_quote_total\":"<<inv.sale.total<<",\"inventory_sent_by_kind\":[";
        bool first=true;for(auto n:inv.action.sentByKind){if(!first)json<<',';first=false;json<<n;}json<<']';
        if(qaTerrainControls){json<<",\"inventory_items\":[";first=true;for(const auto& row:inv.items){if(!first)json<<',';first=false;
            json<<"{\"window\":"<<unsigned(row.first.window)<<",\"cell\":"<<row.first.cell<<",\"vnum\":"<<row.second.vnum<<",\"count\":"<<unsigned(row.second.count)<<",\"sockets\":[";
            bool comma=false;for(auto v:row.second.sockets){if(comma)json<<',';comma=true;json<<v;}json<<"],\"attributes\":[";comma=false;
            for(const auto& a:row.second.attributes){if(comma)json<<',';comma=true;json<<'['<<unsigned(a.type)<<','<<a.value<<']';}json<<"]}";}json<<']';}
    }
