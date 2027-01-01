    FieldState field;
    Clock::time_point lastField{};
    bool TrainPet(unsigned role,unsigned slot,int expected){
        const auto now=Clock::now();
        if(!MarketReady()||market.password||now-lastField<std::chrono::milliseconds(500)||
           !field.CanTrain(role,slot,expected,world.points[11]))return false;
        if(!MarketSend("/companeros upgrade "+std::to_string(role)+" "+std::to_string(slot)+" "+std::to_string(expected)))return false;
        lastField=now;return true;
    }
    void PetCommand(std::string_view cmd){
        if(cmd.substr(0,9)!="CombatPet")return;
        std::istringstream stream{std::string(cmd)};
        std::string name;
        stream>>name;
        const int count=name=="CombatPetState"?9:name=="CombatPetRow"?17:0;
        if(!count)return;
        int v[17]{};
        for(int i=0;i<count;++i)if(!(stream>>v[i]))return;
        if(stream>>name)return;
        if(count==9){
            if(v[0]<0||v[0]>1||v[1]<0||v[1]>1||v[2]<0||v[2]>31||v[3]<-1||v[3]>=5)return;
            if(v[5]<0)return;
            field.essence=v[5];
            field.synced=true;field.unlocked=v[0];field.accepted=v[1];field.bossMask=v[2];field.active=v[3];
        }else{
            if(!field.synced||v[0]<0||v[0]>=5||v[1]<1||v[4]<0||v[4]>v[5]||v[6]<0||v[6]>100)return;
            if(v[1]>80||v[2]<0||v[3]<=v[2]||v[8]<0||v[8]>16||(v[16]&~14))return;
            for(int i=9;i<=12;++i)if(v[i]<0||v[i]>5)return;
            field.pets[v[0]]={v[1],v[4],v[5],v[6],v[2],v[3],v[8],{v[9],v[10],v[11],v[12]},v[16]};
        }
        ++field.revision;
    }
    void FieldEvent(unsigned header,const unsigned char* p,std::size_t size){
        if(!world.vid)return;
        if(header==0x0308){
            if(size!=13||Read32(p+4)!=world.vid||!p[12])return;
            field.ore=Read32(p+8);field.swings=p[12];++field.digSequence;
        }else{
            using F=FieldState::Fishing;
            if(size!=10||p[4]>5)return;
            const auto info=Read32(p+5);
            if(p[4]==5)field.fish=info;
            else if(info!=world.vid)return;
            else{
                constexpr F values[]={F::Waiting,F::Idle,F::Bite,F::Success,F::Failed};
                field.fishing=values[p[4]];
                if(!p[4])field.fish=0;
            }
        }
        ++field.revision;
    }
    bool FieldRequest(FieldAction action,std::uint32_t arg){
        using A=FieldAction;
        if(action==A::Close)return MarketSend("/companeros close");
        const auto now=Clock::now();
        if(!MarketReady()||market.password||now-lastField<std::chrono::milliseconds(350))return false;
        std::string cmd;
        switch(action){
        case A::Ride:cmd="/ride";break;
        case A::Feed:cmd="/user_horse_feed";break;
        case A::SendBack:cmd="/user_horse_back";break;
        case A::Sync:cmd="/companeros sync";break;
        case A::Accept:if(world.points[1]<40||field.accepted||field.unlocked)return false;cmd="/companeros accept";break;
        case A::Trial:if(!field.accepted||field.unlocked)return false;cmd="/companeros trial";break;
        case A::Return:cmd="/companeros return";break;
        case A::Claim:if(field.bossMask!=31||field.unlocked)return false;cmd="/companeros claim";break;
        case A::Summon:
            if(!field.unlocked||arg>=5||world.mountVnum)return false;
            cmd="/companeros summon "+std::to_string(arg);break;
        case A::Hide:if(field.active<0)return false;cmd="/companeros hide";break;
        case A::Follow:if(field.active<0)return false;cmd="/companeros mode 0";break;
        case A::Attack:if(field.active<0||!target.vid)return false;cmd="/companeros attack";break;
        case A::TogglePetAuto:
            if(!field.CanToggleAuto(field.active,arg))return false;
            cmd="/companeros auto "+std::to_string(arg);break;
        case A::Skill:
            if(field.active<0||!arg||arg>3)return false;
            cmd="/companeros skill "+std::to_string(arg);break;
        case A::Fish:{
            if(world.mountVnum||arg>=72)return false;
            unsigned char p[5]={1,11,5,0,static_cast<unsigned char>(arg)};
            if(!Queue(p,sizeof p))return false;
            break;
        }
        case A::Mine:{
            const auto it=actors.find(arg);
            if(world.mountVnum||it==actors.end()||it->second.dead)return false;
            const auto& a=it->second;
            if(!IsVein(a.race))return false;
            const auto x=movement.hasRequestedPosition?movement.lastRequestedX:world.x;
            const auto y=movement.hasRequestedPosition?movement.lastRequestedY:world.y;
            if(std::hypot(double(a.x)-x,double(a.y)-y)>300)return false;
            unsigned char p[8]={2,10,8,0};Write32(p+4,arg);
            if(!Queue(p,sizeof p))return false;
            break;
        }
        default:return false;
        }
        if(!cmd.empty()&&!MarketSend(cmd))return false;
        lastField=now;return true;
    }
