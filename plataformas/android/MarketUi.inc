enum class MarketPage {Home,Storage,Sell,Nearby};
    MarketPage marketPage=MarketPage::Home;
    std::string storageKey,yangDraft,shopTitle,marketConfirm;
    std::vector<m2::net::ShopListing> listings;
    unsigned reviewPage=0,reviewMax=0,marketSeen=0,listingIndex=0;
    bool withdrawing=false;
    unsigned tradeUnits=0,splitCompleted=0,quantityRevision=0;
    int splitCell=-1;
    m2::net::InventoryItem splitPart{};
    void SyncTradeStack(bool& changed){
        const auto& inv=game.Inventory();
        if(!game.Trade().peer){tradeUnits=0;splitCell=-1;return;}
        if(tradeUnits&&quantityRevision!=inv.revision){tradeUnits=0;changed=true;}
        if(splitCell<0||inv.action.pending)return;
        const auto list=MarketChoices();
        const auto it=std::find(list.begin(),list.end(),unsigned(splitCell));
        if(inv.action.completed==splitCompleted+1&&it!=list.end()&&
           inv.items.at({1,std::uint16_t(splitCell)})==splitPart){
            tradeIndex=unsigned(it-list.begin());
            privateNotice="Pila separada. Revisa la cantidad y pulsa Ofrecer.";
        }else privateNotice="División sin confirmar. Revisa el inventario.";
        splitCell=-1;tradeUnits=0;changed=true;
    }
    void ResetMarket(){
        tradeUnits=0;splitCell=-1;
        Erase(storageKey);yangDraft.clear();shopTitle.clear();marketConfirm.clear();listings.clear();
        marketPage=MarketPage::Home;reviewPage=reviewMax=marketSeen=listingIndex=tradeIndex=0;withdrawing=false;
    }
    bool Selling()const{return game.Market().signs.count(game.World().vid)!=0;}
    void SyncMarket(bool& changed){
        const auto& m=game.Market();
        if(marketSeen==m.revision)return;
        marketSeen=m.revision;marketConfirm.clear();changed=true;
        if(m.password||m.capacity){
            marketPage=MarketPage::Storage;
            if(!chatOpen&&WorldToolbarAvailable()){OpenChat();privateOpen=socialOpen=tradeTab=true;guildTab=false;}
            privateNotice=m.wrong?"Clave incorrecta":"";
        }else if(marketPage==MarketPage::Storage){marketPage=MarketPage::Home;Erase(storageKey);}
        if(Selling()){listings.clear();listingIndex=0;marketPage=MarketPage::Sell;privateNotice.clear();}
    }
    std::string MarketIdentity()const{
        return std::to_string(game.Trade().revision)+"/"+std::to_string(game.Inventory().revision)+"/"+
            std::to_string(game.Market().revision)+"/"+std::to_string(game.Target().vid)+"/"+std::to_string(tradeIndex);
    }
    unsigned YangValue()const{
        std::uint64_t value=0;
        for(auto c:yangDraft){if(c<'0'||c>'9')return 0;value=value*10+c-'0';if(value>=2000000000u)return 0;}
        return unsigned(value);
    }
    Rect MarketBox(int id)const{
        const auto b=ChatPanel();const float x=b.x,y=b.y,w=b.w;
        auto full=[&](float top)->Rect{return {x+30,y+top,w-60,43};};
        auto half=[&](float top,bool right)->Rect{return {x+24+(right?w/2:0),y+top,w/2-36,43};};
        switch(id){
        case 46:case 47:return {x+(id==46?18:w-76),y+234,58,43};
        case 48:return {x+86,y+284,w-172,43};
        case 72:case 73:return {x+(id==72?18:w-76),y+284,58,43};
        case 49:case 50:return half(b.h-63,id==50);
        case 51:return full(126);
        case 52:case 53:return half(335,id==53);
        case 54:case 55:return {x+(id==54?18:w-76),y+177,58,40};
        case 56:return full(186);
        case 57:return full(246);
        case 58:return full(306);
        case 59:return full(139);
        case 60:return full(203);
        case 61:return full(134);
        case 62:return full(292);
        case 63:return full(62);
        case 64:return half(335,true);
        case 65:case 66:return half(284,id==66);
        case 67:case 68:return full(303);
        case 69:return full(b.h-63);
        case 70:case 71:return {x+(id==70?18:w-76),y+133,58,41};
        default:return {};
        }
    }
    std::vector<unsigned> MarketChoices()const{
        std::vector<unsigned> result;
        const bool trade=game.Trade().peer!=0;
        if(!trade&&marketPage==MarketPage::Nearby){
            for(const auto& [vid,title]:game.Market().signs)
                if(vid!=game.World().vid&&game.Actors().count(vid))result.push_back(vid);
        }else if(!trade&&marketPage==MarketPage::Storage&&withdrawing){
            for(const auto& [cell,item]:game.Market().stored)result.push_back(cell);
        }else for(const auto& [pos,item]:game.Inventory().items){
            if(pos.window!=1||pos.cell>=270||!item.count)continue;
            if(trade){
                if((item.antiFlags&(1u<<13))||std::any_of(game.Trade().sources.begin(),game.Trade().sources.end(),
                    [cell=pos.cell](const auto& entry){return entry.second==cell;}))continue;
            }else if(marketPage==MarketPage::Sell){
                if(item.vnum==50200||item.vnum==71049||(item.antiFlags&((1u<<13)|(1u<<16)))||
                   std::any_of(listings.begin(),listings.end(),[slot=pos](const auto& l){return l.pos==slot;}))continue;
            }else if(item.antiFlags&(1u<<17))continue;
            result.push_back(pos.cell);
        }
        return result;
    }
    unsigned TradeSelectionCount()const{
        if(!game.Trade().peer)return 0;
        const auto choices=MarketChoices();
        return choices.empty()?0:game.Inventory().items.at({1,std::uint16_t(choices[tradeIndex%choices.size()])}).count;
    }
    unsigned ReviewPages()const{
        unsigned pages=1;
        for(const auto& side:game.Trade().items){
            unsigned count=0;
            for(const auto& entry:side)count+=m2::net::TradeReviewLines(entry.second);
            pages=std::max(pages,count);
        }
        return pages;
    }
    int MarketControl(float x,float y)const{
        const auto& t=game.Trade();const auto& m=game.Market();
        auto match=[&](std::initializer_list<int> ids){
            for(int i:ids)if(Inside(MarketBox(i),x,y))return i;
            return 0;
        };
        if(t.peer){
            if(splitCell>=0)return match({50});
            if(int i=match({49,50,54,55}))return i;
            if(t.waiting||t.accepted[0]||t.accepted[1]||t.unsupported)return 0;
            return match({46,47,48,52,53,72,73});
        }
        if(marketPage==MarketPage::Home)return match({51,56,57,58});
        if(int i=match({69}))return i;
        if(marketPage==MarketPage::Storage)return m.password?match({59,60}):m.capacity?match({46,47,61,62}):0;
        if(marketPage==MarketPage::Nearby)return match({46,47,68});
        return Selling()?match({67}):match({46,47,52,63,64,65,66,70,71});
    }
    int FreeStorage(unsigned height)const{
        const auto& m=game.Market();
        std::vector<bool> used(m.capacity);
        for(const auto& [at,item]:m.stored)
            for(unsigned k=0;k<ItemSize(item.vnum)&&at+k*5<m.capacity;++k)used[at+k*5]=true;
        for(unsigned i=0;i<m.capacity;++i){
            bool ok=true;
            for(unsigned k=0;k<height;++k)if(i+5*k>=m.capacity||used[i+5*k]||(i+5*k)/45!=i/45)ok=false;
            if(ok)return int(i);
        }
        return -1;
    }
    void MarketAction(int id){
        const auto& t=game.Trade();const auto& m=game.Market();
        if(id!=65&&id!=67&&id!=62)marketConfirm.clear();
        if(id==52||id==59||id==63){
            using F=m2::input::Field;
            const auto f=id==52?F::Yang:id==59?F::StorageKey:F::ShopTitle;
            if(m2::input::Show(activity,f,id==52?yangDraft:id==59?storageKey:shopTitle,id==59,id==52?10:id==59?6:32))editing=f;
            return;
        }
        if(id==49){
            if(t.waiting||t.unsupported||t.accepted[0])return;
            if(reviewMax+1<ReviewPages()){privateNotice="Revisa todas las páginas con >";return;}
            if(tradeConfirm!=t.revision){tradeConfirm=t.revision;privateNotice="Confirma solo si estás de acuerdo";}
            else if(!game.AcceptTrade(tradeConfirm))privateNotice="Falta una oferta válida";
        }else if(id==50)game.CancelTrade();
        else if(id==51)privateNotice=game.StartTrade(game.Target().vid)?"Solicitud enviada":"Selecciona a otro jugador cercano";
        else if(id==53){
            if(!game.OfferYang(YangValue()))privateNotice="Revisa el importe o el saldo disponible";
            else yangDraft.clear();
        }else if(id==54||id==55){
            if(id==54&&reviewPage)--reviewPage;
            if(id==55&&reviewPage+1<ReviewPages())++reviewPage;
            reviewMax=std::max(reviewMax,reviewPage);
        }else if(id==56){
            tradeIndex=0;withdrawing=false;
            if(m.capacity||m.password)marketPage=MarketPage::Storage;
            else privateNotice=game.RequestStorage()?"Si no tienes almacén, visita al guardián":"Cierra las otras ventanas";
        }else if(id==57||id==58){
            marketPage=id==57?MarketPage::Sell:MarketPage::Nearby;tradeIndex=0;yangDraft.clear();
        }else if(id==60){
            privateNotice=game.UnlockStorage(storageKey)?"Accediendo...":"Revisa la clave";Erase(storageKey);
        }else if(id==61){withdrawing=!withdrawing;tradeIndex=0;}
        else if(id==65||id==67||id==62){
            const std::string mark=std::to_string(id)+":"+MarketIdentity();
            if(marketConfirm!=mark){
                marketConfirm=mark;
                privateNotice=id==65?"Confirma precios y consumo de bolsa":id==67?"Pulsa de nuevo para cerrar":"Pulsa de nuevo para mover la pila";
                return;
            }
            marketConfirm.clear();
            if(id==65){privateNotice=game.PublishShop(shopTitle,listings)?"Apertura solicitada":"Revisa la bolsa, el título y las pilas";return;}
            if(id==67){privateNotice=game.EndShop()?"Cierre solicitado":"No se pudo cerrar";return;}
            const auto choices=MarketChoices();if(choices.empty())return;
            const auto cell=choices[tradeIndex%choices.size()];
            const auto& item=withdrawing?m.stored.at(cell):game.Inventory().items.at({1,std::uint16_t(cell)});
            const int dest=withdrawing?EmptyInventoryCell(ItemSize(item.vnum)):FreeStorage(ItemSize(item.vnum));
            if(dest<0||!game.MoveStorage(!withdrawing,withdrawing?dest:cell,withdrawing?cell:dest,item))privateNotice="Sin espacio o acción no disponible";
            else privateNotice="Movimiento solicitado";
        }else if(id==69){
            if(m.password||m.capacity)game.CloseStorage();
            Erase(storageKey);marketPage=MarketPage::Home;tradeIndex=0;yangDraft.clear();
        }else if(id==66||id==70||id==71){
            if(listings.empty())return;
            if(id==66){listings.erase(listings.begin()+listingIndex);listingIndex=0;}
            else listingIndex=unsigned((listingIndex+listings.size()+(id==70?-1:1))%listings.size());
        }else{
            const auto choices=MarketChoices();if(choices.empty())return;
            const auto cell=choices[tradeIndex%choices.size()];
            if(id==72||id==73){
                const auto& item=game.Inventory().items.at({1,std::uint16_t(cell)});
                if(!m2::net::CanSplitTradeStack(item,1))return;
                const unsigned n=tradeUnits?tradeUnits:item.count;
                tradeUnits=id==72?(n>1?n-1:1):std::min(n+1,unsigned(item.count));
                quantityRevision=game.Inventory().revision;privateNotice.clear();
            }else if(id==68){
                if(game.VisitShop(cell))CloseChat();else privateNotice="Acércate a la tienda";
            }else if(id==48||id==64){
                const m2::net::ItemPosition pos{1,std::uint16_t(cell)};
                const auto& item=game.Inventory().items.at(pos);
                if(id==48){
                    if(tradeUnits&&tradeUnits<item.count){
                        const int dest=EmptyInventoryCell(ItemSize(item.vnum));
                        if(dest<0){privateNotice="Necesitas espacio para separar la pila";return;}
                        if(!game.SplitTradeStack(pos,{1,std::uint16_t(dest)},item,tradeUnits)){
                            privateNotice="No se pudo separar esta pila";return;
                        }
                        splitCell=dest;splitCompleted=game.Inventory().action.completed;
                        splitPart=item;splitPart.count=std::uint8_t(tradeUnits);
                        tradeUnits=0;privateNotice="Separando la pila...";return;
                    }
                    if(!game.OfferItem(pos,item,ItemSize(item.vnum)))privateNotice="Objeto incompatible o sin espacio";
                }else if(YangValue()&&listings.size()<40){
                    listings.push_back({pos,item,YangValue(),ItemSize(item.vnum)});
                    listingIndex=unsigned(listings.size()-1);yangDraft.clear();
                }else privateNotice="Escribe el precio total de la pila";
            }else{
                tradeUnits=0;
                tradeIndex=unsigned((tradeIndex+choices.size()+(id==46?-1:1))%choices.size());
                if(!t.peer)yangDraft.clear();
            }
        }
    }
