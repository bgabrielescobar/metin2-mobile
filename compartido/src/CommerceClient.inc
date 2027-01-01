TradeState trade;
    unsigned offeredCell=0,offeredHeight=1,offeredSource=0;
    Clock::time_point tradeDeadline{};
    bool CanExtendTrade()const{
        return trade.peer&&!trade.waiting&&!trade.unsupported&&!trade.accepted[0]&&!trade.accepted[1];
    }
    void AwaitTrade(){
        trade.waiting=true;trade.revision=++tradeSerial;
        tradeDeadline=Clock::now()+std::chrono::seconds(6);
    }
    bool OfferYang(unsigned amount){
        if(!CanExtendTrade()||trade.gold[0]||!amount||amount>=2000000000u||world.points[11]<0||
           amount>unsigned(world.points[11])||!TradePacket(3,amount))return false;
        AwaitTrade();return true;
    }
    std::uint64_t tradeSerial=0;
    bool TradePacket(unsigned char kind,std::uint32_t arg=0,ItemPosition pos={}){
        if(!SocialReady())return false;
        unsigned char wire[13]={};
        Write16(wire,0x0508);Write16(wire+2,13);wire[4]=kind;Write32(wire+5,arg);
        if(kind==1){wire[9]=static_cast<unsigned char>(offeredCell);wire[10]=pos.window;Write16(wire+11,pos.cell);}
        return Queue(wire,sizeof(wire));
    }
    bool StartTrade(std::uint32_t vid){
        const auto a=actors.find(vid);
        return ItemReady(false)&&!npc.shop.open&&!npc.dialogue.visible&&vid&&vid!=world.vid&&
            target.vid==vid&&target.requestedVid==vid&&a!=actors.end()&&!a->second.dead&&
            IsPlayerActor(a->second)&&TradePacket(0,vid);
    }
    bool OfferItem(ItemPosition pos,const InventoryItem& expected,unsigned height){
        const auto* item=FindInventoryItem(inventory,pos);
        if(!CanExtendTrade()||!height||height>3||inventory.action.pending||pos.window!=1||pos.cell>=270||
           !item||!(*item==expected)||!item->count||(item->antiFlags&(1u<<13)))return false;
        if(!ReviewableTradeItem(*item))return false;
        std::array<bool,12> used{};
        for(const auto& [cell,h]:trade.heights){
            if(trade.sources.at(cell)==pos.cell)return false;
            for(unsigned k=0;k<h;++k)used[cell+4*k]=true;
        }
        for(unsigned i=0;i+4*(height-1)<12;++i){
            bool free=true;
            for(unsigned k=0;k<height;++k)if(used[i+4*k])free=false;
            if(!free)continue;
            offeredCell=i;offeredSource=pos.cell;offeredHeight=height;
            if(!TradePacket(1,0,pos))return false;
            AwaitTrade();return true;
        }
        return false;
    }
    bool AcceptTrade(std::uint64_t revision){
        if(inventory.action.pending||!trade.peer||trade.revision!=revision||trade.waiting||trade.unsupported||trade.accepted[0]||
           (trade.items[0].empty()&&trade.items[1].empty()&&!trade.gold[0]&&!trade.gold[1])||!TradePacket(4))return false;
        AwaitTrade();return true;
    }
    void ReceiveTrade(const unsigned char* p,std::size_t size){
        if(size!=62){if(trade.peer){trade.unsupported=true;trade.revision=++tradeSerial;}return;}
        const auto kind=p[4];
        const unsigned side=p[5]?0:1;
        const auto arg=Read32(p+6);
        if(kind==0||kind==5){
            trade={};trade.revision=++tradeSerial;
            if(kind==0){
                trade.peer=arg;
                auto it=actors.find(arg);
                if(it==actors.end()||!IsPlayerActor(it->second)){trade.unsupported=true;TradePacket(5);}
                else trade.name=it->second.name;
            }
            return;
        }
        if(!trade.peer)return;
        trade.revision=++tradeSerial;
        if(kind==4){
            trade.accepted[side]=arg!=0;
            if(!side)trade.waiting=false;
            return;
        }
        trade.accepted={};
        if(kind==1){
            const auto cell=Read16(p+11);
            const auto count=Read32(p+13);
            if(!arg||!count||count>255||cell>=12||trade.items[side].count(cell)||(!side&&(!trade.waiting||offeredCell!=cell||cell+4*(offeredHeight-1)>=12))){trade.unsupported=true;return;}
            auto& order=trade.order[side];
            auto hole=std::find(order.begin(),order.end(),12u);
            if(hole==order.end())order.push_back(cell);else *hole=cell;
            if(!side){trade.sources[cell]=offeredSource;trade.heights[cell]=offeredHeight;}
            auto& item=trade.items[side][cell];item.vnum=arg;item.count=static_cast<unsigned char>(count);
            for(unsigned i=0;i<6;++i)item.sockets[i]=Signed32(p+17+i*4);
            for(unsigned i=0;i<7;++i)item.attributes[i]={p[41+3*i],Signed16(p+42+3*i)};
            if(!ReviewableTradeItem(item))trade.unsupported=true;
            if(!side)trade.waiting=false;
        }else if(kind==2){
            // The server reports its internal item index, not the display cell.
            auto& order=trade.order[side];
            if(arg>=order.size()||order[arg]>=12){trade.unsupported=true;return;}
            const auto cell=order[arg];order[arg]=12;
            trade.items[side].erase(cell);
            if(!side){trade.sources.erase(cell);trade.heights.erase(cell);}
        }else if(kind==3){
            trade.gold[side]=arg;
            if(!side)trade.waiting=false;
        }
        else trade.unsupported=true;
    }
