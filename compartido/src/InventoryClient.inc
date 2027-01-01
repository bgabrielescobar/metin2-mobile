    void ResetItems(){saleRows.clear();workshop={};craftSlots.clear();inventory={};itemFrames.clear();itemStarted={};quoteStarted={};}
    bool ItemReady(bool capacity=true,bool split=false)const{return (split||!trade.peer)&&!market.capacity&&!market.signs.count(world.vid)&&state==GameState::World&&cipher.active&&!combat.dead&&!combat.stunned&&world.points[5]>0&&!ground.pending&&!revival.pending&&!skills.pending&&!SkillCastMs()&&!inventory.action.pending&&(!capacity||(inventory.capacityKnown&&inventory.ready));}
    bool ItemCommand(const std::string& text,ItemAction kind){
        if(text.size()>180)return false;std::vector<unsigned char> p(6+text.size(),0);Write16(p.data(),0x0601);Write16(p.data()+2,std::uint16_t(p.size()));
        std::memcpy(p.data()+5,text.data(),text.size());return QueueItem(p.data(),p.size(),kind);
    }
    bool QueueItem(const void* p,std::size_t size,ItemAction kind){
        if(!Queue(p,size))return false;itemFrames.push_back({output.size(),kind});
        auto& a=inventory.action;a.kind=kind;a.useVnum=kind==ItemAction::Use?itemSnapshot.vnum:0;a.pending=true;++a.queued;a.message="Procesando...";
        itemStarted=Clock::now();itemGold=world.points[11];itemState=inventory.statePackets;itemResult=inventory.resultPackets;
        itemSaleResult=inventory.saleResults;itemPreview=inventory.salePreviews;++inventory.revision;return true;
    }
    bool SyncInventory(){return ItemReady(false)&&ItemCommand("/inventario sync",ItemAction::Sync);}
    bool UseItem(ItemPosition pos,const InventoryItem& expected){
        if(!ItemReady()||npc.shop.open||npc.dialogue.visible||npc.awaitingReply||npc.answerPending||npc.shopClosing||
           !NormalizeItemPosition(pos)||pos.window!=1||pos.cell>=inventory.capacity)return false;
        const auto* item=FindInventoryItem(inventory,pos);if(!item||!(*item==expected))return false;
        itemFrom=pos;itemSnapshot=*item;inventory.sale.valid=false;
        std::array<unsigned char,7> p{};Write16(p.data(),0x0501);Write16(p.data()+2,p.size());p[4]=1;Write16(p.data()+5,pos.cell);
        return QueueItem(p.data(),p.size(),ItemAction::Use);
    }
    unsigned splitUnits=0;
    bool MoveItem(ItemPosition from,ItemPosition to,unsigned amount=0,const InventoryItem* expected=nullptr){
        if(!ItemReady(!expected,expected!=nullptr)||npc.shop.open||!NormalizeItemPosition(from)||!NormalizeItemPosition(to)||from.window!=1||to.window!=1||from.cell>=302||to.cell>=302||from==to||
           (from.cell<270&&from.cell>=inventory.capacity)||(to.cell<270&&to.cell>=inventory.capacity)||FindInventoryItem(inventory,to))return false;
        const auto* item=FindInventoryItem(inventory,from);if(!item)return false;
        if(expected){
            if(!CanExtendTrade()||from.cell>=270||to.cell>=270||!(*item==*expected)||
               !CanSplitTradeStack(*item,amount))return false;
            for(const auto& source:trade.sources)if(source.second==from.cell)return false;
        }
        splitUnits=amount;
        itemFrom=from;itemTo=to;itemSnapshot=*item;
        std::array<unsigned char,11> p{};Write16(p.data(),0x0504);Write16(p.data()+2,p.size());p[4]=from.window;Write16(p.data()+5,from.cell);p[7]=to.window;Write16(p.data()+8,to.cell);p[10]=static_cast<unsigned char>(amount);
        return QueueItem(p.data(),p.size(),ItemAction::Move);
    }
    bool BuyShopItem(unsigned pos,std::uint32_t vnum,std::uint32_t price){
        if(!ItemReady()||!npc.shop.open||pos>=npc.shop.tabs.size()*40||npc.shop.tabs[pos/40].currency!=0)return false;
        const auto& item=npc.shop.tabs[pos/40].items[pos%40];if(!item.vnum||item.vnum!=vnum||item.price!=price||world.points[11]<0||price>unsigned(world.points[11]))return false;
        itemVnum=vnum;itemAmount=InventoryItemCount(inventory,vnum);itemPrice=price;itemUnits=item.count;
        const std::array<unsigned char,7> p{{1,8,7,0,1,1,static_cast<unsigned char>(pos)}};return QueueItem(p.data(),p.size(),ItemAction::Buy);
    }
    // One complete /vender quote command, including separators, fits in 180 bytes.
    std::map<unsigned,InventoryItem> saleRows;
    bool QuoteBatchSale(const std::vector<ItemPosition>& rows){
        if(!ItemReady()||!npc.shop.open||rows.empty()||rows.size()>8)return false;
        std::map<unsigned,InventoryItem> snapshot;
        std::string command="/vender quote ";
        for(auto pos:rows){
            // NPC Sell still receives a BYTE cell on the server.
            if(!NormalizeItemPosition(pos)||pos.window!=1||pos.cell>=inventory.capacity||pos.cell>=256)return false;
            const auto* item=FindInventoryItem(inventory,pos);
            if(!item||!item->count||(item->antiFlags&(1u<<8))||!snapshot.emplace(pos.cell,*item).second)return false;
            if(snapshot.size()>1)command+=',';
            command+=std::to_string(pos.cell)+":"+std::to_string(item->vnum)+":"+std::to_string(item->count);
        }
        if(!ItemCommand(command+";",ItemAction::Quote))return false;
        saleRows=std::move(snapshot);inventory.sale={};return true;
    }
    bool SaleMatches()const{
        if(saleRows.empty()||saleRows.size()!=inventory.sale.stacks)return false;
        unsigned units=0;
        for(const auto& row:saleRows){
            const auto* item=FindInventoryItem(inventory,{1,std::uint16_t(row.first)});
            if(!item||!(*item==row.second))return false;
            units+=item->count;
        }
        return units==inventory.sale.units;
    }
    bool SaleRemoved()const{
        for(const auto& row:saleRows)if(FindInventoryItem(inventory,{1,std::uint16_t(row.first)}))return false;
        return !saleRows.empty();
    }
    bool ConfirmSale(std::uint32_t token){
        if(!ItemReady()||!npc.shop.open||!inventory.sale.valid||inventory.sale.token!=token||!SaleMatches()||
           Clock::now()-quoteStarted>std::chrono::seconds(25)||world.points[11]<0||
           std::uint64_t(world.points[11])+inventory.sale.total>=2000000000u)return false;
        itemPrice=inventory.sale.total;return ItemCommand("/vender confirm "+std::to_string(token),ItemAction::Sale);
    }
    bool SortInventory(){if(!ItemReady())return false;inventory.sale.valid=false;return ItemCommand("/inventario sort",ItemAction::Sort);}
    bool ExpandInventory(unsigned rank){if(!ItemReady()||rank!=inventory.rank||rank>=9||!inventory.nextPrice||world.points[11]<0||inventory.nextPrice>unsigned(world.points[11]))return false;
        itemPrice=inventory.nextPrice;itemRank=rank;return ItemCommand("/inventario buy "+std::to_string(rank),ItemAction::Expand);}
    void CheckItemAction(){
        auto& a=inventory.action;if(!a.pending)return;bool done=false,rejected=false;
        switch(a.kind){
        case ItemAction::Sync:done=inventory.statePackets>itemState;break;
        case ItemAction::Move:{const auto* to=FindInventoryItem(inventory,itemTo);const auto* from=FindInventoryItem(inventory,itemFrom);
            if(splitUnits){
                auto part=itemSnapshot,rest=itemSnapshot;
                part.count=static_cast<unsigned char>(splitUnits);rest.count-=part.count;
                done=from&&to&&*from==rest&&*to==part;
            }else done=!from&&to&&*to==itemSnapshot;
            break;}
        case ItemAction::Use:{const auto* item=FindInventoryItem(inventory,itemFrom);
            if(IsAutoElixir(itemSnapshot.vnum)){
                done=item&&ElixirToggled(itemSnapshot,*item);
                break;
            }
            auto remaining=itemSnapshot;--remaining.count;
            done=remaining.count?(item&&*item==remaining):!item;break;}
        case ItemAction::Buy:done=InventoryItemCount(inventory,itemVnum)>=itemAmount+itemUnits&&std::int64_t(world.points[11])==std::int64_t(itemGold)-itemPrice;break;
        case ItemAction::Quote:done=inventory.salePreviews>itemPreview&&inventory.sale.valid;if(done)quoteStarted=Clock::now();
            if(done&&!SaleMatches()){inventory.sale.valid=false;rejected=true;done=false;break;}
            rejected=inventory.saleResults>itemSaleResult&&!inventory.lastResultOk;break;
        case ItemAction::Sale:done=inventory.saleResults>itemSaleResult&&inventory.lastResultOk&&SaleRemoved()&&std::int64_t(world.points[11])==std::int64_t(itemGold)+itemPrice;
            rejected=inventory.saleResults>itemSaleResult&&!inventory.lastResultOk;break;
        case ItemAction::Sort:done=inventory.resultPackets>itemResult&&inventory.lastResultOk;rejected=inventory.resultPackets>itemResult&&!inventory.lastResultOk;break;
        case ItemAction::Expand:done=inventory.statePackets>itemState&&inventory.rank==itemRank+1&&std::int64_t(world.points[11])==std::int64_t(itemGold)-itemPrice&&inventory.resultPackets>itemResult&&inventory.lastResultOk;
            rejected=inventory.resultPackets>itemResult&&!inventory.lastResultOk;break;
        default:break;
        }
        if(done||rejected){a.pending=false;if(done)++a.completed;else ++a.rejected;
            if(done&&a.kind!=ItemAction::Sort&&a.kind!=ItemAction::Expand&&a.kind!=ItemAction::Sale)a.message=a.kind==ItemAction::Use?(IsAutoElixir(itemSnapshot.vnum)?(itemSnapshot.sockets[0]?"Elixir desactivado":"Elixir activado"):"Consumo registrado por el servidor"):a.kind==ItemAction::Quote?"Revisa el precio antes de vender":a.kind==ItemAction::Buy?"Compra completada":a.kind==ItemAction::Move?"Objeto movido":inventory.ready?"Inventario actualizado":"Preparando inventario...";
            ++inventory.revision;}
    }
    bool ItemChat(const unsigned char* p,std::size_t size){
        if(size<10||p[4]!=5||Read32(p+5)!=0)return true;
        std::string text(reinterpret_cast<const char*>(p+10),size-10);if(!text.empty()&&text.back()=='\0')text.pop_back();
        if(text=="CloseRestartWindow"){++revival.closeCommands;++revival.revision;return true;}
        if(text.rfind("QuestNav",0)==0){ReadQuestRouteCommand(text);return true;}
        std::string error;const int applied=ApplyInventoryCommand(text,inventory,error);
        if(applied<0){Fail("PROTOCOL_ERROR","Estado de inventario incompatible.");return false;}return true;
    }
