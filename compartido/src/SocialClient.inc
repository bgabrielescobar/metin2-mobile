SocialState social;
    Clock::time_point guildDeadline{},lastFriend{};
    bool SocialReady()const{return state==GameState::World&&cipher.active;}
    static bool SocialName(const std::string& name){
        return !name.empty()&&name.size()<=64&&std::all_of(name.begin(),name.end(),[](unsigned char c){
            return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='['||c==']'||c>=128;
        });
    }
    void FriendCommand(std::string_view text){
        constexpr std::string_view prefix="messenger_auth ";
        if(text.substr(0,prefix.size())!=prefix)return;
        std::string peer(text.substr(prefix.size()));
        auto& q=social.requests;
        if(SocialName(peer)&&peer!=world.name&&!social.friends.count(peer)&&q.size()<32&&
           std::find(q.begin(),q.end(),peer)==q.end())q.push_back(peer);
    }
    bool FriendAction(const std::string& peer,bool remove){
        if(!SocialReady()||!SocialName(peer)||peer.size()>=64||peer==world.name||
           bool(social.friends.count(peer))!=remove)return false;
        const auto now=Clock::now();
        if(!remove&&now-lastFriend<std::chrono::seconds(2))return false;
        std::array<unsigned char,69> wire{};
        Write16(wire.data(),0x0740);Write16(wire.data()+2,69);wire[4]=remove?2:1;
        std::memcpy(wire.data()+5,peer.data(),peer.size());
        if(!Queue(wire.data(),wire.size()))return false;
        if(!remove)lastFriend=now;
        return true;
    }
    bool AnswerFriend(const std::string& peer,bool accept){
        auto& q=social.requests;
        if(!SocialReady()||q.empty()||q.front()!=peer)return false;
        const std::string cmd=std::string("/messenger_auth ")+(accept?"y ":"n ")+peer;
        std::vector<unsigned char> wire(cmd.size()+6,0);
        Write16(wire.data(),0x0601);Write16(wire.data()+2,static_cast<std::uint16_t>(wire.size()));
        std::memcpy(wire.data()+5,cmd.data(),cmd.size());
        if(!Queue(wire.data(),wire.size()))return false;
        q.pop_front();return true;
    }
    void ReceiveFriends(const unsigned char* p,std::size_t size){
        if(size<5||p[4]==3||p[4]>4)return;
        const unsigned kind=p[4];
        std::map<std::string,bool> entries;
        for(std::size_t i=5;i<size;){
            bool online=kind==1;
            if(!kind){if(p[i]>1)return;online=p[i++]!=0;}
            if(i>=size)return;
            const auto n=p[i++];
            if(n>size-i)return;
            std::string name(reinterpret_cast<const char*>(p+i),n);
            if(!SocialName(name))return;
            i+=n;
            if(kind&&i!=size)return;
            entries[name]=online;
        }
        if(!kind)social.friends=std::move(entries);
        else if(!entries.empty()){
            const auto& name=entries.begin()->first;
            if(kind==4)social.friends.erase(name);
            else social.friends[name]=kind==1;
        }
        auto& q=social.requests;
        q.erase(std::remove_if(q.begin(),q.end(),[&](const auto& name){return social.friends.count(name);}),q.end());
    }
    bool FoundGuild(const std::string& name){
        if(!SocialReady()||!social.canFound||social.guildId||name.size()<2||name.size()>12||
           !std::all_of(name.begin(),name.end(),[](unsigned char c){
               return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9');
           }))return false;
        unsigned char wire[17]={};
        Write16(wire,0x0721);Write16(wire+2,17);
        std::memcpy(wire+4,name.data(),name.size());
        if(!Queue(wire,sizeof(wire)))return false;
        social.canFound=false;return true;
    }
    bool SetGuildGrade(std::uint32_t pid,unsigned grade){
        auto member=social.members.find(pid);
        if(!SocialReady()||!social.guildId||!social.leader||pid==characters[selectedSlot].id||
           member==social.members.end()||member->second.grade==1||member->second.grade==grade||
           grade<2||grade>15)return false;
        unsigned char wire[10]={};
        Write16(wire,0x0720);Write16(wire+2,10);wire[4]=8;Write32(wire+5,pid);wire[9]=static_cast<unsigned char>(grade);
        return Queue(wire,sizeof(wire));
    }
    bool GuildAction(std::uint32_t id,int answer){
        if(!SocialReady()||!id)return false;
        const bool invite=answer<0;
        if(invite){
            const auto it=actors.find(id);
            if(!social.guildId||id!=target.vid||id!=target.requestedVid||id==world.vid||
               it==actors.end()||!IsPlayerActor(it->second)||it->second.guildId)return false;
        }else if(id!=social.invitation||Clock::now()>=guildDeadline||social.guildId)return false;
        unsigned char wire[10]={};
        Write16(wire,0x0720);Write16(wire+2,invite?9:10);wire[4]=invite?0:11;
        Write32(wire+5,id);wire[9]=answer>0;
        if(!Queue(wire,invite?9:10))return false;
        if(!invite){social.invitation=0;social.invitedBy.clear();}
        return true;
    }
    void ReceiveGuild(const unsigned char* p,std::size_t size){
        if(size<5)return;
        const unsigned kind=p[4];
        if(kind==16&&size==21){
            const auto id=Read32(p+5);
            const char* name=reinterpret_cast<const char*>(p+9);
            std::string value(name,std::find(name,name+12,'\0'));
            if(id&&!value.empty()&&(social.guildNames.size()<2048||social.guildNames.count(id)||social.wars.count(id)))
                social.guildNames[id]=value;
            return;
        }
        if(kind==15||kind==19){
            if(!social.guildId||size!=(kind==15?15u:17u))return;
            const auto a=Read32(p+5),b=Read32(p+9);
            if(!a||!b||a==b||(a!=social.guildId&&b!=social.guildId))return;
            const auto rival=a==social.guildId?b:a;
            auto it=social.wars.find(rival);
            if(kind==19){
                // Scores are snapshots. War maps can put the local guild second.
                if(it==social.wars.end()||it->second.phase!=GuildWarPhase::Active)return;
                auto& score=a==social.guildId?it->second.ours:it->second.theirs;
                score=Signed32(p+13);
                return;
            }
            const unsigned phase=p[14];
            if(phase==0||phase==2||phase==5||phase==7||phase==8){
                // END/OVER can arrive in the same Poll as the last score snapshot.
                if((phase==7||phase==8)&&it!=social.wars.end()&&it->second.phase==GuildWarPhase::Active&&
                   it->second.type<=2){
                    const auto name=social.guildNames.find(rival);
                    const auto& w=it->second;
                    arenaResult={characters[selectedSlot].id,social.guildId,rival,w.type,w.ours,w.theirs,
                                 name!=social.guildNames.end()?name->second:"#"+std::to_string(rival)};
                }
                if(social.wars.erase(rival))++social.warRevision;
                return;
            }
            if(p[13]>2||(phase!=1&&phase!=3&&phase!=4&&phase!=6))return;
            if(it!=social.wars.end()&&it->second.phase==GuildWarPhase(phase)&&it->second.type==p[13])return;
            if(phase==6&&arenaResult.rival==rival)arenaResult={};
            social.wars[rival]={GuildWarPhase(phase),p[13],0,0};
            ++social.warRevision;
            return;
        }
        // GuildSub::GC::GUILD_WAR_LIST and GUILD_WAR_END_LIST are deltas.
        // The server may send a list before the local guild INFO.
        if(kind==17||kind==18){
            if((size-5)%8)return;
            bool changed=false;
            for(std::size_t i=5;i<size;i+=8){
                const auto a=Read32(p+i),b=Read32(p+i+4);
                if(!a||!b||a==b)continue;
                const auto key=WarKey(a,b);
                if(kind==18)changed|=guildWars.erase(key)!=0;
                else changed|=guildWars.insert(key).second;
            }
            if(changed)RefreshGuildCombat();
        }else if(kind==14&&size==21&&!social.guildId){
            const char* name=reinterpret_cast<const char*>(p+9);
            social.invitedBy.assign(name,std::find(name,name+12,'\0'));
            social.invitation=Read32(p+5);guildDeadline=Clock::now()+std::chrono::seconds(10);
        }else if(kind==8&&size==40){
            std::string name;
            if(!Text(p+22,13,name,false))return;
            if(arenaResult.guild!=Read32(p+9))arenaResult={};
            if(social.guildId!=Read32(p+9)){social.members.clear();social.wars.clear();++social.warRevision;}
            social.canFound=false;social.leader=Read32(p+13)==characters[selectedSlot].id;
            social.guildId=Read32(p+9);RefreshGuildCombat();social.guildName=name;social.level=p[21];social.capacity=Read16(p+7);
            social.invitation=0;social.invitedBy.clear();
        }else if(kind==2&&social.guildId){
            auto members=social.members;
            for(std::size_t i=5;i<size;){
                if(size-i<14)return;
                auto& m=members[Read32(p+i)];
                m.grade=p[i+4];m.level=Read16(p+i+7);
                const auto named=p[i+13];i+=14;
                if(named){
                    if(size-i<65||!Text(p+i,65,m.name,false))return;
                    i+=65;
                }
                if(m.name.empty())return;
            }
            social.members.swap(members);
        }else if(kind==11&&size==10&&social.guildId){
            const auto m=social.members.find(Read32(p+5));
            if(m!=social.members.end()&&p[9]>=1&&p[9]<=15)m->second.grade=p[9];
        }else if(size==9&&social.guildId){
            const auto id=Read32(p+5);
            if(kind==5){
                social.members.erase(id);
                if(id==characters[selectedSlot].id){arenaResult={};social.members.clear();social.guildId=0;social.wars.clear();++social.warRevision;RefreshGuildCombat();social.leader=false;social.guildName.clear();social.capacity=social.level=0;}
            }else if(kind<=1&&social.members.count(id))social.members[id].online=kind==0;
        }
    }
