#include <m2/input/BowAttack.h>
#include <m2/net/GameClient.h>
#include <m2/net/ControlPackets.h>
#include <sodium.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include <algorithm>
#include <array>
#include <chrono>
#include <charconv>
#include <cmath>
#include <cstring>
#include <limits>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <string_view>
#include <vector>

namespace m2::net {
namespace {
using Clock=std::chrono::steady_clock;
#ifdef _WIN32
using Socket=SOCKET;constexpr Socket Invalid=INVALID_SOCKET;
void Close(Socket value){closesocket(value);}
bool WouldBlock(){const int error=WSAGetLastError();return error==WSAEWOULDBLOCK || error==WSAEINPROGRESS;}
bool SocketInit(){static std::once_flag once;static bool initialized=false;std::call_once(once,[]{WSADATA data;initialized=WSAStartup(MAKEWORD(2,2),&data)==0;});return initialized;}
bool Nonblocking(Socket value){u_long enabled=1;return ioctlsocket(value,FIONBIO,&enabled)==0;}
#else
using Socket=int;constexpr Socket Invalid=-1;
void Close(Socket value){close(value);}
bool WouldBlock(){return errno==EAGAIN || errno==EWOULDBLOCK || errno==EINPROGRESS || errno==EINTR;}
bool SocketInit(){return true;}
bool Nonblocking(Socket value){const int flags=fcntl(value,F_GETFL,0);return flags>=0 && fcntl(value,F_SETFL,flags|O_NONBLOCK)==0;}
#endif
constexpr std::uint16_t Login2=0x0101,LoginSuccess3=0x0104,LoginSuccess4=0x0105,LoginFailure=0x0106,EmpirePacket=0x0109;
constexpr std::uint16_t MainPacket=0x0210,PointsPacket=0x0214,PointChangePacket=0x0215;
constexpr std::size_t MaxBuffer=65536;
void Erase(std::string& value){if(!value.empty())sodium_memzero(value.data(),value.size());value.clear();}
void Erase(std::vector<unsigned char>& value){if(!value.empty())sodium_memzero(value.data(),value.size());value.clear();}
std::uint16_t Read16(const unsigned char* p){return std::uint16_t(p[0])|(std::uint16_t(p[1])<<8);}
std::uint32_t Read32(const unsigned char* p){return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}
void Write16(unsigned char* p,std::uint16_t value){p[0]=value&255;p[1]=value>>8;}
void Write32(unsigned char* p,std::uint32_t value){for(unsigned i=0;i<4;++i)p[i]=static_cast<unsigned char>(value>>(8*i));}
std::int32_t Signed32(const unsigned char* p){const auto bits=Read32(p);std::int32_t value;std::memcpy(&value,&bits,4);return value;}
std::int16_t Signed16(const unsigned char* p){const auto bits=Read16(p);std::int16_t value;std::memcpy(&value,&bits,2);return value;}
float Float32(const unsigned char* p){const auto bits=Read32(p);float value;static_assert(sizeof(value)==4,"Protocol float width");std::memcpy(&value,&bits,4);return value;}
float Rotation(float value){value=std::fmod(value,360.f);return value<0?value+360.f:value;}
std::uint32_t MonotonicMs(){return static_cast<std::uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count());}
// Every GC packet uses the same bounded [header,length] frame. Types not yet
// implemented by the mobile UI are consumed as opaque payloads, never cast to
// a native Windows structure. Only canonical GC headers are accepted.
bool KnownWorldHeader(std::uint16_t h){
    switch(h){
    case 0x0010:case 0x0107:case 0x010c:
    case 0x0205:case 0x0206:case 0x0207:case 0x0208:case 0x0209:case 0x020a:case 0x020b:
    case 0x0210:case 0x0214:case 0x0215:case 0x0216:case 0x0217:case 0x0218:case 0x0219:case 0x021a:case 0x021b:case 0x021c:case 0x021d:case 0x021e:
    case 0x0302:case 0x0304:case 0x0306:case 0x0307:case 0x0308:
    case 0x0410:case 0x0411:case 0x0412:case 0x0413:case 0x0414:case 0x0415:
    case 0x0510:case 0x0511:case 0x0512:case 0x0513:case 0x0514:case 0x0515:case 0x0516:case 0x0517:case 0x0518:case 0x0519:case 0x051a:case 0x051b:case 0x051c:case 0x051d:case 0x051e:case 0x051f:
    case 0x0603:case 0x0604:
    case 0x0710:case 0x0711:case 0x0712:case 0x0713:case 0x0714:case 0x0715:case 0x0716:case 0x0730:case 0x0731:case 0x0732:case 0x0741:case 0x0750:case 0x0751:
    case 0x0810:case 0x0811:case 0x0830:case 0x0831:case 0x0832:case 0x0833:case 0x0834:case 0x0841:case 0x0842:case 0x0843:
    case 0x0910:case 0x0911:case 0x0912:
    case 0x0a10:case 0x0a11:case 0x0a12:case 0x0a13:case 0x0a20:case 0x0a21:case 0x0a30:case 0x0a31:case 0x0a40:case 0x0a41:case 0x0a50:
    case 0x0b10:case 0x0b11:case 0x0b12:case 0x0b13:case 0x0b14:case 0x0b15:case 0x0b20:case 0x0b21:case 0x0b22:
    case 0x0c10:case 0x0c11:case 0x0c12:return true;
    default:return false;
    }
}
bool WorldFrameSize(std::uint16_t header,std::uint16_t size){
    if(size<4)return false;
    switch(header){
    case MainPacket:return size==118;case PointsPacket:return size==1024;case PointChangePacket:return size==17;
    case 0x0710:case 0x0713:return size==8;
    case 0x0711:return size==73;
    case 0x0712:return size==24;
    case 0x0714:case 0x0715:return size==12;
    case 0x0716:return size==5;
    case 0x0205:return size==38;case 0x0206:return size==123;case 0x0207:return size==97;
    case 0x0208:return size==8;case 0x0209:case 0x020a:return size==38;
    case 0x0216:case 0x0217:return size==8;case 0x0218:return size==10;case 0x0219:return size==9;
    case 0x021a:return size==259;case 0x021b:return size==1534 || size==2554;
    case 0x021c:case 0x021d:return size==5;case 0x0302:return size==27;case 0x0304:return (size-4)%12==0;
    case 0x0a10:return size==9;case 0x0a41:return size==12;
    case 0x0410:case 0x0413:return size==13;
    case 0x0414:return size==13;
    case 0x0415:return (size-4)%4==0;
    case 0x0411:case 0x0412:return size==20;
    case 0x0510:case 0x0831:case 0x0843:return size==7;
    case 0x0511:case 0x0830:case 0x0842:return size==66;
    case 0x0514:return size==53;case 0x0515:return size==24;case 0x0516:return size==8;case 0x0517:return size==73;
    case 0x0518:return size==75;
    case 0x0519:return size==8;case 0x051a:return size==5;case 0x051b:return size==6;
    case 0x0603:return size>=11;case 0x0604:return size>=70&&size<=582;
    case 0x0306:return size==18;
    case 0x0910:return size>=7;case 0x0912:return size>=7;
    case 0x0a20:return size==25;case 0x0a21:return size==9;case 0x0a50:return size>=6;
    // The running Linux server uses an eight-byte time_t; historical Windows
    // peers used four. Both frames contain only opaque server time metadata.
    case 0x0308:return size==13;
    case 0x0b10:return size==10;
    case 0x0b13:return size==8 || size==12;case 0x0b14:return size==5;
    default:return true;
    }
}
bool ValidText(const std::string& text,std::size_t max){return !text.empty() && text.size()<=max && std::all_of(text.begin(),text.end(),[](unsigned char c){return c>=32 && c!=127;});}
struct Cipher {
    std::array<unsigned char,32> pk{},sk{},rx{},tx{};
    std::uint64_t rxCount=0,txCount=0;
    bool derived=false,active=false;
    ~Cipher(){Reset();}
    void Reset(){sodium_memzero(pk.data(),pk.size());sodium_memzero(sk.data(),sk.size());sodium_memzero(rx.data(),rx.size());sodium_memzero(tx.data(),tx.size());rxCount=txCount=0;derived=active=false;}
    bool Challenge(const TPacketGCKeyChallenge& input,TPacketCGKeyResponse& output){
        if(derived || crypto_kx_keypair(pk.data(),sk.data())!=0 || crypto_kx_client_session_keys(rx.data(),tx.data(),pk.data(),sk.data(),input.server_pk)!=0)return false;
        output={};output.header=CG::KEY_RESPONSE;output.length=sizeof(output);std::memcpy(output.client_pk,pk.data(),pk.size());
        crypto_auth(output.challenge_response,input.challenge,sizeof(input.challenge),tx.data());derived=true;return true;
    }
    bool Complete(const TPacketGCKeyComplete& input){
        if(!derived || active)return false;
        std::array<unsigned char,32> token{};unsigned long long size=0;
        const bool valid=crypto_aead_xchacha20poly1305_ietf_decrypt(token.data(),&size,nullptr,input.encrypted_token,sizeof(input.encrypted_token),nullptr,0,input.nonce,rx.data())==0 && size==token.size();
        sodium_memzero(token.data(),token.size());if(valid){active=true;sodium_memzero(sk.data(),sk.size());}return valid;
    }
    void Apply(unsigned char* data,std::size_t size,bool outgoing){
        auto& count=outgoing?txCount:rxCount;const auto& key=outgoing?tx:rx;std::array<unsigned char,24> nonce{};nonce[0]=outgoing?2:1;
        const auto offset=static_cast<std::size_t>(count%64);
        if(offset && size){std::array<unsigned char,64> stream{};crypto_stream_xchacha20_xor_ic(stream.data(),stream.data(),stream.size(),nonce.data(),count/64,key.data());
            const auto amount=std::min(size,64-offset);for(std::size_t i=0;i<amount;++i)data[i]^=stream[offset+i];sodium_memzero(stream.data(),stream.size());data+=amount;size-=amount;count+=amount;}
        if(size){crypto_stream_xchacha20_xor_ic(data,data,size,nonce.data(),count/64,key.data());count+=size;}
    }
};
}


