    struct QuickPotionSlot {
        m2::net::ItemPosition position;
        m2::net::InventoryItem item;
        unsigned count=0;
    };
    std::array<QuickPotionSlot,2> quickPotions{};
    std::uint32_t quickPotionsRevision=~0u;
    int quickPotionsLevel=-1,quickPotionPressed=-1;

    void SyncQuickPotions(){
        const auto& inventory=game.Inventory();
        const int level=game.World().points[1];
        if(inventory.revision==quickPotionsRevision&&level==quickPotionsLevel)return;
        quickPotionsRevision=inventory.revision;quickPotionsLevel=level;
        quickPotions={};
        if(!inventory.ready)return;
        for(const auto& [position,item]:inventory.items){
            if(position.window!=1||position.cell>=inventory.capacity||position.cell>=270||!item.count)continue;
            const auto meta=itemLabels.find(item.vnum);
            if(meta==itemLabels.end()||meta->second.use<2||meta->second.use>3||level<int(meta->second.level))continue;
            auto& slot=quickPotions[meta->second.use-2];
            if(!slot.count){slot.position=position;slot.item=item;}
            slot.count+=item.count;
        }
    }

    bool ShowQuickPotions()const{
        return WorldToolbarAvailable()&&!chatOpen&&(quickPotions[0].count||quickPotions[1].count);
    }
    bool QuickPotionReady(unsigned index)const{
        // A second finger can drink during melee. ItemReady still gates each server request.
        return ShowQuickPotions()&&quickPotions[index].count&&
            (!strike.Active()||(quickPotions[index].item.vnum>=27001&&quickPotions[index].item.vnum<=27006))&&!game.SkillCastMs()&&
            !game.Combat().stunned&&game.World().points[5]>0&&!game.Skills().pending&&
            !game.GroundItems().pending&&!game.Inventory().action.pending&&
            !(index==0?VitalsCovered(5,6,35):VitalsCovered(7,8,36));
    }
    Rect QuickPotionRect(unsigned index)const{
        const auto camera=CameraCenterButton();
        return {camera.x+82.f*index,camera.y+49.f,78,42};
    }
    int HitQuickPotion(float x,float y)const{
        if(ShowQuickPotions()){
            for(unsigned index=0;index<quickPotions.size();++index)
                if(Inside(QuickPotionRect(index),x,y))return int(index);
        }
        return -1;
    }
    void UseQuickPotion(unsigned index){
        SyncQuickPotions();
        if(!QuickPotionReady(index))return;
        const auto& slot=quickPotions[index];
        if(game.UseItem(slot.position,slot.item)){Report();WorldReport();}
    }
    void DrawQuickPotions(d3dlite::Device& dev)const{
        if(!ShowQuickPotions())return;
        for(unsigned index=0;index<quickPotions.size();++index){
            const auto box=QuickPotionRect(index);
            const bool ready=QuickPotionReady(index);
            const std::uint32_t color=ready?(index==0?0xffff9b92:0xffa9cfff):0xffa29b91;
            DrawSprite(dev,ready&&quickPotionPressed==int(index)?"button_down":"button",box);
            Text(dev,index==0?"Vida":"Maná",box.x+box.w/2,box.y+17,.58f,color);
            Text(dev,std::to_string(quickPotions[index].count),box.x+box.w/2,box.y+34,.65f,color);
        }
    }
    void QuickPotionDiagnostics(std::ostringstream& json)const{
        constexpr std::array<const char*,2> names{{"quick_hp","quick_sp"}};
        for(unsigned i=0;i<names.size();++i){
            const auto rect=ShowQuickPotions()?QuickPotionRect(i):Rect{};
            json<<",\""<<names[i]<<"\":["<<originX+rect.x*scale<<','<<originY+rect.y*scale<<','
                <<rect.w*scale<<','<<rect.h*scale<<']'
                <<",\""<<names[i]<<"_ready\":"<<(QuickPotionReady(i)?"true":"false")
                <<",\""<<names[i]<<"_count\":"<<quickPotions[i].count;
        }
    }
