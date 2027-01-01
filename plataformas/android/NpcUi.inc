// Methods of GameResources::Impl. All art comes from the original loaded packs.
    bool LoadItemLabels() {
        std::vector<std::uint8_t> bytes;std::string failure;
        if(!AssetBytes("item-labels-es.json",bytes,failure,4*1024*1024))throw std::runtime_error(failure);
        rapidjson::Document data;data.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(data.HasParseError()||!data.IsObject()||!data.HasMember("format")||!data["format"].IsString()||
           std::string(data["format"].GetString())!="m2item-labels-v3"||!data.HasMember("items")||!data["items"].IsArray()||
           data["items"].Empty()||data["items"].Size()>40000)throw std::runtime_error("Catálogo de objetos incompatible");
        itemLabels.clear();
        for(const auto& row:data["items"].GetArray()){
            if(!row.IsObject()||!row.HasMember("vnum")||!row["vnum"].IsUint()||!row["vnum"].GetUint()||
               !row.HasMember("name")||!row["name"].IsString()||!row["name"].GetStringLength()||row["name"].GetStringLength()>128||
               !row.HasMember("size")||!row["size"].IsUint()||row["size"].GetUint()<1||row["size"].GetUint()>3||
               !row.HasMember("icon")||!row["icon"].IsString()||!row.HasMember("wear")||!row["wear"].IsUint()||row["wear"].GetUint()>32767||!row.HasMember("use")||!row["use"].IsUint()||row["use"].GetUint()>5||
               !row.HasMember("level")||!row["level"].IsUint()||row["level"].GetUint()>1000)throw std::runtime_error("Datos de objetos incompatibles");
            const char* name=row["name"].GetString();
            ItemLabel value{name,row["icon"].GetString(),row["size"].GetUint(),row["wear"].GetUint(),row["use"].GetUint(),row["level"].GetUint(),InventorySearchKey(name)};
            if((!value.icon.empty()&&(value.icon.rfind("icon/item/",0)!=0||value.icon.find("..")!=value.icon.npos||value.icon.find('\\')!=value.icon.npos))||
               std::any_of(value.name.begin(),value.name.end(),[](unsigned char c){return c<32;})||
               !itemLabels.emplace(row["vnum"].GetUint(),std::move(value)).second)throw std::runtime_error("Nombre o icono incompatible");
        }
        itemLabelsSha=Hash(bytes.data(),bytes.size());return true;
    }
    unsigned ItemSize(std::uint32_t vnum)const {const auto it=itemLabels.find(vnum);return it==itemLabels.end()?1:it->second.size;}
    std::string ItemName(std::uint32_t vnum)const {const auto it=itemLabels.find(vnum);return it==itemLabels.end()?"Objeto "+std::to_string(vnum):it->second.name;}
    bool NpcModal()const {
        const auto& n=game.NpcInteraction();return n.dialogue.visible||n.shop.open||n.awaitingReply||n.answerPending||n.shopClosing;
    }
    Rect NpcRect()const {return {202,64,620,640};}
    Rect NpcCloseRect()const {const auto r=NpcRect();return {r.x+r.w-48,r.y+4,44,44};}
    Rect TalkRect()const {const auto r=TargetRect();return {r.x+(r.w-176)/2,r.y+65,176,42};}
    Rect ShopCellRect(unsigned cell)const {const auto r=NpcRect();return {r.x+24+(cell%5)*48.f,r.y+112+(cell/5)*48.f,48,48};}
    Rect ShopTabRect(unsigned tab)const {const auto r=NpcRect();return {r.x+24+tab*184.f,r.y+55,176,42};}
    Rect DialogueChoiceRect(unsigned row)const {const auto r=NpcRect();return {r.x+28,r.y+330+row*40.f,r.w-56,36};}
    Rect NpcPrevRect()const {const auto r=NpcRect();return {r.x+24,r.y+r.h-60,176,42};}
    Rect NpcNextRect()const {const auto r=NpcRect();return {r.x+r.w-200,r.y+r.h-60,176,42};}
    void CancelNpcApproach() {if(pendingNpc){pendingNpc=0;StopMovement();}talkPressed=false;}
    bool TalkToNpc() {
        CancelQuestTravel();
        CancelMobileControls();
        CancelLootApproach();
        CancelCombat();
        const auto* actor=SelectedActor();if(!actor||actor->type!=1||NpcModal())return false;
        CancelNpcApproach();pendingNpc=actor->vid;npcApproachStarted=std::chrono::steady_clock::now();npcMessage.clear();
        const auto pose=game.SampleActor(*actor);const auto& center=terrainScene.Center();
        const m2::world::TerrainPoint target{pose.x-center.baseX,pose.y-center.baseY};
        const float distance=std::hypot(target.x-localPosition.x,target.y-localPosition.y);
        if(distance>280){
            // Try walkable points around the actor, rather than walking into its collider.
            const float angle=std::atan2(localPosition.y-target.y,localPosition.x-target.x);bool found=false;
            for(unsigned i=0;i<16&&!found;++i){const float a=angle+(i%2?1.f:-1.f)*float((i+1)/2)*.392699082f;
                found=StartRoute({target.x+240*std::cos(a),target.y+240*std::sin(a)});}
            if(!found){pendingNpc=0;npcMessage="No hay un camino hasta este NPC";movementMessage=npcMessage;return false;}
        }
        WorldReport();Report();return true;
    }
    void UpdateNpcApproach() {
        if(!pendingNpc)return;
        const auto found=game.Actors().find(pendingNpc);
        if(game.GetState()!=m2::net::GameState::World||found==game.Actors().end()||found->second.dead||found->second.type!=1||
           game.Target().requestedVid!=pendingNpc||std::chrono::steady_clock::now()-npcApproachStarted>std::chrono::seconds(15)){
            CancelNpcApproach();movementMessage="No se pudo alcanzar al NPC";return;}
        const auto pose=game.SampleActor(found->second);const float distance=std::hypot(pose.x-GlobalX(),pose.y-GlobalY());
        if(distance<=280){StopMovement();if(game.ClickNpc(pendingNpc)){pendingNpc=0;movementMessage.clear();WorldReport();Report();}}
        else if(!moving){CancelNpcApproach();movementMessage="Acércate un poco más al NPC";}
    }