struct GameClient::Impl {
    ArenaResult arenaResult;
    Socket socket=Invalid;GameState state=GameState::Idle;
    std::string code,message,login,packetTrace;
    Clock::time_point deadline{};Cipher cipher;
    std::vector<unsigned char> input,output;
    std::size_t outputOffset=0;
    std::uint32_t loginKey=0,pingsAnswered=0;
    std::uint32_t serverAddress=0;
    std::uint16_t connectedPort=0;
    std::vector<std::uint16_t> transferPorts;
    GameWorldTransfer transfer;
    Clock::time_point reconnectAt{},transferDeadline{};
    bool transferApproved=false;
    unsigned transferRetries=0;
    std::uint32_t transferPlayerId=0;
    std::uint8_t transferSlot=0;
    std::uint16_t lastPacketHeader=0,lastPacketLength=0;
    bool secure=false,loginSent=false,selectPhase=false,hasRoster=false;
    std::uint8_t empire=0;
    std::array<GameCharacter,4> characters{};
    GameWorld world;
    GameQuestJournal quests;
    m2::ui::PlayerHud playerHud;
    struct {
        AttributeUpgrade state=AttributeUpgrade::Idle;
        unsigned point=0;
        std::int32_t initialValue=0,initialAvailable=0;
        Clock::time_point deadline{};
    } attributeUpgrade;
    GameMovement movement;
    std::map<std::uint32_t,GameActor> actors;
    // The desktop client announces extra positions before NEW_UseSkill starts the motion.
    std::map<std::uint32_t,RemoteSkillMotion> pendingSkillAims;
    // PC keeps PVP keys and challenge/revenge VIDs independently of visible
    // instances (RecvPVPPacket, ClearPVPKeySystem and PythonPlayer::ForgetInstance).
    std::map<std::uint32_t,DuelState> duels;
    std::set<std::uint32_t> arenaOpponents;
    GameActorStats actorStats;
    GameTarget target;
    bool clearTargetAfterRevival=false;
    GameCombat combat;
    Clock::time_point lastAttackQueued{};
    std::uint32_t lastMeleeVictim=0,lastMeleeGeneration=0;
    std::vector<std::size_t> attackFrames;
    std::vector<std::size_t> comboFrames;
    bool comboLive=false,comboManaged=false;unsigned comboStep=0,comboContactsResolved=0;
    m2::input::SwordStyle comboStyle=m2::input::SwordStyle::OneHand;
    std::uint32_t comboWeapon=0;
    std::uint32_t comboVictim=0;double comboSpeed=1;float comboHeading=0;
    Clock::time_point comboStarted{},comboRecovery{};
    struct BowState {std::uint32_t victim=0,generation=0,weapon=0;unsigned race=0;double speed=1;Clock::time_point started{};bool released=false;} bow;
    Clock::time_point bowRecovery{};
    void CancelBowAttack(){bow={};}
    GameNpcInteraction npc;
    std::deque<GameDamagePopup> damagePopups;
    std::uint64_t damagePopupSequence=0;
    std::deque<GameExperienceFlight> experienceFlights;
    std::deque<GameFlameSpiritFlight> flameSpiritFlights;
    std::deque<GameSkillFlight> lightningJumps;
    std::uint64_t skillFlightSequence=0;
    std::deque<GameChatLine> chatLines;
    std::uint64_t chatSequence=0;
    Clock::time_point lastChatQueued{},lastShout{};
    GameInventory inventory;
    GameGroundItems ground;GameRevival revival;
    struct WorldActionFrame {std::size_t end;unsigned kind;};std::vector<WorldActionFrame> worldActionFrames;
    std::uint32_t pickupVid=0,pickupVnum=0,pickupCount=0,revivalClose=0,revivalPosition=0;
    std::int32_t pickupGold=0;
    std::uint32_t pickupNotifiedAmount=0;
    Clock::time_point lastPickup{},lastPickupConfirmed{},lastRevival{};
    struct ItemFrame {std::size_t end;ItemAction kind;};std::vector<ItemFrame> itemFrames;
    Clock::time_point itemStarted{},quoteStarted{};
    ItemPosition itemFrom{},itemTo{};InventoryItem itemSnapshot;
    std::int32_t itemGold=0;
    unsigned itemState=0,itemResult=0,itemSaleResult=0,itemPreview=0,itemVnum=0,itemAmount=0,itemPrice=0,itemUnits=0,itemRank=0;
    std::uint32_t activeNpc=0;
    Clock::time_point lastNpcAction{};
    Clock::time_point clockReceived{},lastMoveQueued{},lastWalkModeQueued{},lastTargetQueued{};
    std::uint32_t clockServerTime=0;
    struct MovementFrame {std::size_t end;std::uint8_t kind;}; // MOVE, WAIT, fixed walk command
    std::vector<MovementFrame> movementFrames;
    struct TargetFrame {std::size_t end;bool clear;};
    std::vector<TargetFrame> targetFrames;
    struct NpcFrame {std::size_t end;std::uint8_t kind;};
    std::vector<NpcFrame> npcFrames;
    enum class Operation {None,Empire,Create,Delete};Operation operation=Operation::None;
    std::uint8_t operationSlot=0,selectedSlot=0;
    bool enterSent=false;
    bool Busy()const{return state==GameState::Transferring || state==GameState::Connecting || state==GameState::Handshake || state==GameState::LoggingIn || state==GameState::ManagingCharacter || state==GameState::Selecting || state==GameState::Entering || (state==GameState::Loading && (!world.mainCharacterReady || !world.pointsReady));}
    bool Connected()const{return Busy() || state==GameState::Roster || state==GameState::Loading || state==GameState::World;}
    void CancelMeleeCombo(){comboLive=false;comboContactsResolved=0;comboVictim=0;}
    using WarPair=std::pair<std::uint32_t,std::uint32_t>;
    std::set<WarPair> guildWars;
    static WarPair WarKey(std::uint32_t a,std::uint32_t b){
        return a<b?WarPair{a,b}:WarPair{b,a};
    }
    void RefreshGuildCombat(){
        for(auto& entry:actors){
            auto& actor=entry.second;
            if(actor.type!=6)continue;
            const bool before=actor.guildWarWithLocal;
            ApplyPlayerCombatState(actor);
            if(before!=actor.guildWarWithLocal){
                ++actorStats.updated;
                if(target.requestedVid==actor.vid)++target.revision;
            }
        }
    }
    void ApplyPlayerCombatState(GameActor& actor){
        if(actor.type!=6)return;
        const auto duel=duels.find(actor.vid);
        actor.duel=duel==duels.end()?DuelState::None:duel->second;
        // InstanceBase::IsAttackableInstance gives arena mode precedence over
        // ordinary PVP keys. An empty DUEL_START freezes player combat.
        actor.guildWarWithLocal=social.guildId&&actor.guildId&&actor.vid!=world.vid&&
            guildWars.count(WarKey(social.guildId,actor.guildId));
        // Outside an arena the PC client also lets you strike players of another
        // empire and killers outside your party. Raiding squads and renegade
        // patrols are drawn as players, so without this nobody could fight back.
        const bool companion=std::any_of(party.members.begin(),party.members.end(),
            [&](const auto& member){return member.second.vid==actor.vid;});
        const bool hostile=IsHostilePlayer(world,actor,companion);
        actor.pvpFightWithLocal=world.arenaMode==ArenaMode::None?(actor.duel==DuelState::Fighting||actor.guildWarWithLocal||hostile):
            world.arenaMode==ArenaMode::Fighting&&arenaOpponents.count(actor.vid);
    }
    void ResetCombat(){CancelBowAttack();bowRecovery={};duels.clear();guildWars.clear();arenaOpponents.clear();playerHud.Reset();quests={};questRoute={};attributeUpgrade={};ResetSkills();combat={};damagePopups.clear();experienceFlights.clear();flameSpiritFlights.clear();lightningJumps.clear();ResetWorldActions();lastAttackQueued={};lastMeleeVictim=lastMeleeGeneration=0;attackFrames.clear();comboFrames.clear();CancelMeleeCombo();comboManaged=false;comboStarted=comboRecovery={};comboStep=0;comboWeapon=0;comboStyle=m2::input::SwordStyle::OneHand;comboSpeed=1;comboHeading=0;}
    void ClearRoster(){characters={};for(std::size_t i=0;i<characters.size();++i)characters[i].slot=static_cast<std::uint8_t>(i);empire=0;hasRoster=selectPhase=false;world={};movement={};ResetItems();actors.clear();pendingSkillAims.clear();actorStats={};target={};ResetCombat();party={};inviteUntil=lastInvite={};chatLines.clear();field={};lastField={};war={};lastWar={};market={};trade={};social={};lastFriend=guildDeadline={};whispers.clear();whisperSequence=0;lastShout=lastChatQueued=lastDuelRequest={};npc={};activeNpc=0;lastNpcAction={};clockReceived=lastMoveQueued=lastWalkModeQueued=lastTargetQueued={};clockServerTime=0;movementFrames.clear();targetFrames.clear();npcFrames.clear();operation=Operation::None;enterSent=false;}
    void CloseTransport(){if(socket!=Invalid){Close(socket);socket=Invalid;}Erase(input);Erase(output);outputOffset=0;cipher.Reset();}
    void CloseAndErase(){arenaResult={};CloseTransport();Erase(login);sodium_memzero(&loginKey,sizeof(loginKey));transfer.pending=false;transferApproved=false;}
    void Finish(GameState terminal,const char* failure,const char* text){state=terminal;code=failure;message=text;CloseAndErase();ClearRoster();}
    void Fail(const char* failure,const char* text){Finish(GameState::Failed,failure,text);}
    bool ConnectTransport(std::uint16_t port,std::uint32_t timeoutMs){
        sockaddr_in address{};
        address.sin_family=AF_INET;
        address.sin_port=htons(port);
        address.sin_addr.s_addr=serverAddress;
        socket=::socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        if(socket==Invalid || !Nonblocking(socket)){Fail("CONNECT_FAILED","No se pudo abrir el canal de juego.");return false;}
#ifndef _WIN32
        if(socket>=FD_SETSIZE){Fail("SOCKET_LIMIT","No se pudo reservar una conexión segura.");return false;}
#endif
        secure=loginSent=false;
        deadline=Clock::now()+std::chrono::milliseconds(timeoutMs);
        connectedPort=port;
        const int connected=::connect(socket,reinterpret_cast<const sockaddr*>(&address),sizeof(address));
        if(connected!=0 && !WouldBlock()){Fail("CONNECT_FAILED","No se pudo conectar al canal de juego.");return false;}
        state=connected==0?GameState::Handshake:GameState::Connecting;
        code=connected==0?"HANDSHAKE":"CONNECTING";
        message=transfer.pending?"Conectando con el mapa de destino...":"Conectando al canal de juego...";
        return true;
    }
    bool AllowedWorldEndpoint(std::uint32_t address,std::uint16_t port)const{
        return loginKey && address==serverAddress &&
            std::find(transferPorts.begin(),transferPorts.end(),port)!=transferPorts.end();
    }
    void BeginWorldReconnect(std::uint16_t port,std::int32_t x,std::int32_t y,std::uint8_t slot,bool fromSelection){
        transfer.pending=true;
        transfer.fromSelection=fromSelection;
        if(!fromSelection)++transfer.sequence;
        transfer.x=x;
        transfer.y=y;
        transfer.port=port;
        transferPlayerId=characters[slot].id;
        transferSlot=slot;
        transferApproved=fromSelection;
        transferRetries=0;
        const auto now=Clock::now();
        reconnectAt=now+std::chrono::milliseconds(300);
        transferDeadline=now+std::chrono::seconds(18);
        auto routeAcrossPortal=fromSelection?GameQuestRoute{}:TakeQuestPortalRoute();
        CloseTransport();
        secure=false;
        ClearRoster();
        questRoute=std::move(routeAcrossPortal);
        state=GameState::Transferring;
        code="WORLD_TRANSFER";
        message=fromSelection?"Abriendo el canal del personaje...":"Preparando el mapa de destino...";
    }
    bool ReceiveWorldTransfer(const unsigned char* packet){
        const auto port=Read16(packet+16);
        std::uint32_t address=0;
        std::memcpy(&address,packet+12,sizeof(address));
        const auto x=Signed32(packet+4),y=Signed32(packet+8);
        if(state!=GameState::World || transfer.pending || x<0 || y<0){
            Fail("PROTOCOL_ERROR","Traslado recibido fuera de orden.");
            return false;
        }
        if(!characters[selectedSlot].id || !AllowedWorldEndpoint(address,port)){
            Fail("WORLD_TRANSFER_ENDPOINT","El destino no pertenece a los canales configurados.");
            return false;
        }
        BeginWorldReconnect(port,x,y,selectedSlot,false);
        return false; // Stop parsing the old connection on this Poll call.
    }
    bool SelectCharacter(std::uint8_t slot){
        if(state!=GameState::Roster || slot>=4 || !characters[slot].id || characters[slot].changeName)return false;
        const auto& character=characters[slot];
        if(!transfer.pending && !transferPorts.empty() && character.port && character.port!=connectedPort){
            if(!AllowedWorldEndpoint(character.address,character.port)){
                Fail("WORLD_TRANSFER_ENDPOINT","La ciudad del personaje está en un canal no configurado.");
                return false;
            }
            BeginWorldReconnect(character.port,character.x,character.y,slot,true);
            return true;
        }
        std::array<unsigned char,5> packet{};
        Write16(packet.data(),0x0203);Write16(packet.data()+2,packet.size());packet[4]=slot;
        if(!Queue(packet.data(),packet.size()))return false;
        auto routeAcrossPortal=transfer.pending&&questRoute.phase==QuestRoutePhase::Resuming?std::move(questRoute):GameQuestRoute{};
        selectedSlot=slot;world={};field={};lastField={};war={};lastWar={};market={};trade={};social={};ResetItems();ResetCombat();party={};inviteUntil=lastInvite={};actors.clear();pendingSkillAims.clear();actorStats={};target={};targetFrames.clear();lastTargetQueued={};
        questRoute=std::move(routeAcrossPortal);
        npc={};npcFrames.clear();activeNpc=0;lastNpcAction={};enterSent=false;state=GameState::Selecting;
        code="CHARACTER_SELECTING";message="Cargando el personaje...";deadline=Clock::now()+std::chrono::seconds(15);
        return true;
    }
    void Trace(std::uint16_t header,std::uint16_t size){
        if(!packetTrace.empty())packetTrace+=',';
        packetTrace+=std::to_string(header)+':'+std::to_string(size);
        while(packetTrace.size()>480){const auto comma=packetTrace.find(',');if(comma==std::string::npos){packetTrace.clear();break;}packetTrace.erase(0,comma+1);}
    }
    bool Queue(const void* data,std::size_t size){
        if(output.size()+size>MaxBuffer){Fail("BUFFER_LIMIT","El servidor envió demasiados datos.");return false;}
        const auto old=output.size();output.resize(old+size);std::memcpy(output.data()+old,data,size);if(cipher.active)cipher.Apply(output.data()+old,size,true);return true;
    }
    bool CanUpgradeAttribute() const {
        return state==GameState::World && cipher.active && world.pointsReady &&
               world.points[UnspentAttributePoint]>0 && world.points[108]==0 &&
               world.points[5]>0 && !combat.dead && !combat.stunned &&
               attributeUpgrade.state!=AttributeUpgrade::Pending;
    }
    bool UpgradeAttribute(CharacterAttribute attribute) {
        constexpr std::array<const char*,4> commands{"/stat ht","/stat iq","/stat st","/stat dx"};
        const auto index=static_cast<unsigned>(attribute);
        if(index>=commands.size() || !CanUpgradeAttribute())return false;

        // Same CG_CHAT frame and four fixed commands as the desktop client.
        std::array<unsigned char,14> packet{};
        Write16(packet.data(),0x0601);
        Write16(packet.data()+2,packet.size());
        std::memcpy(packet.data()+5,commands[index],9);
        if(!Queue(packet.data(),packet.size()))return false;

        const auto point=CharacterAttributePoints[index];
        attributeUpgrade={AttributeUpgrade::Pending,point,world.points[point],
                          world.points[UnspentAttributePoint],Clock::now()+std::chrono::seconds(5)};
        return true;
    }
    void ObserveAttributeUpgrade() {
        auto& request=attributeUpgrade;
        // The displayed points include equipment and bonuses. The server
        // checks the base cap and sends the attribute and debit separately.
        if(request.state==AttributeUpgrade::Pending &&
           world.points[request.point]>request.initialValue &&
           world.points[UnspentAttributePoint]==request.initialAvailable-1)
            request.state=AttributeUpgrade::Confirmed;
    }
    void SyncClock(std::uint32_t time){clockServerTime=time;clockReceived=Clock::now();movement.clockReady=true;}
    std::uint32_t ServerTimeMs()const{
        if(!movement.clockReady)return 0;
        const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-clockReceived).count();
        return clockServerTime+static_cast<std::uint32_t>(elapsed);
    }
    void ReceivedPosition(std::int32_t x,std::int32_t y){
        world.x=x;world.y=y;++world.positionUpdates;
        // A server correction becomes the origin of the next request. It is
        // not an acknowledgement of previously queued movement.
        movement.hasRequestedPosition=false;movement.moving=false;
    }
    bool SendMovement(std::int32_t x,std::int32_t y,float heading,bool stop,bool meleeSync=false,double warpRange=0){
        if(!stop&&(skills.pending||SkillCastMs()))return false;
        if(state!=GameState::World || !cipher.active || !movement.clockReady || !world.mainCharacterReady || !world.pointsReady ||
           combat.dead || combat.stunned || world.points[5]<=0 ||
           x<0 || y<0 || !std::isfinite(heading) || (stop && !movement.moving && !meleeSync))return false;
        const auto originX=movement.hasRequestedPosition?movement.lastRequestedX:world.x;
        const auto originY=movement.hasRequestedPosition?movement.lastRequestedY:world.y;
        const double dx=double(x)-originX,dy=double(y)-originY;
        if(meleeSync&&!warpRange&&dx==0&&dy==0)return true;
        const double stepLimit=warpRange?warpRange:500.;
        if(dx*dx+dy*dy>stepLimit*stepLimit || (!stop && dx==0 && dy==0))return false;
        const auto now=Clock::now();
        if(!stop && movement.movePacketsQueued && now-lastMoveQueued<std::chrono::milliseconds(100))return false;
        heading=std::fmod(heading,360.0f);if(heading<0)heading+=360.0f;
        const auto time=ServerTimeMs();
        // Packed PC/server TPacketCGMove: header,length,func,arg,rot,x,y,time.
        std::array<unsigned char,19> packet{};Write16(packet.data(),0x0301);Write16(packet.data()+2,packet.size());
        packet[4]=stop?0:1;packet[6]=static_cast<unsigned char>(heading/5.0f);
        Write32(packet.data()+7,static_cast<std::uint32_t>(x));Write32(packet.data()+11,static_cast<std::uint32_t>(y));Write32(packet.data()+15,time);
        if(!Queue(packet.data(),packet.size()))return false;
        if(!meleeSync){CancelMeleeCombo();CancelBowAttack();}
        movementFrames.push_back({output.size(),static_cast<std::uint8_t>(stop?1:0)});
        if(stop)++movement.stopPacketsQueued;else{++movement.movePacketsQueued;lastMoveQueued=now;}
        movement.moving=!stop;movement.hasRequestedPosition=true;movement.lastRequestedX=x;movement.lastRequestedY=y;movement.lastPacketTime=time;
        return true;
    }
    bool SetWalking(bool walking){
        if(state!=GameState::World || !cipher.active || (movement.hasWalkingRequest && movement.walkingRequested==walking))return false;
        const auto now=Clock::now();if(movement.hasWalkingRequest && now-lastWalkModeQueued<std::chrono::milliseconds(100))return false;
        const char* command=walking?"/set_walk_mode":"/set_run_mode";const auto textSize=std::strlen(command)+1;
        std::array<unsigned char,20> packet{};Write16(packet.data(),0x0601);Write16(packet.data()+2,static_cast<std::uint16_t>(5+textSize));
        // CHAT_TYPE_TALK=0; the leading slash is consumed by interpret_command
        // before chat counters and broadcast in the original CInputMain.
        std::memcpy(packet.data()+5,command,textSize);if(!Queue(packet.data(),5+textSize))return false;
        movementFrames.push_back({output.size(),2});++movement.walkModePacketsQueued;
        movement.hasWalkingRequest=true;movement.walkingRequested=walking;lastWalkModeQueued=now;return true;
    }
    void DropTargetOnDeath(){
        // The server clears the killer's target, but can retain the victim's.
        // SetTarget ignores an identical VID, so release it once we are alive.
        if(target.requestedVid||target.vid)clearTargetAfterRevival=true;
        ClearTargetSelection();
    }
    void ClearTargetSelection(){
        if(!target.requestedVid && !target.vid && !target.hpKnown)return;
        target.requestedVid=target.vid=0;target.hpPercent=0;target.hpKnown=false;++target.clears;++target.revision;
        if(comboVictim)CancelMeleeCombo();
    }
    void ForgetTarget(std::uint32_t vid){
        if(target.requestedVid==vid || target.vid==vid)ClearTargetSelection();
        if(activeNpc==vid){
            if(npc.shop.open)CloseShop();
            npc.dialogue={};npc.awaitingReply=npc.answerPending=false;activeNpc=0;++npc.revision;
        }
    }
    bool SendTarget(std::uint32_t vid,bool releaseAfterDeath=false){
        if(state!=GameState::World || !cipher.active || !world.mainCharacterReady || !world.pointsReady ||
            (vid==target.requestedVid&&!releaseAfterDeath))return false;
        const auto now=Clock::now();
        if(vid){
            const auto found=actors.find(vid);
            if(found==actors.end() || found->second.dead || !IsSelectableActor(found->second) ||
               (target.requestsQueued && now-lastTargetQueued<std::chrono::milliseconds(100)))return false;
        }
        std::array<unsigned char,8> packet{};Write16(packet.data(),0x0a01);Write16(packet.data()+2,packet.size());Write32(packet.data()+4,vid);
        if(!Queue(packet.data(),packet.size()))return false;
        targetFrames.push_back({output.size(),vid==0});++target.requestsQueued;
        if(!vid){++target.clearRequestsQueued;ClearTargetSelection();}
        else{target.requestedVid=vid;target.vid=0;target.hpPercent=0;target.hpKnown=false;lastTargetQueued=now;++target.revision;}
        return true;
    }
    bool ReceiveTarget(const unsigned char* packet){
        ++target.updatesReceived;const auto vid=Read32(packet+4);
        if(!vid){ClearTargetSelection();return true;}
        if(vid!=target.requestedVid){++target.staleUpdates;return true;}
        const auto found=actors.find(vid);
        if(found==actors.end() || found->second.dead || !IsSelectableActor(found->second)){++target.staleUpdates;ClearTargetSelection();return true;}
        if(packet[8]>100){Fail("PROTOCOL_ERROR","Porcentaje de vida del objetivo incompatible.");return false;}
        target.vid=vid;target.hpKnown=IsCombatTargetType(found->second.type);target.hpPercent=target.hpKnown?packet[8]:0;
        if(target.hpKnown)target.hpArenaUpdate=world.arenaUpdates;
        ++target.revision;
        return true;
    }
    bool MeleeContextReady(bool freeSwing=false)const{
        if(IsBeginnerHorse(world.mountVnum))return false;
        return state==GameState::World&&cipher.active&&world.mainCharacterReady&&world.pointsReady&&
            !combat.dead&&!combat.stunned&&world.points[5]>0&&!movement.moving&&!skills.pending&&!SkillCastMs()&&
            !npc.awaitingReply&&!npc.answerPending&&!npc.shop.open&&!npc.shopClosing&&!npc.dialogue.visible&&
            !(freeSwing?inventory.action.BlocksMelee():inventory.action.pending)&&!ground.pending&&!revival.pending;
    }
    const GameActor* SelectedCombatTarget(std::uint32_t vid)const{
        if(!vid||vid==world.vid||vid!=target.requestedVid||vid!=target.vid)return nullptr;
        const auto found=actors.find(vid);
        return found!=actors.end()&&IsAttackableMeleeTarget(found->second,target)?&found->second:nullptr;
    }
    bool MeleeEligible(std::uint32_t vid,float limit=250.f)const{
        if(!MeleeContextReady())return false;
        const auto* actor=SelectedCombatTarget(vid);
        if(!actor)return false;
        const auto x=movement.hasRequestedPosition?movement.lastRequestedX:world.x;
        const auto y=movement.hasRequestedPosition?movement.lastRequestedY:world.y;
        const auto pose=GameClient::SampleActorAt(*actor,MonotonicMs());
        return std::hypot(double(pose.x)-x,double(pose.y)-y)<=limit;
    }
    std::uint32_t EquippedMeleeWeapon()const{
        const auto* item=FindInventoryItem(inventory,{1,274});
        return item?item->vnum:0;
    }
    bool BeginMeleeCombo(std::uint32_t vid,unsigned step,float heading,m2::input::SwordStyle style){
        const bool mounted=m2::input::MountedStyle(style);
        if(mounted!=bool(world.mountVnum)||(mounted&&(!IsHorseMount(world.mountVnum)||!EquippedMeleeWeapon()||world.appearanceRace!=world.race)))return false;
        if(step>=m2::input::ComboLength(style)||!(vid?MeleeEligible(vid):MeleeContextReady(true))||!movement.clockReady||!std::isfinite(heading)||
           !m2::input::SupportsSwordCombo(world.race,style))return false;
        const auto weapon=EquippedMeleeWeapon();
        if(style==m2::input::SwordStyle::TwoHand&&!weapon)return false;
        if((m2::input::IsSuraSwordRace(world.race)||m2::input::IsNinjaSwordRace(world.race))&&
           (!weapon||world.appearanceRace!=world.race))return false;
        const auto now=Clock::now();
        if(now<bowRecovery)return false;
        if(step==0){if(now<comboRecovery)return false;}
        else{
            if(!comboLive||comboContactsResolved!=m2::input::StrikeContactCount(comboStyle,comboStep)||vid!=comboVictim||step!=comboStep+1||weapon!=comboWeapon||style!=comboStyle)return false;
            const auto elapsed=std::chrono::duration<double>(now-comboStarted).count()*comboSpeed;
            const auto& prior=m2::input::SwordComboForRace(world.race,comboStyle)[comboStep];
            if(elapsed+0.002<prior.directInput||elapsed>std::max(prior.directInput,prior.inputLimit)+.05)return false;
        }
        heading=std::fmod(heading,360.f);if(heading<0)heading+=360.f;
        std::array<unsigned char,19> packet{};Write16(packet.data(),0x0301);Write16(packet.data()+2,packet.size());
        packet[4]=3;packet[5]=static_cast<unsigned char>(14+step);packet[6]=static_cast<unsigned char>(heading/5.f);
        Write32(packet.data()+7,static_cast<unsigned>(movement.hasRequestedPosition?movement.lastRequestedX:world.x));
        Write32(packet.data()+11,static_cast<unsigned>(movement.hasRequestedPosition?movement.lastRequestedY:world.y));Write32(packet.data()+15,ServerTimeMs());
        if(!Queue(packet.data(),packet.size()))return false;
        comboFrames.push_back(output.size());++combat.comboMotionsQueued;++combat.revision;
        comboStep=step;comboLive=comboManaged=true;comboContactsResolved=0;comboVictim=vid;comboStarted=now;comboSpeed=std::clamp(world.points[17],50,200)/100.0;
        comboStyle=style;comboWeapon=weapon;comboHeading=packet[6]*5.f;
        comboRecovery=now+std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(m2::input::SwordComboForRace(world.race,style)[step].duration/comboSpeed));return true;
    }
    bool CanResolveMeleeImpact(Clock::time_point now)const{
        if(m2::input::MountedStyle(comboStyle)!=bool(world.mountVnum)||!comboLive||comboContactsResolved>=m2::input::StrikeContactCount(comboStyle,comboStep)||EquippedMeleeWeapon()!=comboWeapon)return false;
        const auto contact=m2::input::StrikeContact(world.race,comboStyle,comboStep,comboContactsResolved);
        const auto elapsed=std::chrono::duration<double>(now-comboStarted).count()*comboSpeed;
        return elapsed+0.002>=contact.begin&&elapsed<=m2::input::MeleeContactDeadline(contact);
    }
    bool SendMeleeAttack(std::uint32_t vid){
        if(!MeleeEligible(vid))return false;
        const auto now=Clock::now();
        const auto interval=std::chrono::milliseconds(m2::input::BasicMeleeAttackIntervalMs(world.points[17]));
        if(comboLive){
            if(vid!=comboVictim||!CanResolveMeleeImpact(now))return false;
        }else if(comboManaged||now<bowRecovery||now<comboRecovery||(combat.attacksQueued&&now-lastAttackQueued<interval))return false;
        return QueueMeleeHit(vid,now);
    }
    bool BowEligible(std::uint32_t vid,std::uint32_t bowVnum)const{
        if((world.race!=1&&world.race!=5)||world.appearanceRace!=world.race||world.mountVnum||
           !bowVnum||EquippedMeleeWeapon()!=bowVnum||!MeleeEligible(vid,BasicBowReach))return false;
        const auto* arrows=FindInventoryItem(inventory,{1,EquippedArrowCell});
        return arrows&&arrows->count&&!(world.skillGroup==1&&world.points[7]<5);
    }
    bool BeginBowAttack(std::uint32_t vid,std::uint32_t weapon,float heading){
        const auto now=Clock::now();
        if(!BowEligible(vid,weapon)||!movement.clockReady||!std::isfinite(heading)||
           comboLive||now<comboRecovery||now<bowRecovery)return false;
        heading=std::fmod(heading,360.f);if(heading<0)heading+=360.f;
        std::array<unsigned char,35> packet{};WriteFlyTarget(packet.data(),actors.at(vid));
        auto* motion=packet.data()+16;Write16(motion,0x0301);Write16(motion+2,19);
        motion[4]=3;motion[5]=m2::input::NinjaBowMotion;motion[6]=static_cast<unsigned char>(heading/5.f);
        Write32(motion+7,static_cast<unsigned>(movement.hasRequestedPosition?movement.lastRequestedX:world.x));
        Write32(motion+11,static_cast<unsigned>(movement.hasRequestedPosition?movement.lastRequestedY:world.y));
        Write32(motion+15,ServerTimeMs());
        if(!Queue(packet.data(),packet.size()))return false;
        comboFrames.push_back(output.size());++combat.comboMotionsQueued;++combat.revision;
        const double speed=std::clamp(world.points[17],50,200)/100.;
        bow={vid,actors.at(vid).generation,weapon,world.race,speed,now,false};
        bowRecovery=now+std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(m2::input::NinjaBowDuration/speed));
        return true;
    }
    bool SendBowAttack(std::uint32_t vid,std::uint32_t weapon){
        if(!bow.victim||bow.released||vid!=bow.victim||weapon!=bow.weapon||world.race!=bow.race||
           !BowEligible(vid,weapon)||actors.at(vid).generation!=bow.generation)return false;
        const auto now=Clock::now();
        const double elapsed=std::chrono::duration<double>(now-bow.started).count()*bow.speed;
        const auto release=m2::input::NinjaBowRelease(bow.race);
        if(elapsed+.002<release||elapsed>release+.2||elapsed>=m2::input::NinjaBowDuration)return false;
        std::array<unsigned char,5> shot{};Write16(shot.data(),0x0403);Write16(shot.data()+2,shot.size());
        if(!Queue(shot.data(),shot.size()))return false;
        bow.released=true;RecordBasicAttack(vid,now);return true;
    }
    bool ResolveFreeMeleeImpact(std::uint32_t preferredVid,bool selectOnContact){
        const auto now=Clock::now();
        if(comboVictim||!MeleeContextReady(true)||!CanResolveMeleeImpact(now))return false;
        const auto x=movement.hasRequestedPosition?movement.lastRequestedX:world.x;
        const auto y=movement.hasRequestedPosition?movement.lastRequestedY:world.y;
        const double radians=comboHeading*3.141592653589793/180.;
        const double fx=std::sin(radians),fy=std::cos(radians);
        const double limit=m2::input::FreeSwordReach(comboStyle);
        const auto sampleTime=MonotonicMs();
        std::uint32_t victim=0;
        const double limitSquared=limit*limit;
        double closest=limitSquared;
        const auto* preferred=SelectedCombatTarget(preferredVid);
        const auto inSweep=[&](const GameActor& actor,double& distance){
            const auto pose=GameClient::SampleActorAt(actor,sampleTime);
            const double dx=double(pose.x)-x,dy=double(pose.y)-y;
            distance=dx*dx+dy*dy;
            const double forward=dx*fx+dy*fy;
            // Allow a 30-unit body radius at the edge of the frontal sweep.
            // The server decides damage and any splash around the primary hit.
            const double lateral=std::abs(dx*fy-dy*fx);
            return distance<=limitSquared&&forward>=0&&lateral<=forward+42.;
        };
        // Most assisted swings hit the selection. Avoid sampling the whole crowd.
        double distance=0;
        if(preferred&&inSweep(*preferred,distance))return QueueMeleeHit(preferredVid,now);
        for(const auto& [vid,actor]:actors){
            if(&actor==preferred||OwnActor(vid)||!IsBasicAttackEnemy(actor)||!inSweep(actor,distance))continue;
            if(!victim||distance<closest||(distance==closest&&vid<victim)){victim=vid;closest=distance;}
        }
        if(victim){
            // A free swing may acquire only the actual contact. Keep manual
            // selections and pending requests, including an off-axis target.
            // A throttled target request must never suppress a valid hit.
            if(selectOnContact&&!target.requestedVid&&!target.vid)SendTarget(victim);
            return QueueMeleeHit(victim,now);
        }
        ++comboContactsResolved;
        return true;
    }
    bool SyncMeleePosition(std::int32_t x,std::int32_t y,float heading){
        // The PC client publishes its resting position with FUNC_WAIT. This
        // update carries attack movement without starting a walk or a new swing.
        return comboLive&&!comboVictim&&MeleeContextReady(true)&&SendMovement(x,y,heading,true,true);
    }
    static void WriteFlyTarget(unsigned char* frame,const GameActor& victim){
        Write16(frame,0x0404);Write16(frame+2,16);
        Write32(frame+4,victim.vid);
        // The server resolves the VID against its current actor position.
        Write32(frame+8,std::uint32_t(victim.x));Write32(frame+12,std::uint32_t(victim.y));
    }
    bool QueueTargetedShot(const GameActor& victim,unsigned char type){
        // Queue the target and shot together to keep their order under encryption.
        std::array<unsigned char,21> frames{};
        if(output.size()+frames.size()>MaxBuffer)return false;
        WriteFlyTarget(frames.data(),victim);
        Write16(frames.data()+16,0x0403);Write16(frames.data()+18,5);
        frames[20]=type;
        return Queue(frames.data(),frames.size());
    }
    void RecordBasicAttack(std::uint32_t vid,Clock::time_point now){
        attackFrames.push_back(output.size());++combat.attacksQueued;++combat.revision;lastAttackQueued=now;
        lastMeleeVictim=vid;lastMeleeGeneration=actors.at(vid).generation;
    }
    bool QueueMeleeHit(std::uint32_t vid,Clock::time_point now){
        // Packed original TPacketCGAttack, including the two legacy CRC bytes.
        // They remain zero: the current server assembles but never verifies a
        // Windows executable CRC, which has no portable counterpart.
        std::array<unsigned char,11> packet{};Write16(packet.data(),0x0401);Write16(packet.data()+2,packet.size());
        Write32(packet.data()+5,vid);
        if(!Queue(packet.data(),packet.size()))return false;
        RecordBasicAttack(vid,now);
        if(comboLive){
            ++comboContactsResolved;
            if(vid==target.requestedVid&&vid==target.vid)++combat.selectedContacts;
            else ++combat.otherContacts;
        }
        return true;
    }
    void ReceiveDamage(const unsigned char* packet){
        const GameDamage hit{Read32(packet+4),packet[8],Signed32(packet+9)};
        ObserveOffensiveDamage(hit.victimVid,hit.flags,hit.amount);
        ++combat.damagePacketsReceived;
        const bool received=OwnActor(hit.victimVid);
        const auto remote=actors.find(hit.victimVid);
        if(!received&&remote==actors.end()){++combat.unknownDamagePackets;return;}
        if(received)++combat.ownDamagePackets;
        else if(hit.victimVid==target.requestedVid&&IsBasicAttackEnemy(remote->second))++combat.targetDamagePackets;
        const bool avoided=(hit.flags&AvoidedDamageFlags)!=0;
        const bool landed=hit.amount>0&&!avoided;
        if(!received&&IsBasicAttackEnemy(remote->second)&&landed){
            ++remote->second.hitSerial;remote->second.hitStartedMs=MonotonicMs();++actorStats.hits;
        }
        combat.lastDamage=hit;++combat.revision;
        if(landed||avoided){
            const auto now=MonotonicMs();
            GameActorPose pose{};
            if(!received)pose=GameClient::SampleActorAt(remote->second,now);
            if(damagePopups.size()==32)damagePopups.pop_front();
            damagePopups.push_back({hit,now,pose.x,pose.y,pose.z,++damagePopupSequence,received});
        }
    }
    void ReceiveExperienceFlight(const unsigned char* packet){
        constexpr unsigned FlyExperience=1;
        if(state!=GameState::World||packet[4]!=FlyExperience||Read32(packet+9)!=world.vid)return;
        const auto source=actors.find(Read32(packet+5));
        if(source==actors.end())return;
        const auto now=MonotonicMs();
        const auto pose=GameClient::SampleActorAt(source->second,now);
        if(experienceFlights.size()==16)experienceFlights.pop_front();
        experienceFlights.push_back({now,pose.x,pose.y,pose.z});
    }
    void ReceiveSkillFlight(const unsigned char* packet){
        constexpr unsigned FlyChainLightning=14,FlySkillMuyeong=16;
        const bool chain=packet[4]==FlyChainLightning;
        if(state!=GameState::World||(!chain&&packet[4]!=FlySkillMuyeong))return;
        const auto source=Read32(packet+5),target=Read32(packet+9);
        if(!source||!target)return;
        const auto from=actors.find(source),to=actors.find(target);
        if((source!=world.vid&&from==actors.end())||(target!=world.vid&&to==actors.end()))return;
        const auto now=MonotonicMs();
        GameActorPose origin{};
        if(source!=world.vid)origin=GameClient::SampleActorAt(from->second,now);
        const auto generation=target==world.vid?0u:to->second.generation;
        if(chain&&source==target)return;
        auto& flights=chain?lightningJumps:flameSpiritFlights;
        if(flights.size()==32)flights.pop_front();
        const auto destination=target==world.vid?GameActorPose{}:GameClient::SampleActorAt(to->second,now);
        flights.push_back({++skillFlightSequence,now,source,target,generation,origin,destination});
    }
