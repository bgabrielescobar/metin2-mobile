MarketState market;
    Clock::time_point lastMarketAction{};
    bool MarketReady()const{
        return ItemReady(false)&&!npc.shop.open&&!npc.dialogue.visible&&!npc.shopClosing&&!npc.answerPending&&!npc.awaitingReply;
    }
    bool MarketSend(std::string cmd){
        if(!SocialReady()||cmd.size()>64)return false;
        unsigned char wire[72]={};
        Write16(wire,0x0601);Write16(wire+2,static_cast<unsigned short>(cmd.size()+6));
        std::memcpy(wire+5,cmd.data(),cmd.size());
        const bool ok=Queue(wire,cmd.size()+6);
        std::fill(cmd.begin(),cmd.end(),0);std::fill(std::begin(wire),std::end(wire),0);
        return ok;
    }
    bool UnlockStorage(const std::string& pass){
        if(!market.password||market.capacity||pass.empty()||pass.size()>6||
           !std::all_of(pass.begin(),pass.end(),[](unsigned char c){return c>32&&c<127&&c!='"';}))return false;
        if(!MarketSend("/safebox_password "+pass))return false;
        market.password=market.wrong=false;++market.revision;return true;
    }
    bool CloseStorage(){
        if(market.capacity&&!MarketSend("/safebox_close"))return false;
        MarketCommand("CloseSafebox");return true;
    }
    void MarketCommand(std::string_view command){
        if(command=="ShowMeSafeboxPassword"){
            market.password=true;market.wrong=false;++market.revision;
        }else if(command=="CloseSafebox"){
            market.capacity=0;market.password=market.wrong=false;market.stored.clear();++market.revision;
        }
    }
    void ReceiveMarket(unsigned header,const unsigned char* p,std::size_t size){
        if(header==0x0811&&size==41){
            const auto id=Read32(p+4);std::string title;
            if(!id||!Text(p+8,33,title,false))return;
            if(title.empty())market.signs.erase(id);else market.signs[id]=title;
        }else if(header==0x0832&&size==4){
            market.wrong=market.password=true;
        }else if(header==0x0833&&size==5&&p[4]<=45){
            market.capacity=p[4]*5u;market.password=market.wrong=false;
            for(auto it=market.stored.lower_bound(market.capacity);it!=market.stored.end();)it=market.stored.erase(it);
        }else if((header==0x0830||header==0x0831)&&size>=7&&p[4]==3){
            const auto slot=Read16(p+5);
            if(slot>=market.capacity)return;
            if(header==0x0831)market.stored.erase(slot);
            else if(size==66){
                // Storage does not initialize the inventory highlight flag.
                unsigned char buf[66];std::memcpy(buf,p,66);Write16(buf,0x0511);buf[4]=1;buf[20]=0;
                GameInventory tmp;std::string error;
                if(!ApplyInventoryPacket(buf,66,tmp,error))return;
                market.stored[slot]=tmp.items.begin()->second;
            }
        }else return;
        ++market.revision;
    }
    bool MoveStorage(bool deposit,unsigned bag,unsigned slot,const InventoryItem& expected){
        if(!SocialReady()||slot>=market.capacity||bag>=inventory.capacity||bag>=270||trade.peer||inventory.action.pending)return false;
        const ItemPosition pos{1,static_cast<std::uint16_t>(bag)};
        const auto* item=FindInventoryItem(inventory,pos);
        const auto stored=market.stored.find(slot);
        if(deposit){
            if(!item||!(*item==expected)||(item->antiFlags&(1u<<17))||stored!=market.stored.end())return false;
        }else if(item||stored==market.stored.end()||!(stored->second==expected))return false;
        if(Clock::now()-lastMarketAction<std::chrono::milliseconds(350))return false;
        unsigned char wire[8]={};Write16(wire,deposit?0x0820:0x0821);Write16(wire+2,8);
        wire[4]=static_cast<unsigned char>(slot);wire[5]=1;Write16(wire+6,pos.cell);
        if(!Queue(wire,8))return false;
        lastMarketAction=Clock::now();return true;
    }
    bool PublishShop(const std::string& title,const std::vector<ShopListing>& rows){
        if(!MarketReady()||rows.empty()||rows.size()>40||title.empty()||title.size()>32||
           title.find_first_not_of(' ')==std::string::npos||
           std::any_of(title.begin(),title.end(),[](unsigned char c){return c<32||c==127||c=='|';})||
           (!InventoryItemCount(inventory,50200)&&!InventoryItemCount(inventory,71049))||
           Clock::now()-lastMarketAction<std::chrono::seconds(3))return false;
        std::vector<unsigned char> wire(38+rows.size()*13,0);
        Write16(wire.data(),0x0802);Write16(wire.data()+2,static_cast<unsigned short>(wire.size()));
        std::memcpy(wire.data()+4,title.data(),title.size());wire[37]=static_cast<unsigned char>(rows.size());
        std::uint64_t total=world.points[11];
        std::array<bool,40> used{};std::array<bool,270> listed{};
        unsigned off=38;
        for(const auto& r:rows){
            const auto* item=FindInventoryItem(inventory,r.pos);
            if(r.pos.window!=1||r.pos.cell>=270||listed[r.pos.cell]||!item||!(*item==r.item)||
               (item->antiFlags&((1u<<13)|(1u<<16)))||item->vnum==50200||item->vnum==71049||
               !r.price||!r.height||r.height>3||(total+=r.price)>=2000000000u)return false;
            listed[r.pos.cell]=true;
            unsigned at=0;
            for(;at+5*(r.height-1)<40;++at){
                bool free=true;
                for(unsigned i=0;i<r.height;++i)if(used[at+5*i])free=false;
                if(free)break;
            }
            if(at+5*(r.height-1)>=40)return false;
            for(unsigned i=0;i<r.height;++i)used[at+5*i]=true;
            auto* p=wire.data()+off;Write32(p,item->vnum);p[4]=item->count;p[5]=1;
            Write16(p+6,r.pos.cell);Write32(p+8,r.price);p[12]=static_cast<unsigned char>(at);off+=13;
        }
        if(!Queue(wire.data(),wire.size()))return false;
        lastMarketAction=Clock::now();return true;
    }
    bool VisitShop(std::uint32_t vid){
        if(!MarketReady()||vid==world.vid||!market.signs.count(vid)||!actors.count(vid))return false;
        unsigned char wire[8]={};Write16(wire,0x0a02);Write16(wire+2,8);Write32(wire+4,vid);
        return Queue(wire,8);
    }
