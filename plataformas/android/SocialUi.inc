bool socialOpen=false,guildTab=false;
    unsigned socialIndex=0,warIndex=0;
    bool IncomingWar()const{
        for(const auto& pair:game.Social().wars)
            if(pair.second.phase==m2::net::GuildWarPhase::Received)return true;
        return false;
    }
    std::string socialTouch,removeConfirm;
    std::size_t socialCount=0;
    bool SocialAlert()const{return game.Trade().peer||IncomingWar()||game.Social().canFound||game.Social().invitation||!game.Social().requests.empty();}
    bool SyncSocial(){
        const auto& s=game.Social();
        const auto n=s.friends.size()+4096*s.requests.size()+131072*std::size_t(s.invitation!=0);
        if(n==socialCount)return false;
        if(!guildTab&&!tradeTab)privateNotice.clear();
        socialCount=n;removeConfirm.clear();return true;
    }
    Rect SocialBox(int id)const{
        auto b=ChatPanel();
        if(id==30)return {b.x+128,b.y+8,106,38};
        if(id==31)return {b.x+14,b.y+8,122,38};
        if(id==32||id==33)return {b.x+146+(id-32)*146.f,b.y+8,138,38};
        if(id==34||id==35)return {b.x+(id==34?16:b.w-72),b.y+130,56,48};
        if(id==36||id==37)return {b.x+b.w/2-154+(id-36)*158.f,b.y+194,150,44};
        if(id==38||id==39)return {b.x+b.w/2-154+(id-38)*158.f,b.y+302,150,44};
        return {b.x+24,b.y+b.h-72,b.w-48,46};
    }
    std::string SocialPeer()const{
        const auto& s=game.Social();
        if(guildTab){
            if(s.members.empty())return {};
            auto it=s.members.begin();std::advance(it,socialIndex%s.members.size());return it->second.name;
        }
        if(s.friends.empty())return {};
        auto it=s.friends.begin();std::advance(it,socialIndex%s.friends.size());return it->first;
    }
    std::uint32_t SelectedWarRival()const{
        const auto& wars=game.Social().wars;
        if(!socialOpen||!guildTab||tradeTab||wars.empty())return 0;
        auto it=wars.begin();std::advance(it,warIndex%wars.size());
        return it->first;
    }
    std::uint16_t WarEntryLetter()const{
        if(gradePid||game.Social().invitation||ChatPanel().h<390)return 0;
        return game.GuildWarLetter(SelectedWarRival());
    }
    Rect WarEntryRect()const{
        const auto b=ChatPanel();
        return {b.x+b.w/2-154,b.y+258,308,46};
    }
    std::string SocialIdentity(int id)const{
        const auto& s=game.Social();
        if(id==77)return std::to_string(SelectedWarRival())+"/"+std::to_string(WarEntryLetter())+"/"+std::to_string(s.warRevision);
        if(id>=41)return CommerceIdentity(id);
        if(id==36||id==37)return SocialPeer();
        if(id==38||id==39)return guildTab?std::to_string(s.invitation):s.requests.empty()?"":s.requests.front();
        if(id==40)return guildTab?std::to_string(game.Target().vid):privatePeer;
        return {};
    }
    int SocialControl(float x,float y)const{
        const auto& s=game.Social();
        if(editing>=m2::input::Field::GuildName)return 0;
        if(WarEntryLetter()&&Inside(WarEntryRect(),x,y))return 77;
        if(int c=CommerceControl(x,y))return c;
        for(int id=31;id<=(tradeTab?33:40);++id){
            if(!Inside(SocialBox(id),x,y))continue;
            if(id>=34&&id<=37&&(SocialPeer().empty()||(guildTab&&id==37&&!CanGrade())))continue;
            if((id==38||id==39)&&(guildTab?!s.invitation:s.requests.empty()))continue;
            if(id==40&&guildTab&&!s.guildId&&!s.canFound)continue;
            if(id==40&&!guildTab&&s.friends.count(privatePeer))continue;
            return id;
        }
        return 0;
    }
    void SocialAction(int id){
        if(socialTouch!=SocialIdentity(id))return;
        const auto& s=game.Social();
        const auto peer=SocialPeer();
        privateNotice.clear();
        if(id!=37)removeConfirm.clear();
        if(id<41){
            if(tradeTab&&(game.Market().capacity||game.Market().password))game.CloseStorage();
            Erase(storageKey);marketConfirm.clear();gradePid=0;tradeConfirm=0;
        }
        if(id==77){
            const auto letter=WarEntryLetter();
            if(letter&&game.OpenQuest(letter,false))CloseChat();
            else privateNotice="La invitación ya no está disponible";
            return;
        }
        if(id>=41){CommerceAction(id);return;}
        if(id==37&&guildTab){gradePid=GuildPid();gradeDraft=s.members.at(gradePid).grade;return;}
        if(id==30||id==32||id==33){
            if(id==33&&guildTab&&!tradeTab&&!s.wars.empty())warIndex=(warIndex+1)%s.wars.size();
            else warIndex=0;
            socialOpen=true;socialIndex=0;tradeTab=id==30&&game.Trade().peer;guildTab=id==33||(id==30&&!tradeTab&&(s.invitation||s.canFound));
        }else if(id==31)socialOpen=false;
        else if(id==34||id==35){
            const auto count=guildTab?s.members.size():s.friends.size();
            if(count)socialIndex=unsigned((socialIndex+count+(id==34?-1:1))%count);
        }else if(id==36){
            if(!privateBody.empty()&&!SameContact(peer,privatePeer))privateNotice="Envía o borra el borrador primero";
            else{privatePeer=peer;socialOpen=false;privateScroll=0;ReadPrivate();}
        }else if(id==37){
            if(removeConfirm!=peer){removeConfirm=peer;privateNotice="Pulsa Confirmar para quitar a "+peer;}
            else{privateNotice=game.RemoveFriend(peer)?"Baja solicitada":"No se pudo quitar";removeConfirm.clear();}
        }else if(id==38||id==39){
            const bool ok=guildTab?game.AnswerGuild(s.invitation,id==38):game.AnswerFriend(socialTouch,id==38);
            privateNotice=ok?"Respuesta enviada":"Solicitud no disponible";
        }else if(id==40){
            if(guildTab&&s.canFound){
                if(guildDraft.empty())privateNotice="Escribe el nombre del gremio";
                else if(foundConfirm!=guildDraft){foundConfirm=guildDraft;privateNotice="Confirma la fundación por 200 000 Yang";}
                else if(game.FoundGuild(guildDraft)){guildDraft.clear();foundConfirm.clear();privateNotice="Solicitud enviada";}
                else privateNotice="Usa de 2 a 12 letras o números sin espacios";
            }else if(guildTab)privateNotice=game.InviteGuild(game.Target().vid)?"Invitación enviada":"Selecciona a un jugador sin gremio";
            else if(privatePeer.empty()){socialOpen=false;privateNotice="Escribe el nombre y vuelve a Social";}
            else privateNotice=game.RequestFriend(privatePeer)?"Solicitud enviada":"Revisa el nombre o espera un momento";
        }
    }
    void DrawSocial(d3dlite::Device& dev){
        const auto b=ChatPanel();
        ThinBoard(dev,b);
        const auto& s=game.Social();
        auto button=[&](int id,const std::string& label){NpcButton(dev,SocialBox(id),label.c_str(),chatPressed==id||(id==32&&!guildTab&&!tradeTab)||(id==33&&guildTab));};
        auto row=[&](float y,const std::string& text,std::uint32_t color=0xfff1daaa){
            ChatText(dev,text,b.x+84,b.y+y,b.w-168,color);
        };
        button(31,"Privados");button(32,s.requests.empty()?"Amigos":"Amigos (!)");button(33,(s.invitation||IncomingWar())?"Gremio (!)":"Gremio");
        NpcButton(dev,ChatBox(1),"X",chatPressed==1);
        NpcButton(dev,CommerceBox(41),"Comercio",tradeTab||chatPressed==41);
        if(tradeTab){DrawTrade(dev);return;}
        if(guildTab&&s.canFound){
            NpcButton(dev,CommerceBox(42),guildDraft.empty()?"Nombre del gremio":guildDraft,chatPressed==42);
            if(b.h>230){row(176,"Fundar cuesta 200 000 Yang");row(b.h-93,privateNotice);
                button(40,!foundConfirm.empty()?"Confirmar fundación":"Fundar gremio");}
            return;
        }
        const auto name=SocialPeer();
        const auto n=guildTab?s.members.size():s.friends.size();
        std::string title=guildTab?(s.guildId?s.guildName+" · Nv. "+std::to_string(s.level):"Sin gremio"):"Amigos";
        if(n)title+="   "+std::to_string(1+socialIndex%n)+" / "+std::to_string(n);
        row(99,title);
        if(guildTab&&!s.wars.empty()){
            using Phase=m2::net::GuildWarPhase;
            auto it=s.wars.begin();std::advance(it,warIndex%s.wars.size());
            const auto& war=it->second;
            const auto nameIt=s.guildNames.find(it->first);
            const auto rival=nameIt==s.guildNames.end()?"#"+std::to_string(it->first):nameIt->second;
            const char* mode=war.type==0?"Campo":war.type==1?"Batalla":"Bandera";
            const auto status=war.phase==Phase::Active?std::to_string(war.ours)+" - "+std::to_string(war.theirs):
                war.phase==Phase::Sent?"Enviada":war.phase==Phase::Received?"Recibida":"En espera";
            row(123,std::string(mode)+" · "+status+" · "+rival+(s.wars.size()>1?"  >":""),0xffffcb77);
        }else if(guildTab){
            if(const auto* last=game.LastArenaResult()){
                const char* mode=last->type==0?"Última de campo":last->type==1?"Última batalla":"Última bandera";
                row(123,std::string(mode)+" · "+std::to_string(last->ours)+" - "+
                    std::to_string(last->theirs)+" · "+last->rivalName,0xffffcb77);
            }
        }
        if(!name.empty()){
            bool online;
            std::string details;
            if(guildTab){
                auto it=s.members.begin();std::advance(it,socialIndex%n);
                online=it->second.online;details=" · Nv. "+std::to_string(it->second.level)+" · Rango "+std::to_string(it->second.grade);
            }else online=s.friends.at(name);
            row(148,name);row(174,(online?"En línea":"Desconectado")+details,online?0xff96edac:0xffbcbcbc);
            button(34,"<");button(35,">");button(36,"Escribir");
            if(!guildTab)button(37,removeConfirm==name?"Confirmar":"Quitar");
            else if(CanGrade()){
                button(37,"Rango");
                if(gradePid==GuildPid()){
                    NpcButton(dev,CommerceBox(43),"-",chatPressed==43);
                    NpcButton(dev,CommerceBox(44),"+",chatPressed==44);
                    NpcButton(dev,CommerceBox(45),"Asignar rango "+std::to_string(gradeDraft),chatPressed==45);
                }
            }
        }else row(158,guildTab?"Sin miembros":"Todavía no tienes amigos");
        if(WarEntryLetter())NpcButton(dev,WarEntryRect(),"Entrar en guerra",chatPressed==77);
        if(guildTab?s.invitation!=0:!s.requests.empty()){
            row(281,guildTab?"Invitación de "+s.invitedBy:"Solicitud de "+s.requests.front());
            button(38,"Aceptar");button(39,"Rechazar");
        }
        if(!privateNotice.empty())row(b.h-93,privateNotice,0xffffbd82);
        if(!guildTab&&!s.friends.count(privatePeer))button(40,privatePeer.empty()?"Escribir nombre en Privados":"Añadir a "+privatePeer);
        else if(guildTab&&s.guildId)button(40,"Invitar al jugador seleccionado");
    }