#include "PartyClient.inc"
#include "WhisperClient.inc"
#include "SocialClient.inc"
#include "CommerceClient.inc"
#include "MarketClient.inc"
#include "FieldClient.inc"
#include "WarClient.inc"
#include "WorkshopClient.inc"
    unsigned ShoutCooldownSeconds(Clock::time_point now)const{
        if(lastShout==Clock::time_point{})return 0;
        const auto remaining=lastShout+std::chrono::seconds(15)-now;
        return remaining>Clock::duration::zero()?unsigned(std::chrono::ceil<std::chrono::seconds>(remaining).count()):0u;
    }
    bool SendLocalChat(const std::string& input,unsigned char channel=0,bool war=false){
        constexpr unsigned char PartyChannel=3,GuildChannel=4,ShoutChannel=6;
        if(channel!=0&&channel!=PartyChannel&&channel!=GuildChannel&&channel!=ShoutChannel)return false;
        if(channel==GuildChannel&&!social.guildId)return false;
        if(war&&(channel!=0||social.WarAction(input).empty()))return false;
        if(channel==PartyChannel&&!party.members.count(party.self))return false;
        const auto first=input.find_first_not_of(' '),last=input.find_last_not_of(' ');
        if(state!=GameState::World||!cipher.active||first==std::string::npos||(!war&&input[first]=='/')||
           last-first+1>384||std::any_of(input.begin(),input.end(),[](unsigned char c){return c<32||c==127;}))return false;
        const auto now=Clock::now();
        if(lastChatQueued!=Clock::time_point{}&&now-lastChatQueued<std::chrono::milliseconds(1200))return false;
        if(channel==ShoutChannel&&(!world.pointsReady||world.points[1]<3||ShoutCooldownSeconds(now)))return false;
        const auto length=last-first+1;
        std::array<unsigned char,390> wire{};
        Write16(wire.data(),0x0601);Write16(wire.data()+2,length+6);
        wire[4]=channel;
        std::memcpy(wire.data()+5,input.data()+first,length);
        if(!Queue(wire.data(),length+6))return false;
        lastChatQueued=now;
        if(channel==ShoutChannel)lastShout=now;
        return true;
    }
    Clock::time_point lastDuelRequest{};
    const GameActor* PendingDuel()const{
        if(state!=GameState::World||world.arenaMode!=ArenaMode::None||!world.empire||
           combat.dead||combat.stunned||world.points[5]<=0)return nullptr;
        const GameActor* choice=nullptr;
        double best=0;
        for(const auto& [id,phase]:duels){
            if(phase!=DuelState::Challenge&&phase!=DuelState::Revenge)continue;
            const auto it=actors.find(id);
            if(it==actors.end())continue;
            const auto& a=it->second;
            if(!IsPlayerActor(a)||a.dead||a.vid==world.vid||a.empire!=world.empire||
               a.duel!=phase||a.pvpFightWithLocal)continue;
            const double dx=double(a.x)-world.x,dy=double(a.y)-world.y;
            const double distance=dx*dx+dy*dy;
            if(!choice||(choice->duel!=phase?phase==DuelState::Challenge:distance<best)){
                choice=&a;best=distance;
            }
        }
        return choice;
    }
    bool RequestDuel(std::uint32_t vid){
        const auto opponent=actors.find(vid);
        if(!MeleeContextReady()||world.arenaMode!=ArenaMode::None||vid==world.vid||opponent==actors.end()||!IsPlayerActor(opponent->second)||
           opponent->second.dead||!world.empire||opponent->second.empire!=world.empire||
           target.vid!=vid||target.requestedVid!=vid||opponent->second.duel==DuelState::Requested||
           opponent->second.pvpFightWithLocal)return false;
        const auto now=Clock::now();
        if(lastDuelRequest!=Clock::time_point{}&&now-lastDuelRequest<std::chrono::milliseconds(1200))return false;
        const auto command="/pvp "+std::to_string(vid);
        std::vector<unsigned char> packet(command.size()+6,0);
        Write16(packet.data(),0x0601);Write16(packet.data()+2,packet.size());
        std::memcpy(packet.data()+5,command.data(),command.size());
        if(!Queue(packet.data(),packet.size()))return false;
        lastDuelRequest=now;
        return true;
    }
    void ReceiveSummonScale(const char* begin,const char* end){
        constexpr std::string_view prefix="SummonScale ";
        const std::string_view command(begin,std::size_t(end-begin));
        if(command.substr(0,prefix.size())!=prefix)return;
        begin+=prefix.size();
        std::uint32_t vid=0;
        const auto identity=std::from_chars(begin,end,vid);
        if(identity.ec!=std::errc{}||identity.ptr==end||*identity.ptr!=' ')return;
        unsigned percent=0;
        const auto value=std::from_chars(identity.ptr+1,end,percent);
        if(value.ec!=std::errc{}||value.ptr!=end||percent<2||percent>500)return;
        if(auto* actor=RemoteActor(vid);actor&&IsDarkSummonRace(actor->race)){
            // uinewskills.py applies int(percent * .80) before passing it to chr.
            actor->renderScale=float(percent*8u/10u)/100.f;
            ++actorStats.updated;
        }
    }
    void ReceiveDarkAuraCommand(std::string_view text){
        const auto split=text.find(' ');
        if(split==std::string_view::npos)return;
        const auto command=text.substr(0,split);
        text.remove_prefix(split+1);
        const auto number=[&text](auto& value){
            if(text.empty())return false;
            const auto end=text.data()+text.size();
            const auto result=std::from_chars(text.data(),end,value);
            if(result.ec!=std::errc{}||(result.ptr!=end&&*result.ptr!=' '))return false;
            text.remove_prefix(std::size_t(result.ptr-text.data())+(result.ptr!=end));
            return true;
        };
        if(command=="AimRadius"){
            unsigned id=0,radius=0,learnedRadius=darkAuraAimRadius;
            while(!text.empty()){
                if(!number(id)||!number(radius))return;
                if(id==DarkAuraSkillId&&radius>=50&&radius<=3000)learnedRadius=radius;
            }
            darkAuraAimRadius=learnedRadius;
        }else if(command=="DarkAuraEnd"){
            std::uint32_t id=0;
            if(number(id)&&text.empty())darkAuras.erase(id);
        }else if(command=="DarkAura"){
            std::uint32_t id=0;
            unsigned tenths=0;
            GameDarkAura aura;
            if(!number(id)||!number(aura.x)||!number(aura.y)||!number(aura.radius)||!number(tenths)||!text.empty()||
               !id||aura.radius<50||aura.radius>3000||!tenths||tenths>6000)return;
            if(darkAuras.size()>=GameClient::MaxActors&&!darkAuras.count(id))return;
            // PC delays the presentation by 0.60 s and keeps it alive for at least 1 s.
            aura.appearsMs=MonotonicMs()+600;
            aura.expiresMs=aura.appearsMs+100*(tenths>16?tenths-6:10);
            darkAuras.insert_or_assign(id,aura);
        }
    }
    void ReceiveChat(const unsigned char* packet,std::size_t size){
        const auto channel=packet[4];
        if(channel==7||channel>8||size>523)return;
        const char* begin=reinterpret_cast<const char*>(packet+10);
        const auto* end=std::find(begin,begin+size-10,'\0');
        if(channel==5){
            // CHARACTER::ChatPacket sends the formatted bytes without a trailing NUL.
            if(Read32(packet+5)==0&&state==GameState::World)
                {const auto command=std::string_view(begin,std::size_t(end-begin));FriendCommand(command);MarketCommand(command);PetCommand(command);CubeCommand(command);WarCommand(command);}
            if(Read32(packet+5)==0&&end<begin+size-10){
                if(state==GameState::World)ReceiveSummonScale(begin,end);
                ReceiveDarkAuraCommand(std::string_view(begin,std::size_t(end-begin)));
            }
            return;
        }
        std::string text(begin,end);
        if(text.empty())return;
        for(auto& c:text)if(static_cast<unsigned char>(c)<32||c==127)c=' ';
        if(chatLines.size()==60)chatLines.pop_front();
        chatLines.push_back({channel,std::move(text),++chatSequence,std::time(nullptr)});
    }
    bool ClickNpc(std::uint32_t vid){
        const auto found=actors.find(vid);const auto now=Clock::now();
        if(skills.pending||SkillCastMs()||state!=GameState::World||!cipher.active||found==actors.end()||found->second.type!=1||found->second.dead||
           npc.awaitingReply||npc.answerPending||npc.shop.open||npc.shopClosing||npc.dialogue.visible||
           (npc.clicksQueued&&now-lastNpcAction<std::chrono::milliseconds(500)))return false;
        const auto x=movement.hasRequestedPosition?movement.lastRequestedX:world.x,y=movement.hasRequestedPosition?movement.lastRequestedY:world.y;
        if(std::hypot(double(found->second.x)-x,double(found->second.y)-y)>1000)return false;
        std::array<unsigned char,8> p{};Write16(p.data(),0x0a02);Write16(p.data()+2,p.size());Write32(p.data()+4,vid);
        if(!Queue(p.data(),p.size()))return false;npcFrames.push_back({output.size(),0});++npc.clicksQueued;
        npc.awaitingReply=true;npc.questId=0;activeNpc=vid;lastNpcAction=now;++npc.revision;return true;
    }
    bool OpenQuest(std::uint16_t id,bool details){
        if(state!=GameState::World || !cipher.active || !world.pointsReady || world.points[5]<=0 ||
           combat.dead || combat.stunned || npc.awaitingReply || npc.answerPending ||
           npc.shop.open || npc.shopClosing || npc.dialogue.visible)return false;
        const auto found=quests.entries.find(id);
        if(found==quests.entries.end() || (details?!found->second.hasInfo:found->second.letterTitle.empty()))return false;

        std::array<unsigned char,8> packet{};
        Write16(packet.data(),0x0902);
        Write16(packet.data()+2,packet.size());
        Write32(packet.data()+4,std::uint32_t(id)|(details?0x80000000u:0u));
        if(!Queue(packet.data(),packet.size()))return false;

        activeNpc=0;
        npc.questId=id;
        npc.awaitingReply=true;
        lastNpcAction=Clock::now();
        ++npc.revision;
        return true;
    }
    bool CanReply(QuestPrompt prompt,std::uint32_t revision)const{
        return state==GameState::World&&npc.revision==revision&&npc.dialogue.visible&&
            npc.dialogue.prompt==prompt&&!npc.dialogue.unsupported&&!npc.answerPending&&
            !npc.awaitingReply&&!npc.shop.open&&!npc.shopClosing;
    }
    bool QueueReply(const unsigned char* data,std::size_t length){
        if(!Queue(data,length))return false;
        npcFrames.push_back({output.size(),1});++npc.answersQueued;
        npc.dialogue.visible=false;npc.answerPending=true;lastNpcAction=Clock::now();++npc.revision;
        return true;
    }
    bool SubmitQuestText(std::uint32_t revision,const std::string& text){
        if(!CanReply(QuestPrompt::Text,revision)||!ValidQuestAnswer(text))return false;
        std::array<unsigned char,69> packet{};
        Write16(packet.data(),0x0904);Write16(packet.data()+2,packet.size());
        std::memcpy(packet.data()+4,text.data(),text.size());
        return QueueReply(packet.data(),packet.size());
    }
    bool SubmitQuestItem(std::uint32_t revision,unsigned cell,const InventoryItem& expected){
        // Cell zero is the PC cancellation sentinel for select_item().
        if(!CanReply(QuestPrompt::Item,revision)||!cell||cell>=270||cell>=inventory.capacity||
           inventory.action.pending||!expected.count||!expected.vnum)return false;
        const auto* current=FindInventoryItem(inventory,{1,std::uint16_t(cell)});
        if(!current||!(*current==expected))return false;
        unsigned char packet[8]={3,9,8,0};Write32(packet+4,cell);
        return QueueReply(packet,sizeof packet);
    }
    bool CancelDialogue(){
        const auto& d=npc.dialogue;
        if(state!=GameState::World||!d.visible||npc.answerPending||npc.awaitingReply||npc.shop.open)return false;
        if(!d.next&&!d.unsupported&&d.choices.empty()&&d.prompt==QuestPrompt::None)return CloseDialogue();
        // QUEST_CANCEL releases the running quest without a reply frame.
        const unsigned char cancel[]={6,9,4,0};
        if(!Queue(cancel,sizeof cancel))return false;
        npc.dialogue={};npc.questId=0;activeNpc=0;lastNpcAction=Clock::now();++npc.revision;
        return true;
    }
    bool AnswerDialogue(unsigned answer){
        const auto& d=npc.dialogue;
        if(state!=GameState::World||!d.visible||d.unsupported||npc.answerPending||
           (d.choices.empty()?(!d.next||answer!=254):answer>=d.choices.size()))return false;
        std::array<unsigned char,5> p{};Write16(p.data(),0x0901);Write16(p.data()+2,p.size());p[4]=static_cast<unsigned char>(answer);
        return QueueReply(p.data(),p.size());
    }
    bool CloseDialogue(){
        if(!npc.dialogue.visible||npc.dialogue.prompt!=QuestPrompt::None||npc.dialogue.unsupported)return false;
        if(npc.dialogue.next)return AnswerDialogue(254);
        if(!npc.dialogue.choices.empty()){const auto cancel=DialogueCancelChoice(npc.dialogue);return cancel>=0&&AnswerDialogue(unsigned(cancel));}
        if(npc.dialogue.unsupported)return false;
        npc.dialogue={};npc.questId=0;++npc.revision;return true;
    }
    bool CloseShop(){
        if(state!=GameState::World||!npc.shop.open||npc.shopClosing||inventory.action.pending)return false;
        std::array<unsigned char,5> p{};Write16(p.data(),0x0801);Write16(p.data()+2,p.size());p[4]=0;
        if(!Queue(p.data(),p.size()))return false;npcFrames.push_back({output.size(),2});++npc.shopClosesQueued;
        const auto revision=npc.shop.revision+1;npc.shop={};npc.shop.revision=revision;npc.shopClosing=true;
        lastNpcAction=Clock::now();++npc.revision;return true;
    }