#include "QuestReplyUi.inc"
    void DismissNpc() {
        const auto& n=game.NpcInteraction();
        if(n.shop.open)game.CloseShop();
        else if(n.dialogue.visible){
            // Closing a question must never silently choose its last action/reward.
            if(n.dialogue.prompt!=Prompt::None||n.dialogue.unsupported||n.dialogue.next||
               (!n.dialogue.choices.empty()&&m2::net::DialogueCancelChoice(n.dialogue)<0)){
                if(game.CancelDialogue())ClearQuestReply();
            }else game.CloseDialogue();
        }else if(NpcModal())LeaveSelection();
        else CancelNpcApproach();
        npcPressed=0;WorldReport();Report();
    }
    std::vector<std::string> WrapNpcText(const std::string& text,float available,float size)const {
        std::vector<std::string> lines;std::string line,word;
        const auto addWord=[&](){if(word.empty())return;const auto next=line.empty()?word:line+" "+word;
            if(!line.empty()&&TextWidth(next,size)>available){lines.push_back(line);line.clear();}
            if(!line.empty())line+=' ';
            for(std::size_t i=0;i<word.size();){std::size_t end=i+1;while(end<word.size()&&(static_cast<unsigned char>(word[end])&0xc0)==0x80)++end;
                const auto part=word.substr(i,end-i);if(!line.empty()&&TextWidth(line+part,size)>available){lines.push_back(line);line.clear();}line+=part;i=end;}word.clear();};
        for(char c:text){if(c=='\n'||c=='\r'||c=='\t'||c==' '){addWord();if(c=='\n'){lines.push_back(line);line.clear();}}else word+=c;}
        addWord();if(!line.empty())lines.push_back(line);return lines;
    }
    unsigned DialoguePages()const {
        const auto& d=game.NpcInteraction().dialogue;
        return std::max(1u,std::max(unsigned((WrapNpcText(d.text,560,.70f).size()+8)/9),unsigned((d.choices.size()+5)/6)));
    }
    int ShopItemAt(unsigned cell)const {
        const auto& shop=game.NpcInteraction().shop;if(shopTab>=shop.tabs.size()||cell>=40)return -1;
        const auto& items=shop.tabs[shopTab].items;
        for(unsigned i=0;i<40;++i)if(items[i].vnum&&i%5==cell%5&&cell/5>=i/5&&cell/5<i/5+ItemSize(items[i].vnum))return int(i);
        return -1;
    }
    int NpcControl(float x,float y)const {
        if(!NpcModal())return 0;if(Inside(NpcCloseRect(),x,y))return 100;
        const auto& n=game.NpcInteraction();
        if(n.shop.open){
            if(Inside(NpcPrevRect(),x,y))return 103;
            if(shopSelected>=0&&Inside(NpcNextRect(),x,y))return 104;
            for(unsigned i=0;i<n.shop.tabs.size();++i)if(Inside(ShopTabRect(i),x,y))return 400+int(i);
            for(unsigned i=0;i<40;++i)if(Inside(ShopCellRect(i),x,y)){const auto item=ShopItemAt(i);return item<0?0:300+item;}
        }else if(n.dialogue.visible){
            if(!EditingQuest()&&npcPage>0&&Inside(NpcPrevRect(),x,y))return 101;
            if(n.dialogue.prompt!=Prompt::None&&npcPage+1>=DialoguePages())return QuestReplyControl(x,y);
            if(Inside(NpcNextRect(),x,y))return 102;
            if(!n.dialogue.unsupported)for(unsigned i=0;i<6&&npcPage*6+i<n.dialogue.choices.size();++i)
                if(Inside(DialogueChoiceRect(i),x,y))return 200+int(npcPage*6+i);
        }
        return 0;
    }
    void ActivateNpc(int control) {
        const auto& n=game.NpcInteraction();
        if(control==100)DismissNpc();
        else if((control>=105&&control<=109)||control>=500)ActivateQuestReply(control);
        else if(control==103)OpenInventory();
        else if(control==104)BeginBuyConfirmation();
        else if(control==101&&npcPage>0)--npcPage;
        else if(control==102&&n.dialogue.visible){
            if(npcPage+1<DialoguePages())++npcPage;
            else if(n.dialogue.next&&!n.dialogue.unsupported)game.AnswerDialogue(254);
            else if(n.dialogue.unsupported||n.dialogue.choices.empty())DismissNpc();
        }else if(control>=200&&control<264&&n.dialogue.visible)game.AnswerDialogue(unsigned(control-200));
        else if(control>=300&&control<340&&n.shop.open){shopSelected=control-300;++shopItemSelections;}
        else if(control>=400&&control<403&&n.shop.open&&unsigned(control-400)<n.shop.tabs.size()){shopTab=control-400;shopSelected=-1;}
        WorldReport();Report();
    }
    void SyncNpcUi() {
        const auto& n=game.NpcInteraction();
        if(npcRevision==n.revision){WatchQuestBag();return;}
        ClearQuestReply();npcRevision=n.revision;
        npcPage=0;npcFocus=0;npcPressed=0;
        if(NpcModal()){CancelMobileControls();camera.CancelGesture();groundPressed=settingsButtonPressed=worldBackPressed=targetClosePressed=talkPressed=false;StopMovement();}
        if(n.shop.open){if(shopTab>=n.shop.tabs.size())shopTab=0;
            if(shopSelected<0||shopSelected>=40||!n.shop.tabs[shopTab].items[shopSelected].vnum)shopSelected=-1;}
        else{shopSelected=-1;shopTab=0;}
        WorldReport();Report();
    }
    void PrepareShopIcons(d3dlite::Device& dev) {
        const auto& shop=game.NpcInteraction().shop;if(!shop.open||shopAtlasRevision==shop.revision)return;
        shopAtlasRevision=shop.revision;shopIcons.clear();shopMissingIcons=0;
        DecodedTexture atlas;atlas.width=512;atlas.height=1024;atlas.rgba.assign(512*1024*4,0);unsigned index=0;
        for(const auto& tab:shop.tabs)for(const auto& item:tab.items){
            if(!item.vnum||shopIcons.count(item.vnum))continue;
            const auto meta=itemLabels.find(item.vnum);if(meta==itemLabels.end()||meta->second.icon.empty()){++shopMissingIcons;continue;}
            std::vector<unsigned char> bytes;DecodedTexture decoded;std::string failure;
            if(!icons.Read(meta->second.icon,bytes,&failure)||!DecodeTexture(bytes.data(),bytes.size(),decoded,failure,128*384*4)||
               !decoded.width||!decoded.height||decoded.width>128||decoded.height>384){++shopMissingIcons;continue;}
            const unsigned x=(index%16)*32,y=(index/16)*96;
            const float ratio=std::min(32.f/decoded.width,96.f/decoded.height);
            const unsigned w=std::max(1u,unsigned(decoded.width*ratio)),h=std::max(1u,unsigned(decoded.height*ratio));
            for(unsigned py=0;py<h;++py)for(unsigned px=0;px<w;++px){
                const auto src=(std::min(decoded.height-1,py*decoded.height/h)*decoded.width+std::min(decoded.width-1,px*decoded.width/w))*4;
                std::copy_n(decoded.rgba.data()+src,4,atlas.rgba.data()+((y+py)*512+x+px)*4);}
            shopIcons.emplace(item.vnum,Sprite{{0,512,1024},float(x)/512,float(y)/1024,float(x+w)/512,float(y+h)/1024});++index;
            // Bounded to this shop (at most 120 records), not every item ever seen.
        }
        if(shopAtlas.id){if(!dev.UpdateTextureRGBA(shopAtlas.id,atlas.width,atlas.height,atlas.rgba.data()))throw std::runtime_error("No se pudo actualizar el catálogo");}
        else shopAtlas=Upload(dev,atlas);
        for(auto& icon:shopIcons)icon.second.texture=shopAtlas;
        WorldReport();
    }
    void NpcButton(d3dlite::Device& dev,Rect rect,const std::string& label,bool selected=false)const {
        DrawSprite(dev,selected?"button_over":"button",rect);float size=.68f;
        const auto width=TextWidth(label,size);if(width>rect.w-16)size*=(rect.w-16)/width;
        Text(dev,label,rect.x+rect.w/2,rect.y+rect.h*.68f,size);
    }
    void DrawNpc(d3dlite::Device& dev) {
        if(!NpcModal())return;const auto& n=game.NpcInteraction();const auto r=NpcRect();
        Board(dev,r);
        const auto* speaker=SelectedActor();
        const bool teacher=speaker&&speaker->type==1&&speaker->race>=20300&&speaker->race<=20347&&
                           (speaker->race-20300)%20<8;
        const auto title=n.shop.open?std::string("Tienda"):teacher?std::string("Maestro de doctrina"):
                         n.questId?std::string("Misión"):targetName.empty()?std::string("Conversación"):targetName;
        Text(dev,title,r.x+r.w/2,r.y+37,std::min(.82f,480.f/std::max(1.f,TextWidth(title))),0xffffdb94);
        Ornament(dev,r.x+r.w/2,r.y+51,250);
        RoundButton(dev,NpcCloseRect(),"X",npcPressed==100);
        if(n.shop.open){
            PrepareShopIcons(dev);
            for(unsigned i=0;i<n.shop.tabs.size();++i)NpcButton(dev,ShopTabRect(i),n.shop.tabs[i].name.empty()?"Artículos":n.shop.tabs[i].name,shopTab==i);
            const auto& tab=n.shop.tabs[shopTab];
            for(unsigned i=0;i<40;++i)DrawSprite(dev,"slot",ShopCellRect(i));
            for(unsigned i=0;i<40;++i){const auto& item=tab.items[i];if(!item.vnum)continue;const auto cell=ShopCellRect(i);
                const auto icon=shopIcons.find(item.vnum);const unsigned size=std::min(ItemSize(item.vnum),8-i/5);
                if(int(i)==shopSelected)for(unsigned j=0;j<size;++j)Blit(dev,sprites.at("slot"),{cell.x,cell.y+j*48,48,48},0xffffd080);
                if(icon!=shopIcons.end()){const auto& s=icon->second;Blit(dev,s,{cell.x,cell.y,48*(s.r-s.l)*512/32,48*(s.b-s.t)*1024/32});}
                if(item.count>1)Text(dev,std::to_string(item.count),cell.x+35,cell.y+size*48-5,.48f);
            }
            const float center=r.x+450;
            if(shopSelected>=0&&shopSelected<40){const auto& item=tab.items[shopSelected];
                const auto lines=WrapNpcText(ItemName(item.vnum),260,.76f);
                for(unsigned i=0;i<lines.size()&&i<4;++i)Text(dev,lines[i],center,r.y+151+i*28,.76f);
                Text(dev,"Cantidad: "+std::to_string(item.count),center,r.y+296,.68f);
                Text(dev,std::to_string(item.price),center,r.y+346,.88f,0xffffd66a);
                Text(dev,tab.currency==0?"Yang":"Monedas especiales",center,r.y+378,.68f);
            }else{
                Text(dev,"Selecciona un objeto",center,r.y+220,.70f);
                Text(dev,"para ver su precio",center,r.y+251,.70f);
            }
            Text(dev,"Yang: "+std::to_string(game.World().points[11]),r.x+r.w/2,r.y+550,.70f);
            const auto notice=WrapNpcText(game.Inventory().action.message,260,.55f);
            for(unsigned i=0;i<notice.size()&&i<3;++i)Text(dev,notice[i],r.x+450,r.y+434+i*23,.55f);
            NpcButton(dev,NpcPrevRect(),"Inventario");
            if(shopSelected>=0)NpcButton(dev,NpcNextRect(),game.Inventory().action.pending?"Esperando...":"Comprar");
        }else if(n.dialogue.visible){
            const auto& d=n.dialogue;const auto lines=WrapNpcText(d.text,560,.70f);
            if(EditingQuest()&&QuestInputActive()){DrawQuestReply(dev);return;}
            if(!lines.empty())JadePanel(dev,{r.x+24,r.y+67,r.w-48,249},true);
            for(unsigned i=0;i<9&&npcPage*9+i<lines.size();++i)
                Text(dev,lines[npcPage*9+i],r.x+r.w/2,r.y+95+i*25,.70f);
            if(d.prompt!=Prompt::None&&npcPage+1>=DialoguePages()){
                DrawQuestReply(dev);
                if(npcPage>0)NpcButton(dev,NpcPrevRect(),"Anterior");
                return;
            }
            if(d.unsupported){Text(dev,"Esta conversación requiere otro control",r.x+r.w/2,r.y+386,.64f);Text(dev,"Usa Volver para cancelar el diálogo",r.x+r.w/2,r.y+420,.64f);}
            else for(unsigned i=0;i<6&&npcPage*6+i<d.choices.size();++i)NpcButton(dev,DialogueChoiceRect(i),d.choices[npcPage*6+i],npcFocus==int(npcPage*6+i));
            if(npcPage>0)NpcButton(dev,NpcPrevRect(),"Anterior");
            const std::string next=npcPage+1<DialoguePages()?"Más":d.unsupported?"Volver":d.next?"Continuar":d.choices.empty()?"Cerrar":"";
            if(!next.empty())NpcButton(dev,NpcNextRect(),next);
            Text(dev,std::to_string(npcPage+1)+" / "+std::to_string(DialoguePages()),r.x+r.w/2,r.y+r.h-34,.55f);
        }else Text(dev,n.shopClosing?"Cerrando tienda...":"Esperando respuesta...",r.x+r.w/2,r.y+310,.84f);
    }
