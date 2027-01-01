// Replies stay local until an explicit tap. No draft is written to QA reports.
    using Prompt=m2::net::QuestPrompt;
    std::string questDraft,questFeedback;
    int questCell=-1;
    m2::net::InventoryItem questCandidate{};
    unsigned questItemPage=0;
    std::uint32_t questBagRevision=0;
    static constexpr unsigned QuestRows=4;
    bool EditingQuest()const{return editing==m2::input::Field::QuestAnswer;}
    void FinishQuestEdit(){
        if(EditingQuest()){editing=m2::input::Field::None;m2::input::Clear(activity);}
    }
    void ClearQuestReply(){
        FinishQuestEdit();Erase(questDraft);questFeedback.clear();
        questCell=-1;questCandidate={};questItemPage=0;questBagRevision=game.Inventory().revision;
    }
    bool QuestInputActive()const{
        const auto& n=game.NpcInteraction();
        return n.revision==npcRevision&&n.dialogue.visible&&n.dialogue.prompt==Prompt::Text;
    }
    std::vector<unsigned> QuestCells()const{
        std::vector<unsigned> cells;const auto& inv=game.Inventory();
        for(const auto& [pos,item]:inv.items)
            if(pos.window==1&&pos.cell>0&&pos.cell<270&&pos.cell<inv.capacity&&item.count&&item.vnum)
                cells.push_back(pos.cell);
        return cells;
    }
    Rect QuestEntryRect()const{
        const auto r=NpcRect();
        return {r.x+28,r.y+(EditingQuest()?104.f:377.f),r.w-56,62};
    }
    Rect QuestItemRect(unsigned row)const{
        const auto r=NpcRect();return {r.x+28,r.y+327+row*47.f,r.w-56,44};
    }
    Rect QuestStepRect(bool next)const{
        const auto r=NpcRect();return {r.x+(next?245.f:28.f),r.y+522,100,44};
    }
    Rect QuestSendRect()const{
        const auto r=NpcRect();return {r.x+r.w-256,r.y+522,228,44};
    }
    void WatchQuestBag(){
        const auto& n=game.NpcInteraction();const auto& inv=game.Inventory();
        if(!n.dialogue.visible||n.dialogue.prompt!=Prompt::Item||questBagRevision==inv.revision)return;
        questBagRevision=inv.revision;npcPressed=0;
        if(questCell>=0)questFeedback="La mochila cambió. Vuelve a elegir.";
        questCell=-1;questCandidate={};
        const auto count=QuestCells().size();
        questItemPage=std::min(questItemPage,count?unsigned((count-1)/QuestRows):0u);
    }
    int QuestReplyControl(float x,float y)const{
        const auto& d=game.NpcInteraction().dialogue;
        if(d.prompt==Prompt::None||npcPage+1<DialoguePages())return 0;
        if(d.prompt==Prompt::Text){
            if(Inside(QuestEntryRect(),x,y))return 105;
            if(!EditingQuest()&&m2::net::ValidQuestAnswer(questDraft)&&Inside(QuestSendRect(),x,y))return 106;
        }else{
            const auto cells=QuestCells();
            if(questItemPage&&Inside(QuestStepRect(false),x,y))return 107;
            if((questItemPage+1)*QuestRows<cells.size()&&Inside(QuestStepRect(true),x,y))return 108;
            if(questCell>0&&Inside(QuestSendRect(),x,y))return 109;
            for(unsigned row=0;row<QuestRows&&questItemPage*QuestRows+row<cells.size();++row)
                if(Inside(QuestItemRect(row),x,y))return 500+int(cells[questItemPage*QuestRows+row]);
        }
        return 0;
    }
    void ActivateQuestReply(int control){
        const auto& n=game.NpcInteraction();const auto& inv=game.Inventory();
        if(!n.dialogue.visible||npcRevision!=n.revision||npcPage+1<DialoguePages())return;
        questFeedback.clear();
        if(QuestInputActive()){
            if(control==105&&!EditingQuest()){
                if(m2::input::Show(activity,m2::input::Field::QuestAnswer,questDraft,false,64))
                    editing=m2::input::Field::QuestAnswer;
                else questFeedback="No se pudo abrir el teclado.";
            }else if(control==106&&!EditingQuest()){
                if(!m2::net::ValidQuestAnswer(questDraft))questFeedback="Escribe una respuesta de hasta 64 bytes.";
                else if(game.SubmitQuestText(npcRevision,questDraft))ClearQuestReply();
                else questFeedback="Revisa la respuesta antes de reenviarla.";
            }
        }else if(n.dialogue.prompt==Prompt::Item&&questBagRevision==inv.revision){
            if(control==107||control==108){
                if(control==107&&questItemPage)--questItemPage;
                if(control==108&&(questItemPage+1)*QuestRows<QuestCells().size())++questItemPage;
                questCell=-1;questCandidate={};
            }else if(control>500&&control<770){
                const auto* item=m2::net::FindInventoryItem(inv,{1,std::uint16_t(control-500)});
                if(item){questCell=control-500;questCandidate=*item;}
            }else if(control==109&&questCell>0){
                if(game.SubmitQuestItem(npcRevision,unsigned(questCell),questCandidate))ClearQuestReply();
                else {questCell=-1;questFeedback="Revisa la mochila y vuelve a elegir.";}
            }
        }
    }
    void DrawQuestReply(d3dlite::Device& dev)const{
        const auto r=NpcRect();
        const auto center=r.x+r.w/2;
        if(QuestInputActive()){
            const bool writing=EditingQuest();
            Text(dev,writing?"Termina de escribir para revisar":"Respuesta para la misión",center,r.y+(writing?90:362),.68f,0xffffda99);
            NpcButton(dev,QuestEntryRect(),questDraft.empty()?"Toca para escribir":questDraft,writing);
            const bool valid=m2::net::ValidQuestAnswer(questDraft);
            Text(dev,std::to_string(questDraft.size())+" / 64 bytes",center,r.y+(writing?198:477),.62f,
                 questDraft.size()>64?0xffff8877:0xffffda99);
            if(!writing){
                if(valid)NpcButton(dev,QuestSendRect(),"Enviar respuesta",npcPressed==106);
                Text(dev,questFeedback.empty()?"El teclado no envía la respuesta.":questFeedback,center,r.y+508,.58f);
            }
        }else{
            const auto cells=QuestCells();
            const auto pages=std::max(1u,unsigned((cells.size()+QuestRows-1)/QuestRows));
            for(unsigned row=0;row<QuestRows&&questItemPage*QuestRows+row<cells.size();++row){
                const auto cell=cells[questItemPage*QuestRows+row];
                const auto& item=game.Inventory().items.at({1,std::uint16_t(cell)});
                const auto label=std::to_string(cell+1)+" · "+ItemName(item.vnum)+" × "+std::to_string(item.count);
                NpcButton(dev,QuestItemRect(row),label,int(cell)==questCell);
            }
            if(cells.empty())Text(dev,"No hay objetos disponibles",center,r.y+397,.68f);
            if(questItemPage)NpcButton(dev,QuestStepRect(false),"<");
            if(questItemPage+1<pages)NpcButton(dev,QuestStepRect(true),">");
            Text(dev,std::to_string(questItemPage+1)+" / "+std::to_string(pages),r.x+186,r.y+552,.60f);
            if(questCell>0)NpcButton(dev,QuestSendRect(),"Confirmar casilla "+std::to_string(questCell+1),npcPressed==109);
            else Text(dev,"Elige un objeto",r.x+r.w-142,r.y+551,.62f);
            const char* tip=game.Inventory().items.count({1,0})?"Mueve el objeto de la casilla 1 a otra antes de elegir.":"Solo se envía el objeto que confirmes.";
            Text(dev,questFeedback.empty()?tip:questFeedback,center,r.y+610,.56f,0xffffda99);
        }
    }