#include "InventoryClient.inc"
#include "WorldActionsClient.inc"
#include "SkillsClient.inc"
#include "OffensiveSkillClient.inc"
#include "QuestRouteClient.inc"
    bool SendLogin(){
        if(!cipher.active || loginSent){Fail("PROTOCOL_ERROR","La sesión segura no está preparada.");return false;}
        std::array<unsigned char,39> packet{};Write16(packet.data(),Login2);Write16(packet.data()+2,packet.size());
        std::memcpy(packet.data()+4,login.data(),login.size());
        for(unsigned i=0;i<4;++i)packet[35+i]=static_cast<unsigned char>(loginKey>>(8*i));
        const bool queued=Queue(packet.data(),packet.size());sodium_memzero(packet.data(),packet.size());
        if(transferPorts.empty()){Erase(login);sodium_memzero(&loginKey,sizeof(loginKey));}
        if(queued){loginSent=true;state=GameState::LoggingIn;code="LOGGING_IN";message="Consultando personajes...";}return queued;
    }
    static bool Text(const unsigned char* data,std::size_t size,std::string& result,bool nonempty){
        const auto* end=static_cast<const unsigned char*>(std::memchr(data,0,size));
        if(!end || (nonempty && end==data) || !std::all_of(data,end,[](unsigned char c){return c>=32 && c!=127;}))return false;
        result.assign(reinterpret_cast<const char*>(data),reinterpret_cast<const char*>(end));return true;
    }
    bool Simple(const unsigned char* p,GameCharacter& character){
        character.id=Read32(p);if(!character.id)return true;
        if(!Text(p+4,65,character.name,true)){Fail("PROTOCOL_ERROR","Nombre de personaje incompatible.");return false;}
        character.job=p[69];character.level=Read16(p+70);character.playMinutes=Read32(p+72);
        character.strength=p[76];character.vitality=p[77];character.dexterity=p[78];character.intelligence=p[79];
        character.armor=Read16(p+80);character.changeName=p[82]!=0;character.hair=Read16(p+83);
        character.x=Signed32(p+89);character.y=Signed32(p+93);character.address=Read32(p+97);
        character.port=Read16(p+101);character.skillGroup=p[103];return true;
    }
    bool Roster(const unsigned char* packet,std::size_t slots){
        if(!cipher.active || !loginSent || !selectPhase || !empire || (state!=GameState::LoggingIn && state!=GameState::Roster && !(state==GameState::ManagingCharacter && operation==Operation::Empire))){Fail("PROTOCOL_ERROR","Lista de personajes recibida fuera de orden.");return false;}
        std::array<GameCharacter,4> incoming{};
        for(std::size_t i=0;i<incoming.size();++i){
            auto& character=incoming[i];character.slot=static_cast<std::uint8_t>(i);if(i>=slots)continue;
            if(!Simple(packet+4+104*i,character))return false;if(!character.id)continue;
            character.guildId=Read32(packet+4+slots*104+4*i);
            if(character.guildId && !Text(packet+4+slots*108+13*i,13,character.guildName,false)){
                Fail("PROTOCOL_ERROR","Nombre de clan incompatible.");return false;
            }
            for(std::size_t previous=0;previous<i;++previous)if(incoming[previous].id==character.id){Fail("PROTOCOL_ERROR","Lista de personajes duplicada.");return false;}
        }
        characters=std::move(incoming);hasRoster=true;state=GameState::Roster;
        if(transfer.pending){
            if(characters[transferSlot].id!=transferPlayerId || !SelectCharacter(transferSlot)){
                Fail("WORLD_TRANSFER_CHARACTER","El canal de destino no devolvió el mismo personaje.");
                return false;
            }
            return true;
        }
        code=operation==Operation::Empire?"EMPIRE_SELECTED":"ROSTER_READY";operation=Operation::None;
        const bool any=std::any_of(characters.begin(),characters.end(),[](const GameCharacter& c){return c.id!=0;});
        message=any?"Personajes recibidos. Elige un espacio.":"Esta cuenta no tiene personajes.";return true;
    }
    bool OwnActor(std::uint32_t vid)const{return world.mainCharacterReady && vid==world.vid;}
    GameActor* RemoteActor(std::uint32_t vid){
        if(OwnActor(vid))return nullptr;
        const auto found=actors.find(vid);if(found==actors.end()){++actorStats.unknown;return nullptr;}return &found->second;
    }
    static void SnapActor(GameActor& actor,std::int32_t x,std::int32_t y,std::uint32_t now){
        actor.x=actor.targetX=x;actor.y=actor.targetY=y;actor.startX=float(x);actor.startY=float(y);actor.durationMs=0;actor.movementStartedMs=now;
    }
    static void FreezeActor(GameActor& actor,std::uint32_t now){
        const auto pose=GameClient::SampleActorAt(actor,now);actor.startX=pose.x;actor.startY=pose.y;
        actor.durationMs=0;actor.movementStartedMs=now;actor.moveFunction=0;
        actor.swordCast.active=false;
        actor.classProjectile={};
        actor.meleeSkill={};actor.buffCast={};actor.basicSwing={};
    }
    void ActorDead(GameActor& actor,std::uint32_t now){
        if(!actor.dead){
            actor.deathStartedMs=now;++actorStats.deaths;
            // The server can clear GC_TARGET before announcing death. Retain
            // one recently attacked spawn briefly; never infer death from HP.
            const bool recent=actor.vid==lastMeleeVictim&&actor.generation==lastMeleeGeneration&&combat.attacksSent&&Clock::now()-lastAttackQueued<=std::chrono::seconds(5);
            if(IsCombatTargetType(actor.type)&&(actor.vid==target.requestedVid||recent))++combat.selectedEnemyDeaths;
        }
        if(actor.vid==lastMeleeVictim&&actor.generation==lastMeleeGeneration)lastMeleeVictim=lastMeleeGeneration=0;
        actor.dead=true;actor.stateFlags|=1;actor.auraPulseMask=0;FreezeActor(actor,now);ForgetTarget(actor.vid);
    }
    bool AddActor(std::uint16_t header,const unsigned char* packet){
        ++world.entitiesSeen;const bool legacy=header==0x0206;
        GameActor actor;actor.vid=Read32(packet+4);
        const float angle=Float32(packet+(legacy?73:8));
        if(!actor.vid || !std::isfinite(angle)){Fail("PROTOCOL_ERROR","Identidad o rotación de actor incompatible.");return false;}
        actor.rotation=Rotation(angle);actor.type=packet[legacy?89:24];actor.race=Read16(packet+(legacy?90:25));
        actor.z=Signed32(packet+(legacy?85:20));SnapActor(actor,Signed32(packet+(legacy?77:12)),Signed32(packet+(legacy?81:16)),MonotonicMs());
        actor.movingSpeed=packet[legacy?100:27];actor.attackSpeed=packet[legacy?101:28];actor.stateFlags=packet[legacy?102:29];
        actor.affects={Read32(packet+(legacy?103:30)),Read32(packet+(legacy?107:34))};actor.dead=(actor.stateFlags&1u)!=0;
        if(ActorHasAffect(actor,DispelAffectFlag))actor.dispelStartedMs=actor.movementStartedMs;
        actor.generation=actorStats.added+actorStats.replaced+1;if(actor.dead)actor.deathStartedMs=MonotonicMs();
        if(legacy){
            if(!Text(packet+8,65,actor.name,false)){Fail("PROTOCOL_ERROR","Nombre de actor incompatible.");return false;}
            actor.nameReceived=true;for(unsigned i=0;i<4;++i)actor.parts[i]=Read16(packet+92+2*i);
            actor.empire=packet[111];actor.guildId=Read32(packet+112);actor.alignment=Signed16(packet+116);
            actor.pkMode=packet[118];actor.mountVnum=Read32(packet+119);
        }
        if(OwnActor(actor.vid)){world.SetWarFlag(actor.affects[1]);world.appearanceRace=actor.race;world.mountVnum=actor.mountVnum;ReceivedPosition(actor.x,actor.y);world.z=actor.z;combat.dead=actor.dead;combat.stunned=false;++combat.revision;return true;}
        pendingSkillAims.erase(actor.vid);
        if(actor.type>9){ForgetTarget(actor.vid);if(actors.erase(actor.vid))++actorStats.removed;++actorStats.dropped;return true;}
        ApplyPlayerCombatState(actor);
        const auto existing=actors.find(actor.vid);
        if(existing==actors.end()){
            if(actors.size()>=GameClient::MaxActors){++actorStats.dropped;return true;}
            actors.emplace(actor.vid,std::move(actor));++actorStats.added;
        }else{ForgetTarget(actor.vid);existing->second=std::move(actor);++actorStats.replaced;}
        return true;
    }
    bool ActorPacket(std::uint16_t header,const unsigned char* packet,std::size_t size){
        if(header==0x0205 || header==0x0206)return AddActor(header,packet);
        const auto now=MonotonicMs();
        if(header==0x0304){
            for(std::size_t offset=4;offset<size;offset+=12){
                const auto vid=Read32(packet+offset);const auto x=Signed32(packet+offset+4),y=Signed32(packet+offset+8);
                if(OwnActor(vid)){ReceivedPosition(x,y);continue;}
                if(auto* actor=RemoteActor(vid)){SnapActor(*actor,x,y,now);actor->moveFunction=0;++actorStats.synced;}
            }return true;
        }
        if(header==0x0302){
            const auto duration=Read32(packet+23);
            if(packet[4]>=6 && !(packet[4]&0x80)){Fail("PROTOCOL_ERROR","Movimiento de actor incompatible.");return false;}
            const auto vid=Read32(packet+7);const auto x=Signed32(packet+11),y=Signed32(packet+15);
            if(OwnActor(vid)){ReceivedPosition(x,y);return true;}
            if(auto* actor=RemoteActor(vid)){
                const auto oldElapsed=std::uint32_t(now-actor->movementStartedMs);
                const auto remaining=oldElapsed<actor->durationMs?actor->durationMs-oldElapsed:0u;
                const auto pose=GameClient::SampleActorAt(*actor,now);
                const bool sameDestination=actor->targetX==x&&actor->targetY==y;
                actor->x=actor->targetX=x;actor->y=actor->targetY=y;
                actor->rotation=Rotation(packet[6]*5.f);actor->moveFunction=packet[4];actor->moveArgument=packet[5];
                actor->moveServerTimeMs=Read32(packet+19);actor->movementStartedMs=now;
                const bool monster=actor->type==0||IsDarkSummonRace(actor->race);
                const bool canMove=!actor->dead&&!actor->stunned;
                const bool attack=packet[4]==2||packet[4]==3;
                if(packet[4]!=0){
                    actor->swordCast.active=false;
                    actor->basicSwing={};
                }
                if(canMove&&IsPlayerActor(*actor)&&x>=0&&y>=0){
                    const auto step=RemoteBasicSwingStep(packet[4],packet[5]);
                    if(step)actor->basicSwing={step,now,actor->rotation,++actor->basicSwingSerial,actor->parts[1]};
                }
                if(packet[4]&0x80){
                    const auto motion=packet[4]&0x7f;
                    auto pending=pendingSkillAims.extract(vid);
                    actor->classProjectile={};
                    actor->meleeSkill={};actor->buffCast={};
                    if(canMove&&IsPlayerActor(*actor)&&x>=0&&y>=0){
                        const auto job=actor->race%4;
                        if(const auto* buff=SelfSkillForMotion(job,motion))
                            actor->buffCast={buff->id,now,x,y,actor->rotation,unsigned(motion)/SkillMotionGradeGap};
                        else if(const auto* rule=OffensiveSkillForMotion(job,motion)){
                            if(rule->id==SwordShotSkillId){
                                auto& cast=actor->swordCast;
                                cast={cast.serial+1,now,0,0,x,y,0,0,actor->rotation,true,false};
                            }else if(rule->id==RepeatedShotSkillId||rule->id==ArrowShowerSkillId){
                                actor->meleeSkill={rule->id,now,x,y,actor->rotation,unsigned(motion)/SkillMotionGradeGap,unsigned(packet[5]&15)};
                                if(rule->id==ArrowShowerSkillId&&!pending.empty()&&
                                   std::uint32_t(now-pending.mapped().startedMs)<=500){
                                    actor->meleeSkill.fan=std::move(pending.mapped().fan);
                                    actor->meleeSkill.aim=pending.mapped().aim;
                                }
                            }else if(rule->delivery==OffensiveDelivery::TargetArea){
                                auto& cast=actor->meleeSkill;
                                cast={rule->id,now,x,y,actor->rotation,unsigned(motion)/SkillMotionGradeGap};
                                if(!pending.empty()&&std::uint32_t(now-pending.mapped().startedMs)<=500)
                                    cast.aim=pending.mapped().aim;
                            }else if(rule->delivery==OffensiveDelivery::Projectile){
                                actor->classProjectile={rule->id,now,0,x,y};
                                actor->classProjectile.heading=actor->rotation;
                                actor->classProjectile.grade=unsigned(motion)/SkillMotionGradeGap;
                                if(rule->id==LightningClawSkillId&&!pending.empty()&&pending.mapped().aim.valid&&
                                   std::uint32_t(now-pending.mapped().startedMs)<=500){
                                    const auto& aim=pending.mapped().aim;
                                    SetRemoteClassAim(*actor,aim.target,aim.x,aim.y,aim.targetGeneration);
                                }
                            }else actor->meleeSkill={rule->id,now,x,y,actor->rotation,unsigned(motion)/SkillMotionGradeGap};
                        }else if(job==1 && unsigned(motion)<SkillMotionGradeGap*SkillMotionGrades){
                            for(const auto& cast:NinjaCastMotions){
                                if(cast.index!=unsigned(motion)%SkillMotionGradeGap)continue;
                                actor->meleeSkill={cast.skill,now,x,y,actor->rotation,unsigned(motion)/SkillMotionGradeGap,unsigned(packet[5]&15)};
                                break;
                            }
                        }
                    }
                }else if(packet[4]!=0){
                    auto& projectile=actor->classProjectile;
                    if(!projectile.launched||
                       (WaitForRemoteRelease(projectile.skill)&&std::uint32_t(now-projectile.launchedMs)>0x7fffffffu))
                        projectile={};
                    else projectile.poseInterrupted=true;
                    actor->meleeSkill={};actor->buffCast={};
                }
                const double distance=std::hypot(double(x)-pose.x,double(y)-pose.y);
                if(monster&&canMove&&attack){
                    ++actor->attackSerial;actor->attackStartedMs=now;++actorStats.attacks;
                }
                std::uint32_t travel=0;
                if(duration>60000){
                    // Expired legacy durations may arrive as unsigned values.
                    ++actorStats.durationFallbacks;
                }else if(canMove&&duration&&(packet[4]==1||(monster&&packet[4]==0&&distance>1.))){
                    // CHARACTER::Follow sends FUNC_WAIT with the chase destination and duration.
                    travel=packet[4]==0&&sameDestination&&remaining?std::min(duration,remaining):duration;
                }else if(canMove&&attack&&distance>=50.){
                    travel=duration?duration:remaining;
                    if(!travel&&monster&&distance<=1000.&&actor->movingSpeed){
                        // PC approaches a nearby attack destination even without a preceding MOVE.
                        travel=static_cast<std::uint32_t>(std::clamp(1000.*distance/(3.*actor->movingSpeed),120.,900.));
                    }
                    if(travel){
                        actor->attackStartedMs=now+travel;++actorStats.attackApproaches;
                        if(actor->basicSwing.step)actor->basicSwing.startedMs=now+travel;
                    }
                }
                if(travel){
                    actor->startX=pose.x;actor->startY=pose.y;actor->durationMs=travel;
                }else SnapActor(*actor,x,y,now);
                ++actorStats.moves;
            }return true;
        }
        const auto vid=Read32(packet+4);
        if(header==0x0207){
            std::string name;if(!Text(packet+8,65,name,false)){Fail("PROTOCOL_ERROR","Nombre adicional incompatible.");return false;}
            if(OwnActor(vid))world.mountVnum=Read32(packet+93);
            if(auto* actor=RemoteActor(vid)){
                const auto oldWeapon=actor->parts[1];const auto oldMount=actor->mountVnum;
                actor->name=std::move(name);actor->nameReceived=true;
                for(unsigned i=0;i<4;++i)actor->parts[i]=Read16(packet+73+2*i);
                actor->empire=packet[81];actor->guildId=Read32(packet+82);ApplyPlayerCombatState(*actor);actor->level=Read32(packet+86);
                actor->alignment=Signed16(packet+90);actor->pkMode=packet[92];actor->mountVnum=Read32(packet+93);++actorStats.updated;
                if(oldWeapon!=actor->parts[1]||oldMount!=actor->mountVnum)actor->basicSwing={};
                if(target.requestedVid==vid)++target.revision;
            }return true;
        }
        if(header==0x0208){
            ForgetTarget(vid);
            if(!OwnActor(vid)){pendingSkillAims.erase(vid);if(actors.erase(vid))++actorStats.removed;else ++actorStats.unknown;}return true;
        }
        if(header==0x0219){
            if(packet[8]>1){Fail("PROTOCOL_ERROR","Modo de movimiento incompatible.");return false;}
            if(OwnActor(vid)){movement.walkModeReady=true;movement.walking=packet[8]==1;return true;}
            if(auto* actor=RemoteActor(vid)){actor->walking=packet[8]==1;++actorStats.updated;}return true;
        }
        if(OwnActor(vid)){
            if(header==0x0216 || header==0x0217){
                if(header==0x0216)combat.stunned=true;else{combat.dead=true;++combat.ownDeathPackets;DropTargetOnDeath();}
                movement.moving=false;++combat.revision;
            }else if(header==0x0209 || header==0x020a){
                world.SetWarFlag(Read32(packet+23));
                world.mountVnum=Read32(packet+34);combat.dead=(packet[18]&1u)!=0;
                if(combat.dead){movement.moving=false;DropTargetOnDeath();}
                ++combat.revision;
            }
            return true;
        }
        if(auto* actor=RemoteActor(vid)){
            if(header==0x0209 || header==0x020a){
                const bool wasVisible=!actor->dead&&IsPlayerActor(*actor);
                const bool hadDispel=ActorHasAffect(*actor,DispelAffectFlag);
                const auto previousAuras=RemoteSkillAuraMask(*actor);
                const auto oldWeapon=actor->parts[1];const auto oldMount=actor->mountVnum;
                for(unsigned i=0;i<4;++i)actor->parts[i]=Read16(packet+8+2*i);
                actor->movingSpeed=packet[16];actor->attackSpeed=packet[17];actor->stateFlags=packet[18];
                actor->affects={Read32(packet+19),Read32(packet+23)};actor->guildId=Read32(packet+27);ApplyPlayerCombatState(*actor);
                if(!ActorHasAffect(*actor,DispelAffectFlag))actor->dispelStartedMs=0;
                else if(!hadDispel)actor->dispelStartedMs=now;
                actor->alignment=Signed16(packet+31);actor->pkMode=packet[33];actor->mountVnum=Read32(packet+34);
                if(oldWeapon!=actor->parts[1]||oldMount!=actor->mountVnum)actor->basicSwing={};
                if(actor->stateFlags&1u)ActorDead(*actor,now);else actor->dead=false;
                const auto activeAuras=RemoteSkillAuraMask(*actor);
                actor->auraPulseMask&=activeAuras;
                if(wasVisible){
                    const auto gained=activeAuras&~previousAuras;
                    actor->auraPulseMask|=gained;
                    for(unsigned i=0;i<RemoteSkillAuras.size();++i)
                        if(gained&(std::uint32_t(1)<<i))actor->auraPulseStartedMs[i]=now;
                }
            }else if(header==0x0216){actor->stunned=true;FreezeActor(*actor,now);}
            else if(header==0x0217)ActorDead(*actor,now);
            else if(header==0x0218)actor->movingSpeed=Read16(packet+8);
            ++actorStats.updated;
        }return true;
    }
    // PC can send the aim during wind-up. Android sends poison arrow aim and shot together.
    static bool WaitForRemoteRelease(unsigned skill){
        return AimsAtCast(skill)||skill==PoisonArrowSkillId;
    }
    void SetRemoteClassAim(GameActor& actor,std::uint32_t target,std::int32_t x,std::int32_t y,std::uint32_t generation){
        auto& projectile=actor.classProjectile;
        if(!projectile.skill||projectile.launched||actor.dead||actor.stunned||!IsPlayerActor(actor))return;
        const auto* rule=OffensiveSkillRule(projectile.skill);
        const auto now=MonotonicMs();
        const unsigned launchWindow=rule&&(rule->job==3||rule->id==FireArrowSkillId||
            rule->id==SpiritStrikeSkillId||rule->id==DarkOrbSkillId||WaitForRemoteRelease(rule->id))?rule->recoveryMs:1400u;
        if(!rule||std::uint32_t(now-projectile.startedMs)>launchWindow||!target||target==actor.vid||x<0||y<0||
           std::hypot(double(x)-projectile.x,double(y)-projectile.y)>rule->castRange+150.)return;
        projectile.targetX=x;projectile.targetY=y;projectile.target=target;
        projectile.targetGeneration=generation;
        const unsigned releaseMs=unsigned(OffensiveFirstImpact(*rule,projectile.grade,actor.race)*1000.+.5);
        const auto elapsed=std::uint32_t(now-projectile.startedMs);
        projectile.launchedMs=WaitForRemoteRelease(rule->id)&&elapsed<releaseMs?projectile.startedMs+releaseMs:now;
        projectile.launched=true;
    }
    RemoteSkillMotion& ArrowTargets(GameActor& shooter){
        const auto now=MonotonicMs();
        auto& cast=shooter.meleeSkill;
        if(cast.skill==ArrowShowerSkillId&&std::uint32_t(now-cast.startedMs)<=2000)return cast;
        auto& pending=pendingSkillAims[shooter.vid];
        if(std::uint32_t(now-pending.startedMs)>500){pending={};pending.startedMs=now;}
        return pending;
    }
    void ReceiveExtraArrow(const unsigned char* packet){
        const auto shooter=actors.find(Read32(packet+4));
        if(shooter==actors.end()||shooter->second.dead||shooter->second.stunned)return;
        if(!IsPlayerActor(shooter->second)||shooter->second.race%4!=1)return;
        auto& cast=ArrowTargets(shooter->second);
        const auto vid=Read32(packet+8);
        const auto x=Signed32(packet+12),y=Signed32(packet+16);
        if(cast.fan.size()>=ArrowShowerLimit-1||x<0||y<0||vid==shooter->first)return;
        if(vid&&(vid==cast.aim.target||std::any_of(cast.fan.begin(),cast.fan.end(),
           [vid](const auto& a){return a.target==vid;})))return;
        const auto target=actors.find(vid);
        cast.fan.push_back({vid,target==actors.end()?0:target->second.generation,x,y,true});
    }
    void ReceiveRemoteFlyTarget(const unsigned char* packet){
        const auto shooter=actors.find(Read32(packet+4));
        if(shooter==actors.end())return;
        // PC SetFlyTarget also accepts a coordinate target (VID 0 or unknown).
        // Retain the generation received now; never bind a later reused VID.
        auto& aim=shooter->second.flyTarget;
        aim={};
        const auto targetVid=Read32(packet+8);
        const auto aimX=Signed32(packet+12),aimY=Signed32(packet+16);
        if(IsPlayerActor(shooter->second)&&!shooter->second.dead&&!shooter->second.stunned&&
           targetVid!=shooter->first&&aimX>=0&&aimY>=0){
            const auto recipient=actors.find(targetVid);
            aim={targetVid,recipient==actors.end()?0:recipient->second.generation,aimX,aimY,true};
        }
        auto& motion=shooter->second.meleeSkill;
        if(aim.valid&&shooter->second.race%4==3){
            const auto now=MonotonicMs();
            if(motion.skill==LightningCallSkillId&&!motion.aim.valid&&std::uint32_t(now-motion.startedMs)<=500)
                motion.aim=aim;
            else if(!shooter->second.classProjectile.skill&&motion.skill!=DragonShotSkillId){
                auto& pending=pendingSkillAims[shooter->first];
                pending.startedMs=now;
                pending.aim=aim;
            }
        }
        if(aim.valid&&shooter->second.race%4==1){
            auto& volley=ArrowTargets(shooter->second);
            if(!volley.skill||!volley.aim.valid){
                volley.aim=aim;
                if(aim.target)volley.fan.erase(std::remove_if(volley.fan.begin(),volley.fan.end(),
                    [&](const auto& a){return a.target==aim.target;}),volley.fan.end());
            }
        }
        if(motion.skill==RepeatedShotSkillId&&!motion.aim.valid&&aim.valid&&
           std::uint32_t(MonotonicMs()-motion.startedMs)<=2000u)motion.aim=aim;
        if(aim.valid)SetRemoteClassAim(shooter->second,aim.target,aim.x,aim.y,aim.targetGeneration);
        auto& cast=shooter->second.swordCast;
        if(!cast.active||std::uint32_t(MonotonicMs()-cast.startedMs)>1400)return;
        const auto target=Read32(packet+8);
        const auto x=Signed32(packet+12),y=Signed32(packet+16);
        if(!target||target==shooter->first||x<0||y<0||
           std::hypot(double(x)-cast.x,double(y)-cast.y)>1400.)return;
        cast.target=target;cast.targetX=x;cast.targetY=y;
        const auto actor=actors.find(target);
        cast.targetGeneration=actor==actors.end()?0:actor->second.generation;
        cast.aimed=true;
    }
    bool WorldPacket(std::uint16_t header,const unsigned char* packet,std::size_t size){
        if(!cipher.active || (state!=GameState::Selecting && state!=GameState::Loading && state!=GameState::Entering && state!=GameState::World)){
            Fail("PROTOCOL_ERROR","Datos del mundo recibidos fuera de orden.");return false;
        }
        ++world.packetsReceived;
        if(header>=0x0710&&header<=0x0716)return ReceiveParty(header,packet);
        if(header==0x0731&&size==4){social.canFound=!social.guildId;return true;}
        if(header==0x0811||(header>=0x0830&&header<=0x0833)){ReceiveMarket(header,packet,size);return true;}
        if(header==0x051e){SmithQuote(packet,size);return true;}
        if(header==0x051c){ReceiveTrade(packet,size);return true;}
        if(header==0x0741){ReceiveFriends(packet,size);return true;}
        if(header==0x0730){ReceiveGuild(packet,size);return true;}
        if(header==0x0604)return ReceiveWhisper(packet,size);
        if(header==MainPacket){
            if(state!=GameState::Loading || world.mainCharacterReady || !Read32(packet+4) || packet[116]<1 || packet[116]>3 || packet[117]>2 || !Text(packet+10,65,world.name,true)){
                Fail("PROTOCOL_ERROR","Personaje principal incompatible.");return false;
            }
            world.vid=Read32(packet+4);world.race=world.appearanceRace=Read16(packet+8);ReceivedPosition(Signed32(packet+104),Signed32(packet+108));world.z=Signed32(packet+112);
            Text(packet+75,25,world.music,false);
            if(!std::all_of(world.music.begin(),world.music.end(),[](unsigned char c){
                return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.';
            }))world.music.clear();
            const auto musicVolumeBits=Read32(packet+100);
            float volume=0;
            std::memcpy(&volume,&musicVolumeBits,sizeof(volume));
            if(!world.music.empty()&&std::isfinite(volume)&&volume>=0&&volume<=1)world.musicVolume=volume;
            if(transfer.pending && (world.name!=characters[selectedSlot].name ||
                (!transfer.fromSelection && std::hypot(double(world.x)-transfer.x,double(world.y)-transfer.y)>1000.))){
                Fail("WORLD_TRANSFER_POSITION","El canal no confirmó el mapa de destino. Vuelve a entrar.");
                return false;
            }
            world.empire=packet[116];world.skillGroup=packet[117];world.mainCharacterReady=true;
            for(auto& entry:actors)if(entry.second.type==6)ApplyPlayerCombatState(entry.second);
            pendingSkillAims.erase(world.vid);actors.erase(world.vid);
            std::array<unsigned char,70> version{};Write16(version.data(),0x000d);Write16(version.data()+2,version.size());
            std::memcpy(version.data()+4,"Metin2Android",13);std::memcpy(version.data()+37,"1215955205",10);
            if(!Queue(version.data(),version.size()))return false;
        }else if(header==PointsPacket){
            if(!world.mainCharacterReady){Fail("PROTOCOL_ERROR","Atributos recibidos antes del personaje.");return false;}
            for(std::size_t i=0;i<world.points.size();++i)world.points[i]=Signed32(packet+4+4*i);
            // The destination has confirmed the character and its attributes.
            // Terrain and model preparation on Android can outlast the network
            // handshake budget. Only the first snapshot opens this window.
            if(transfer.pending && state==GameState::Loading && !world.pointsReady)
                transferDeadline=Clock::now()+std::chrono::seconds(60);
            world.pointsReady=true;playerHud.ReceivePoints(world.points);ObserveAttributeUpgrade();
        }else if(header==PointChangePacket){
            if(world.mainCharacterReady && Read32(packet+4)==world.vid && packet[8]<world.points.size()){
                if(state==GameState::World&&packet[8]==3&&Signed32(packet+9)>0)
                    world.experienceGained+=std::uint32_t(Signed32(packet+9));
                const auto previous=world.points[packet[8]];
                world.points[packet[8]]=Signed32(packet+13);
                ObserveSkillPoint(packet[8],previous,world.points[packet[8]]);
                if(world.pointsReady){playerHud.ReceivePoints(world.points);ObserveAttributeUpgrade();}
            }
        }else if((header>=0x021a&&header<=0x021d)||header==0x0a20||header==0x0a21){
            if(!SkillPacket(header,packet,size))return false;
        }else if(header==0x0a10){
            if(!ReceiveTarget(packet))return false;
        }else if(header==0x0410){ReceiveDamage(packet);
        }else if(header==0x0411){ReceiveRemoteFlyTarget(packet);
        }else if(header==0x0412){ReceiveExtraArrow(packet);
        }else if(header==0x0413){ReceiveExperienceFlight(packet);ReceiveSkillFlight(packet);
        }else if(header==0x0414){
            const auto source=Read32(packet+4),destination=Read32(packet+8);
            if(world.vid&&source&&destination&&packet[12]<=3&&source!=destination&&(source==world.vid||destination==world.vid)){
                const auto vid=source==world.vid?destination:source;
                const auto duel=packet[12]==2?DuelState::Fighting:packet[12]==0?DuelState::None:
                    destination!=world.vid?DuelState::Requested:
                    packet[12]==3?DuelState::Revenge:DuelState::Challenge;
                if(duel==DuelState::None)duels.erase(vid);
                else duels[vid]=duel;
                const auto opponent=actors.find(vid);
                if(opponent!=actors.end()&&opponent->second.type==6){
                    ApplyPlayerCombatState(opponent->second);
                    ++actorStats.updated;
                }
            }
        }else if(header==0x0415){
            if(!world.mainCharacterReady){Fail("PROTOCOL_ERROR","Arena recibida antes del personaje.");return false;}
            // RecvDuelStartPacket appends DUEL keys until the world is left.
            // A zero-length list changes the mode without forgetting those keys.
            for(std::size_t offset=4;offset<size;offset+=4){
                const auto vid=Read32(packet+offset);
                if(vid&&vid!=world.vid)arenaOpponents.insert(vid);
            }
            world.arenaMode=size==4?ArenaMode::CannotAttack:ArenaMode::Fighting;
            ++world.arenaUpdates;
            for(auto& entry:actors){
                if(entry.second.type==6){ApplyPlayerCombatState(entry.second);++actorStats.updated;}
            }
        }else if(header==0x0515||header==0x0516||header==0x0517){if(!GroundPacket(header,packet))return false;
        }else if(header==0x0518){PickupNotification(packet);
        }else if(header==0x0912){
            ApplyQuestInfo(packet,quests);
        }else if(header==0x0910){
            GameDialogue dialogue;
            std::string error;
            if(!DecodeNpcDialogue(packet,size,dialogue,error)){Fail("PROTOCOL_ERROR","Diálogo del servidor incompatible.");return false;}
            ++npc.scriptPackets;
            ApplyQuestLetters(dialogue.questLetters,quests);
            if(dialogue.skin!=0 || dialogue.questLetters.empty()){
                dialogue.questLetters.clear();
                npc.dialogue=std::move(dialogue);
                if(!npc.dialogue.visible)npc.questId=0;
                npc.awaitingReply=npc.answerPending=false;
                ++npc.revision;
            }
        }else if(header==0x0810){
            std::string error;if(!DecodeNpcShop(packet,size,npc.shop,error)){Fail("PROTOCOL_ERROR","Tienda del servidor incompatible.");return false;}
            ++npc.shopPackets;if(packet[4]==0||packet[4]==10){++npc.shopOpens;npc.dialogue={};}
            if(inventory.action.pending&&inventory.action.kind==ItemAction::Buy&&((packet[4]>=5&&packet[4]<=9)||packet[4]==11)){
                inventory.action.pending=false;++inventory.action.rejected;
                inventory.action.message=packet[4]==7?"No hay espacio en el inventario":packet[4]==5||packet[4]==11?"No tienes suficiente Yang":"El artículo ya no está disponible";++inventory.revision;
            }
            if(packet[4]==1){++npc.shopEnds;npc.shopClosing=false;activeNpc=0;}
            npc.awaitingReply=npc.answerPending=false;++npc.revision;
        }else if((header>=0x0205 && header<=0x020a) || (header>=0x0216 && header<=0x0219) || header==0x0302 || header==0x0304){
            if(!ActorPacket(header,packet,size))return false;
        }else if(header==0x0511||header==0x0510||header==0x0514){
            std::string error;if(!ApplyInventoryPacket(packet,size,inventory,error)){Fail("PROTOCOL_ERROR","Objeto de inventario incompatible.");return false;}
            if(header==0x0511)++world.itemsSeen;
        }else if(header==0x0b10||header==0x0308){
            FieldEvent(header,packet,size);
        }else if(header==0x0603){
            if(!ItemChat(packet,size))return false;
            ReceiveChat(packet,size);
        }else if(header==0x0a50){
            if(size!=6+std::size_t(Read16(packet+4))*78){Fail("PROTOCOL_ERROR","Lista de posiciones incompatible.");return false;}++world.ignoredPackets;
        }else if(header==0x0306){return ReceiveWorldTransfer(packet);
        }else{++world.ignoredPackets;}
        CheckItemAction();
        CheckWorldActions();CheckSkills();CheckOffensive();
        if(state==GameState::Loading && world.mainCharacterReady && world.pointsReady){code="WORLD_LOADING";message="Personaje recibido. Preparando el mapa...";}
        return true;
    }
    bool Parse(){
        // World handlers consume the bytes synchronously. Compact once per
        // burst, retaining any partial header or body for the next read.
        std::size_t consumed=0;
        while(Connected() && input.size()-consumed>=4){
            const auto* frame=input.data()+consumed;
            const auto available=input.size()-consumed;
            const auto header=Read16(frame),size=Read16(frame+2);lastPacketHeader=header;lastPacketLength=size;std::size_t expected=0;bool worldPacket=false;
            switch(header){case GC::PHASE:expected=5;break;case GC::PING:expected=8;break;case GC::KEY_CHALLENGE:expected=72;break;case GC::KEY_COMPLETE:expected=76;break;
                case LoginSuccess3:expected=375;break;case LoginSuccess4:expected=496;break;case LoginFailure:expected=13;break;case EmpirePacket:expected=5;break;
                case 0x020c:expected=109;break;case 0x020d:expected=(size==5 || size==13)?size:5;break;
                case 0x020e:expected=5;break;case 0x020f:expected=4;break;
                default:
                    if(KnownWorldHeader(header) && WorldFrameSize(header,size)){expected=size;worldPacket=true;}
                    else{Trace(header,size);Fail("PROTOCOL_ERROR","Respuesta desconocida o incompatible del canal de juego.");return false;}
            }
            if(size!=expected){Trace(header,size);Fail("PROTOCOL_ERROR","Respuesta incompleta o incompatible del canal.");return false;}
            std::size_t frameSize=size;
            if(header==0x0912){
                if(available<7)break;
                // The existing PC receiver reads quest fields from the flags.
                // Legacy questpc.cpp copies its seven-byte header to the
                // output buffer before increasing length for those fields.
                frameSize=QuestInfoSize(frame[6]);
                if(!frameSize){Trace(header,size);Fail("PROTOCOL_ERROR","Campos de misión incompatibles.");return false;}
                if(size!=7 && size!=frameSize){Trace(header,size);Fail("PROTOCOL_ERROR","Longitud de misión incompatible.");return false;}
            }
            if(available<frameSize)break;
            Trace(header,size);
            if(worldPacket){
                if(!WorldPacket(header,frame,frameSize))return false;
                if(input.empty())return Connected(); // A transfer may close the transport.
                consumed+=frameSize;
                continue;
            }
            // Control frames can change the interpretation of the entire tail.
            std::vector<unsigned char> packet(frame,frame+frameSize);
            input.erase(input.begin(),input.begin()+consumed+frameSize);
            consumed=0;
            if(header==GC::KEY_CHALLENGE){
                if(cipher.active || loginSent){Fail("PROTOCOL_ERROR","Intercambio de claves repetido.");return false;}
                TPacketGCKeyChallenge challenge{};TPacketCGKeyResponse response{};std::memcpy(&challenge,packet.data(),sizeof(challenge));
                if(!cipher.Challenge(challenge,response)){Fail("KEY_EXCHANGE","No se pudo negociar una conexión segura.");return false;}if(!Queue(&response,sizeof(response)))return false;
                SyncClock(challenge.server_time);
            }else if(header==GC::KEY_COMPLETE){
                TPacketGCKeyComplete complete{};std::memcpy(&complete,packet.data(),sizeof(complete));
                if(!cipher.Complete(complete)){Fail("KEY_EXCHANGE","El canal no completó la conexión segura.");return false;}secure=true;
                if(!input.empty())cipher.Apply(input.data(),input.size(),false);
            }else if(header==GC::PING){
                SyncClock(Read32(packet.data()+4));
                TPacketCGPong pong{CG::PONG,sizeof(TPacketCGPong)};if(!Queue(&pong,sizeof(pong)))return false;++pingsAnswered;
            }else if(header==GC::PHASE){
                const auto phase=packet[4];
                if(phase==0){Fail("SERVER_CLOSED","El canal cerró la sesión.");return false;}
                if(phase==2){if(!SendLogin())return false;}
                else if(phase==3){if(!cipher.active || !loginSent || (selectPhase && operation!=Operation::Empire)){Fail("PROTOCOL_ERROR","Selección recibida fuera de orden.");return false;}selectPhase=true;}
                else if(phase==4){
                    if(!cipher.active || state!=GameState::Selecting){Fail("PROTOCOL_ERROR","Carga recibida fuera de orden.");return false;}
                    state=GameState::Loading;code="WORLD_LOADING";message="Recibiendo el personaje...";
                }else if(phase==6){
                    // PHASE_DEAD keeps the main channel and arrives before
                    // GC_DEAD in the original server's CHARACTER::Dead.
                    if(state!=GameState::World||!cipher.active||!world.mainCharacterReady||!world.pointsReady){Fail("PROTOCOL_ERROR","Muerte recibida fuera del mundo.");return false;}
                    combat.dead=true;movement.moving=false;++combat.deathPhases;++combat.revision;CancelMeleeCombo();DropTargetOnDeath();
                }else if(phase==5){
                    const bool restart=state==GameState::World&&(combat.dead||revival.pending);
                    if((state!=GameState::Entering&&!restart) || !enterSent || !world.mainCharacterReady || !world.pointsReady){Fail("PROTOCOL_ERROR","Entrada al mundo recibida fuera de orden.");return false;}
                    state=GameState::World;code="WORLD_READY";message="Conexión al mundo establecida.";
                    if(transfer.pending){
                        transfer.pending=false;transferApproved=false;
                        if(!transfer.fromSelection)++transfer.completed;
                        if(questRoute.phase==QuestRoutePhase::Resuming)ScheduleQuestResume();
                    }
                }
                else if(phase!=1 || loginSent || cipher.active){Fail("WRONG_ENDPOINT","Este puerto no corresponde al canal de juego.");return false;}
            }else if(header==EmpirePacket){
                if(!cipher.active || !loginSent || packet[4]<1 || packet[4]>3){Fail("PROTOCOL_ERROR","Reino recibido fuera de orden.");return false;}empire=packet[4];
            }else if(header==LoginSuccess3 || header==LoginSuccess4){
                if(!Roster(packet.data(),header==LoginSuccess4?4:3))return false;
            }else if(header==0x020c){
                if(state!=GameState::ManagingCharacter || operation!=Operation::Create || packet[4]!=operationSlot){Fail("PROTOCOL_ERROR","Creación recibida fuera de orden.");return false;}
                GameCharacter character;character.slot=operationSlot;if(!Simple(packet.data()+5,character))return false;
                if(!character.id){Fail("PROTOCOL_ERROR","Identidad del personaje creado inválida.");return false;}
                characters[operationSlot]=std::move(character);operation=Operation::None;state=GameState::Roster;code="CHARACTER_CREATED";message="Personaje creado.";
            }else if(header==0x020d){
                if(state!=GameState::ManagingCharacter || operation!=Operation::Create){Fail("PROTOCOL_ERROR","Creación recibida fuera de orden.");return false;}
                operation=Operation::None;state=GameState::Roster;code="CREATE_REJECTED";message="El servidor no pudo crear el personaje.";
            }else if(header==0x020e || header==0x020f){
                if(state!=GameState::ManagingCharacter || operation!=Operation::Delete || (header==0x020e && packet[4]!=operationSlot)){Fail("PROTOCOL_ERROR","Eliminación recibida fuera de orden.");return false;}
                if(header==0x020e){characters[operationSlot]={};characters[operationSlot].slot=operationSlot;code="CHARACTER_DELETED";message="Personaje eliminado.";}
                else{code="DELETE_REJECTED";message="El servidor rechazó la eliminación.";}
                operation=Operation::None;state=GameState::Roster;
            }else if(header==LoginFailure){
                if(!cipher.active || !loginSent || hasRoster){Fail("PROTOCOL_ERROR","Rechazo recibido fuera de orden.");return false;}
                const auto* status=packet.data()+4;const auto* end=static_cast<const unsigned char*>(std::memchr(status,0,9));
                if(!end || end==status || !std::all_of(status,end,[](unsigned char c){return (c>='A'&&c<='Z') || (c>='0'&&c<='9') || c=='_';})){Fail("PROTOCOL_ERROR","Código de respuesta inválido.");return false;}
                const std::string failure(reinterpret_cast<const char*>(status),reinterpret_cast<const char*>(end));
                if(failure=="ALREADY" && transfer.pending && transferRetries<4){
                    ++transferRetries;
                    CloseTransport();ClearRoster();
                    secure=false;
                    state=GameState::Transferring;
                    reconnectAt=Clock::now()+std::chrono::milliseconds(450);
                    return false;
                }
                Finish(GameState::Rejected,failure.c_str(),failure=="ALREADY"?"La cuenta ya está conectada.":failure=="NOID"?"La sesión caducó. Vuelve a entrar.":"El canal rechazó la sesión.");return false;
            }
        }
        if(consumed)input.erase(input.begin(),input.begin()+consumed);
        return Connected();
    }
};

