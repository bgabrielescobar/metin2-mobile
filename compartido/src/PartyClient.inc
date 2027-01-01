PartyState party;
    Clock::time_point inviteUntil{},lastInvite{};
    bool PartyAction(unsigned header,std::uint32_t id,bool accept=false){
        if(!id||state!=GameState::World||!cipher.active)return false;
        const auto now=Clock::now();
        if(header==0x0701){
            const auto it=actors.find(id);
            if(id==world.vid||it==actors.end()||!IsPlayerActor(it->second)||it->second.dead||
               !world.empire||it->second.empire!=world.empire||party.members.size()>=8||
               (!party.members.empty()&&!party.Leader())||party.inviter||
               (lastInvite!=Clock::time_point{}&&now-lastInvite<std::chrono::seconds(1)))return false;
            for(const auto& entry:party.members)if(entry.second.vid==id)return false;
        }else if(header==0x0702){
            if(id!=party.inviter||now>=inviteUntil||!party.members.empty())return false;
        }else if(header!=0x0703||id!=party.self||!party.members.count(id))return false;
        unsigned char bytes[9]{};
        const unsigned length=header==0x0702?9:8;
        Write16(bytes,header);Write16(bytes+2,length);Write32(bytes+4,id);bytes[8]=accept;
        if(!Queue(bytes,length))return false;
        if(header==0x0701)lastInvite=now;
        if(header==0x0702){party.inviter=0;++party.revision;}
        return true;
    }
    bool ReceiveParty(unsigned header,const unsigned char* packet){
        if(header==0x0716){party.distribution=packet[4];++party.revision;return true;}
        const auto id=Read32(packet+4);
        if(!id)return true;
        if(header==0x0710){
            if(party.members.empty()&&id!=world.vid){
                party.inviter=id;inviteUntil=Clock::now()+std::chrono::seconds(10);
            }
        }else if(header==0x0713){
            if(id==party.self){party.members.clear();party.self=0;party.distribution=0;}
            else party.members.erase(id);
        }else if(header==0x0711){
            std::string name;
            if(!Text(packet+8,65,name,false)){Fail("PROTOCOL_ERROR","Nombre de grupo inválido.");return false;}
            if(!party.members.count(id)&&party.members.size()>=8)return true;
            party.inviter=0;party.self=characters[selectedSlot].id;
            auto& member=party.members[id];
            if(!name.empty())member.name=std::move(name);
            else{member.vid=0;member.hp=255;}
        }else{
            const auto it=party.members.find(id);
            if(it==party.members.end())return true;
            auto& member=it->second;
            if(header==0x0712){
                member.role=packet[8];member.hp=packet[9]<=100?packet[9]:255;
            }else if(header==0x0714)member.vid=Read32(packet+8);
            else if(header==0x0715&&member.vid==Read32(packet+8)){member.vid=0;member.hp=255;}
        }
        ++party.revision;
        return true;
    }
