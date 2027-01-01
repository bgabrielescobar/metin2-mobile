std::deque<WhisperLine> whispers;
    std::uint64_t whisperSequence=0;
    void AppendWhisper(std::string peer,std::string text,bool outgoing,unsigned type){
        if(whispers.size()>=100)whispers.pop_front();
        whispers.push_back({std::move(peer),std::move(text),outgoing,type,++whisperSequence});
    }
    bool SendWhisper(const std::string& peer,const std::string& message){
        if(state!=GameState::World||!cipher.active||peer.empty()||peer.size()>64||
           !std::all_of(peer.begin(),peer.end(),[](unsigned char c){
               return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='['||c==']'||c>=128;
           }))return false;
        const auto fold=[](unsigned char c){return c>='A'&&c<='Z'?c+32:int(c);};
        if(peer.size()==world.name.size()&&std::equal(peer.begin(),peer.end(),world.name.begin(),
            [&](unsigned char a,unsigned char b){return fold(a)==fold(b);}))return false;
        const auto first=message.find_first_not_of(' '),last=message.find_last_not_of(' ');
        if(first==std::string::npos||last-first+1>254||
           std::any_of(message.begin(),message.end(),[](unsigned char c){return c<32||c==127;}))return false;
        const auto now=Clock::now();
        if(lastChatQueued!=Clock::time_point{}&&now-lastChatQueued<std::chrono::milliseconds(1200))return false;
        const auto body=message.substr(first,last-first+1);
        std::vector<unsigned char> wire(69+body.size()+1,0);
        Write16(wire.data(),0x0602);Write16(wire.data()+2,static_cast<std::uint16_t>(wire.size()));
        std::memcpy(wire.data()+4,peer.data(),peer.size());std::memcpy(wire.data()+69,body.data(),body.size());
        if(!Queue(wire.data(),wire.size()))return false;
        lastChatQueued=now;
        AppendWhisper(peer,body,true,0);
        return true;
    }
    bool ReceiveWhisper(const unsigned char* packet,std::size_t size){
        const unsigned type=packet[4]==255?255:packet[4]&15;
        std::string peer;
        if(!Text(packet+5,65,peer,false))return true;
        if(peer.empty()){
            if(type!=255)return true;
            peer="(Sistema)";
        }
        std::string text;
        switch(type){
        case 1:text="El personaje no está conectado.";break;
        case 2:text="El personaje no acepta mensajes privados.";break;
        case 3:text="Tienes bloqueados los mensajes privados.";break;
        case 4:text="El servidor rechazó el mensaje.";break;
        case 0:case 5:case 255:{
            const auto begin=reinterpret_cast<const char*>(packet+70);
            text.assign(begin,std::find(begin,begin+size-70,'\0'));
            if(text.empty())return true;
            for(char& c:text)if(static_cast<unsigned char>(c)<32||c==127)c=' ';
            break;
        }
        default:return true;
        }
        AppendWhisper(std::move(peer),std::move(text),false,type);
        return true;
    }