GameClient::GameClient():impl_(new Impl){impl_->ClearRoster();}
GameClient::~GameClient(){impl_->CloseAndErase();}
bool GameClient::Start(const Endpoint& endpoint,const std::string& login,std::uint32_t key,std::uint32_t timeoutMs){
    auto& a=*impl_;a.CloseAndErase();a.ClearRoster();a.transfer={};a.state=State::Idle;a.code.clear();a.message.clear();a.packetTrace.clear();a.secure=false;a.loginSent=false;a.pingsAnswered=0;a.lastPacketHeader=a.lastPacketLength=0;
    if(sodium_init()<0 || !SocketInit()){a.Fail("INITIALIZATION","No se pudo preparar la conexión.");return false;}
    sockaddr_in address{};address.sin_family=AF_INET;address.sin_port=htons(endpoint.port);
    if(!endpoint.port || !timeoutMs || timeoutMs>60000 || !key || endpoint.address.size()>15 || endpoint.address.find('\0')!=std::string::npos || !ValidText(login,30) || inet_pton(AF_INET,endpoint.address.c_str(),&address.sin_addr)!=1){a.Fail("INVALID_INPUT","Revisa el servidor y vuelve a entrar.");return false;}
    a.serverAddress=address.sin_addr.s_addr;
    a.login=login;a.loginKey=key;
    return a.ConnectTransport(endpoint.port,timeoutMs);
}
bool GameClient::SelectCharacter(std::uint8_t slot){return impl_->SelectCharacter(slot);}
void GameClient::EnableWorldTransfers(std::vector<std::uint16_t> gamePorts){
    if(!impl_->Connected())impl_->transferPorts=std::move(gamePorts);
}
const GameWorldTransfer& GameClient::WorldTransfer()const{return impl_->transfer;}
bool GameClient::ContinueWorldTransfer(){
    auto& a=*impl_;
    if(a.state!=State::Transferring || !a.transfer.pending || a.transferApproved)return false;
    a.transferApproved=true;
    a.reconnectAt=Clock::now()+std::chrono::milliseconds(300);
    return true;
}
void GameClient::DeclineWorldTransfer(){
    auto& a=*impl_;
    if(a.transfer.pending)
        a.Fail("WORLD_TRANSFER_UNAVAILABLE","El mapa de destino aún no está incluido en Android.");
}
bool GameClient::EnterWorld(){
    auto& a=*impl_;if(a.state!=State::Loading || !a.world.mainCharacterReady || !a.world.pointsReady || a.enterSent)return false;
    std::array<unsigned char,4> packet{};Write16(packet.data(),0x0204);Write16(packet.data()+2,packet.size());
    if(!a.Queue(packet.data(),packet.size()))return false;
    a.enterSent=true;a.state=State::Entering;a.code="WORLD_ENTERING";a.message="Entrando al mundo...";a.deadline=Clock::now()+std::chrono::seconds(15);
    if(a.transfer.pending)a.transferDeadline=a.deadline;
    return true;
}
bool GameClient::SendMove(std::int32_t x,std::int32_t y,float heading){return impl_->SendMovement(x,y,heading,false);}
bool GameClient::SendStop(std::int32_t x,std::int32_t y,float heading){return impl_->SendMovement(x,y,heading,true);}
bool GameClient::SetWalking(bool walking){return impl_->SetWalking(walking);}
bool GameClient::SendTarget(std::uint32_t vid){return impl_->SendTarget(vid);}
bool GameClient::SendMeleeAttack(std::uint32_t vid){return impl_->SendMeleeAttack(vid);}
bool GameClient::BeginBowAttack(std::uint32_t vid,std::uint32_t weapon,float heading){return impl_->BeginBowAttack(vid,weapon,heading);}
void GameClient::CancelBowAttack(){impl_->CancelBowAttack();}
bool GameClient::SendBowAttack(std::uint32_t vid,std::uint32_t bowVnum){return impl_->SendBowAttack(vid,bowVnum);}
bool GameClient::PickUpItem(std::uint32_t vid){return impl_->PickUpItem(vid);}
const GameGroundItems& GameClient::GroundItems()const{return impl_->ground;}
bool GameClient::ReviveHere(){return impl_->RequestRevival(false);}
bool GameClient::ReviveAtTown(){return impl_->RequestRevival(true);}
const GameRevival& GameClient::Revival()const{return impl_->revival;}
bool GameClient::BeginMeleeCombo(std::uint32_t vid,unsigned step,float heading,m2::input::SwordStyle style){return impl_->BeginMeleeCombo(vid,step,heading,style);}
bool GameClient::ResolveFreeMeleeImpact(std::uint32_t preferredVid,bool selectOnContact){return impl_->ResolveFreeMeleeImpact(preferredVid,selectOnContact);}
bool GameClient::SyncMeleePosition(std::int32_t x,std::int32_t y,float heading){return impl_->SyncMeleePosition(x,y,heading);}
void GameClient::CancelMeleeCombo(){impl_->CancelMeleeCombo();}
const GameCombat& GameClient::Combat()const{return impl_->combat;}
const std::deque<GameDamagePopup>& GameClient::DamagePopups()const{return impl_->damagePopups;}
const std::deque<GameExperienceFlight>& GameClient::ExperienceFlights()const{return impl_->experienceFlights;}
const std::deque<GameSkillFlight>& GameClient::LightningJumps()const{return impl_->lightningJumps;}
const std::deque<GameFlameSpiritFlight>& GameClient::FlameSpiritFlights()const{return impl_->flameSpiritFlights;}
const FieldState& GameClient::Field()const{return impl_->field;}
const LadderState& GameClient::Ladder()const{return impl_->war;}
bool GameClient::LadderRequest(LadderAction action,std::uint32_t id){return impl_->LadderRequest(action,id);}
bool GameClient::TrainPet(unsigned role,unsigned slot,int rank){return impl_->TrainPet(role,slot,rank);}
bool GameClient::FieldRequest(FieldAction action,std::uint32_t argument){return impl_->FieldRequest(action,argument);}
bool GameClient::SendLocalChat(const std::string& text){return impl_->SendLocalChat(text);}
const GameActor* GameClient::PendingDuel()const{return impl_->PendingDuel();}
bool GameClient::RequestDuel(std::uint32_t vid){return impl_->RequestDuel(vid);}
const PartyState& GameClient::Party()const{return impl_->party;}
bool GameClient::InviteParty(std::uint32_t vid){return impl_->PartyAction(0x0701,vid);}
bool GameClient::AnswerParty(std::uint32_t inviter,bool accept){return impl_->PartyAction(0x0702,inviter,accept);}
bool GameClient::LeaveParty(){return impl_->PartyAction(0x0703,impl_->party.self);}
bool GameClient::SendPartyChat(const std::string& text){return impl_->SendLocalChat(text,3);}
unsigned GameClient::ShoutCooldownSeconds()const{return impl_->ShoutCooldownSeconds(Clock::now());}
bool GameClient::SendShoutChat(const std::string& text){return impl_->SendLocalChat(text,6);}
bool GameClient::SendGuildChat(const std::string& text){return impl_->SendLocalChat(text,4);}
const SocialState& GameClient::Social()const{return impl_->social;}
const ArenaResult* GameClient::LastArenaResult()const{
    const auto& a=*impl_;
    const auto& r=a.arenaResult;
    return r.character&&a.state==State::World&&r.character==a.characters[a.selectedSlot].id&&
           r.guild==a.social.guildId?&r:nullptr;
}
bool GameClient::RequestFriend(const std::string& peer){return impl_->FriendAction(peer,false);}
bool GameClient::RemoveFriend(const std::string& peer){return impl_->FriendAction(peer,true);}
bool GameClient::AnswerFriend(const std::string& peer,bool accept){return impl_->AnswerFriend(peer,accept);}
bool GameClient::FoundGuild(const std::string& name){return impl_->FoundGuild(name);}
std::uint16_t GameClient::GuildWarLetter(std::uint32_t rival)const{
    const auto& s=Social();
    const auto it=s.wars.find(rival);
    if(!s.guildId||it==s.wars.end()||it->second.phase!=GuildWarPhase::Active||
       (it->second.type!=1&&it->second.type!=2))return 0;
    // The deployed quest sends a localized QUESTBUTTON with no stable numeric ID.
    // Never substitute an unrelated quest or guess between two active wars.
    for(const auto& other:s.wars)
        if(other.first!=rival&&other.second.phase==GuildWarPhase::Active)return 0;
    std::uint16_t letter=0;
    for(const auto& entry:Quests().entries){
        const auto& title=entry.second.letterTitle;
        if(title!="Pedir permiso para entrar"&&title!="Pedir permiso para entrar ")continue;
        if(letter)return 0;
        letter=entry.first;
    }
    return letter;
}
std::string SocialState::WarAction(const std::string& command)const{
    if(!leader||!guildId)return {};
    const bool refuse=command.compare(0,7,"/nowar ")==0;
    if(!refuse&&(command.compare(0,5,"/war ")!=0||command.size()<9||
       command[command.size()-2]!=' '||command.back()<'0'||command.back()>'2'))return {};
    const auto name=refuse?command.substr(7):command.substr(5,command.size()-7);
    if(name.size()<2||name.size()>12||name==guildName||!std::all_of(name.begin(),name.end(),[](unsigned char c){
        return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9');
    }))return {};
    bool incoming=false;
    for(const auto& entry:wars){
        if(!refuse&&entry.second.phase==GuildWarPhase::Active)return {};
        const auto it=guildNames.find(entry.first);
        if(it==guildNames.end()||it->second!=name)continue;
        if(entry.second.phase!=GuildWarPhase::Received)return {};
        if(!refuse&&entry.second.type!=unsigned(command.back()-'0'))return {};
        incoming=true;
    }
    if(refuse&&!incoming)return {};
    return std::string(refuse?"Rechazar":incoming?"Aceptar":"Declarar")+" guerra con "+name;
}
bool GameClient::SendGuildWarCommand(const std::string& command){return impl_->SendLocalChat(command,0,true);}
bool GameClient::SetGuildGrade(std::uint32_t pid,unsigned grade){return impl_->SetGuildGrade(pid,grade);}
const TradeState& GameClient::Trade()const{return impl_->trade;}
bool GameClient::StartTrade(std::uint32_t vid){return impl_->StartTrade(vid);}
bool GameClient::OfferItem(ItemPosition pos,const InventoryItem& expected,unsigned height){return impl_->OfferItem(pos,expected,height);}
bool GameClient::OfferYang(unsigned amount){return impl_->OfferYang(amount);}
const MarketState& GameClient::Market()const{return impl_->market;}
bool GameClient::RequestStorage(){return impl_->MarketReady()&&impl_->MarketSend("/inventario almacen");}
bool GameClient::UnlockStorage(const std::string& password){return impl_->UnlockStorage(password);}
bool GameClient::CloseStorage(){return impl_->CloseStorage();}
bool GameClient::MoveStorage(bool deposit,unsigned bag,unsigned slot,const InventoryItem& item){return impl_->MoveStorage(deposit,bag,slot,item);}
bool GameClient::PublishShop(const std::string& title,const std::vector<ShopListing>& items){return impl_->PublishShop(title,items);}
bool GameClient::VisitShop(std::uint32_t vid){return impl_->VisitShop(vid);}
bool GameClient::EndShop(){return impl_->market.signs.count(impl_->world.vid)&&impl_->MarketSend("/close_shop");}
bool GameClient::AcceptTrade(std::uint64_t revision){return impl_->AcceptTrade(revision);}
bool GameClient::CancelTrade(){return impl_->trade.peer&&impl_->TradePacket(5);}
bool GameClient::InviteGuild(std::uint32_t vid){return impl_->GuildAction(vid,-1);}
bool GameClient::AnswerGuild(std::uint32_t id,bool accept){return impl_->GuildAction(id,accept);}
bool GameClient::SendWhisper(const std::string& peer,const std::string& message){return impl_->SendWhisper(peer,message);}
const std::deque<WhisperLine>& GameClient::Whispers()const{return impl_->whispers;}
const std::deque<GameChatLine>& GameClient::ChatLines()const{return impl_->chatLines;}
const GameSkills& GameClient::Skills()const{return impl_->skills;}
bool GameClient::UseSelfSkill(unsigned id,float heading){return impl_->UseSelfSkill(id,heading,0);}
bool GameClient::UseSupportSkill(unsigned id,std::uint32_t allyVid,float heading){
    const auto* rule=SelfSkill(id);
    const auto found=impl_->actors.find(allyVid);
    if(!rule||!rule->allyRange||!allyVid||allyVid==impl_->world.vid||found==impl_->actors.end()||
       !IsPlayerActor(found->second)||found->second.dead||impl_->target.requestedVid!=allyVid||impl_->target.vid!=allyVid)return false;
    // All six Shaman support skills have CAN_USE_FOR_ME in PC skilldesc.
    // PythonPlayerSkill::__UseSkill redirects an enemy selection to self.
    return impl_->UseSelfSkill(id,heading,IsSupportAlly(impl_->world,found->second)?allyVid:0);
}
bool GameClient::UseAimedSkill(unsigned id,std::int32_t x,std::int32_t y,std::int32_t mapBaseY,float heading){
    // The PC point cast transmits renderer Y for the fly target and map Y for /aim.
    const auto flyY=std::int64_t(mapBaseY)*2-y;
    if(flyY<std::numeric_limits<std::int32_t>::min()||flyY>std::numeric_limits<std::int32_t>::max())return false;
    return impl_->UseSelfSkill(id,heading,0,Impl::GroundAim{x,y,static_cast<std::int32_t>(flyY)});
}
unsigned GameClient::DarkAuraAimRadius()const{return impl_->darkAuraAimRadius;}
const std::map<std::uint32_t,GameDarkAura>& GameClient::DarkAuras()const{return impl_->darkAuras;}
bool GameClient::CanSupportTarget(unsigned id,std::uint32_t allyVid)const{return impl_->CanSupportTarget(id,allyVid);}
bool GameClient::UpgradeSelfSkill(unsigned id){return impl_->UpgradeSelfSkill(id);}
unsigned GameClient::SkillCooldownMs(unsigned id)const{return impl_->SkillCooldownMs(id);}
unsigned GameClient::SkillActiveMs(unsigned id)const{return impl_->SkillActiveMs(id);}
const GameSkillEffect* GameClient::SkillEffect(unsigned id)const{return impl_->SkillEffect(id);}
unsigned GameClient::SkillCastMs()const{return impl_->SkillCastMs();}
bool GameClient::UpgradeSkill(unsigned id){return impl_->UpgradeSkill(id);}
bool GameClient::PrepareWarriorCharge(std::uint32_t victim){return impl_->PrepareWarriorCharge(victim);}
bool GameClient::BeginOffensiveSkill(unsigned id,std::uint32_t vid,float heading,const std::vector<std::uint32_t>& visible){return impl_->BeginOffensive(id,vid,heading,visible);}
double GameClient::OffensiveElapsed()const{
    return std::chrono::duration<double>(Clock::now()-impl_->offensiveStarted).count();
}
bool GameClient::SyncRollingDaggerPosition(std::int32_t x,std::int32_t y,float heading){
    auto& a=*impl_;
    const auto& rule=*OffensiveSkillRule(RollingDaggerSkillId);
    if(!a.rollingMovementOpen||a.offensive.id!=rule.id||!a.OffensiveValid(rule))return false;
    if(!a.offensive.active&&OffensiveElapsed()>rule.duration+.25)return false;
    return a.SendMovement(x,y,heading,true,true);
}
bool GameClient::SyncQuickAttackWarp(std::uint32_t vid,std::uint32_t generation,std::int32_t x,std::int32_t y,float heading){
    return impl_->SyncQuickAttackWarp(vid,generation,x,y,heading);
}
bool GameClient::PulseOffensiveSkill(const std::vector<std::uint32_t>& visible,unsigned event){return impl_->PulseOffensive(visible,event);}
void GameClient::CancelOffensiveSkill(){impl_->CancelOffensive();}
const GameOffensiveSkill& GameClient::OffensiveSkill()const{return impl_->offensive;}
bool GameClient::GiveTowerKey(unsigned vid,unsigned slot,const InventoryItem& item){return impl_->GiveTowerKey(vid,slot,item);}
bool GameClient::ClickNpc(std::uint32_t vid){return impl_->ClickNpc(vid);}
bool GameClient::AnswerDialogue(unsigned answer){return impl_->AnswerDialogue(answer);}
bool GameClient::CancelDialogue(){return impl_->CancelDialogue();}
bool GameClient::SubmitQuestText(std::uint32_t rev,const std::string& text){return impl_->SubmitQuestText(rev,text);}
bool GameClient::SubmitQuestItem(std::uint32_t rev,unsigned cell,const InventoryItem& item){return impl_->SubmitQuestItem(rev,cell,item);}
bool GameClient::CloseDialogue(){return impl_->CloseDialogue();}
bool GameClient::CloseShop(){return impl_->CloseShop();}
const GameNpcInteraction& GameClient::NpcInteraction()const{return impl_->npc;}
const GameInventory& GameClient::Inventory()const{return impl_->inventory;}
const WorkshopState& GameClient::Workshop()const{return impl_->workshop;}
bool GameClient::AskSmith(unsigned vid,unsigned slot,const InventoryItem& expected,unsigned scrollSlot){return impl_->AskSmith(vid,slot,expected,scrollSlot);}
bool GameClient::PrepareCraft(unsigned index){return impl_->PrepareCraft(index);}
bool GameClient::ConfirmWorkshop(unsigned revision){return impl_->ConfirmWorkshop(revision);}
void GameClient::CancelWorkshop(){impl_->CloseWorkshop();}
bool GameClient::SyncInventory(){return impl_->SyncInventory();}
bool GameClient::UseItem(ItemPosition pos,const InventoryItem& expected){return impl_->UseItem(pos,expected);}
bool GameClient::SplitTradeStack(ItemPosition from,ItemPosition to,const InventoryItem& expected,unsigned amount){
    return impl_->MoveItem(from,to,amount,&expected);
}
bool GameClient::MoveItem(ItemPosition from,ItemPosition to){return impl_->MoveItem(from,to);}
bool GameClient::BuyShopItem(unsigned p,std::uint32_t v,std::uint32_t price){return impl_->BuyShopItem(p,v,price);}
bool GameClient::QuoteSale(ItemPosition p){return impl_->QuoteBatchSale({p});}
bool GameClient::QuoteBatchSale(const std::vector<ItemPosition>& rows){return impl_->QuoteBatchSale(rows);}
bool GameClient::ConfirmSale(std::uint32_t token){return impl_->ConfirmSale(token);}
bool GameClient::SortInventory(){return impl_->SortInventory();}
bool GameClient::ExpandInventory(unsigned rank){return impl_->ExpandInventory(rank);}
const GameTarget& GameClient::Target()const{return impl_->target;}
bool GameClient::ChooseEmpire(std::uint8_t empire){
    auto& a=*impl_;if(a.state!=State::Roster || empire<1 || empire>3 || std::any_of(a.characters.begin(),a.characters.end(),[](const auto& c){return c.id!=0;}))return false;
    std::array<unsigned char,5> packet{};Write16(packet.data(),0x010a);Write16(packet.data()+2,packet.size());packet[4]=empire;
    if(!a.Queue(packet.data(),packet.size()))return false;
    a.operation=Impl::Operation::Empire;a.state=State::ManagingCharacter;a.code="EMPIRE_SELECTING";a.message="Eligiendo reino...";a.deadline=Clock::now()+std::chrono::seconds(15);return true;
}
bool GameClient::CreateCharacter(std::uint8_t slot,const std::string& name,std::uint16_t race,std::uint8_t shape){
    auto& a=*impl_;if(a.state!=State::Roster || slot>=4 || a.characters[slot].id || race>=8 || shape>1 || name.empty() || name.size()>64 ||
        !std::all_of(name.begin(),name.end(),[](unsigned char c){return (c>='A'&&c<='Z') || (c>='a'&&c<='z') || (c>='0'&&c<='9');}))return false;
    std::array<unsigned char,77> packet{};Write16(packet.data(),0x0201);Write16(packet.data()+2,packet.size());packet[4]=slot;
    std::memcpy(packet.data()+5,name.data(),name.size());Write16(packet.data()+70,race);packet[72]=shape;
    if(!a.Queue(packet.data(),packet.size()))return false;
    a.operation=Impl::Operation::Create;a.operationSlot=slot;a.state=State::ManagingCharacter;a.code="CHARACTER_CREATING";a.message="Creando el personaje...";a.deadline=Clock::now()+std::chrono::seconds(15);return true;
}
bool GameClient::DeleteCharacter(std::uint8_t slot,const std::string& social){
    auto& a=*impl_;if(a.state!=State::Roster || slot>=4 || !a.characters[slot].id || social.size()!=7 || !std::all_of(social.begin(),social.end(),[](unsigned char c){return c>='0'&&c<='9';}))return false;
    std::array<unsigned char,13> packet{};Write16(packet.data(),0x0202);Write16(packet.data()+2,packet.size());packet[4]=slot;std::memcpy(packet.data()+5,social.data(),social.size());
    const bool queued=a.Queue(packet.data(),packet.size());sodium_memzero(packet.data(),packet.size());if(!queued)return false;
    a.operation=Impl::Operation::Delete;a.operationSlot=slot;a.state=State::ManagingCharacter;a.code="CHARACTER_DELETING";a.message="Eliminando el personaje...";a.deadline=Clock::now()+std::chrono::seconds(15);return true;
}
void GameClient::Poll(){
    if(impl_->trade.waiting&&Clock::now()>impl_->tradeDeadline){
        impl_->trade.waiting=false;impl_->trade.unsupported=true;impl_->trade.revision=++impl_->tradeSerial;
    }
    if(impl_->social.invitation&&Clock::now()>=impl_->guildDeadline){impl_->social.invitation=0;impl_->social.invitedBy.clear();}
    if(impl_->party.inviter&&Clock::now()>=impl_->inviteUntil){impl_->party.inviter=0;++impl_->party.revision;}
    impl_->CheckSkills();impl_->CheckOffensive();
    auto& a=*impl_;if(!a.Connected())return;
    if(a.transfer.pending && Clock::now()>=a.transferDeadline){a.Fail("WORLD_TRANSFER_TIMEOUT","El traslado tardó demasiado. Vuelve a entrar.");return;}
    if(a.state==State::Transferring){
        if(a.transferApproved && Clock::now()>=a.reconnectAt)a.ConnectTransport(a.transfer.port,10000);
        return;
    }
    a.CheckWorkshop();
    a.CheckQuestRoute();
    if(a.attributeUpgrade.state==AttributeUpgrade::Pending && Clock::now()>=a.attributeUpgrade.deadline)
        a.attributeUpgrade.state=AttributeUpgrade::Unconfirmed;
    if(a.ground.pending&&Clock::now()-a.lastPickup>std::chrono::seconds(6)){a.ground.pending=false;++a.ground.timeouts;++a.ground.revision;}
    if(a.revival.pending&&Clock::now()-a.lastRevival>std::chrono::seconds(5)){a.revival.pending=false;++a.revival.timeouts;++a.revival.revision;}
    if(a.inventory.action.pending&&Clock::now()-a.itemStarted>std::chrono::seconds(6)){
        a.inventory.action.pending=false;++a.inventory.action.timeouts;a.inventory.action.message="Sin confirmación; revisa el estado recibido antes de repetir";++a.inventory.revision;}
    if((a.npc.awaitingReply||a.npc.answerPending||a.npc.shopClosing)&&Clock::now()-a.lastNpcAction>std::chrono::seconds(5)){
        a.npc.awaitingReply=a.npc.answerPending=a.npc.shopClosing=false;a.npc.questId=0;++a.npc.revision;
    }
    if(a.Busy() && Clock::now()>=a.deadline){a.Fail("TIMEOUT","El servidor tardó demasiado en responder.");return;}
    fd_set readable,writable,errors;FD_ZERO(&readable);FD_ZERO(&writable);FD_ZERO(&errors);FD_SET(a.socket,&readable);FD_SET(a.socket,&writable);FD_SET(a.socket,&errors);timeval wait{};
    const int selected=select(static_cast<int>(a.socket)+1,&readable,&writable,&errors,&wait);
    if(selected<0){if(!WouldBlock())a.Fail("SOCKET_ERROR","Falló la conexión con el servidor.");return;}
    if(a.state==State::Connecting && (FD_ISSET(a.socket,&writable)||FD_ISSET(a.socket,&errors))){
        int error=0;
#ifdef _WIN32
        int size=sizeof(error);
#else
        socklen_t size=sizeof(error);
#endif
        if(getsockopt(a.socket,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&error),&size)!=0 || error){a.Fail("CONNECT_FAILED","No se pudo conectar al servidor.");return;}
        a.state=State::Handshake;a.code="HANDSHAKE";a.message="Preparando acceso seguro...";
    }
    if(a.state==State::Connecting)return;
    if(FD_ISSET(a.socket,&errors)){a.Fail("SOCKET_ERROR","Falló la conexión con el servidor.");return;}
    if(FD_ISSET(a.socket,&readable))for(unsigned attempt=0;attempt<8 && a.Connected();++attempt){
        std::array<unsigned char,4096> buffer{};
        // Leave subsequent frames in TCP until Parse frees the current frame.
        if(a.input.size()>=MaxBuffer){a.Fail("BUFFER_LIMIT","El servidor envió demasiados datos.");return;}
        const auto capacity=std::min(buffer.size(),MaxBuffer-a.input.size());
        const int count=::recv(a.socket,reinterpret_cast<char*>(buffer.data()),static_cast<int>(capacity),0);
        if(count==0){a.Fail("DISCONNECTED","El servidor cerró la conexión.");return;}
        if(count<0){if(!WouldBlock())a.Fail("SOCKET_ERROR","No se pudo recibir la respuesta.");break;}
        if(a.cipher.active)a.cipher.Apply(buffer.data(),count,false);
        a.input.insert(a.input.end(),buffer.begin(),buffer.begin()+count);
        if(!a.Parse())return;
    }
    if(a.Connected() && a.outputOffset<a.output.size()){
#ifdef MSG_NOSIGNAL
        constexpr int flags=MSG_NOSIGNAL;
#else
        constexpr int flags=0;
#endif
        const int sent=::send(a.socket,reinterpret_cast<const char*>(a.output.data()+a.outputOffset),static_cast<int>(a.output.size()-a.outputOffset),flags);
        if(sent<0){if(!WouldBlock())a.Fail("SOCKET_ERROR","No se pudo enviar la solicitud.");return;}
        if(!sent){a.Fail("DISCONNECTED","El servidor cerró la conexión.");return;}
        a.outputOffset+=sent;
        auto frame=a.movementFrames.begin();
        while(frame!=a.movementFrames.end() && frame->end<=a.outputOffset){
            if(frame->kind==2)++a.movement.walkModePacketsSent;
            else if(frame->kind==1)++a.movement.stopPacketsSent;else ++a.movement.movePacketsSent;
            ++frame;
        }
        a.movementFrames.erase(a.movementFrames.begin(),frame);
        auto targetFrame=a.targetFrames.begin();
        while(targetFrame!=a.targetFrames.end() && targetFrame->end<=a.outputOffset){
            ++a.target.requestsSent;if(targetFrame->clear)++a.target.clearRequestsSent;++targetFrame;
        }
        a.targetFrames.erase(a.targetFrames.begin(),targetFrame);
        auto offensiveFrame=a.offensiveFrames.begin();while(offensiveFrame!=a.offensiveFrames.end()&&offensiveFrame->end<=a.outputOffset){
            if(offensiveFrame->kind==0)++a.offensive.motionsSent;
            else if(offensiveFrame->kind==1)++a.offensive.castsSent;
            else if(offensiveFrame->kind==2)++a.offensive.hitsSent;
            else ++a.offensive.shotsSent;
            ++offensiveFrame;}
        a.offensiveFrames.erase(a.offensiveFrames.begin(),offensiveFrame);
        auto skillFrame=a.skillFrames.begin();while(skillFrame!=a.skillFrames.end()&&skillFrame->end<=a.outputOffset){
            if(skillFrame->kind==0)++a.skills.motionsSent;else if(skillFrame->kind==1)++a.skills.usesSent;else ++a.skills.trainingSent;++skillFrame;}
        a.skillFrames.erase(a.skillFrames.begin(),skillFrame);
        auto attackFrame=a.attackFrames.begin();
        while(attackFrame!=a.attackFrames.end() && *attackFrame<=a.outputOffset){++a.combat.attacksSent;++a.combat.revision;++attackFrame;}
        a.attackFrames.erase(a.attackFrames.begin(),attackFrame);
        auto comboFrame=a.comboFrames.begin();while(comboFrame!=a.comboFrames.end()&&*comboFrame<=a.outputOffset){++a.combat.comboMotionsSent;++comboFrame;}
        a.comboFrames.erase(a.comboFrames.begin(),comboFrame);
        auto npcFrame=a.npcFrames.begin();
        while(npcFrame!=a.npcFrames.end()&&npcFrame->end<=a.outputOffset){
            if(npcFrame->kind==0)++a.npc.clicksSent;else if(npcFrame->kind==1)++a.npc.answersSent;else ++a.npc.shopClosesSent;++npcFrame;
        }
        a.npcFrames.erase(a.npcFrames.begin(),npcFrame);
        auto itemFrame=a.itemFrames.begin();while(itemFrame!=a.itemFrames.end()&&itemFrame->end<=a.outputOffset){
            ++a.inventory.action.sent;++a.inventory.action.sentByKind[unsigned(itemFrame->kind)];++itemFrame;}
        a.itemFrames.erase(a.itemFrames.begin(),itemFrame);
        auto actionFrame=a.worldActionFrames.begin();while(actionFrame!=a.worldActionFrames.end()&&actionFrame->end<=a.outputOffset){
            if(actionFrame->kind==0)++a.ground.requestsSent;else ++a.revival.requestsSent;++actionFrame;}
        a.worldActionFrames.erase(a.worldActionFrames.begin(),actionFrame);
        if(a.outputOffset==a.output.size()){Erase(a.output);a.outputOffset=0;}
    }
}

