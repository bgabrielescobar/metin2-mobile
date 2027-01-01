    std::string TradeReviewLine(unsigned side,unsigned page){
        const auto& items=game.Trade().items[side];
        for(const auto& entry:items){
            const auto& item=entry.second;
            const unsigned lines=m2::net::TradeReviewLines(item);
            if(page>=lines){page-=lines;continue;}
            const auto id="#"+std::to_string(item.vnum);
            const auto slot="Casilla "+std::to_string(entry.first+1)+" · ";
            if(!page)return slot+std::to_string(item.count)+" × "+ItemName(item.vnum)+" ("+id+")";
            for(unsigned i=0;i<item.sockets.size();++i){
                const int value=item.sockets[i];
                if(!value||--page)continue;
                const auto label=slot+"Hueco "+std::to_string(i+1)+" · ";
                if(value==1||value==2)return label+"Vacío ("+std::to_string(value)+")";
                if(value<=0)return label+"No compatible";
                return label+ItemName(value)+" (#"+std::to_string(value)+")";
            }
            for(auto attr:item.attributes){
                if((!attr.type&&!attr.value)||--page)continue;
                return slot+AttributeName(attr.type)+" "+(attr.value>0?"+":"")+std::to_string(attr.value);
            }
        }
        return items.empty()?"Sin objetos":"Sin más detalles";
    }
    void DrawTrade(d3dlite::Device& dev){
        const auto b=ChatPanel();const auto& t=game.Trade();const auto& m=game.Market();
        auto row=[&](float y,const std::string& text,float margin=32.f,std::uint32_t color=0xffffda99){
            ChatText(dev,text,b.x+margin,b.y+y,b.w-2*margin,color);
        };
        auto button=[&](int id,const std::string& label){NpcButton(dev,CommerceBox(id),label,chatPressed==id);};
        if(editing>=m2::input::Field::Yang||b.h<450){
            if(editing==m2::input::Field::StorageKey)row(92,"Clave del almacén   "+std::string(storageKey.size(),'*'));
            else if(editing==m2::input::Field::Yang)row(92,"Yang   "+yangDraft);
            else if(editing==m2::input::Field::ShopTitle)row(92,"Tienda   "+shopTitle);
            else row(92,"Cierra el teclado para continuar");
            return;
        }
        auto selector=[&]{
            const auto list=MarketChoices();
            button(46,"<");button(47,">");
            if(list.empty()){row(262,marketPage==MarketPage::Nearby&&!t.peer?"Sin tiendas cercanas":"Sin pilas disponibles",88);return;}
            const auto cell=list[tradeIndex%list.size()];
            if(!t.peer&&marketPage==MarketPage::Nearby)row(262,m.signs.at(cell),88);
            else{
                const auto& item=!t.peer&&marketPage==MarketPage::Storage&&withdrawing?m.stored.at(cell):game.Inventory().items.at({1,std::uint16_t(cell)});
                row(262,"#"+std::to_string(cell+1)+" · "+std::to_string(item.count)+" × "+ItemName(item.vnum),88);
            }
        };
        if(t.peer){
            for(unsigned i=0;i<2;++i){
                const auto& items=t.items[i];
                row(74+i*59,(i?t.name:"Tú")+(t.accepted[i]?" · Aceptado":"")+" · "+std::to_string(t.gold[i])+" Yang · "+std::to_string(items.size())+" pilas");
                row(99+i*59,TradeReviewLine(i,reviewPage),32,0xffeee8d7);
            }
            button(54,"<");button(55,">");row(204,"Oferta "+std::to_string(reviewPage+1)+" / "+std::to_string(ReviewPages()),88);
            if(!t.waiting&&!t.accepted[0]&&!t.accepted[1]&&!t.unsupported){
                selector();
                const auto choices=MarketChoices();
                if(splitCell>=0)row(313,"Esperando al servidor...");
                else if(!choices.empty()){
                    const auto& item=game.Inventory().items.at({1,std::uint16_t(choices[tradeIndex%choices.size()])});
                    if(m2::net::CanSplitTradeStack(item,1)){button(72,"-");button(73,"+");}
                    button(48,tradeUnits&&tradeUnits<item.count?"Separar "+std::to_string(tradeUnits)+" de "+std::to_string(item.count):
                        "Ofrecer "+std::to_string(item.count));
                }
                if(!t.gold[0]){button(52,yangDraft.empty()?"Cantidad de Yang":yangDraft);button(53,"Ofrecer Yang");}
                else row(363,"Ya has ofrecido Yang");
            }
            button(49,t.unsupported?"No compatible":t.waiting||t.accepted[0]?"Esperando":tradeConfirm==t.revision?"Confirmar":"Aceptar");
            button(50,"Cancelar");
        }else if(marketPage==MarketPage::Home){
            row(94,"Saldo   "+std::to_string(game.World().points[11])+" Yang");
            button(51,"Intercambiar con la selección");button(56,"Almacén");
            button(57,Selling()?"Gestionar mi tienda":"Crear tienda privada");button(58,"Tiendas cercanas");
        }else{
            button(69,marketPage==MarketPage::Storage?"Cerrar almacén":"Volver a comercio");
            if(marketPage==MarketPage::Storage){
                if(m.password){
                    row(103,"Clave de tu almacén");
                    button(59,storageKey.empty()?"Introducir clave":std::string(storageKey.size(),'*'));button(60,"Abrir");
                }else{
                    row(95,"Almacén · "+std::to_string(m.stored.size())+(m.stored.size()==1?" pila · ":" pilas · ")+std::to_string(m.capacity)+" casillas");
                    button(61,withdrawing?"Ver inventario":"Ver contenido del almacén");
                    row(215,withdrawing?"En el almacén":"En tu inventario");
                    selector();button(62,withdrawing?"Retirar pila":"Depositar pila");
                }
            }else if(marketPage==MarketPage::Nearby){
                row(119,"Tiendas de jugadores");row(166,"Acércate al vendedor para comprar.");
                selector();button(68,"Ver tienda");
            }else if(Selling()){
                row(120,"Tienda abierta");row(165,m.signs.at(game.World().vid));button(67,"Cerrar mi tienda");
            }else{
                button(63,shopTitle.empty()?"Nombre de la tienda":shopTitle);
                if(listings.empty())row(159,"Añade artículos con un precio por pila");
                else{
                    const auto& l=listings[listingIndex];
                    button(70,"<");button(71,">");
                    row(142,std::to_string(listingIndex+1)+"/"+std::to_string(listings.size())+" · "+std::to_string(l.item.count)+" × "+ItemName(l.item.vnum),86);
                    row(168,std::to_string(l.price)+" Yang por la pila",86);
                }
                row(211,"Necesitas una bolsa y quitarte la armadura.");
                selector();button(65,"Publicar tienda");button(66,"Quitar de la lista");
                button(52,yangDraft.empty()?"Precio en Yang":yangDraft);button(64,"Añadir a la lista");
            }
        }
        row(b.h-93,t.unsupported?"Oferta no compatible. Cancela el intercambio.":privateNotice,22,0xffffbd82);
    }
