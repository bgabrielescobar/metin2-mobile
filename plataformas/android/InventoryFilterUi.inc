    enum class InventoryFilter {All,Equipment,Consumables};
    InventoryFilter inventoryFilter=InventoryFilter::All;
    std::string inventorySearch,inventorySearchKey;

    static std::string InventorySearchKey(std::string_view text){
        constexpr std::string_view accents[]={"á","é","í","ó","ú","ü","Á","É","Í","Ó","Ú","Ü"};
        constexpr std::string_view vowels="aeiouuaeiouu";
        std::string key;
        key.reserve(text.size());
        for(std::size_t i=0;i<text.size();++i){
            const auto pair=text.substr(i,2);
            const auto accent=std::find(std::begin(accents),std::end(accents),pair);
            if(accent!=std::end(accents)){
                key+=vowels[accent-std::begin(accents)];
                ++i;
            }else if(pair=="Ñ"){
                key+="ñ";
                ++i;
            }else if(pair=="\xcc\x81"||pair=="\xcc\x88"){
                ++i;
            }else{
                const auto c=text[i];
                key+=c>='A'&&c<='Z'?char(c-'A'+'a'):c;
            }
        }
        const auto start=key.find_first_not_of(' ');
        return start==std::string::npos?std::string{}:key.substr(start,key.find_last_not_of(' ')-start+1);
    }

    Rect InventorySearchRect()const{
        const auto r=InventoryRect();
        return {r.x+200,r.y+14,300,46};
    }
    Rect InventorySearchClearRect()const{
        const auto r=InventorySearchRect();
        return {r.x+r.w+6,r.y,84,r.h};
    }
    bool EditingInventorySearch()const{return editing==m2::input::Field::InventorySearch;}
    void StopInventorySearch(){
        if(!EditingInventorySearch())return;
        editing=m2::input::Field::None;
        m2::input::Hide(activity);
    }
    void EditInventorySearch(){
        if(EditingInventorySearch())m2::input::Commit(activity);
        else if(m2::input::Show(activity,m2::input::Field::InventorySearch,inventorySearch,false,48))
            editing=m2::input::Field::InventorySearch;
    }
    bool InventoryFilterActive()const{return inventoryFilter!=InventoryFilter::All||!inventorySearchKey.empty();}

    Rect InventoryFilterRect()const{
        const auto r=InventoryRect();
        return {r.x+218,r.y+72,186,46};
    }
    const char* InventoryFilterName()const{
        switch(inventoryFilter){
        case InventoryFilter::Equipment:return "Equipo";
        case InventoryFilter::Consumables:return "Consumibles";
        case InventoryFilter::All:return "Todo";
        }
        return "Todo";
    }
    bool MatchesInventoryFilter(const m2::net::InventoryItem& item)const{
        if(!InventoryFilterActive())return true;
        const auto meta=itemLabels.find(item.vnum);
        if(inventoryFilter!=InventoryFilter::All){
            if(meta==itemLabels.end())return false;
            if(inventoryFilter==InventoryFilter::Equipment&&(!meta->second.wear||meta->second.use))return false;
            if(inventoryFilter==InventoryFilter::Consumables&&meta->second.use<2&&!m2::net::IsAutoElixir(meta->first))return false;
        }
        if(inventorySearchKey.empty())return true;
        if(meta!=itemLabels.end())return meta->second.searchName.find(inventorySearchKey)!=std::string::npos;
        return InventorySearchKey(ItemName(item.vnum)).find(inventorySearchKey)!=std::string::npos;
    }
    int FilteredInventoryItemAt(unsigned cell)const{
        const int selected=InventoryItemAt(cell);
        if(selected<0)return -1;
        const auto* item=m2::net::FindInventoryItem(game.Inventory(),{1,std::uint16_t(selected)});
        return item&&MatchesInventoryFilter(*item)?selected:-1;
    }
    std::array<unsigned,6> InventoryFilterPages()const{
        const auto& inventory=game.Inventory();
        std::array<unsigned,6> counts{};
        for(const auto& [pos,item]:inventory.items){
            if(pos.window==1&&pos.cell<270&&pos.cell<inventory.capacity&&MatchesInventoryFilter(item))
                ++counts[pos.cell/45];
        }
        return counts;
    }
    void RefreshInventoryFilter(){
        inventoryMoveMode=false;
        inventoryMessage.clear();
        if(InventoryFilterActive()){
            const auto counts=InventoryFilterPages();
            if(!counts[inventoryPage]){
                const auto found=std::find_if(counts.begin(),counts.end(),[](unsigned count){return count>0;});
                if(found!=counts.end())inventoryPage=unsigned(found-counts.begin());
            }
        }
        inventoryCursor=int(inventoryPage)*45;
        if(inventorySelected>=0&&inventorySelected<270){
            const auto* item=SelectedInventoryItem();
            if(!item||unsigned(inventorySelected)/45!=inventoryPage||!MatchesInventoryFilter(*item))inventorySelected=-1;
        }
    }
    void CycleInventoryFilter(){
        inventoryFilter=InventoryFilter((unsigned(inventoryFilter)+1)%3);
        RefreshInventoryFilter();
    }
    void SetInventorySearch(const std::string& text){
        inventorySearch=text;
        const auto key=InventorySearchKey(text);
        if(key==inventorySearchKey)return;
        inventorySearchKey=key;
        RefreshInventoryFilter();
    }