void GameClient::Cancel(){auto& a=*impl_;a.Finish(State::Cancelled,"CANCELLED","Sesión cancelada.");a.secure=false;}
GameClient::State GameClient::GetState()const{return impl_->state;}
bool GameClient::Busy()const{return impl_->Busy();}
bool GameClient::Connected()const{return impl_->Connected();}
bool GameClient::Secure()const{return impl_->secure;}
const std::string& GameClient::Code()const{return impl_->code;}
const std::string& GameClient::Message()const{return impl_->message;}
const std::array<GameCharacter,4>& GameClient::Characters()const{return impl_->characters;}
const GameWorld& GameClient::World()const{return impl_->world;}
const m2::ui::PlayerHudState& GameClient::PlayerHud()const{return impl_->playerHud.State();}
bool GameClient::CanUpgradeAttribute()const{return impl_->CanUpgradeAttribute();}
bool GameClient::UpgradeAttribute(CharacterAttribute attribute){return impl_->UpgradeAttribute(attribute);}
AttributeUpgrade GameClient::AttributeUpgradeState()const{return impl_->attributeUpgrade.state;}
const GameQuestJournal& GameClient::Quests()const{return impl_->quests;}
bool GameClient::OpenQuest(std::uint16_t id,bool details){return impl_->OpenQuest(id,details);}
const GameQuestRoute& GameClient::QuestRoute()const{return impl_->questRoute;}
bool GameClient::ListQuestDestinations(std::uint16_t id){return impl_->ListQuestDestinations(id);}
bool GameClient::StartQuestRoute(unsigned destination){return impl_->StartQuestRoute(destination);}
bool GameClient::ReplanQuestRoute(QuestWaypoint obstacle){return impl_->ReplanQuestRoute(obstacle);}
void GameClient::StopQuestRoute(){impl_->StopQuestRoute();}
void GameClient::FinishQuestRoute(){impl_->FinishQuestRoute();}
const GameMovement& GameClient::Movement()const{return impl_->movement;}
const std::map<std::uint32_t,GameActor>& GameClient::Actors()const{return impl_->actors;}
const GameActorStats& GameClient::ActorStats()const{return impl_->actorStats;}
std::uint32_t GameClient::ActorTimeMs(){return MonotonicMs();}
GameActorPose GameClient::SampleActor(const GameActor& actor)const{return SampleActorAt(actor,ActorTimeMs());}
GameActorPose GameClient::SampleActorAt(const GameActor& actor,std::uint32_t now){
    GameActorPose pose;pose.x=actor.startX;pose.y=actor.startY;pose.z=float(actor.z);pose.rotation=actor.rotation;
    pose.walking=actor.walking;pose.dead=actor.dead;pose.stunned=actor.stunned;
    if(!std::isfinite(pose.x)||!std::isfinite(pose.y)){pose.x=float(actor.x);pose.y=float(actor.y);return pose;}
    if(actor.durationMs && actor.durationMs<=60000){
        const auto difference=std::uint32_t(now-actor.movementStartedMs);const auto elapsed=difference>0x7fffffffu?0u:difference;
        const double alpha=std::min(1.0,double(elapsed)/actor.durationMs);
        pose.x=float(double(actor.startX)+(double(actor.targetX)-actor.startX)*alpha);
        pose.y=float(double(actor.startY)+(double(actor.targetY)-actor.startY)*alpha);
        pose.moving=elapsed<actor.durationMs && !actor.dead && !actor.stunned && (actor.startX!=actor.targetX || actor.startY!=actor.targetY);
    }return pose;
}
std::uint32_t GameClient::ServerTimeMs()const{return impl_->ServerTimeMs();}
const std::string& GameClient::PacketTrace()const{return impl_->packetTrace;}
std::uint8_t GameClient::Empire()const{return impl_->empire;}
std::uint32_t GameClient::PingsAnswered()const{return impl_->pingsAnswered;}
std::uint16_t GameClient::LastPacketHeader()const{return impl_->lastPacketHeader;}
std::uint16_t GameClient::LastPacketLength()const{return impl_->lastPacketLength;}
const char* GameClient::StateName(State state){switch(state){case State::Idle:return "idle";case State::Connecting:return "connecting";case State::Handshake:return "handshake";case State::LoggingIn:return "logging_in";case State::Roster:return "roster";case State::ManagingCharacter:return "managing_character";case State::Selecting:return "selecting";case State::Loading:return "loading";case State::Entering:return "entering";case State::World:return "world";case State::Transferring:return "transferring";case State::Rejected:return "rejected";case State::Failed:return "failed";case State::Cancelled:return "cancelled";}return "failed";}
}
