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
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include <algorithm>
#include <atomic>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <exception>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {
using namespace m2::net;
using Bytes=std::vector<unsigned char>;
#ifdef _WIN32
using Socket=SOCKET;constexpr auto Invalid=INVALID_SOCKET;void Close(Socket s){closesocket(s);}
#else
using Socket=int;constexpr auto Invalid=-1;void Close(Socket s){close(s);}
#endif
void Check(bool good,const char* detail){if(!good)throw std::runtime_error(detail);}
void Send(Socket socket,const unsigned char* bytes,std::size_t count){
    while(count){
#ifdef MSG_NOSIGNAL
        constexpr int flags=MSG_NOSIGNAL;
#else
        constexpr int flags=0;
#endif
        const int sent=send(socket,reinterpret_cast<const char*>(bytes),static_cast<int>(count),flags);
        Check(sent>0,"fixture send failed");bytes+=sent;count-=sent;
    }
}
template<class T> void Send(Socket socket,const T& packet){Send(socket,reinterpret_cast<const unsigned char*>(&packet),sizeof(packet));}
void Fragment(Socket socket,const Bytes& bytes){
    std::size_t offset=0;const std::size_t pieces[]={1,2,3,7,64,1,63};
    // Preserve separate partial writes without assuming Sleep(1) is 1 ms:
    // Windows can round it to 15.6 ms and exhaust the protocol test timeout
    // while sending the valid 2554-byte skill packet before the first PING.
    unsigned i=0;while(offset<bytes.size()){const auto amount=std::min(pieces[i++%7],bytes.size()-offset);Send(socket,bytes.data()+offset,amount);offset+=amount;std::this_thread::yield();}
}
Bytes Receive(Socket socket,std::size_t count){Bytes bytes(count);std::size_t offset=0;
    while(offset<count){const int received=recv(socket,reinterpret_cast<char*>(bytes.data()+offset),static_cast<int>(count-offset),0);Check(received>0,"fixture receive failed");offset+=received;}
    return bytes;
}
struct Server {
    Socket listener=Invalid;std::uint16_t port=0;std::thread thread;std::exception_ptr error;std::atomic<bool> accepted{false};
    explicit Server(std::function<void(Socket)> run,const std::string& bindAddress="127.0.0.1",std::uint16_t desiredPort=0,unsigned acceptSeconds=3){
        listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);Check(listener!=Invalid,"fixture socket failed");
        sockaddr_in address{};address.sin_family=AF_INET;address.sin_port=htons(desiredPort);Check(inet_pton(AF_INET,bindAddress.c_str(),&address.sin_addr)==1,"fixture bind address invalid");
        Check(bind(listener,reinterpret_cast<const sockaddr*>(&address),sizeof(address))==0,"fixture bind failed");Check(listen(listener,1)==0,"fixture listen failed");
#ifdef _WIN32
        int size=sizeof(address);
#else
        socklen_t size=sizeof(address);
#endif
        Check(getsockname(listener,reinterpret_cast<sockaddr*>(&address),&size)==0,"fixture getsockname failed");port=ntohs(address.sin_port);
        thread=std::thread([this,run,acceptSeconds]{fd_set ready;FD_ZERO(&ready);FD_SET(listener,&ready);timeval limit{static_cast<long>(acceptSeconds),0};
            if(select(static_cast<int>(listener)+1,&ready,nullptr,nullptr,&limit)<=0){error=std::make_exception_ptr(std::runtime_error("fixture accept timed out"));return;}
            Socket client=accept(listener,nullptr,nullptr);if(client==Invalid){error=std::make_exception_ptr(std::runtime_error("fixture accept failed"));return;}
            accepted.store(true);int nodelay=1;setsockopt(client,IPPROTO_TCP,TCP_NODELAY,reinterpret_cast<const char*>(&nodelay),sizeof(nodelay));
#ifdef _WIN32
            DWORD timeout=3000;setsockopt(client,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout));setsockopt(client,SOL_SOCKET,SO_SNDTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout));
#else
            timeval timeout{3,0};setsockopt(client,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));setsockopt(client,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
#endif
            try{run(client);}catch(...){error=std::current_exception();}Close(client);
        });
    }
    void Join(){if(thread.joinable())thread.join();if(error)std::rethrow_exception(error);}
    ~Server(){if(listener!=Invalid)Close(listener);if(thread.joinable())thread.join();}
};
struct ServerCipher {
    std::array<unsigned char,32> rx{},tx{};
    std::uint64_t sent=0,received=0;
    void Apply(Bytes& bytes,bool outbound){
        // Independent reference: generate the entire keystream prefix, then
        // select bytes by absolute offset. Small fixtures keep this bounded.
        auto& count=outbound?sent:received;const auto& key=outbound?tx:rx;
        std::array<unsigned char,24> nonce{};nonce[0]=outbound?1:2;
        Bytes stream(static_cast<std::size_t>(count)+bytes.size());
        crypto_stream_xchacha20(stream.data(),stream.size(),nonce.data(),key.data());
        for(std::size_t i=0;i<bytes.size();++i)bytes[i]^=stream[static_cast<std::size_t>(count)+i];count+=bytes.size();
        sodium_memzero(stream.data(),stream.size());
    }
    ~ServerCipher(){sodium_memzero(rx.data(),rx.size());sodium_memzero(tx.data(),tx.size());}
};
template<class T> Bytes Encode(const T& value){const auto* data=reinterpret_cast<const unsigned char*>(&value);return Bytes(data,data+sizeof(value));}

void Put16(Bytes& bytes,std::size_t offset,std::uint16_t value){bytes.at(offset)=value&255;bytes.at(offset+1)=value>>8;}
void Put32(Bytes& bytes,std::size_t offset,std::uint32_t value){for(unsigned i=0;i<4;++i)bytes.at(offset+i)=static_cast<unsigned char>(value>>(8*i));}
void PutFloat(Bytes& bytes,std::size_t offset,float value){std::uint32_t bits;std::memcpy(&bits,&value,4);Put32(bytes,offset,bits);}
std::uint32_t Get32(const Bytes& bytes,std::size_t offset){return std::uint32_t(bytes.at(offset))|(std::uint32_t(bytes.at(offset+1))<<8)|(std::uint32_t(bytes.at(offset+2))<<16)|(std::uint32_t(bytes.at(offset+3))<<24);}
constexpr std::uint32_t FixtureClock=0x10203040u;
Bytes RosterBytes(unsigned slots,bool empty){
    Bytes result(12+slots*121,0xA5);Put16(result,0,slots==4?0x0105:0x0104);Put16(result,2,static_cast<std::uint16_t>(result.size()));
    for(unsigned i=0;i<slots;++i){
        const auto start=4+104*i;
        if(empty){Put32(result,start,0);continue;}
        Put32(result,start,101+i);std::memset(result.data()+start+4,0,65);
        const std::string name=i==0?"GuerreroA":i==1?"NinjaB":i==2?"SuraC":"ChamanD";std::memcpy(result.data()+start+4,name.data(),name.size());
        result[start+69]=static_cast<unsigned char>(i+4);Put16(result,start+70,static_cast<std::uint16_t>(1000-i*100));Put32(result,start+72,12345+i);
        result[start+76]=250;result[start+77]=249;result[start+78]=248;result[start+79]=247;
        Put16(result,start+80,65000+i);result[start+82]=i==0?1:0;Put16(result,start+83,32000+i);
        Put32(result,start+89,static_cast<std::uint32_t>(-123456));Put32(result,start+93,654321);
        result[start+97]=127;result[start+98]=0;result[start+99]=0;result[start+100]=1;Put16(result,start+101,11011);result[start+103]=2;
        const auto guild=4+slots*104+4*i;Put32(result,guild,i%2?0:201+i);
        if(i%2==0){const auto guildName=4+slots*108+13*i;std::memset(result.data()+guildName,0,13);std::memcpy(result.data()+guildName,"ClanPrueba",10);}
        // Zero-ID guild-name buffers deliberately retain non-NUL junk: the
        // real server only initializes byte0 when there is no guild.
    }
    return result;
}
enum class Scenario { FourRoster,EmptyRoster,ThreeRoster,Rejected,BadToken,WrongEndpoint,Malformed,Truncated,BadName,Duplicate,OutOfOrder,Disconnect,
    World,Movement,MovementCancel,MainLength,MainOrder,MainTruncated,WorldUnknown,QuestLength,QuestFlags,QuestTruncated,ManageCreate,ManageCreateRejected,ManageDelete,ManageDeleteRejected,
    Actors,ActorCapacity,ActorBadAngle,ActorBadName,ActorLegacyUnsignedDuration,ActorBadSync,ActorBadSpeedFrame,ActorBadAddFrame,ActorBadWalk,ActorActions,ActorBadFunction,
    DuelVisibility,Arena,ArenaSura,ArenaBow,ArenaBadLength,ArenaTruncated,ArenaHealthBoard,SupportRouting,SkillCooldownReset,SkillRange,SkillRangeHuge,SkillRangeLost,SkillRangeAlly,AmbushContact,AmbushContactDuel,AmbushContactExpired,
    WarriorSwordArena,NinjaFireArena,SuraFingerArena,SuraDarkArena,ShamanTalismanArena,SuraDarkArenaClosed,SuraFingerArenaClosed,
    ArenaSpin,ArenaSwirl,ArenaFlame,ArenaSpinClosed,
    Targets,TargetBadLength,TargetBadHP,TargetTruncated,Party,NpcInteraction,NpcGone,NpcBadScript,NpcBadShop,NpcTruncated,InventoryActions,InventoryDenied,InventoryUse,
    NinjaBow,NinjaBowMale,NinjaBowFast,NinjaBowMaleFast,NinjaBowCancel,RemoteBowPackets,Combat,StoneCombat,CombatBadLength,CombatTruncated,Combo,TwoHandCombo,FreeCombo,AssistedFreeCombo,AcquireFreeCombo,Skills,TwoHandSkills,NinjaStealth,NinjaFeatherWalk,SuraArmor,ShamanBlessing,ShamanSwift,ShamanReflect,ShamanDragonAid,ShamanAttackBuff,ShamanHeal,ShamanHealFull,ShamanAllyBuff,ShamanAllyHeal,SuraBlade,SuraProtection,SuraFlameSpirit,SuraDarkSummon,NinjaAmbush,NinjaFireArrow,SuraFinger,SuraDark,SuraSpirit,SuraOrb,SuraFlameStrike,ShamanTalisman,ShamanLightning,Offensive,TwoHandOffensive,SpiritPulse,MentalStrike,MentalStomp,MentalSwordShot,WorldActions,WorldActionsTown,GroundBadLength,GroundBadOwner,GroundBadVid,GroundTruncated,GroundCapacity,Attributes,QuestJournal,
    SuraDarkAura,ShamanDragonRoar,SuraDragonSwirl,SuraFear,SuraDispel,SuraDispelDuel,SuraWeaponCombo,SuraMagicCombo,NinjaSwordCombo,NinjaSwordComboMale,NinjaDaggerCombo,NinjaDaggerComboMale,Duel,DuelSura,DuelBow,WarriorSwordDuel,NinjaFireDuel,SuraDarkDuel,SuraSpiritDuel,SuraOrbDuel,ShamanTalismanDuel,ShamanLightningDuel,SuraDarkDuelClosed,NinjaFireDuelClosed,NinjaAmbushDuel,SuraFingerDuel,NinjaAmbushDuelClosed,SuraFingerDuelClosed,DuelSpin,DuelPulse,DuelStrike,DuelStomp,DuelSwirl,DuelFlame,DuelSpinClosed,DuelPulseClosed,DuelStrikeClosed,TransferOrigin,TransferOtherHost,TransferDestination,QuestPortalOrigin,QuestPortalDestination,
    SelectionSource,SelectionOtherHost };
void EncryptedSend(Socket socket,ServerCipher& cipher,Bytes bytes){cipher.Apply(bytes,true);Fragment(socket,bytes);}
void AwaitClose(Socket socket){unsigned char byte=0;const int amount=recv(socket,reinterpret_cast<char*>(&byte),1,0);Check(amount==0,"client sent unexpected create/select/enter-world data or did not close");}
Bytes EncryptedReceive(Socket socket,ServerCipher& cipher,std::size_t size){auto bytes=Receive(socket,size);cipher.Apply(bytes,false);return bytes;}
Bytes Frame(std::uint16_t header,std::size_t size){Bytes bytes(size,0);Put16(bytes,0,header);Put16(bytes,2,static_cast<std::uint16_t>(size));return bytes;}
Bytes AddActorBytes(std::uint32_t vid,std::uint16_t race=102,std::uint8_t type=0,bool legacy=false){
    auto bytes=Frame(legacy?0x0206:0x0205,legacy?123:38);Put32(bytes,4,vid);PutFloat(bytes,legacy?73:8,450.f);
    Put32(bytes,legacy?77:12,470000);Put32(bytes,legacy?81:16,964000);Put32(bytes,legacy?85:20,100);
    bytes[legacy?89:24]=type;Put16(bytes,legacy?90:25,race);bytes[legacy?100:27]=100;bytes[legacy?101:28]=80;
    Put32(bytes,legacy?103:30,0x12345678);Put32(bytes,legacy?107:34,0x87654321);
    if(legacy){std::memcpy(bytes.data()+8,"LegacyPC",8);for(unsigned i=0;i<4;++i)Put16(bytes,92+2*i,100+i);bytes[111]=3;Put32(bytes,112,99);Put16(bytes,116,static_cast<std::uint16_t>(-35));bytes[118]=2;Put32(bytes,119,20101);}
    return bytes;
}
Bytes AdditionalBytes(std::uint32_t vid,const char* name,unsigned level){
    auto bytes=Frame(0x0207,97);Put32(bytes,4,vid);std::memcpy(bytes.data()+8,name,std::strlen(name));
    for(unsigned i=0;i<4;++i)Put16(bytes,73+2*i,200+i);bytes[81]=2;Put32(bytes,82,88);Put32(bytes,86,level);
    Put16(bytes,90,static_cast<std::uint16_t>(-120));bytes[92]=1;Put32(bytes,93,20102);return bytes;
}
Bytes ActorMoveBytes(std::uint32_t vid,std::int32_t x,std::int32_t y,std::uint32_t duration=1000,std::uint8_t function=1){
    auto bytes=Frame(0x0302,27);bytes[4]=function;bytes[5]=7;bytes[6]=18;Put32(bytes,7,vid);Put32(bytes,11,x);Put32(bytes,15,y);Put32(bytes,19,123456);Put32(bytes,23,duration);return bytes;
}
Bytes ActorIdBytes(std::uint16_t header,std::uint32_t vid,std::size_t size=8){auto bytes=Frame(header,size);Put32(bytes,4,vid);return bytes;}
Bytes ArenaBytes(std::initializer_list<std::uint32_t> rivals){
    auto packet=Frame(0x0415,4+4*rivals.size());
    std::size_t offset=4;
    for(const auto vid:rivals){Put32(packet,offset,vid);offset+=4;}
    return packet;
}
std::atomic<unsigned> actorPermit{0};
void ActorBarrier(Socket socket,ServerCipher& cipher,unsigned stage){
    TPacketGCPing ping{GC::PING,sizeof(ping),FixtureClock+2000+stage};EncryptedSend(socket,cipher,Encode(ping));
    Check(EncryptedReceive(socket,cipher,4)==Bytes({6,0,4,0}),"actor barrier PONG");
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(3);
    while(actorPermit.load()<stage && std::chrono::steady_clock::now()<deadline)std::this_thread::sleep_for(std::chrono::milliseconds(1));
    Check(actorPermit.load()>=stage,"actor fixture barrier timed out");
}
void ActorProtocol(Socket socket,ServerCipher& cipher,Scenario scenario){
    if(scenario==Scenario::ActorActions){
        EncryptedSend(socket,cipher,AddActorBytes(5002));
        auto chase=ActorMoveBytes(5002,470300,964000,2000,0);chase[5]=0;
        EncryptedSend(socket,cipher,chase);ActorBarrier(socket,cipher,1);
        auto attack=ActorMoveBytes(5002,470300,964000,0,2);attack[5]=0;EncryptedSend(socket,cipher,attack);ActorBarrier(socket,cipher,2);
        auto redirected=ActorMoveBytes(5002,470400,964100,1200,3);redirected[5]=14;EncryptedSend(socket,cipher,redirected);
        EncryptedSend(socket,cipher,AddActorBytes(5004));
        EncryptedSend(socket,cipher,ActorMoveBytes(5004,470150,964000,0,2));ActorBarrier(socket,cipher,3);
        auto damage=Frame(0x0410,13);Put32(damage,4,5002);damage[8]=1;Put32(damage,9,42);EncryptedSend(socket,cipher,damage);ActorBarrier(socket,cipher,4);
        EncryptedSend(socket,cipher,ActorIdBytes(0x0217,5002));EncryptedSend(socket,cipher,ActorIdBytes(0x0217,5002));
        EncryptedSend(socket,cipher,attack);EncryptedSend(socket,cipher,damage);ActorBarrier(socket,cipher,5);
        EncryptedSend(socket,cipher,ActorIdBytes(0x0208,5002));ActorBarrier(socket,cipher,6);AwaitClose(socket);return;
    }

    if(scenario==Scenario::ActorBadAngle){auto bytes=AddActorBytes(5001);PutFloat(bytes,8,std::numeric_limits<float>::quiet_NaN());EncryptedSend(socket,cipher,bytes);return;}
    if(scenario==Scenario::ActorBadName){auto bytes=AdditionalBytes(9002,"fixture",1);std::memset(bytes.data()+8,'x',65);EncryptedSend(socket,cipher,bytes);return;}
    if(scenario==Scenario::ActorLegacyUnsignedDuration){
        EncryptedSend(socket,cipher,ActorMoveBytes(9002,470500,964500,0xfffffff0u));
        EncryptedSend(socket,cipher,ActorMoveBytes(88888,1,2,0xfffffff0u));
        ActorBarrier(socket,cipher,1);AwaitClose(socket);return;
    }
    if(scenario==Scenario::ActorBadSync){auto bytes=Frame(0x0304,5);bytes.resize(4);EncryptedSend(socket,cipher,bytes);return;}
    if(scenario==Scenario::ActorBadSpeedFrame){auto bytes=ActorIdBytes(0x0218,9002,9);bytes.resize(4);EncryptedSend(socket,cipher,bytes);return;}
    if(scenario==Scenario::ActorBadAddFrame){auto bytes=AddActorBytes(5001);Put16(bytes,2,37);bytes.resize(4);EncryptedSend(socket,cipher,bytes);return;}
    if(scenario==Scenario::ActorBadWalk){auto bytes=ActorIdBytes(0x0219,9002,9);bytes[8]=2;EncryptedSend(socket,cipher,bytes);return;}
    if(scenario==Scenario::ActorBadFunction){EncryptedSend(socket,cipher,ActorMoveBytes(9002,1,2,100,6));return;}
    EncryptedSend(socket,cipher,ActorIdBytes(0x0208,9002));
    if(scenario==Scenario::ActorCapacity){
        Bytes batch;batch.reserve(38*(GameClient::MaxActors+1));
        for(unsigned i=0;i<=GameClient::MaxActors;++i){auto bytes=AddActorBytes(10000+i);batch.insert(batch.end(),bytes.begin(),bytes.end());}
        cipher.Apply(batch,true);Send(socket,batch.data(),batch.size());
        // A legal, nearly 64 KiB sync followed immediately by a replacement.
        // Split inside the last record so that both arrive in the same read.
        auto sync=Frame(0x0304,4+5460*12);
        for(unsigned i=0;i<5460;++i){
            Put32(sync,4+i*12,10002);Put32(sync,8+i*12,470000+i);Put32(sync,12+i*12,964000);
        }
        const auto next=AddActorBytes(10000,103);
        sync.insert(sync.end(),next.begin(),next.end());
        cipher.Apply(sync,true);
        Send(socket,sync.data(),65521);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        Send(socket,sync.data()+65521,sync.size()-65521);
        EncryptedSend(socket,cipher,ActorIdBytes(0x0208,10001));EncryptedSend(socket,cipher,AddActorBytes(99999));
        ActorBarrier(socket,cipher,1);AwaitClose(socket);return;
    }
    EncryptedSend(socket,cipher,AddActorBytes(5001,9003,1));EncryptedSend(socket,cipher,AddActorBytes(5002));
    EncryptedSend(socket,cipher,AdditionalBytes(5002,"Lobo",12));EncryptedSend(socket,cipher,AdditionalBytes(5001,"Vendedora",50));
    EncryptedSend(socket,cipher,AddActorBytes(5003,5,6,true));EncryptedSend(socket,cipher,AddActorBytes(9001,4,6));
    EncryptedSend(socket,cipher,AdditionalBytes(9001,"MainMemoryOnly",1));
    EncryptedSend(socket,cipher,AdditionalBytes(88888,"Unknown",1));EncryptedSend(socket,cipher,ActorIdBytes(0x0209,88888,38));
    EncryptedSend(socket,cipher,ActorMoveBytes(88888,1,2));
    auto walk=ActorIdBytes(0x0219,5002,9);walk[8]=1;EncryptedSend(socket,cipher,walk);
    auto speed=ActorIdBytes(0x0218,5002,10);Put16(speed,8,321);EncryptedSend(socket,cipher,speed);
    auto sync=Frame(0x0304,40);Put32(sync,4,5002);Put32(sync,8,470200);Put32(sync,12,964250);
    Put32(sync,16,9001);Put32(sync,20,469300);Put32(sync,24,964200);Put32(sync,28,88888);Put32(sync,32,1);Put32(sync,36,2);EncryptedSend(socket,cipher,sync);
    ActorBarrier(socket,cipher,1);
    EncryptedSend(socket,cipher,ActorMoveBytes(5002,471200,964250,2000));ActorBarrier(socket,cipher,2);
    auto change=ActorMoveBytes(5002,471200,965250,1000);change[6]=36;EncryptedSend(socket,cipher,change);ActorBarrier(socket,cipher,3);
    EncryptedSend(socket,cipher,ActorMoveBytes(5002,471100,965100,0,0));
    auto update=ActorIdBytes(0x020a,5002,38);for(unsigned i=0;i<4;++i)Put16(update,8+2*i,300+i);
    update[16]=150;update[17]=95;Put32(update,19,0xabcdef01);Put32(update,23,0x12345678);Put32(update,27,99);Put16(update,31,static_cast<std::uint16_t>(-300));update[33]=3;Put32(update,34,20103);EncryptedSend(socket,cipher,update);
    EncryptedSend(socket,cipher,ActorIdBytes(0x0216,5002));EncryptedSend(socket,cipher,ActorIdBytes(0x0217,5002));
    EncryptedSend(socket,cipher,AddActorBytes(5001,9001,1));ActorBarrier(socket,cipher,4);
    EncryptedSend(socket,cipher,ActorIdBytes(0x0208,5002));EncryptedSend(socket,cipher,ActorIdBytes(0x0208,88888));
    EncryptedSend(socket,cipher,ActorIdBytes(0x0208,5001));EncryptedSend(socket,cipher,AddActorBytes(5001,9003,1));
    EncryptedSend(socket,cipher,AddActorBytes(6000,102,255));
    auto ownership=ActorIdBytes(0x0a41,5001,12);Put32(ownership,8,5003);EncryptedSend(socket,cipher,ownership);
    ActorBarrier(socket,cipher,5);EncryptedSend(socket,cipher,AddActorBytes(5003,102,255));ActorBarrier(socket,cipher,6);AwaitClose(socket);
}
Bytes TargetBytes(std::uint32_t vid,std::uint8_t hp){auto bytes=ActorIdBytes(0x0a10,vid,9);bytes[8]=hp;return bytes;}
void ExpectTarget(Socket socket,ServerCipher& cipher,std::uint32_t vid){
    const auto bytes=EncryptedReceive(socket,cipher,8);
    Check(bytes[0]==1 && bytes[1]==10 && bytes[2]==8 && bytes[3]==0 && Get32(bytes,4)==vid,"CG_TARGET original packed frame");
}
void TargetProtocol(Socket socket,ServerCipher& cipher,Scenario scenario){
    if(scenario==Scenario::TargetBadLength){auto bytes=Frame(0x0a10,8);bytes.resize(4);EncryptedSend(socket,cipher,bytes);return;}
    if(scenario==Scenario::TargetTruncated){auto bytes=TargetBytes(5002,80);bytes.resize(6);EncryptedSend(socket,cipher,bytes);return;}
    EncryptedSend(socket,cipher,AddActorBytes(5001,9003,1));EncryptedSend(socket,cipher,AddActorBytes(5002,101,0));
    EncryptedSend(socket,cipher,AddActorBytes(5003,4,6));auto dead=AddActorBytes(5004);dead[29]=1;EncryptedSend(socket,cipher,dead);
    EncryptedSend(socket,cipher,TargetBytes(5002,75));ActorBarrier(socket,cipher,1);
    if(scenario==Scenario::TargetBadHP){ExpectTarget(socket,cipher,5002);EncryptedSend(socket,cipher,TargetBytes(5002,101));return;}
    ExpectTarget(socket,cipher,5001);EncryptedSend(socket,cipher,TargetBytes(5001,100));
    EncryptedSend(socket,cipher,AdditionalBytes(5001,"Vendedora",0));ActorBarrier(socket,cipher,2);
    ExpectTarget(socket,cipher,5002);EncryptedSend(socket,cipher,TargetBytes(5001,55));
    EncryptedSend(socket,cipher,TargetBytes(88888,100));EncryptedSend(socket,cipher,TargetBytes(5002,37));ActorBarrier(socket,cipher,3);
    ExpectTarget(socket,cipher,0);EncryptedSend(socket,cipher,TargetBytes(5002,10));EncryptedSend(socket,cipher,TargetBytes(0,0));ActorBarrier(socket,cipher,4);
    ExpectTarget(socket,cipher,5002);EncryptedSend(socket,cipher,TargetBytes(5002,0));ActorBarrier(socket,cipher,5);
    EncryptedSend(socket,cipher,ActorIdBytes(0x0208,5002));EncryptedSend(socket,cipher,TargetBytes(5002,90));
    EncryptedSend(socket,cipher,AddActorBytes(5002,101,0));ActorBarrier(socket,cipher,6);
    ExpectTarget(socket,cipher,5002);EncryptedSend(socket,cipher,TargetBytes(5002,80));
    EncryptedSend(socket,cipher,ActorIdBytes(0x0217,5002));EncryptedSend(socket,cipher,TargetBytes(5002,30));ActorBarrier(socket,cipher,7);
    ExpectTarget(socket,cipher,5001);EncryptedSend(socket,cipher,TargetBytes(5001,100));
    EncryptedSend(socket,cipher,AddActorBytes(5001,9001,1));EncryptedSend(socket,cipher,TargetBytes(5001,100));ActorBarrier(socket,cipher,8);
    ExpectTarget(socket,cipher,5001);EncryptedSend(socket,cipher,TargetBytes(5001,100));
    EncryptedSend(socket,cipher,TargetBytes(0,0));ActorBarrier(socket,cipher,9);
    EncryptedSend(socket,cipher,AddActorBytes(5005,20053,1));
    EncryptedSend(socket,cipher,AdditionalBytes(5005,"Veta de Jade",0));ActorBarrier(socket,cipher,10);
    ExpectTarget(socket,cipher,5005);EncryptedSend(socket,cipher,TargetBytes(5005,100));ActorBarrier(socket,cipher,11);
    EncryptedSend(socket,cipher,ActorIdBytes(0x0208,5005));
    EncryptedSend(socket,cipher,TargetBytes(5005,100));ActorBarrier(socket,cipher,12);
    AwaitClose(socket);
}
void MovementProtocol(Socket socket,ServerCipher& cipher,Scenario scenario){
    if(scenario==Scenario::MovementCancel){AwaitClose(socket);return;}
    const auto walk=EncryptedReceive(socket,cipher,20);
    Check(walk==Bytes({1,6,20,0,0,'/','s','e','t','_','w','a','l','k','_','m','o','d','e',0}),"walking uses original fixed CG_CHAT command including NUL");
    Bytes walkMode(9,0);Put16(walkMode,0,0x0219);Put16(walkMode,2,9);Put32(walkMode,4,9002);EncryptedSend(socket,cipher,walkMode);
    Put32(walkMode,4,9001);walkMode[8]=1;EncryptedSend(socket,cipher,walkMode);
    const auto move=EncryptedReceive(socket,cipher,19);
    Check(move[0]==1 && move[1]==3 && move[2]==19 && move[3]==0 && move[4]==1 && move[5]==0 && move[6]==70,"CG_MOVE packed header/function/argument/rotation");
    Check(Get32(move,7)==469450 && Get32(move,11)==964200,"CG_MOVE signed global coordinate offsets");
    Check(Get32(move,15)>=FixtureClock+1009 && Get32(move,15)<FixtureClock+5000,"CG_MOVE uses PING monotonic clock instead of epoch TIME");
    const auto stop=EncryptedReceive(socket,cipher,19);
    Check(std::equal(stop.begin(),stop.begin()+4,move.begin()) && stop[4]==0 && stop[5]==0 && stop[6]==1,"CG_MOVE FUNC_WAIT is 19 bytes with normalized heading");
    Check(Get32(stop,7)==469450 && Get32(stop,11)==964200 && Get32(stop,15)>=Get32(move,15),"FUNC_WAIT preserves target and synchronized time");
    // Real server excludes the actor from PacketAround(MOVE). This fixture
    // deliberately provides a correction; socket sends alone prove no ack.
    Bytes foreign(27,0);Put16(foreign,0,0x0302);Put16(foreign,2,27);Put32(foreign,7,9002);Put32(foreign,11,1);Put32(foreign,15,1);EncryptedSend(socket,cipher,foreign);
    Bytes correction(38,0);Put16(correction,0,0x0205);Put16(correction,2,38);Put32(correction,4,9001);Put32(correction,12,469325);Put32(correction,16,964225);Put32(correction,20,80);EncryptedSend(socket,cipher,correction);
    const auto second=EncryptedReceive(socket,cipher,19);
    Check(second[4]==1 && second[6]==18 && Get32(second,7)==469475 && Get32(second,11)==964225,"movement after correction starts from received position");
    // The unsigned clock may wrap; elapsed time is still uint32 arithmetic.
    TPacketGCPing ping{GC::PING,sizeof(ping),0xfffffff0u};EncryptedSend(socket,cipher,Encode(ping));
    Check(EncryptedReceive(socket,cipher,4)==Bytes({6,0,4,0}),"movement keeps encrypted PING stream live");
    auto lastStop=EncryptedReceive(socket,cipher,19);
    Check(lastStop[4]==0 && std::uint32_t(Get32(lastStop,15)-0xfffffff0u)<1000,"FUNC_WAIT clock tolerates uint32 wrap");
    Bytes own(27,0);Put16(own,0,0x0302);Put16(own,2,27);Put32(own,7,9001);Put32(own,11,469475);Put32(own,15,964225);EncryptedSend(socket,cipher,own);
    const auto run=EncryptedReceive(socket,cipher,19);
    Check(run==Bytes({1,6,19,0,0,'/','s','e','t','_','r','u','n','_','m','o','d','e',0}),"running uses original fixed CG_CHAT command including NUL");
    walkMode[8]=0;EncryptedSend(socket,cipher,walkMode);
    AwaitClose(socket);
}
Bytes ScriptBytes(const std::string& text,unsigned skin=1){auto p=Frame(0x0910,7+text.size());p[4]=skin;Put16(p,5,static_cast<std::uint16_t>(text.size()));std::copy(text.begin(),text.end(),p.begin()+7);return p;}
void NpcProtocol(Socket socket,ServerCipher& cipher,Scenario scenario){
    if(scenario==Scenario::NpcBadScript){auto p=ScriptBytes("bad");Put16(p,5,2);EncryptedSend(socket,cipher,p);return;}
    if(scenario==Scenario::NpcBadShop){auto p=Frame(0x0810,2209);Put32(p,5,5001);Put32(p,9,27001);EncryptedSend(socket,cipher,p);return;}
    if(scenario==Scenario::NpcTruncated){auto p=ScriptBytes("truncated NPC");p.resize(9);EncryptedSend(socket,cipher,p);return;}
    EncryptedSend(socket,cipher,AddActorBytes(5001,9003,1));EncryptedSend(socket,cipher,AddActorBytes(5002,101,0));
    auto farActor=AddActorBytes(5003,9001,1);Put32(farActor,12,1);Put32(farActor,16,1);EncryptedSend(socket,cipher,farActor);ActorBarrier(socket,cipher,1);
    auto click=EncryptedReceive(socket,cipher,8);Check(click==Bytes({2,10,8,0,137,19,0,0}),"NPC click original eight-byte frame");
    EncryptedSend(socket,cipher,ScriptBytes("Hola[ENTER][QUESTION 1;Productos|2;Cancelar]"));ActorBarrier(socket,cipher,2);
    Check(EncryptedReceive(socket,cipher,5)==Bytes({1,9,5,0,0}),"choice sent with zero-based answer");
    EncryptedSend(socket,cipher,ScriptBytes("Bienvenido[NEXT]"));ActorBarrier(socket,cipher,3);
    Check(EncryptedReceive(socket,cipher,5)==Bytes({1,9,5,0,254}),"next sends original resume answer 254");
    auto shop=Frame(0x0810,2209);Put32(shop,5,5001);Put32(shop,9,27001);Put32(shop,13,30);shop[17]=200;
    EncryptedSend(socket,cipher,shop);EncryptedSend(socket,cipher,ScriptBytes("[DONE]",0));
    if(scenario==Scenario::NpcGone){auto gone=Frame(0x0208,8);Put32(gone,4,5001);EncryptedSend(socket,cipher,gone);
        Check(EncryptedReceive(socket,cipher,5)==Bytes({1,8,5,0,0}),"removed NPC sends shop END before later PONG");}
    ActorBarrier(socket,cipher,4);
    if(scenario!=Scenario::NpcGone)Check(EncryptedReceive(socket,cipher,5)==Bytes({1,8,5,0,0}),"shop closes with original END and no buy/sell frame");
    auto end=Frame(0x0810,5);end[4]=1;EncryptedSend(socket,cipher,end);ActorBarrier(socket,cipher,5);AwaitClose(socket);
}
Bytes InventorySet(unsigned cell,unsigned vnum,unsigned count=1){auto p=Frame(0x0511,66);p[4]=cell>=270?2:1;Put16(p,5,cell);Put32(p,7,vnum);p[11]=count;
    if(vnum==19){Put32(p,21,0xfffffff9u);p[45]=1;Put16(p,46,0xfffe);}return p;}
Bytes InventoryDel(unsigned cell){auto p=Frame(0x0510,7);p[4]=1;Put16(p,5,cell);return p;}
void InventoryChat(Socket s,ServerCipher& c,const std::string& text){auto p=Frame(0x0603,10+text.size());p[4]=5;std::copy(text.begin(),text.end(),p.begin()+10);EncryptedSend(s,c,p);}
void InventoryGold(Socket s,ServerCipher& c,unsigned amount){auto p=Frame(0x0215,17);Put32(p,4,9001);p[8]=11;Put32(p,13,amount);EncryptedSend(s,c,p);}
void InventoryCommand(Socket s,ServerCipher& c,const std::string& text){auto p=EncryptedReceive(s,c,5);Check(p[0]==1&&p[1]==6&&p[4]==0,"item command original CHAT header");
    const auto tail=EncryptedReceive(s,c,text.size()+1);Check(p[2]+256*p[3]==6+text.size()&&tail.back()==0&&std::equal(text.begin(),text.end(),tail.begin()),"item command exact fixed text and NUL");}
void InventoryProtocol(Socket s,ServerCipher& c,bool denied){
    EncryptedSend(s,c,AddActorBytes(5001,9003,1));
    InventoryCommand(s,c,"/inventario sync");InventoryChat(s,c,"InventoryState 0 90 270 9 5000 1");InventoryGold(s,c,10000);ActorBarrier(s,c,1);
    if(denied){Check(EncryptedReceive(s,c,8)==Bytes({2,10,8,0,137,19,0,0}),"denied trade NPC click");
        auto shop=Frame(0x0810,2209);Put32(shop,5,5001);Put32(shop,9,14000);Put32(shop,13,500);shop[17]=1;EncryptedSend(s,c,shop);ActorBarrier(s,c,2);
        Check(EncryptedReceive(s,c,7)==Bytes({1,8,7,0,1,1,0}),"denied BUY frame");auto rejected=Frame(0x0810,5);rejected[4]=7;EncryptedSend(s,c,rejected);ActorBarrier(s,c,3);AwaitClose(s);return;}
    auto move=EncryptedReceive(s,c,11);Check(move==Bytes({4,5,11,0,1,0,0,1,18,1,0}),"item MOVE uses 16-bit equipment slot 274");
    EncryptedSend(s,c,InventoryDel(0));ActorBarrier(s,c,2);EncryptedSend(s,c,InventorySet(274,19));ActorBarrier(s,c,3);
    Check(EncryptedReceive(s,c,8)==Bytes({2,10,8,0,137,19,0,0}),"inventory test opens NPC normally");auto shop=Frame(0x0810,2209);Put32(shop,5,5001);Put32(shop,9,14000);Put32(shop,13,500);shop[17]=1;EncryptedSend(s,c,shop);ActorBarrier(s,c,4);
    Check(EncryptedReceive(s,c,7)==Bytes({1,8,7,0,1,1,0}),"BUY keeps original count then position order");InventoryGold(s,c,9500);ActorBarrier(s,c,5);
    EncryptedSend(s,c,InventorySet(1,14000));EncryptedSend(s,c,InventorySet(46,27001,3));ActorBarrier(s,c,6);
    InventoryCommand(s,c,"/vender quote 1:14000:1,46:27001:3;");InventoryChat(s,c,"SellBatchPreview 91 2 4 100 0");ActorBarrier(s,c,7);
    InventoryCommand(s,c,"/vender confirm 91");EncryptedSend(s,c,InventoryDel(1));InventoryGold(s,c,9600);ActorBarrier(s,c,8);
    EncryptedSend(s,c,InventoryDel(46));InventoryChat(s,c,"SellBatchResult 1 56656e7461204f4b");ActorBarrier(s,c,9);
    InventoryCommand(s,c,"/inventario buy 0");InventoryChat(s,c,"InventoryState 1 110 270 9 25000 1");InventoryGold(s,c,4600);InventoryChat(s,c,"InventoryResult 1 4f4b");ActorBarrier(s,c,10);
    InventoryCommand(s,c,"/inventario sort");InventoryChat(s,c,"InventoryResult 1 4f4b");ActorBarrier(s,c,11);
    Check(EncryptedReceive(s,c,5)==Bytes({1,8,5,0,0}),"commerce test ends shop");auto end=Frame(0x0810,5);end[4]=1;EncryptedSend(s,c,end);ActorBarrier(s,c,12);AwaitClose(s);
}
void UseProtocol(Socket s,ServerCipher& c){
    InventoryCommand(s,c,"/inventario sync");InventoryChat(s,c,"InventoryState 9 270 270 9 0 1");
    EncryptedSend(s,c,InventorySet(269,27001,2));EncryptedSend(s,c,InventorySet(1,50187));ActorBarrier(s,c,1);
    Check(EncryptedReceive(s,c,7)==Bytes({1,5,7,0,1,13,1}),"USE keeps 16-bit bag cell 269");
    InventoryGold(s,c,10000);EncryptedSend(s,c,InventorySet(2,15));ActorBarrier(s,c,2);
    EncryptedSend(s,c,InventorySet(269,27001,1));ActorBarrier(s,c,3);
    Check(EncryptedReceive(s,c,7)==Bytes({1,5,7,0,1,1,0}),"gift USE original packet");
    EncryptedSend(s,c,InventorySet(3,11205));ActorBarrier(s,c,4);
    EncryptedSend(s,c,InventoryDel(1));ActorBarrier(s,c,5);
    Check(EncryptedReceive(s,c,7)==Bytes({1,5,7,0,1,13,1}),"last potion USE");
    EncryptedSend(s,c,InventorySet(269,27004));ActorBarrier(s,c,6);
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(8);
    while(actorPermit.load()<7&&std::chrono::steady_clock::now()<deadline)std::this_thread::sleep_for(std::chrono::milliseconds(1));
    Check(actorPermit.load()>=7,"use timeout fixture barrier");AwaitClose(s);
}
void CombatProtocol(Socket socket,ServerCipher& cipher,Scenario scenario){
    if(scenario==Scenario::CombatBadLength){EncryptedSend(socket,cipher,Bytes({0x10,4,12,0}));return;}
    if(scenario==Scenario::CombatTruncated){auto p=Frame(0x0410,13);p.resize(10);EncryptedSend(socket,cipher,p);return;}
    const unsigned victimType=scenario==Scenario::StoneCombat?2:0;
    auto actor=[&](unsigned vid,unsigned type,unsigned x){auto p=AddActorBytes(vid,type==2?8005:type==1?9003:101,static_cast<std::uint8_t>(type));Put32(p,12,x);Put32(p,16,964200);EncryptedSend(socket,cipher,p);};
    auto point=[&](unsigned index,std::int32_t value,std::int32_t amount=0){auto p=ActorIdBytes(0x0215,9001,17);p[8]=static_cast<unsigned char>(index);Put32(p,9,amount);Put32(p,13,value);EncryptedSend(socket,cipher,p);};
    auto damage=[&](unsigned vid,unsigned flags,std::int32_t amount){auto p=ActorIdBytes(0x0410,vid,13);p[8]=static_cast<unsigned char>(flags);Put32(p,9,static_cast<unsigned>(amount));EncryptedSend(socket,cipher,p);};
    auto movement=[&](unsigned x){for(unsigned kind:{1u,0u}){const auto p=EncryptedReceive(socket,cipher,19);Check(p[0]==1&&p[1]==3&&p[4]==kind&&Get32(p,7)==x&&Get32(p,11)==964200,"combat MOVE/WAIT exact coordinates");}};
    auto attack=[&]{Check(EncryptedReceive(socket,cipher,11)==Bytes({1,4,11,0,0,0x8a,0x13,0,0,0,0}),"basic ATTACK exact packed bytes, type zero and victim 5002");};
    actor(5001,1,469400);actor(5002,victimType,469500);actor(5003,6,469400);
    actor(5004,0,469400);EncryptedSend(socket,cipher,ActorIdBytes(0x0217,5004));
    point(17,1000);ActorBarrier(socket,cipher,1);
    ExpectTarget(socket,cipher,5002);EncryptedSend(socket,cipher,TargetBytes(5002,80));ActorBarrier(socket,cipher,2);
    movement(469800);ActorBarrier(socket,cipher,3);
    movement(469300);
    if(!victimType)EncryptedSend(socket,cipher,ActorMoveBytes(5002,470200,964200,8000,0));
    ActorBarrier(socket,cipher,4);
    attack();
    if(!victimType)EncryptedSend(socket,cipher,ActorMoveBytes(5002,469500,964200,0,0));
    ActorBarrier(socket,cipher,5);
    attack();damage(5002,scenario==Scenario::StoneCombat?0x10:0x10|DodgedDamageFlag,scenario==Scenario::StoneCombat?12345:0);damage(9001,1,-7);damage(88888,32,900);ActorBarrier(socket,cipher,6);
    if(scenario==Scenario::Combat){
        const std::string message=u8"¡Hola, campeón!";
        auto sent=Frame(0x0601,6+message.size());
        std::copy(message.begin(),message.end(),sent.begin()+5);
        Check(EncryptedReceive(socket,cipher,sent.size())==sent,"map chat frame contains a UTF-8 message and terminator");
        const auto reply=std::string("GuerreroA : ")+message;
        auto echo=Frame(0x0603,11+reply.size());
        Put32(echo,5,9001);std::copy(reply.begin(),reply.end(),echo.begin()+10);EncryptedSend(socket,cipher,echo);
        damage(5002,1,81);damage(5002,1|CriticalDamageFlag,173);
        damage(9001,1,32);damage(9001,1|CriticalDamageFlag,86);
        damage(9001,BlockedDamageFlag,0);damage(5002,BlockedDamageFlag,200);
        point(4,1000);point(3,310,60);
        auto fly=Frame(0x0413,13);
        fly[4]=1;Put32(fly,5,5002);Put32(fly,9,9001);
        EncryptedSend(socket,cipher,fly);
        Put32(fly,9,9002);EncryptedSend(socket,cipher,fly);
        Put32(fly,9,9001);fly[4]=2;EncryptedSend(socket,cipher,fly);
        fly[4]=16;Put32(fly,5,9001);Put32(fly,9,5002);EncryptedSend(socket,cipher,fly);
        Put32(fly,5,5002);Put32(fly,9,9001);EncryptedSend(socket,cipher,fly);
        Put32(fly,9,987654);EncryptedSend(socket,cipher,fly);
    }
    EncryptedSend(socket,cipher,TargetBytes(5002,60));point(5,48000);ActorBarrier(socket,cipher,7);
    if(scenario==Scenario::Combat){
        Bytes burst;
        for(unsigned i=0;i<62;++i){
            const std::string message="GuerreroA : historial "+std::to_string(i);
            auto echo=Frame(0x0603,11+message.size());
            Put32(echo,5,9001);
            std::copy(message.begin(),message.end(),echo.begin()+10);
            burst.insert(burst.end(),echo.begin(),echo.end());
        }
        EncryptedSend(socket,cipher,burst);
    }
    EncryptedSend(socket,cipher,ActorIdBytes(0x0216,9001));ActorBarrier(socket,cipher,8);
    actor(9001,6,469300);point(5,0);ActorBarrier(socket,cipher,9);
    point(5,49000);EncryptedSend(socket,cipher,ScriptBytes("Espera[NEXT]"));ActorBarrier(socket,cipher,10);
    EncryptedSend(socket,cipher,ScriptBytes("[DONE]",0));auto shop=Frame(0x0810,2209);Put32(shop,5,5001);
    EncryptedSend(socket,cipher,shop);ActorBarrier(socket,cipher,11);
    Check(EncryptedReceive(socket,cipher,5)==Bytes({1,8,5,0,0}),"combat test closes real shop");auto end=Frame(0x0810,5);end[4]=1;EncryptedSend(socket,cipher,end);ActorBarrier(socket,cipher,12);
    InventoryCommand(socket,cipher,"/inventario sync");InventoryChat(socket,cipher,"InventoryState 0 90 270 9 5000 1");ActorBarrier(socket,cipher,13);
    EncryptedSend(socket,cipher,TargetBytes(5002,0));EncryptedSend(socket,cipher,ActorIdBytes(0x0216,5002));ActorBarrier(socket,cipher,14);
    attack();EncryptedSend(socket,cipher,TargetBytes(0,0));auto dead=ActorIdBytes(0x0209,5002,38);dead[18]=1;EncryptedSend(socket,cipher,dead);
    EncryptedSend(socket,cipher,ActorIdBytes(0x0217,5002));actor(5002,victimType,469500);EncryptedSend(socket,cipher,ActorIdBytes(0x0217,5002));ActorBarrier(socket,cipher,15);
    EncryptedSend(socket,cipher,ActorIdBytes(0x0217,9001));ActorBarrier(socket,cipher,16);AwaitClose(socket);
}
Bytes SkillLevels(unsigned stride,unsigned id=0,unsigned level=0){auto p=Frame(stride==1?0x021a:0x021b,4+255*stride);if(id)p[4+stride*id+(stride==1?0:1)]=level;return p;}
void SkillPoint(Socket s,ServerCipher& c,unsigned point,unsigned value){auto p=Frame(0x0215,17);Put32(p,4,9001);p[8]=point;Put32(p,13,value);EncryptedSend(s,c,p);}
void SkillEffect(Socket s,ServerCipher& c,unsigned id,unsigned point){auto p=Frame(0x0a20,25);Put32(p,4,id);p[8]=point;Put32(p,9,5);Put32(p,17,65);EncryptedSend(s,c,p);}
void ExpectSkill(Socket s,ServerCipher& c,unsigned id,unsigned target=0,unsigned aimX=0){
    const bool shamanSupport=(id>=94&&id<=96)||(id>=109&&id<=111);
    unsigned baseMotion=shamanSupport?id-90:id;
    if(id==31||id==61||id==91)baseMotion=1;
    else if(id==QuickAttackSkillId||id==92)baseMotion=2;
    else if(id==RollingDaggerSkillId)baseMotion=3;
    else if(id==PoisonCloudSkillId)baseMotion=5;
    else if(id==RepeatedShotSkillId)baseMotion=16;
    else if(id==DragonRoarSkillId)baseMotion=3;
    else if(id==47||id==LightningCallSkillId)baseMotion=17;
    else if(id==50)baseMotion=20;
    else if(id==48||id==LightningClawSkillId)baseMotion=18;
    else if(id==76||id==106)baseMotion=16;
    else if(id>=77&&id<=DarkSummonSkillId)baseMotion=id-60;
    else if(id==34)baseMotion=4;
    else if(id==49||id==79)baseMotion=19;
    else if(id==63)baseMotion=3;
    else if(id==DragonSwirlSkillId)baseMotion=2;
    else if(id==FearSkillId)baseMotion=4;
    else if(id==65)baseMotion=5;
    else if(id==DispelSkillId)baseMotion=6;
    const auto m=EncryptedReceive(s,c,19);
    Check(m[0]==1&&m[1]==3&&m[4]==(0x80|baseMotion)&&m[5]==(id==RepeatedShotSkillId?2:0)&&m[6]==18&&Get32(m,7)==469300&&Get32(m,11)==964200,"original standing skill motion/position");
    if(aimX){
        auto aim=ActorIdBytes(0x0404,target,16);Put32(aim,8,aimX);Put32(aim,12,964200);
        Check(EncryptedReceive(s,c,16)==aim,"Skill advertises the target before casting");
    }
    const auto p=EncryptedReceive(s,c,12);
    Check(p[0]==2&&p[1]==4&&p[2]==12&&Get32(p,4)==id&&Get32(p,8)==target,"skill request has correct target");
}
void OffensiveProtocol(Socket s,ServerCipher& c,bool twoHand){
    EncryptedSend(s,c,SkillLevels(10));SkillPoint(s,c,7,1000);SkillPoint(s,c,21,100);SkillPoint(s,c,28,4);EncryptedSend(s,c,InventorySet(274,twoHand?3000:15));
    for(unsigned i=0;i<13;++i){
        const bool stone=i==1;
        auto actor=AddActorBytes(5002+i,stone?8006:101,stone?2:0);
        Put32(actor,12,twoHand&&i==0?469450:469310+i*10);
        Put32(actor,16,964200);
        EncryptedSend(s,c,actor);
    }
    auto a=AddActorBytes(5001,9003,1);Put32(a,12,469300);Put32(a,16,964200);EncryptedSend(s,c,a);
    a=AddActorBytes(7001,101,0);Put32(a,12,twoHand?469525:469501);Put32(a,16,964200);EncryptedSend(s,c,a);
    a=AddActorBytes(7002,101,0);Put32(a,12,469305);Put32(a,16,964200);a[29]=1;EncryptedSend(s,c,a);ActorBarrier(s,c,1);
    InventoryCommand(s,c,"/skillup 2");EncryptedSend(s,c,SkillLevels(10,2,1));SkillPoint(s,c,28,3);ActorBarrier(s,c,2);
    ExpectTarget(s,c,5002);EncryptedSend(s,c,TargetBytes(5002,80));
    if(twoHand){
        EncryptedSend(s,c,ActorMoveBytes(5002,469750,964200,30000,0));
        EncryptedSend(s,c,ActorMoveBytes(7001,469360,964200,30000,0));
    }
    ActorBarrier(s,c,3);
    auto cast=[&](){const auto m=EncryptedReceive(s,c,19);Check(m[4]==0x82&&m[5]==0&&m[6]==18&&Get32(m,7)==469300&&Get32(m,11)==964200,"original palbang motion stays in place");
        const auto use=EncryptedReceive(s,c,12);Check(use[0]==2&&use[1]==4&&Get32(use,4)==2&&Get32(use,8)==5002,"original palbang use and target");};
    cast();ActorBarrier(s,c,4);SkillPoint(s,c,7,944);ActorBarrier(s,c,5);
    for(unsigned i=0;i<12;++i){
        const auto hit=EncryptedReceive(s,c,11);
        const auto vid=Get32(hit,5);
        Check(hit[0]==1&&hit[1]==4&&hit[2]==11&&hit[4]==2&&hit[9]==0&&hit[10]==0,"original typed skill attack");
        Check(vid==5002+i,
              "casts prioritize their in-range target followed by the closest eleven");
    }
    auto damage=Frame(0x0410,13);Put32(damage,4,5002);damage[8]=1;Put32(damage,9,100);EncryptedSend(s,c,damage);EncryptedSend(s,c,TargetBytes(5002,20));ActorBarrier(s,c,6);
    EncryptedSend(s,c,Bytes({0x1c,2,5,0,2}));ActorBarrier(s,c,7);
    cast();SkillPoint(s,c,7,888);ActorBarrier(s,c,8);EncryptedSend(s,c,ActorIdBytes(0x0217,9001));ActorBarrier(s,c,9);AwaitClose(s);
}
void SpiritPulseProtocol(Socket s,ServerCipher& c){
    EncryptedSend(s,c,Bytes({0x1d,2,5,0,2}));
    EncryptedSend(s,c,SkillLevels(10));
    SkillPoint(s,c,7,1000);SkillPoint(s,c,21,100);SkillPoint(s,c,28,4);
    EncryptedSend(s,c,InventorySet(274,3000));
    for(unsigned i=0;i<6;++i){
        auto actor=AddActorBytes(5002+i,101,0);
        Put32(actor,12,469555+i*8);Put32(actor,16,964200);
        EncryptedSend(s,c,actor);
    }
    for(const auto [vid,x,y]:{std::array<unsigned,3>{5010,469100,964200},
                               std::array<unsigned,3>{5011,469550,964400},
                               std::array<unsigned,3>{5012,469340,964200}}){
        auto actor=AddActorBytes(vid,101,0);Put32(actor,12,x);Put32(actor,16,y);EncryptedSend(s,c,actor);
    }
    ActorBarrier(s,c,1);
    InventoryCommand(s,c,"/skillup 16");
    EncryptedSend(s,c,SkillLevels(10,16,1));SkillPoint(s,c,28,3);ActorBarrier(s,c,2);
    ExpectTarget(s,c,5002);EncryptedSend(s,c,TargetBytes(5002,100));ActorBarrier(s,c,3);
    const auto motion=EncryptedReceive(s,c,19);
    Check(motion[4]==0x90&&motion[6]==18&&Get32(motion,7)==469300&&Get32(motion,11)==964200,"original Pulso motion and heading");
    const auto use=EncryptedReceive(s,c,12);
    Check(use[0]==2&&use[1]==4&&Get32(use,4)==16&&Get32(use,8)==5002,"original targeted Pulso request");
    SkillPoint(s,c,7,934);ActorBarrier(s,c,4);
    for(const auto vid:{5002u,5003u,5004u,5005u}){
        const auto hit=EncryptedReceive(s,c,11);
        Check(hit[0]==1&&hit[1]==4&&hit[4]==16&&Get32(hit,5)==vid,"four unique enemies within the forward circle");
    }
    auto damage=Frame(0x0410,13);Put32(damage,4,5002);damage[8]=1;Put32(damage,9,88);EncryptedSend(s,c,damage);
    EncryptedSend(s,c,TargetBytes(5002,50));ActorBarrier(s,c,5);
    EncryptedSend(s,c,Bytes({0x1c,2,5,0,16}));ActorBarrier(s,c,6);AwaitClose(s);
}
void MentalStrikeProtocol(Socket s,ServerCipher& c){
    EncryptedSend(s,c,Bytes({0x1d,2,5,0,2}));
    EncryptedSend(s,c,SkillLevels(10));
    SkillPoint(s,c,7,1000);SkillPoint(s,c,21,100);SkillPoint(s,c,28,4);
    EncryptedSend(s,c,InventorySet(274,3000));
    for(const auto [vid,dx,dy]:{std::array<int,3>{5002,580,0},std::array<int,3>{5003,170,0},
                                std::array<int,3>{5004,380,0},std::array<int,3>{5005,275,0},
                                std::array<int,3>{5006,400,140},std::array<int,3>{5007,-170,0}}){
        auto actor=AddActorBytes(vid,101,0);
        Put32(actor,12,469300+dx);Put32(actor,16,964200+dy);EncryptedSend(s,c,actor);
    }
    ActorBarrier(s,c,1);
    InventoryCommand(s,c,"/skillup 17");
    EncryptedSend(s,c,SkillLevels(10,17,1));SkillPoint(s,c,28,3);ActorBarrier(s,c,2);
    ExpectTarget(s,c,5002);EncryptedSend(s,c,TargetBytes(5002,100));ActorBarrier(s,c,3);
    const auto motion=EncryptedReceive(s,c,19);
    Check(motion[4]==0x91&&motion[6]==18&&Get32(motion,7)==469300&&Get32(motion,11)==964200,"original Golpe motion and heading");
    const auto use=EncryptedReceive(s,c,12);
    Check(use[0]==2&&use[1]==4&&Get32(use,4)==17&&Get32(use,8)==5002,"typed Golpe cast");
    SkillPoint(s,c,7,933);ActorBarrier(s,c,4);
    for(const auto vid:{5003u,5005u,5004u,5002u}){
        const auto hit=EncryptedReceive(s,c,11);
        Check(hit[0]==1&&hit[1]==4&&hit[4]==17&&Get32(hit,5)==vid,"four unique hits in order of the frontal areas");
    }
    auto damage=Frame(0x0410,13);Put32(damage,4,5002);damage[8]=1;Put32(damage,9,120);EncryptedSend(s,c,damage);
    EncryptedSend(s,c,TargetBytes(5002,40));ActorBarrier(s,c,5);AwaitClose(s);
}
void MentalStompProtocol(Socket s,ServerCipher& c){
    EncryptedSend(s,c,Bytes({0x1d,2,5,0,2}));
    EncryptedSend(s,c,SkillLevels(10));
    SkillPoint(s,c,7,1000);SkillPoint(s,c,21,100);SkillPoint(s,c,28,4);ActorBarrier(s,c,1);
    InventoryCommand(s,c,"/skillup 18");
    EncryptedSend(s,c,SkillLevels(10,18,1));SkillPoint(s,c,28,3);ActorBarrier(s,c,2);
    const auto receiveMotion=[&]{
        const auto motion=EncryptedReceive(s,c,19);
        Check(motion[0]==1&&motion[1]==3&&motion[4]==0x92&&motion[6]==18&&
              Get32(motion,7)==469300&&Get32(motion,11)==964200,"Tocón casts in place");
    };
    receiveMotion();
    ActorBarrier(s,c,3);
    receiveMotion();
    const auto use=EncryptedReceive(s,c,12);
    Check(use[0]==2&&use[1]==4&&Get32(use,4)==18&&Get32(use,8)==0,"Tocón delegates damage to the server without a target");
    SkillPoint(s,c,7,943);ActorBarrier(s,c,4);
    AwaitClose(s);
}
void ClassAreaProtocol(Socket s,ServerCipher& c,unsigned id){
    EncryptedSend(s,c,SkillLevels(10,id,1));
    SkillPoint(s,c,7,200);SkillPoint(s,c,21,100);ActorBarrier(s,c,1);
    ExpectSkill(s,c,id);
    SkillPoint(s,c,7,id==DragonRoarSkillId?142:id==DragonSwirlSkillId?143:133);ActorBarrier(s,c,2);
    AwaitClose(s);
}
void MentalSwordShotProtocol(Socket s,ServerCipher& c){
    EncryptedSend(s,c,Bytes({0x1d,2,5,0,2}));
    EncryptedSend(s,c,SkillLevels(10));
    SkillPoint(s,c,7,1000);SkillPoint(s,c,21,100);SkillPoint(s,c,28,4);
    EncryptedSend(s,c,InventorySet(274,3000));
    for(unsigned i=0;i<2;++i){
        auto actor=AddActorBytes(5002+i,101,0);
        Put32(actor,12,470400+200*i);Put32(actor,16,964200);
        EncryptedSend(s,c,actor);
    }
    const auto flyTarget=[&](std::uint32_t shooter,std::uint32_t target,std::int32_t x){
        auto fly=Frame(0x0411,20);
        Put32(fly,4,shooter);Put32(fly,8,target);Put32(fly,12,x);Put32(fly,16,964200);
        EncryptedSend(s,c,fly);
    };
    for(unsigned i=0;i<2;++i){
        auto observer=AddActorBytes(6001+i,i?1u:4u,6);
        Put32(observer,30,0);Put32(observer,34,0);
        EncryptedSend(s,c,observer);
        EncryptedSend(s,c,AdditionalBytes(6001+i,"SwordObserver",12));
    }
    flyTarget(6001,5002,470400);
    for(unsigned i=0;i<5;++i){
        constexpr unsigned races[]{1,6,3,7,4};
        auto observer=AddActorBytes(6010+i,races[i],6);
        Put32(observer,30,0);Put32(observer,34,0);
        EncryptedSend(s,c,observer);
        EncryptedSend(s,c,AdditionalBytes(6010+i,"RemoteCaster",12));
    }
    flyTarget(6010,5002,470400);
    for(unsigned grade=0;grade<m2::net::SkillMotionGrades;++grade){
        auto observer=AddActorBytes(6040+grade,grade%2?6u:2u,6);
        Put32(observer,30,0);Put32(observer,34,0);
        EncryptedSend(s,c,observer);
        EncryptedSend(s,c,AdditionalBytes(6040+grade,"DispelCaster",12));
    }
    constexpr unsigned meleeRaces[]{1,6,4,3,7,3,7};
    for(unsigned i=0;i<7;++i){
        auto observer=AddActorBytes(6020+i,meleeRaces[i],6);
        Put32(observer,30,0);Put32(observer,34,0);
        EncryptedSend(s,c,observer);
        EncryptedSend(s,c,AdditionalBytes(6020+i,"RemoteMelee",12));
    }
    for(unsigned i=0;i<5;++i){
        constexpr unsigned warriorRaces[]{0,4,4,0,1};
        auto observer=AddActorBytes(6030+i,warriorRaces[i],6);
        Put32(observer,30,0);Put32(observer,34,0);
        EncryptedSend(s,c,observer);
        EncryptedSend(s,c,AdditionalBytes(6030+i,"NearbyCaster",12));
    }
    ActorBarrier(s,c,1);
    InventoryCommand(s,c,"/skillup 20");
    EncryptedSend(s,c,SkillLevels(10,20,1));SkillPoint(s,c,28,3);ActorBarrier(s,c,2);
    ExpectTarget(s,c,5003);EncryptedSend(s,c,TargetBytes(5003,100));ActorBarrier(s,c,3);
    ExpectTarget(s,c,5002);EncryptedSend(s,c,TargetBytes(5002,100));ActorBarrier(s,c,4);
    const auto receiveUse=[&](unsigned motionIndex){
        const auto motion=EncryptedReceive(s,c,19);
        Check(motion[0]==1&&motion[1]==3&&motion[4]==(0x80|motionIndex)&&motion[6]==18&&
              Get32(motion,7)==469300&&Get32(motion,11)==964200,"original geompung motion");
        const auto use=EncryptedReceive(s,c,12);
        Check(use[0]==2&&use[1]==4&&Get32(use,4)==20&&Get32(use,8)==5002,"original geompung use");
    };
    receiveUse(20);SkillPoint(s,c,7,954);
    EncryptedSend(s,c,ActorMoveBytes(6001,469900,964200,0,0x80|70)); // GM geompung.
    EncryptedSend(s,c,ActorMoveBytes(6002,469900,964200,0,0x80|70));
    flyTarget(6001,5002,471500); // Out-of-range aim cannot arm the presentation.
    flyTarget(6002,5002,470400); // Other classes do not cast this warrior projectile.
    constexpr unsigned classMotions[]{18,41,51,91,18};
    for(unsigned i=0;i<5;++i){
        EncryptedSend(s,c,ActorMoveBytes(6010+i,469900,964200,0,0x80|classMotions[i]));
        flyTarget(6010+i,5002,480900);
    }
    ActorBarrier(s,c,5);
    const auto aim=EncryptedReceive(s,c,16);
    Check(aim[0]==4&&aim[1]==4&&aim[2]==16&&Get32(aim,4)==5002&&
          Get32(aim,8)==470400&&Get32(aim,12)==964200,"CG_FLY_TARGETING uses the acknowledged enemy");
    Check(EncryptedReceive(s,c,5)==Bytes({3,4,5,0,20}),"original CG_SHOOT and no melee hit");
    flyTarget(9001,5002,470400);
    flyTarget(6001,5002,470400);
    for(unsigned i=0;i<5;++i)flyTarget(6010+i,i==1?5003:5002,i==1?470600:470400);
    for(unsigned grade=0;grade<m2::net::SkillMotionGrades;++grade){
        const auto motion=6u+grade*m2::net::SkillMotionGradeGap;
        EncryptedSend(s,c,ActorMoveBytes(6040+grade,469900,964200,0,0x80|motion));
        flyTarget(6040+grade,9001,469300);
    }
    flyTarget(6010,5003,470600);
    auto bowWait=ActorMoveBytes(6010,469900,964200,0,0);
    bowWait[6]=0;
    EncryptedSend(s,c,bowWait);
    EncryptedSend(s,c,ActorMoveBytes(6020,469900,964200,0,0x80|26));
    EncryptedSend(s,c,ActorMoveBytes(6021,469900,964200,0,0x80|76));
    EncryptedSend(s,c,ActorMoveBytes(6022,469900,964200,0,0x80|26));
    EncryptedSend(s,c,ActorMoveBytes(6020,469900,964200,0,0));
    flyTarget(6020,5002,470400);
    for(unsigned grade=0;grade<4;++grade)
        EncryptedSend(s,c,ActorMoveBytes(6023+grade,469900,964200,0,0x80|(3+25*grade)));
    constexpr unsigned warriorMotions[]{2,41,67,93,2};
    for(unsigned i=0;i<5;++i)EncryptedSend(s,c,ActorMoveBytes(6030+i,470000+i*10,964200,0,0x80|warriorMotions[i]));
    auto idle=ActorMoveBytes(6030,470500,964200,0,0);
    idle[6]=0;
    EncryptedSend(s,c,idle);
    auto damage=Frame(0x0410,13);Put32(damage,4,5002);damage[8]=1;Put32(damage,9,110);EncryptedSend(s,c,damage);
    EncryptedSend(s,c,TargetBytes(5002,64));ActorBarrier(s,c,6);
    EncryptedSend(s,c,Bytes({0x1c,2,5,0,20}));
    auto mastered=SkillLevels(10,SwordShotSkillId,30);
    mastered[4+10*SwordShotSkillId]=2;
    EncryptedSend(s,c,mastered);
    EncryptedSend(s,c,ActorIdBytes(0x0208,6001));EncryptedSend(s,c,AddActorBytes(6001,0,6));
    flyTarget(6001,5002,470400);
    EncryptedSend(s,c,ActorIdBytes(0x0208,6010));
    auto replacement=AddActorBytes(6010,1,6);
    Put32(replacement,30,0);Put32(replacement,34,0);
    EncryptedSend(s,c,replacement);EncryptedSend(s,c,AdditionalBytes(6010,"NewCaster",12));
    flyTarget(6010,5002,470400);
    EncryptedSend(s,c,ActorMoveBytes(6012,470020,964200,120,1));
    EncryptedSend(s,c,ActorMoveBytes(6012,470020,964200,0,0));
    EncryptedSend(s,c,ActorMoveBytes(6020,470020,964200,120,1));
    EncryptedSend(s,c,ActorIdBytes(0x0216,6021));
    EncryptedSend(s,c,ActorIdBytes(0x0217,6030));
    EncryptedSend(s,c,ActorMoveBytes(6031,470020,964200,120,1));
    EncryptedSend(s,c,ActorMoveBytes(6032,470020,964200,0,0x80|255u));
    EncryptedSend(s,c,ActorIdBytes(0x0208,5003));
    EncryptedSend(s,c,AddActorBytes(5003,101,0));
    auto swing=ActorMoveBytes(6022,469900,964200,0,3);
    swing[5]=17;
    EncryptedSend(s,c,swing);
    auto swingWait=ActorMoveBytes(6022,469900,964200,0,0);
    swingWait[6]=0;
    EncryptedSend(s,c,swingWait);
    ActorBarrier(s,c,7);
    receiveUse(70);
    EncryptedSend(s,c,ActorMoveBytes(6022,470000,964200,120,1));
    SkillPoint(s,c,7,954-OffensiveMana(*OffensiveSkillRule(SwordShotSkillId),30));EncryptedSend(s,c,ActorIdBytes(0x0208,5002));ActorBarrier(s,c,8);
    AwaitClose(s);
}
void SkillsProtocol(Socket s,ServerCipher& c,bool twoHand){
    EncryptedSend(s,c,SkillLevels(6));EncryptedSend(s,c,SkillLevels(10));SkillPoint(s,c,7,1000);SkillPoint(s,c,21,100);SkillPoint(s,c,28,4);ActorBarrier(s,c,1);
    InventoryCommand(s,c,"/skillup 3");ActorBarrier(s,c,2);
    EncryptedSend(s,c,SkillLevels(10,3,1));SkillPoint(s,c,28,3);ActorBarrier(s,c,3);
    ExpectSkill(s,c,3);SkillEffect(s,c,3,18);ActorBarrier(s,c,4);
    SkillPoint(s,c,7,943);SkillEffect(s,c,3,17);ActorBarrier(s,c,5);
    auto remove=Frame(0x0a21,9);Put32(remove,4,3);remove[8]=17;EncryptedSend(s,c,remove);
    auto bodySkills=SkillLevels(10,19,1);bodySkills[4+10*3+1]=1;
    EncryptedSend(s,c,Bytes({0x1d,2,5,0,2}));EncryptedSend(s,c,bodySkills);ActorBarrier(s,c,6);
    ExpectSkill(s,c,19);SkillEffect(s,c,19,96);ActorBarrier(s,c,7);SkillPoint(s,c,7,852);ActorBarrier(s,c,8);
    auto auraSkills=SkillLevels(10,4,1);auraSkills[4+10*3+1]=1;
    EncryptedSend(s,c,Bytes({0x1d,2,5,0,1}));EncryptedSend(s,c,auraSkills);
    EncryptedSend(s,c,InventorySet(274,twoHand?3000:15,1));ActorBarrier(s,c,9);
    ExpectSkill(s,c,4);SkillPoint(s,c,7,742);SkillEffect(s,c,4,95);ActorBarrier(s,c,10);
    EncryptedSend(s,c,Bytes({0x1c,2,5,0,4}));ActorBarrier(s,c,11);
    EncryptedSend(s,c,ActorIdBytes(0x0217,9001));ActorBarrier(s,c,12);
    EncryptedSend(s,c,SkillLevels(10,4,41));AwaitClose(s);
}
void ComboProtocol(Socket socket,ServerCipher& cipher,bool twoHand,bool sura,bool daggers=false){
    auto actor=AddActorBytes(5002,101,0);Put32(actor,12,469500);Put32(actor,16,964200);EncryptedSend(socket,cipher,actor);
    auto speed=ActorIdBytes(0x0215,9001,17);speed[8]=17;Put32(speed,13,1000);EncryptedSend(socket,cipher,speed);ActorBarrier(socket,cipher,1);
    if(twoHand)EncryptedSend(socket,cipher,InventorySet(274,3000));
    if(sura)EncryptedSend(socket,cipher,InventorySet(274,15));
    if(daggers)EncryptedSend(socket,cipher,InventorySet(274,1000));
    ExpectTarget(socket,cipher,5002);EncryptedSend(socket,cipher,TargetBytes(5002,80));ActorBarrier(socket,cipher,2);
    for(unsigned step=0;step<4;++step){
        const auto motion=EncryptedReceive(socket,cipher,19);
        Check(motion[0]==1&&motion[1]==3&&motion[2]==19&&motion[4]==3&&motion[5]==14+step&&motion[6]==18&&Get32(motion,7)==469300&&Get32(motion,11)==964200,"combo motion original FUNC_COMBO/14..17, heading and stationary coordinates");
        Check(Get32(motion,15)>=FixtureClock+1000&&Get32(motion,15)<FixtureClock+10000,"combo uses synchronized monotonic server clock");
        for(unsigned contact=0;contact<(daggers&&step<2?2u:1u);++contact)
            Check(EncryptedReceive(socket,cipher,11)==Bytes({1,4,11,0,0,0x8a,0x13,0,0,0,0}),"one original basic attack per contact");
    }
    auto damage=ActorIdBytes(0x0410,5002,13);Put32(damage,9,100);EncryptedSend(socket,cipher,damage);EncryptedSend(socket,cipher,TargetBytes(5002,20));ActorBarrier(socket,cipher,3);AwaitClose(socket);
}
void FreeComboProtocol(Socket s,ServerCipher& c,bool assisted,bool acquire){
    const auto actor=[&](unsigned vid,unsigned x,unsigned y,unsigned type=0){
        auto p=AddActorBytes(vid,101,type);Put32(p,12,x);Put32(p,16,y);EncryptedSend(s,c,p);
    };
    actor(5002,469290,964268); // Behind the initial swing, at the edge of the return swing.
    actor(5003,469305,964325); // Too far to the side.
    actor(5004,469640,964200); // Beyond the reach of a sword.
    actor(5005,469365,964200,1); // NPC, even when directly in front.
    SkillPoint(s,c,17,200);ActorBarrier(s,c,1);
    const auto swing=[&](unsigned step,unsigned rotation,unsigned startX,unsigned endX){
        const auto motion=EncryptedReceive(s,c,19);
        Check(motion[4]==3&&motion[5]==14+step&&motion[6]==rotation&&
              Get32(motion,7)==startX&&Get32(motion,11)==964200,"next swing starts from committed position");
        const auto advance=EncryptedReceive(s,c,19);
        Check(advance[4]==0&&advance[5]==0&&advance[6]==rotation&&
              Get32(advance,7)==endX&&Get32(advance,11)==964200,"advance uses WAIT before the hit packet");
    };
    swing(0,18,469300,469324);
    actor(5006,469582,964200);actor(5007,469587,964170);
    if(assisted){
        Check(EncryptedReceive(s,c,8)==ActorIdBytes(0x0a01,5007),"select the farther actor before the assisted hit");
        EncryptedSend(s,c,TargetBytes(5007,80));ActorBarrier(s,c,2);
    }
    swing(1,18,469324,469360);
    if(acquire){
        Check(EncryptedReceive(s,c,8)==ActorIdBytes(0x0a01,5006),"select only the nearest actual contact after a miss");
        EncryptedSend(s,c,TargetBytes(5006,80));
    }
    const auto hit=EncryptedReceive(s,c,11);
    Check(hit[0]==1&&hit[1]==4&&hit[4]==0&&Get32(hit,5)==(assisted?5007u:5006u),
          "the assisted swing prefers its eligible selection while the free swing uses the nearest actor");
    swing(2,54,469360,469332);
    const auto turned=EncryptedReceive(s,c,11);
    Check(turned[0]==1&&turned[1]==4&&turned[4]==0&&Get32(turned,5)==5002,
          "fall back to the eligible actor when the selected actor is behind the sweep");
    ActorBarrier(s,c,assisted?3:2);AwaitClose(s);
}
void WorldActionsProtocol(Socket socket,ServerCipher& cipher,Scenario scenario){
    auto add=[&](unsigned vid,unsigned vnum,unsigned x=469400){auto p=Frame(0x0515,24);Put32(p,4,x);Put32(p,8,964200);Put32(p,16,vid);Put32(p,20,vnum);return p;};
    auto owner=[&](unsigned vid,const char* name){auto p=ActorIdBytes(0x0517,vid,73);std::memcpy(p.data()+8,name,std::strlen(name));return p;};
    if(scenario==Scenario::GroundBadLength){EncryptedSend(socket,cipher,Bytes({0x17,5,72,0}));return;}
    if(scenario==Scenario::GroundBadOwner){auto p=owner(7001,"");std::fill(p.begin()+8,p.end(),'x');EncryptedSend(socket,cipher,p);return;}
    if(scenario==Scenario::GroundBadVid){EncryptedSend(socket,cipher,add(0,27001));return;}
    if(scenario==Scenario::GroundTruncated){auto p=add(7001,27001);p.resize(12);EncryptedSend(socket,cipher,p);return;}
    if(scenario==Scenario::GroundCapacity){Bytes batch;for(unsigned i=0;i<2049;++i){auto p=add(7000+i,27001);batch.insert(batch.end(),p.begin(),p.end());}EncryptedSend(socket,cipher,batch);ActorBarrier(socket,cipher,1);AwaitClose(socket);return;}
    ActorBarrier(socket,cipher,1);InventoryCommand(socket,cipher,"/inventario sync");InventoryChat(socket,cipher,"InventoryState 0 90 270 9 5000 1");
    EncryptedSend(socket,cipher,add(7001,27001));EncryptedSend(socket,cipher,owner(7001,"GuerreroA"));
    EncryptedSend(socket,cipher,add(7002,27001));EncryptedSend(socket,cipher,owner(7002,"AnotherPlayer"));
    EncryptedSend(socket,cipher,add(7003,27001,480000));EncryptedSend(socket,cipher,add(7004,1));EncryptedSend(socket,cipher,owner(7004,""));
    EncryptedSend(socket,cipher,add(7005,27004));ActorBarrier(socket,cipher,2);
    auto pickup=[&](unsigned vid){auto p=Frame(0x0505,8);Put32(p,4,vid);Check(EncryptedReceive(socket,cipher,8)==p,"original pickup exact bytes");};
    pickup(7001);EncryptedSend(socket,cipher,InventorySet(1,27001,2));ActorBarrier(socket,cipher,3);
    EncryptedSend(socket,cipher,ActorIdBytes(0x0516,7001));
    EncryptedSend(socket,cipher,InventorySet(2,27001,3));
    auto itemGet=Frame(0x0518,75);Put32(itemGet,4,27001);itemGet[8]=3;
    EncryptedSend(socket,cipher,itemGet);ActorBarrier(socket,cipher,4);
    pickup(7004);InventoryGold(socket,cipher,12);ActorBarrier(socket,cipher,5);EncryptedSend(socket,cipher,ActorIdBytes(0x0516,7004));ActorBarrier(socket,cipher,6);
    pickup(7005);EncryptedSend(socket,cipher,ActorIdBytes(0x0516,7005));ActorBarrier(socket,cipher,7);
    EncryptedSend(socket,cipher,add(7005,27004));
    EncryptedSend(socket,cipher,AddActorBytes(5002,101,0));ActorBarrier(socket,cipher,8);
    ExpectTarget(socket,cipher,5002);EncryptedSend(socket,cipher,TargetBytes(5002,80));
    auto hp=ActorIdBytes(0x0215,9001,17);hp[8]=5;EncryptedSend(socket,cipher,hp);TPacketGCPhase deadPhase{GC::PHASE,sizeof(deadPhase),6};EncryptedSend(socket,cipher,Encode(deadPhase));EncryptedSend(socket,cipher,ActorIdBytes(0x0217,9001));ActorBarrier(socket,cipher,9);
    InventoryCommand(socket,cipher,scenario==Scenario::WorldActionsTown?"/restart_town":"/restart_here");InventoryChat(socket,cipher,"CloseRestartWindow");TPacketGCPhase phase{GC::PHASE,sizeof(phase),5};EncryptedSend(socket,cipher,Encode(phase));ActorBarrier(socket,cipher,10);
    auto own=AddActorBytes(9001,4,6);
    Put32(own,12,scenario==Scenario::WorldActionsTown?462600:469300);
    Put32(own,16,scenario==Scenario::WorldActionsTown?953800:964200);
    EncryptedSend(socket,cipher,own);ActorBarrier(socket,cipher,11);
    Put32(hp,13,50);EncryptedSend(socket,cipher,hp);
    ExpectTarget(socket,cipher,0);EncryptedSend(socket,cipher,TargetBytes(0,0));ActorBarrier(socket,cipher,12);
    ExpectTarget(socket,cipher,5002);EncryptedSend(socket,cipher,TargetBytes(5002,75));AwaitClose(socket);
}
constexpr std::array<unsigned,4> TestAttributePoints{13,15,12,14};
void AttributeProtocol(Socket socket,ServerCipher& cipher){
    constexpr std::array<const char*,4> expected{"/stat ht","/stat iq","/stat st","/stat dx"};
    const auto change=[&](unsigned vid,unsigned index,unsigned value){
        auto packet=Frame(0x0215,17);
        Put32(packet,4,vid);
        packet[8]=static_cast<unsigned char>(index);
        Put32(packet,13,value);
        EncryptedSend(socket,cipher,packet);
    };
    for(unsigned i=0;i<4;++i){
        auto request=Frame(0x0601,14);
        std::memcpy(request.data()+5,expected[i],9);
        Check(EncryptedReceive(socket,cipher,14)==request,"fixed PC /stat command and framing");
        if(i==0){
            change(9002,TestAttributePoints[i],999);
            change(9001,TestAttributePoints[i],256);
            ActorBarrier(socket,cipher,1);
        }else change(9001,TestAttributePoints[i],21);
        change(9001,26,3-i);
        ActorBarrier(socket,cipher,2+i);
    }
    AwaitClose(socket);
}

void QuestJournalProtocol(Socket socket,ServerCipher& cipher){
    auto begin=Frame(0x0912,60);
    Put16(begin,2,7); // Legacy server writes the length before appending fields.
    Put16(begin,4,19);
    begin[6]=0x33; // Begin, title, counter name and counter value.
    begin[7]=1;
    std::memcpy(begin.data()+8,"Caza del bosque",15);
    std::memcpy(begin.data()+39,"Lobos",5);
    Put32(begin,56,2);
    EncryptedSend(socket,cipher,begin);
    EncryptedSend(socket,cipher,ScriptBytes("[QUESTBUTTON idx;19|name;Carta del guardia][DONE]",0));
    ActorBarrier(socket,cipher,1);

    auto click=Frame(0x0902,8);
    Put32(click,4,19);
    Check(EncryptedReceive(socket,cipher,8)==click,"quest letter click has no info flag");
    EncryptedSend(socket,cipher,ScriptBytes("Busca al guardia[ENTER]Trae tus provisiones[NEXT]"));
    EncryptedSend(socket,cipher,ScriptBytes("[QUESTBUTTON idx;20|name;Carta nueva][DONE]",0));
    ActorBarrier(socket,cipher,2);
    Check(EncryptedReceive(socket,cipher,5)==Bytes({1,9,5,0,254}),"quest uses standard next answer");
    EncryptedSend(socket,cipher,ScriptBytes("Nombre[INPUT]"));
    auto answer=Frame(0x0904,69);
    std::memcpy(answer.data()+4,"Pe\xc3\xb1" "a",5);
    Check(EncryptedReceive(socket,cipher,69)==answer,"zero padded UTF-8 quest answer");
    EncryptedSend(socket,cipher,InventorySet(12,28001,2));
    EncryptedSend(socket,cipher,ScriptBytes("Elige una piedra[SELECT_ITEM]"));
    Check(EncryptedReceive(socket,cipher,8)==Bytes({3,9,8,0,12,0,0,0}),"select exact PC inventory cell");
    EncryptedSend(socket,cipher,ScriptBytes("Otra pregunta[INPUT]"));
    Check(EncryptedReceive(socket,cipher,4)==Bytes({6,9,4,0}),"cancel without answering");
    EncryptedSend(socket,cipher,ScriptBytes("Lee los detalles en el diario[DONE]"));
    ActorBarrier(socket,cipher,3);

    Put32(click,4,0x80000013u);
    Check(EncryptedReceive(socket,cipher,8)==click,"quest details set PC high bit");
    auto update=Frame(0x0912,11);
    Put16(update,4,19);
    update[6]=32;
    Put32(update,7,3);
    EncryptedSend(socket,cipher,update);
    EncryptedSend(socket,cipher,ScriptBytes("[DONE]",0));
    ActorBarrier(socket,cipher,4);

    InventoryCommand(socket,cipher,"/ruta quest 19");
    InventoryChat(socket,cipher,"QuestNavChoices 19 43617a61");
    InventoryChat(socket,cipher,"QuestNavChoice 19 0 0 1 47756172646961 5368696e736f6f");
    ActorBarrier(socket,cipher,5);
    InventoryCommand(socket,cipher,"/ruta go 19 0 1");
    InventoryChat(socket,cipher,"QuestNavBegin 1 19 1 1 20084 0 469600 964200 0 5001 47756172646961");
    InventoryChat(socket,cipher,"QuestNavPoint 42 0 0");
    InventoryChat(socket,cipher,"QuestNavPoint 1 469450 964200");
    InventoryChat(socket,cipher,"QuestNavPoint 1 469550 964200");
    InventoryChat(socket,cipher,"QuestNavReady 1 2");
    ActorBarrier(socket,cipher,6);
    InventoryCommand(socket,cipher,"/ruta blocked 1 469450 964195");
    InventoryChat(socket,cipher,"QuestNavBegin 1 19 1 1 20084 0 469600 964200 0 5001 47756172646961");
    InventoryChat(socket,cipher,"QuestNavPoint 1 469550 964210");
    InventoryChat(socket,cipher,"QuestNavReady 1 1");
    ActorBarrier(socket,cipher,7);
    InventoryCommand(socket,cipher,"/ruta arrived 1");
    ActorBarrier(socket,cipher,8);

    auto end=Frame(0x0912,8);
    Put16(end,4,19);
    end[6]=1;
    EncryptedSend(socket,cipher,end);
    EncryptedSend(socket,cipher,ScriptBytes("[QUESTBUTTON_CLOSE idx;20][DONE]",0));
    ActorBarrier(socket,cipher,9);
    AwaitClose(socket);
}

void QuestPortalOriginProtocol(Socket socket,ServerCipher& cipher){
    auto quest=Frame(0x0912,39);
    Put16(quest,2,7);Put16(quest,4,19);quest[6]=3;quest[7]=1;
    std::memcpy(quest.data()+8,"Caza del bosque",15);
    EncryptedSend(socket,cipher,quest);
    InventoryCommand(socket,cipher,"/ruta quest 19");
    InventoryChat(socket,cipher,"QuestNavChoices 19 43617a61");
    InventoryChat(socket,cipher,"QuestNavChoice 19 0 0 3 47756172646961 4a6179616e67");
    InventoryCommand(socket,cipher,"/ruta go 19 0 1");
    InventoryChat(socket,cipher,"QuestNavBegin 1 19 1 3 20084 0 88400 160000 1 5001 47756172646961");
    InventoryChat(socket,cipher,"QuestNavPoint 1 469350 964200");
    InventoryChat(socket,cipher,"QuestNavReady 1 1");
    InventoryCommand(socket,cipher,"/ruta arrived 1");
}
void QuestPortalDestinationProtocol(Socket socket,ServerCipher& cipher){
    InventoryCommand(socket,cipher,"/ruta resume 19 20084 3 0 2");
    InventoryChat(socket,cipher,"QuestNavRetry 1");
    InventoryChat(socket,cipher,"QuestNavRetry 2");
    InventoryCommand(socket,cipher,"/ruta resume 19 20084 3 0 3");
    InventoryChat(socket,cipher,"QuestNavBegin 2 19 3 3 20084 0 88400 160000 0 7001 47756172646961");
    InventoryChat(socket,cipher,"QuestNavPoint 2 88100 160050");
    InventoryChat(socket,cipher,"QuestNavReady 2 1");
    InventoryChat(socket,cipher,"QuestNavBegin 3 19 3 3 20084 0 88400 160000 0 6002 47756172646961");
    InventoryChat(socket,cipher,"QuestNavPoint 3 88250 160000");
    InventoryChat(socket,cipher,"QuestNavReady 3 1");
    InventoryCommand(socket,cipher,"/ruta arrived 3");
    AwaitClose(socket);
}

void RemoteBowPacketsProtocol(Socket s,ServerCipher& c){
    const auto archer=[&](unsigned vid,unsigned race,unsigned speed,unsigned weapon){
        auto add=AddActorBytes(vid,race,6);Put32(add,12,470000);Put32(add,16,964200);add[28]=speed;
        Put32(add,30,0);Put32(add,34,0);EncryptedSend(s,c,add);
        auto extra=AdditionalBytes(vid,"RemoteArcher",50);Put16(extra,75,weapon);Put32(extra,93,0);EncryptedSend(s,c,extra);
    };
    const auto aim=[&](unsigned shooter,unsigned target,int x=471000,int y=964200){
        auto p=Frame(0x0411,20);Put32(p,4,shooter);Put32(p,8,target);Put32(p,12,x);Put32(p,16,y);EncryptedSend(s,c,p);
    };
    const auto motion=[&](unsigned vid){auto p=ActorMoveBytes(vid,470000,964200,0,3);p[5]=14;EncryptedSend(s,c,p);};
    archer(6001,1,100,2000);archer(6002,5,200,2000);EncryptedSend(s,c,AddActorBytes(5002,101,0));
    aim(6001,5002);aim(6002,7777);aim(9999,5002);ActorBarrier(s,c,1);
    motion(6001);motion(6002);ActorBarrier(s,c,2);
    EncryptedSend(s,c,ActorIdBytes(0x0208,5002));EncryptedSend(s,c,AddActorBytes(5002,101,0));
    EncryptedSend(s,c,AddActorBytes(7777,101,0));ActorBarrier(s,c,3);
    EncryptedSend(s,c,ActorMoveBytes(6001,470100,964200,200,1));
    auto extra=AdditionalBytes(6002,"RemoteArcher",50);Put16(extra,75,2001);Put32(extra,93,0);EncryptedSend(s,c,extra);
    ActorBarrier(s,c,4);
    motion(6001);aim(6001,0);aim(6002,9001,469300);ActorBarrier(s,c,5);
    aim(6001,5002,-1);
    auto gear=ActorIdBytes(0x0209,6001,38);for(unsigned i=0;i<4;++i)Put16(gear,8+2*i,200+i);
    Put16(gear,10,2001);gear[16]=100;gear[17]=100;EncryptedSend(s,c,gear);ActorBarrier(s,c,6);
    EncryptedSend(s,c,ActorIdBytes(0x0208,6001));archer(6001,1,100,2000);ActorBarrier(s,c,7);
    AwaitClose(s);
}
void NinjaBowProtocol(Socket socket,ServerCipher& cipher,Scenario scenario){
    SkillPoint(socket,cipher,17,scenario==Scenario::NinjaBowFast||scenario==Scenario::NinjaBowMaleFast?200:100);
    auto mob=AddActorBytes(5002,101,0);
    Put32(mob,12,471200);Put32(mob,16,964200);
    EncryptedSend(socket,cipher,mob);
    EncryptedSend(socket,cipher,InventorySet(274,2000));
    EncryptedSend(socket,cipher,InventorySet(279,8000));
    SkillPoint(socket,cipher,7,5);
    ActorBarrier(socket,cipher,1);
    ExpectTarget(socket,cipher,5002);EncryptedSend(socket,cipher,TargetBytes(5002,80));
    ActorBarrier(socket,cipher,2);
    EncryptedSend(socket,cipher,ActorMoveBytes(5002,471100,964200,0,0));
    EncryptedSend(socket,cipher,InventoryDel(279));
    ActorBarrier(socket,cipher,3);
    EncryptedSend(socket,cipher,InventorySet(279,8000));
    SkillPoint(socket,cipher,7,4);
    ActorBarrier(socket,cipher,4);
    SkillPoint(socket,cipher,7,5);
    ActorBarrier(socket,cipher,5);
    auto aim=ActorIdBytes(0x0404,5002,16);
    Put32(aim,8,471100);Put32(aim,12,964200);
    Check(EncryptedReceive(socket,cipher,16)==aim,"basic bow targeting uses the current VID and coordinates");
    const auto motion=EncryptedReceive(socket,cipher,19);
    Check(motion[0]==1&&motion[1]==3&&motion[4]==3&&motion[5]==14&&motion[6]==18&&
          Get32(motion,7)==469300&&Get32(motion,11)==964200,"bow starts with original FUNC_COMBO/14");
    if(scenario==Scenario::NinjaBowCancel){ActorBarrier(socket,cipher,6);AwaitClose(socket);return;}
    Check(EncryptedReceive(socket,cipher,5)==Frame(0x0403,5),"basic bow shot follows targeting with type zero");
    auto damage=ActorIdBytes(0x0410,5002,13);damage[8]=1;Put32(damage,9,125);
    EncryptedSend(socket,cipher,damage);
    EncryptedSend(socket,cipher,InventoryDel(279));
    SkillPoint(socket,cipher,7,0);
    ActorBarrier(socket,cipher,6);AwaitClose(socket);
}
struct ClassBuffCase {
    Scenario scenario;
    unsigned race,group,id,point,cost,target;
    unsigned drain=0,secondary=0,alongside=0;
};
constexpr std::array<ClassBuffCase,12> ClassBuffCases{{
    {Scenario::NinjaStealth,1,1,34,0,33,0},
    {Scenario::NinjaFeatherWalk,5,2,49,19,32,0},
    {Scenario::SuraArmor,6,1,65,96,78,0},
    {Scenario::SuraFear,2,1,FearSkillId,68,66,0},
    {Scenario::ShamanBlessing,3,1,94,99,48,9001},
    {Scenario::ShamanSwift,7,2,110,19,66,9001},
    {Scenario::ShamanReflect,3,1,95,79,48,9001,0,0,94},
    {Scenario::ShamanDragonAid,7,1,96,40,48,9001,0,0,94},
    {Scenario::ShamanAttackBuff,3,2,111,95,66,9001,0,0,110},
    {Scenario::SuraBlade,2,1,63,95,32,0,3,100},
    {Scenario::SuraProtection,6,2,79,96,21,0,5,102},
    {Scenario::SuraFlameSpirit,2,2,78,0,21,0,7,96}
}};
void ClassBuffProtocol(Socket s,ServerCipher& c,const ClassBuffCase& buff){
    SkillPoint(s,c,7,buff.cost-1);SkillPoint(s,c,21,100);SkillPoint(s,c,28,1);
    ActorBarrier(s,c,1);
    InventoryCommand(s,c,("/skillup "+std::to_string(buff.id)).c_str());
    auto learned=SkillLevels(10,buff.id,1);
    learned[4+10*3+1]=1;
    EncryptedSend(s,c,learned);SkillPoint(s,c,28,0);
    if(buff.alongside)SkillEffect(s,c,buff.alongside,buff.group==1?99:19);
    ActorBarrier(s,c,2);
    SkillPoint(s,c,7,200);
    ActorBarrier(s,c,3);
    ExpectSkill(s,c,buff.id,buff.target);
    SkillEffect(s,c,buff.id,buff.point==19?21:19);
    ActorBarrier(s,c,4);
    SkillEffect(s,c,buff.id,buff.point);SkillPoint(s,c,7,200-buff.cost);
    ActorBarrier(s,c,5);
    auto removal=ActorIdBytes(0x0a21,buff.id,9);removal[8]=buff.point;
    EncryptedSend(s,c,removal);
    ActorBarrier(s,c,6);AwaitClose(s);
}
void SuraToggleProtocol(Socket s,ServerCipher& c,const ClassBuffCase& buff){
    SkillPoint(s,c,7,200);SkillPoint(s,c,21,100);SkillPoint(s,c,28,1);
    ActorBarrier(s,c,1);
    InventoryCommand(s,c,("/skillup "+std::to_string(buff.id)).c_str());
    EncryptedSend(s,c,SkillLevels(10,buff.id,1));SkillPoint(s,c,28,0);
    ActorBarrier(s,c,2);
    if(buff.id==EnchantedBladeSkillId)EncryptedSend(s,c,InventorySet(274,15));
    ActorBarrier(s,c,3);
    ExpectSkill(s,c,buff.id);
    SkillEffect(s,c,buff.id,buff.secondary);
    ActorBarrier(s,c,4);
    auto effect=ActorIdBytes(0x0a20,buff.id,25);effect[8]=buff.point;
    Put32(effect,9,25);Put32(effect,17,60);Put32(effect,21,buff.drain);
    EncryptedSend(s,c,effect);SkillPoint(s,c,7,200-buff.cost);
    ActorBarrier(s,c,5);
    SkillPoint(s,c,7,0);
    ActorBarrier(s,c,6);
    auto use=Frame(0x0402,12);Put32(use,4,buff.id);
    Check(EncryptedReceive(s,c,12)==use,"deactivation uses only the use skill packet");
    ActorBarrier(s,c,7);
    auto remove=ActorIdBytes(0x0a21,buff.id,9);remove[8]=buff.secondary;
    EncryptedSend(s,c,remove);
    ActorBarrier(s,c,8);
    remove[8]=buff.point;EncryptedSend(s,c,remove);
    ActorBarrier(s,c,9);AwaitClose(s);
}
void DarkSummonProtocol(Socket s,ServerCipher& c){
    SkillPoint(s,c,7,205);SkillPoint(s,c,21,100);
    EncryptedSend(s,c,SkillLevels(10,DarkSummonSkillId,1));ActorBarrier(s,c,1);
    ExpectSkill(s,c,DarkSummonSkillId);
    ActorBarrier(s,c,2);
    SkillPoint(s,c,7,127);
    EncryptedSend(s,c,AddActorBytes(5007,DarkSummonFemaleRace,1));
    EncryptedSend(s,c,AddActorBytes(5008,101,0));
    const auto scale=[&](std::uint8_t type,std::uint32_t sender,const std::string& text){
        auto chat=Frame(0x0603,11+text.size());
        chat[4]=type;Put32(chat,5,sender);std::copy(text.begin(),text.end(),chat.begin()+10);
        EncryptedSend(s,c,chat);
    };
    scale(5,0,"SummonScale 5007 76");
    scale(5,0,"SummonScale 5008 125");
    scale(5,0,"SummonScale 5007 5x");
    scale(5,9001,"SummonScale 5007 125");
    scale(0,9001,"SummonScale 5007 125");
    ActorBarrier(s,c,3);
    EncryptedSend(s,c,ActorMoveBytes(5007,470000,964200,1000,0));
    EncryptedSend(s,c,ActorMoveBytes(5007,470000,964200,0,2));
    ActorBarrier(s,c,4);
    EncryptedSend(s,c,ActorIdBytes(0x0208,5007));
    EncryptedSend(s,c,AddActorBytes(5007,DarkSummonMaleRace,1));ActorBarrier(s,c,5);
    AwaitClose(s);
}
void DarkAuraProtocol(Socket s,ServerCipher& c){
    const auto command=[&](const std::string& text){
        auto chat=Frame(0x0603,11+text.size());
        chat[4]=5;
        std::copy(text.begin(),text.end(),chat.begin()+10);
        EncryptedSend(s,c,chat);
    };
    SkillPoint(s,c,7,205);
    SkillPoint(s,c,21,100);
    EncryptedSend(s,c,SkillLevels(10,DarkAuraSkillId,1));
    command("AimRadius 76 200 83 322");
    command("AimRadius 83 500 76 nope");
    ActorBarrier(s,c,1);
    const auto fly=EncryptedReceive(s,c,16);
    Check(Get32(fly,0)==(16u<<16|0x0404)&&Get32(fly,4)==0&&
          Get32(fly,8)==469300&&Get32(fly,12)==955400,"ground fly coordinates use PC renderer Y");
    const auto motion=EncryptedReceive(s,c,19);
    Check(motion[0]==1&&motion[1]==3&&motion[4]==(0x80|23)&&motion[6]==0&&
          Get32(motion,7)==469300&&Get32(motion,11)==964200,"original Dark Aura motion at standing position");
    InventoryCommand(s,c,"/aim 83 469300 964600");
    SkillPoint(s,c,7,105);
    command("DarkAura 100 469300 964600 322 90");
    command("DarkAura 100 469301 964600 0 90");
    ActorBarrier(s,c,2);
    command("DarkAuraEnd 100");
    ActorBarrier(s,c,3);
    AwaitClose(s);
}
void ShamanHealProtocol(Socket socket,ServerCipher& cipher,bool full){
    SkillPoint(socket,cipher,5,full?60000:19000);
    SkillPoint(socket,cipher,7,49);SkillPoint(socket,cipher,21,100);SkillPoint(socket,cipher,28,1);
    ActorBarrier(socket,cipher,1);
    InventoryCommand(socket,cipher,"/skillup 109");
    EncryptedSend(socket,cipher,SkillLevels(10,109,1));SkillPoint(socket,cipher,28,0);
    ActorBarrier(socket,cipher,2);
    SkillPoint(socket,cipher,7,200);
    ActorBarrier(socket,cipher,3);
    ExpectSkill(socket,cipher,109,9001);
    auto otherMana=ActorIdBytes(0x0215,9002,17);otherMana[8]=7;Put32(otherMana,13,150);
    EncryptedSend(socket,cipher,otherMana);
    SkillPoint(socket,cipher,7,195);
    SkillEffect(socket,cipher,109,5);
    ActorBarrier(socket,cipher,4);
    SkillPoint(socket,cipher,7,145);
    ActorBarrier(socket,cipher,5);
    if(!full)SkillPoint(socket,cipher,5,19950);
    ActorBarrier(socket,cipher,6);AwaitClose(socket);
}
enum class SupportRoute { DuelSelf, ForeignSelf, ArenaSelf, ArenaForeignAlly };
struct SupportRoutingCase { unsigned skill;SupportRoute route; };
void SupportRoutingProtocol(Socket s,ServerCipher& c,const SupportRoutingCase& entry){
    const auto& rule=*SelfSkill(entry.skill);
    const bool ally=entry.route==SupportRoute::ArenaForeignAlly;
    const bool arena=ally||entry.route==SupportRoute::ArenaSelf;
    auto player=AddActorBytes(5002,3,6);
    Put32(player,12,469300+rule.allyRange);Put32(player,16,964200);Put32(player,30,0);Put32(player,34,0);
    EncryptedSend(s,c,player);
    auto extra=AdditionalBytes(5002,"SupportSelection",50);Put32(extra,93,0);EncryptedSend(s,c,extra);
    EncryptedSend(s,c,SkillLevels(10,entry.skill,1));
    SkillPoint(s,c,5,19000);SkillPoint(s,c,7,1000);SkillPoint(s,c,21,100);
    ActorBarrier(s,c,1);
    ExpectTarget(s,c,5002);EncryptedSend(s,c,TargetBytes(5002,0));ActorBarrier(s,c,2);
    EncryptedSend(s,c,ActorMoveBytes(5002,469300+rule.allyRange-1,964200,0,0));ActorBarrier(s,c,3);
    auto pvp=Frame(0x0414,13);Put32(pvp,4,5002);Put32(pvp,8,9001);pvp[12]=1;
    EncryptedSend(s,c,pvp);ActorBarrier(s,c,4);
    pvp[12]=3;EncryptedSend(s,c,pvp);ActorBarrier(s,c,5);
    pvp[12]=2;EncryptedSend(s,c,pvp);ActorBarrier(s,c,6);
    pvp[12]=0;EncryptedSend(s,c,pvp);ActorBarrier(s,c,7);
    if(arena)EncryptedSend(s,c,ArenaBytes({}));
    if(ally){extra[81]=3;EncryptedSend(s,c,extra);}
    ActorBarrier(s,c,8);
    if(entry.route==SupportRoute::DuelSelf){pvp[12]=2;EncryptedSend(s,c,pvp);}
    if(entry.route==SupportRoute::ForeignSelf){extra[81]=3;EncryptedSend(s,c,extra);}
    if(arena)EncryptedSend(s,c,ArenaBytes({ally?5003u:5002u}));
    if(!ally)EncryptedSend(s,c,ActorMoveBytes(5002,469300+rule.allyRange+100,964200,0,0));
    ActorBarrier(s,c,9);
    ExpectSkill(s,c,entry.skill,ally?5002:9001);
    SkillPoint(s,c,7,1000-SkillMana(rule,1));
    if(!ally&&!rule.instant)SkillEffect(s,c,entry.skill,rule.point);
    ActorBarrier(s,c,10);
    if(rule.instant){if(!ally)SkillPoint(s,c,5,19100);}
    else if(ally){
        const auto aura=std::find_if(RemoteSkillAuras.begin(),RemoteSkillAuras.end(),[&](const auto& a){return a.skill==entry.skill;});
        Check(aura!=RemoteSkillAuras.end(),"Support skill has its original affect flag");
        auto update=ActorIdBytes(0x0209,5002,38);update[16]=100;update[17]=80;Put32(update,19,1u<<(aura->flag-1));
        EncryptedSend(s,c,update);
    }
    ActorBarrier(s,c,11);AwaitClose(s);
}
void AllySupportProtocol(Socket s,ServerCipher& c,bool heal){
    const unsigned id=heal?109:94;
    auto ally=AddActorBytes(5005,3,6);
    Put32(ally,12,470401);Put32(ally,16,964200);Put32(ally,30,1u<<24);Put32(ally,34,0);
    EncryptedSend(s,c,ally);
    auto enemy=AddActorBytes(5006,7,6);
    Put32(enemy,12,469600);Put32(enemy,16,964200);Put32(enemy,30,0);Put32(enemy,34,0);
    EncryptedSend(s,c,enemy);
    auto equipment=AdditionalBytes(5005,"AllyFixture",12);
    Put16(equipment,73,11800);Put16(equipment,75,7000);
    EncryptedSend(s,c,equipment);
    auto foreign=AdditionalBytes(5006,"ForeignFixture",13);foreign[81]=3;EncryptedSend(s,c,foreign);
    auto sura=AddActorBytes(5007,2,6);
    Put32(sura,30,0);Put32(sura,34,0);
    EncryptedSend(s,c,sura);EncryptedSend(s,c,AdditionalBytes(5007,"SuraFixture",12));
    SkillPoint(s,c,7,200);SkillPoint(s,c,21,100);EncryptedSend(s,c,SkillLevels(10,id,1));
    ActorBarrier(s,c,1);
    ExpectTarget(s,c,5006);EncryptedSend(s,c,TargetBytes(5006,0));ActorBarrier(s,c,2);
    ExpectTarget(s,c,5005);EncryptedSend(s,c,TargetBytes(5005,0));ActorBarrier(s,c,3);
    auto outfit=ActorIdBytes(0x0209,5005,38);
    Put16(outfit,8,11810);Put16(outfit,10,5000);outfit[16]=100;outfit[17]=80;
    Put32(outfit,19,1u<<24);
    EncryptedSend(s,c,outfit);
    const auto motion=std::uint8_t(0x80|(heal?94:4));
    EncryptedSend(s,c,ActorMoveBytes(5005,469900,964200,0,motion));
    EncryptedSend(s,c,ActorMoveBytes(5007,469900,964200,0,motion));
    EncryptedSend(s,c,ActorMoveBytes(5005,469900,964200,0,0));ActorBarrier(s,c,4);
    ExpectSkill(s,c,id,5005);
    SkillEffect(s,c,id,heal?5:99);
    const auto spiritMotion=std::uint8_t(0x80|SelfSkillMotionIndex(*SelfSkill(FlameSpiritSkillId),3));
    EncryptedSend(s,c,ActorMoveBytes(5007,469900,964200,0,spiritMotion));
    ActorBarrier(s,c,5);
    if(!heal){Put32(outfit,19,(1u<<22)|(1u<<24));EncryptedSend(s,c,outfit);}
    EncryptedSend(s,c,ActorMoveBytes(5005,469910,964200,120,1));
    EncryptedSend(s,c,ActorIdBytes(0x0216,5007));
    SkillPoint(s,c,7,heal?150:152);ActorBarrier(s,c,6);
    Put16(outfit,8,0);Put16(outfit,10,0);
    EncryptedSend(s,c,outfit);ActorBarrier(s,c,7);
    Put32(outfit,19,0);
    EncryptedSend(s,c,outfit);ActorBarrier(s,c,8);
    EncryptedSend(s,c,ActorIdBytes(0x0208,5005));ActorBarrier(s,c,9);
    AwaitClose(s);
}
struct ClassAttackCase {
    Scenario scenario;
    unsigned race,group,id,weapon,cost,range;
    bool projectile,arrows=false,duel=false,interrupt=false,arena=false;
};
constexpr std::array<ClassAttackCase,30> ClassAttackCases{{
    {Scenario::WarriorSwordArena,4,2,20,3000,46,1200,true,false,true,false,true},
    {Scenario::NinjaFireArena,5,2,48,2000,56,2500,true,true,true,false,true},
    {Scenario::SuraFingerArena,2,1,61,15,37,170,false,false,true,false,true},
    {Scenario::SuraDarkArena,6,2,76,15,37,1500,true,false,true,false,true},
    {Scenario::ShamanTalismanArena,3,1,91,7000,38,1800,true,false,true,false,true},
    {Scenario::SuraDarkArenaClosed,6,2,76,15,37,1500,true,false,true,true,true},
    {Scenario::SuraFingerArenaClosed,2,1,61,15,37,170,false,false,true,true,true},
    {Scenario::NinjaAmbush,1,1,31,1000,48,170,false},
    {Scenario::NinjaFireArrow,5,2,48,2000,56,2500,true,true},
    {Scenario::SuraFinger,2,1,61,15,37,170,false},
    {Scenario::SuraDispel,2,1,66,0,36,1800,true},
    {Scenario::SuraDispelDuel,6,1,66,0,36,1800,true,false,true},
    {Scenario::NinjaAmbushDuel,1,1,31,1000,48,170,false,false,true},
    {Scenario::SuraFingerDuel,2,1,61,15,37,170,false,false,true},
    {Scenario::NinjaAmbushDuelClosed,1,1,31,1000,48,170,false,false,true,true},
    {Scenario::SuraFingerDuelClosed,2,1,61,15,37,170,false,false,true,true},
    {Scenario::WarriorSwordDuel,4,2,20,3000,46,1200,true,false,true},
    {Scenario::NinjaFireDuel,5,2,48,2000,56,2500,true,true,true},
    {Scenario::SuraDarkDuel,6,2,76,15,37,1500,true,false,true},
    {Scenario::SuraSpiritDuel,2,2,80,15,46,1200,true,false,true},
    {Scenario::SuraOrbDuel,6,2,81,15,91,1500,true,false,true},
    {Scenario::ShamanTalismanDuel,3,1,91,7000,38,1800,true,false,true},
    {Scenario::ShamanLightningDuel,7,2,106,5000,37,1800,true,false,true},
    {Scenario::SuraDarkDuelClosed,6,2,76,15,37,1500,true,false,true,true},
    {Scenario::NinjaFireDuelClosed,5,2,48,2000,56,2500,true,true,true,true},
    {Scenario::SuraDark,6,2,76,15,37,1500,true},
    {Scenario::SuraSpirit,2,2,80,15,46,1200,true},
    {Scenario::SuraOrb,6,2,81,15,91,1500,true},
    {Scenario::ShamanTalisman,3,1,91,7000,38,1800,true},
    {Scenario::ShamanLightning,7,2,106,5000,37,1800,true}
}};
void ClassAttackProtocol(Socket s,ServerCipher& c,const ClassAttackCase& attack){
    const bool duel=attack.duel;
    auto mob=AddActorBytes(5002,duel?4:101,duel?6:0);
    Put32(mob,12,469300+attack.range+20);Put32(mob,16,964200);
    if(duel){Put32(mob,30,1u<<16);Put32(mob,34,0);}
    EncryptedSend(s,c,mob);
    if(duel)EncryptedSend(s,c,AdditionalBytes(5002,"Opponent",12));
    if(attack.id==FingerStrikeSkillId){
        for(unsigned vid=5003;vid<=5007;++vid){
            const bool player=duel&&(vid==5003||vid==5005);
            auto secondary=AddActorBytes(vid,player?4:101,player?6:0);
            if(player){Put32(secondary,30,0);Put32(secondary,34,0);}
            Put32(secondary,12,469430);Put32(secondary,16,964200+10*(vid-5003));
            EncryptedSend(s,c,secondary);
            if(player)EncryptedSend(s,c,AdditionalBytes(vid,"NearbyPlayer",50));
        }
        EncryptedSend(s,c,ActorIdBytes(0x0217,5007,8));
    }
    if(attack.weapon)EncryptedSend(s,c,InventorySet(274,attack.weapon));
    if(attack.arrows)EncryptedSend(s,c,InventorySet(279,8000));
    SkillPoint(s,c,7,200);SkillPoint(s,c,21,100);SkillPoint(s,c,28,1);
    ActorBarrier(s,c,1);
    InventoryCommand(s,c,("/skillup "+std::to_string(attack.id)).c_str());
    auto learned=SkillLevels(10,attack.id,1);
    learned[4+10*SpinSkillId+1]=1;
    EncryptedSend(s,c,learned);SkillPoint(s,c,28,0);
    ExpectTarget(s,c,5002);EncryptedSend(s,c,TargetBytes(5002,duel?0:80));
    ActorBarrier(s,c,2);
    const unsigned enemyX=469300+attack.range-35;
    EncryptedSend(s,c,ActorMoveBytes(5002,enemyX,964200,0,0));
    if(attack.arrows)EncryptedSend(s,c,InventoryDel(279));
    ActorBarrier(s,c,3);
    if(attack.arrows)EncryptedSend(s,c,InventorySet(279,8000));
    auto pvp=Frame(0x0414,13);
    if(duel){
        Put32(pvp,4,5002);Put32(pvp,8,9001);pvp[12]=2;
        if(attack.arena)EncryptedSend(s,c,attack.id==FingerStrikeSkillId?ArenaBytes({5002,5005}):ArenaBytes({5002}));
        else{
            EncryptedSend(s,c,pvp);
            if(attack.id==FingerStrikeSkillId){
                auto secondary=pvp;Put32(secondary,4,5005);
                EncryptedSend(s,c,secondary);
            }
        }
    }
    ActorBarrier(s,c,4);
    ExpectSkill(s,c,attack.id,5002,attack.id==DispelSkillId?enemyX:0);
    const auto castReceived=std::chrono::steady_clock::now();
    ActorBarrier(s,c,5);
    const unsigned releaseX=enemyX-20;
    if(attack.projectile)EncryptedSend(s,c,ActorMoveBytes(5002,releaseX,964200,0,0));
    SkillPoint(s,c,7,200-attack.cost);
    if(attack.interrupt){
        pvp[12]=0;
        EncryptedSend(s,c,attack.arena?ArenaBytes({}):pvp);
        ActorBarrier(s,c,6);AwaitClose(s);return;
    }
    if(attack.projectile){
        auto aim=ActorIdBytes(0x0404,5002,16);Put32(aim,8,releaseX);Put32(aim,12,964200);
        if(attack.id!=DispelSkillId)Check(EncryptedReceive(s,c,16)==aim,"targeted class projectile aim");
        auto shot=Frame(0x0403,5);shot[4]=static_cast<unsigned char>(attack.id);
        Check(EncryptedReceive(s,c,5)==shot,"targeted class projectile type");
        if(attack.id==DispelSkillId){
            const auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-castReceived).count();
            Check(elapsed>=DispelRelease-.05&&elapsed<=DispelRelease+.12,"Dispel shoots at the original left hand event");
        }
        if(attack.id==DarkStrikeSkillId){
            const auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-castReceived).count();
            Check(elapsed>=DarkStrikeRelease-.05&&elapsed<=DarkStrikeRelease+.1,"Dark Strike release follows PC event");
        }
        if(attack.id==FlyingTalismanSkillId){
            const auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-castReceived).count();
            Check(elapsed>=FlyingTalismanRelease[0]-.05&&elapsed<=FlyingTalismanRelease[0]+.12,
                  "Flying Talisman release follows the original right finger event");
        }
        if(attack.id==LightningShotSkillId){
            const auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-castReceived).count();
            Check(elapsed>=LightningShotRelease[0]-.05&&elapsed<=LightningShotRelease[0]+.12,
                  "Lightning Shot release follows the original right finger event");
        }
        if(attack.id==FireArrowSkillId){
            const auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-castReceived).count();
            Check(elapsed>=FireArrowRelease-.05&&elapsed<=FireArrowRelease+.12,
                  "Fire Arrow release follows the original equip_right event");
        }
        if(attack.id==SpiritStrikeSkillId||attack.id==DarkOrbSkillId){
            const auto release=attack.id==SpiritStrikeSkillId?SpiritStrikeRelease:DarkOrbRelease;
            const auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-castReceived).count();
            Check(elapsed>=release-.05&&elapsed<=release+.12,"Black Magic shot follows its original release event");
        }
    }else if(attack.id==FingerStrikeSkillId){
        const std::array<unsigned,4> victims=duel?std::array<unsigned,4>{5002,5004,5005,5006}:
            std::array<unsigned,4>{5003,5002,5004,5005};
        for(unsigned vid:victims){
            auto hit=Frame(0x0401,11);hit[4]=static_cast<unsigned char>(attack.id);Put32(hit,5,vid);
            Check(EncryptedReceive(s,c,11)==hit,"Finger Strike sends four distinct contacted targets");
            const double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-castReceived).count();
            Check(elapsed>=FingerStrikeImpact[0]-.05&&elapsed<=FingerStrikeImpact[0]+FingerStrikeHitWindow+.1,
                  "Each Finger Strike hit arrives inside the original window");
            if(vid!=5002){
                auto secondaryDamage=ActorIdBytes(0x0410,vid,13);secondaryDamage[8]=1;Put32(secondaryDamage,9,100);
                EncryptedSend(s,c,secondaryDamage);
            }
        }
    }else{
        auto hit=Frame(0x0401,11);hit[4]=static_cast<unsigned char>(attack.id);Put32(hit,5,5002);
        Check(EncryptedReceive(s,c,11)==hit,"single typed class attack to selected enemy");
    }
    auto damage=ActorIdBytes(0x0410,5002,13);damage[8]=1;Put32(damage,9,150);
    EncryptedSend(s,c,damage);EncryptedSend(s,c,TargetBytes(5002,duel?0:55));
    if(attack.id==DispelSkillId){
        auto outfit=ActorIdBytes(0x0209,5002,38);
        Put32(outfit,23,1);
        EncryptedSend(s,c,outfit);
    }
    if(duel&&attack.id==DispelSkillId){
        auto apply=ActorIdBytes(0x0a20,DispelSkillId,25);
        Put32(apply,13,DispelAffectFlag);Put32(apply,17,12);
        EncryptedSend(s,c,apply);
    }
    if(duel){pvp[12]=0;EncryptedSend(s,c,attack.arena?ArenaBytes({}):pvp);}
    if(attack.arrows)EncryptedSend(s,c,InventoryDel(279));
    ActorBarrier(s,c,6);
    if(attack.id==DispelSkillId){
        EncryptedSend(s,c,ActorIdBytes(0x0209,5002,38));
        if(duel)EncryptedSend(s,c,ActorIdBytes(0x0a21,DispelSkillId,9));
        ActorBarrier(s,c,7);
    }
    AwaitClose(s);
}
struct DuelAreaCase {Scenario scenario;unsigned skill,race,group;bool interrupt=false,arena=false;};
constexpr std::array<DuelAreaCase,13> DuelAreaCases{{
    {Scenario::ArenaSpin,2,4,1,false,true},{Scenario::ArenaSwirl,62,2,1,false,true},
    {Scenario::ArenaFlame,77,6,2,false,true},{Scenario::ArenaSpinClosed,2,4,1,true,true},
    {Scenario::DuelSpin,2,4,1},{Scenario::DuelPulse,16,0,2},{Scenario::DuelStrike,17,4,2},
    {Scenario::DuelStomp,18,0,2},{Scenario::DuelSwirl,62,2,1},{Scenario::DuelFlame,77,6,2},
    {Scenario::DuelSpinClosed,2,4,1,true},{Scenario::DuelPulseClosed,16,0,2,true},
    {Scenario::DuelStrikeClosed,17,4,2,true}
}};
void DuelAreaProtocol(Socket s,ServerCipher& c,const DuelAreaCase& entry){
    const auto& rule=*OffensiveSkillRule(entry.skill);
    const bool self=rule.delivery==OffensiveDelivery::SelfArea;
    const unsigned distance=entry.skill==16?250:entry.skill==17?580:100;
    for(unsigned i=0;i<2;++i){
        auto actor=AddActorBytes(5002+i,4,6);
        Put32(actor,12,469300+distance);Put32(actor,16,964200);
        Put32(actor,30,0);Put32(actor,34,0);
        EncryptedSend(s,c,actor);
        auto extra=AdditionalBytes(5002+i,i?"NeutralPlayer":"DuelOpponent",50);Put32(extra,93,0);
        EncryptedSend(s,c,extra);
    }
    if(!self)EncryptedSend(s,c,InventorySet(274,3000));
    EncryptedSend(s,c,SkillLevels(10,entry.skill,1));
    SkillPoint(s,c,7,1000);SkillPoint(s,c,21,100);
    ActorBarrier(s,c,1);
    ExpectTarget(s,c,5002);EncryptedSend(s,c,TargetBytes(5002,0));
    auto pvp=Frame(0x0414,13);Put32(pvp,4,5002);Put32(pvp,8,9001);pvp[12]=2;
    EncryptedSend(s,c,entry.arena?ArenaBytes({5002}):pvp);ActorBarrier(s,c,2);
    const auto motion=EncryptedReceive(s,c,19);
    Check(motion[4]==(0x80|rule.motionIndex)&&Get32(motion,7)==469300&&Get32(motion,11)==964200,
          "Area duel preserves the original stationary motion");
    const auto started=std::chrono::steady_clock::now();
    const auto use=EncryptedReceive(s,c,12);
    Check(use[0]==2&&use[1]==4&&Get32(use,4)==entry.skill&&Get32(use,8)==(self?0:5002),
          "Area duel preserves the original use target");
    if(entry.skill==StompSkillId)
        Check(std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count()>=StompImpact-.05,
              "Tocon releases at its original footstrike event");
    SkillPoint(s,c,7,1000-OffensiveMana(rule,1));
    if(entry.interrupt){pvp[12]=0;EncryptedSend(s,c,entry.arena?ArenaBytes({}):pvp);}
    ActorBarrier(s,c,3);
    if(entry.interrupt){AwaitClose(s);return;}
    if(!self){
        auto hit=Frame(0x0401,11);hit[4]=entry.skill;Put32(hit,5,5002);
        Check(EncryptedReceive(s,c,11)==hit,"Area hits the duel rival and excludes the neutral player");
        const auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count();
        Check(elapsed>=rule.FirstImpact()-.05&&elapsed<=rule.LastImpactEnd()+.1,"Original area impact window");
    }
    auto damage=ActorIdBytes(0x0410,5002,13);damage[8]=1;Put32(damage,9,120);
    EncryptedSend(s,c,damage);ActorBarrier(s,c,4);
    pvp[12]=0;EncryptedSend(s,c,entry.arena?ArenaBytes({}):pvp);ActorBarrier(s,c,5);
    AwaitClose(s);
}
void ExpectDuelBowMotion(Socket s,ServerCipher& c){
    const auto motion=EncryptedReceive(s,c,19);
    Check(motion[0]==1&&motion[1]==3&&motion[4]==3&&motion[5]==14&&motion[6]==18,"Bow attack motion before release");
}
void DuelProtocol(Socket s,ServerCipher& c,bool bow){
    auto player=AddActorBytes(5002,2,6);
    Put32(player,12,469450);Put32(player,16,964200);
    Put32(player,30,0);Put32(player,34,0);
    EncryptedSend(s,c,player);
    auto additional=AdditionalBytes(5002,"DuelOpponent",50);Put32(additional,93,0);
    EncryptedSend(s,c,additional);
    EncryptedSend(s,c,InventorySet(274,bow?2000:15));
    SkillPoint(s,c,17,100);
    if(bow){
        EncryptedSend(s,c,InventorySet(279,8000));
        SkillPoint(s,c,7,100);
    }
    ActorBarrier(s,c,1);
    ExpectTarget(s,c,5002);EncryptedSend(s,c,TargetBytes(5002,0));
    ActorBarrier(s,c,2);
    InventoryCommand(s,c,"/pvp 5002");
    auto duel=Frame(0x0414,13);
    Put32(duel,4,9001);Put32(duel,8,5002);duel[12]=1;
    EncryptedSend(s,c,duel);ActorBarrier(s,c,3);
    Put32(duel,4,5002);Put32(duel,8,9001);
    EncryptedSend(s,c,duel);ActorBarrier(s,c,4);
    InventoryCommand(s,c,"/pvp 5002");
    duel[12]=2;EncryptedSend(s,c,duel);ActorBarrier(s,c,5);
    const auto receiveHit=[&](){
        if(bow){
            const auto aim=EncryptedReceive(s,c,16);
            Check(aim[0]==4&&aim[1]==4&&Get32(aim,4)==5002,"Duel bow aim preserves the rival VID");
            ExpectDuelBowMotion(s,c);
            Check(EncryptedReceive(s,c,5)==Bytes({3,4,5,0,0}),"Duel basic bow uses the original SHOOT packet");
        }else{
            auto hit=Frame(0x0401,11);Put32(hit,5,5002);
            Check(EncryptedReceive(s,c,11)==hit,"Duel uses the original basic melee hit");
        }
    };
    receiveHit();
    auto damage=ActorIdBytes(0x0410,5002,13);damage[8]=1;Put32(damage,9,120);
    EncryptedSend(s,c,damage);
    duel[12]=3;EncryptedSend(s,c,duel);ActorBarrier(s,c,6);
    InventoryCommand(s,c,"/pvp 5002");
    duel[12]=2;EncryptedSend(s,c,duel);ActorBarrier(s,c,7);
    if(!bow){
        const auto combo=EncryptedReceive(s,c,19);
        Check(combo[0]==1&&combo[1]==3&&combo[4]==3&&combo[5]==14,"Duel preserves the original first combo motion");
    }
    receiveHit();
    duel[12]=0;EncryptedSend(s,c,duel);ActorBarrier(s,c,8);
    AwaitClose(s);
}
struct DuelVisibilityCase { unsigned mode;bool incoming;DuelState state; };
constexpr std::array<DuelVisibilityCase,8> DuelVisibilityCases{{
    {1,true,DuelState::Challenge},{1,false,DuelState::Requested},
    {2,true,DuelState::Fighting},{2,false,DuelState::Fighting},
    {3,true,DuelState::Revenge},{3,false,DuelState::Requested},
    {0,true,DuelState::None},{0,false,DuelState::None}
}};
void DuelVisibilityProtocol(Socket s,ServerCipher& c){
    const auto spawn=[&](std::uint32_t vid,bool legacy=false){
        auto player=AddActorBytes(vid,2,6,legacy);
        Put32(player,legacy?77:12,469450);Put32(player,legacy?81:16,964200);
        Put32(player,legacy?103:30,0);Put32(player,legacy?107:34,0);
        if(legacy){player[111]=2;Put32(player,119,0);}
        EncryptedSend(s,c,player);
        if(!legacy){auto extra=AdditionalBytes(vid,"DuelReappearing",50);Put32(extra,93,0);EncryptedSend(s,c,extra);}
    };
    const auto pvp=[&](unsigned mode,bool incoming,std::uint32_t vid=5002){
        auto duel=Frame(0x0414,13);Put32(duel,4,incoming?vid:9001);Put32(duel,8,incoming?9001:vid);duel[12]=mode;
        EncryptedSend(s,c,duel);
    };
    spawn(5003); // A reused GameClient must not inherit the previous session's key.
    EncryptedSend(s,c,InventorySet(274,15));SkillPoint(s,c,17,100);
    unsigned stage=0;
    for(unsigned i=0;i<DuelVisibilityCases.size();++i){
        const auto& entry=DuelVisibilityCases[i];
        EncryptedSend(s,c,ActorIdBytes(0x0208,5002));
        pvp(entry.mode,entry.incoming);
        pvp(4,true); // Unknown modes do not overwrite an authoritative state.
        auto foreign=Frame(0x0414,13);Put32(foreign,4,6001);Put32(foreign,8,5002);foreign[12]=2;
        EncryptedSend(s,c,foreign);ActorBarrier(s,c,++stage);
        spawn(5002);ActorBarrier(s,c,++stage);
        ExpectTarget(s,c,5002);EncryptedSend(s,c,TargetBytes(5002,0));ActorBarrier(s,c,++stage);
        if(i==2){
            auto hit=Frame(0x0401,11);Put32(hit,5,5002);
            Check(EncryptedReceive(s,c,11)==hit,"Reappearing duel rival receives the original melee packet");
        }
        spawn(5002,true);ActorBarrier(s,c,++stage);
        EncryptedSend(s,c,ActorIdBytes(0x0208,5002));ActorBarrier(s,c,++stage);
        spawn(5002);ActorBarrier(s,c,++stage);
        EncryptedSend(s,c,ActorIdBytes(0x0208,5002));pvp(0,true);
        spawn(5002,true);ActorBarrier(s,c,++stage);
    }
    // Guild list can arrive before INFO and before the rival is visible.
    auto wars=Frame(0x0730,21);wars[4]=17;Put32(wars,5,77);Put32(wars,9,99);
    Put32(wars,13,88);Put32(wars,17,55);EncryptedSend(s,c,wars);
    spawn(5002);ActorBarrier(s,c,++stage);
    ExpectTarget(s,c,5002);EncryptedSend(s,c,TargetBytes(5002,0));ActorBarrier(s,c,++stage);
    auto guild=Frame(0x0730,40);guild[4]=8;Put16(guild,7,40);Put32(guild,9,55);
    Put32(guild,13,101);guild[21]=8;guild[22]='G';EncryptedSend(s,c,guild);ActorBarrier(s,c,++stage);
    auto hit=Frame(0x0401,11);Put32(hit,5,5002);
    Check(EncryptedReceive(s,c,11)==hit,"Guild war sends the normal attack");
    auto update=ActorIdBytes(0x0209,5002,38);Put32(update,27,55);EncryptedSend(s,c,update);ActorBarrier(s,c,++stage);
    Put32(update,27,88);EncryptedSend(s,c,update);ActorBarrier(s,c,++stage);
    auto malformed=Frame(0x0730,14);malformed[4]=18;Put32(malformed,5,55);Put32(malformed,9,88);
    EncryptedSend(s,c,malformed);ActorBarrier(s,c,++stage);
    auto endWar=Frame(0x0730,13);endWar[4]=18;Put32(endWar,5,55);Put32(endWar,9,88);
    EncryptedSend(s,c,endWar);ActorBarrier(s,c,++stage);
    EncryptedSend(s,c,wars);pvp(2,true);EncryptedSend(s,c,endWar);ActorBarrier(s,c,++stage);
    pvp(0,true);ActorBarrier(s,c,++stage);
    // A killer of the own empire and a raider of another one, without duel or war.
    auto stranger=AdditionalBytes(5002,"Raider",25);Put32(stranger,82,0);Put32(stranger,93,0);EncryptedSend(s,c,stranger);
    auto mark=ActorIdBytes(0x0209,5002,38);mark[18]=1u<<3;EncryptedSend(s,c,mark);ActorBarrier(s,c,++stage);
    mark[18]=0;EncryptedSend(s,c,mark);ActorBarrier(s,c,++stage);
    stranger[81]=3;EncryptedSend(s,c,stranger);ActorBarrier(s,c,++stage);
    auto defence=Frame(0x0401,11);Put32(defence,5,5002);
    Check(EncryptedReceive(s,c,11)==defence,"A player can strike back at a raider of another empire");
    // Cache a fight while its opponent is absent, then close the world.
    pvp(2,true,5003);EncryptedSend(s,c,ActorIdBytes(0x0208,5003));ActorBarrier(s,c,++stage);
    AwaitClose(s);
}
void ArenaProtocol(Socket s,ServerCipher& c,bool bow){
    const auto spawn=[&](std::uint32_t vid){
        auto player=AddActorBytes(vid,2,6);Put32(player,12,469450);Put32(player,16,964200);
        Put32(player,30,0);Put32(player,34,0);EncryptedSend(s,c,player);
        auto extra=AdditionalBytes(vid,"ArenaPlayer",50);Put32(extra,93,0);EncryptedSend(s,c,extra);
    };
    spawn(5002);spawn(5003);
    EncryptedSend(s,c,InventorySet(274,bow?2000:15));SkillPoint(s,c,17,100);
    if(bow){EncryptedSend(s,c,InventorySet(279,8000));SkillPoint(s,c,7,100);}
    auto pvp=Frame(0x0414,13);Put32(pvp,4,5003);Put32(pvp,8,9001);pvp[12]=2;
    EncryptedSend(s,c,pvp);ActorBarrier(s,c,1);
    ExpectTarget(s,c,5002);EncryptedSend(s,c,TargetBytes(5002,0));ActorBarrier(s,c,2);
    EncryptedSend(s,c,ArenaBytes({}));ActorBarrier(s,c,3);
    Put32(pvp,4,5002);EncryptedSend(s,c,pvp);ActorBarrier(s,c,4);
    EncryptedSend(s,c,ArenaBytes({5002}));ActorBarrier(s,c,5);
    if(bow){
        const auto aim=EncryptedReceive(s,c,16);
        Check(aim[0]==4&&aim[1]==4&&Get32(aim,4)==5002,"Arena basic bow targets the assigned rival");
        ExpectDuelBowMotion(s,c);
        Check(EncryptedReceive(s,c,5)==Bytes({3,4,5,0,0}),"Arena basic bow uses original SHOOT");
    }else{
        auto hit=Frame(0x0401,11);Put32(hit,5,5002);
        Check(EncryptedReceive(s,c,11)==hit,"Arena sword uses the original melee packet");
    }
    pvp[12]=0;EncryptedSend(s,c,pvp);ActorBarrier(s,c,6);
    EncryptedSend(s,c,ActorIdBytes(0x0208,5002));ActorBarrier(s,c,7);
    spawn(5002);ActorBarrier(s,c,8);
    // PC appends the keys even when their actors have not appeared yet.
    EncryptedSend(s,c,ArenaBytes({5004,5004}));spawn(5004);ActorBarrier(s,c,9);
    EncryptedSend(s,c,ArenaBytes({}));ActorBarrier(s,c,10);
    EncryptedSend(s,c,ArenaBytes({5003}));ActorBarrier(s,c,11);
    AwaitClose(s);
}
void SkillCooldownResetProtocol(Socket s,ServerCipher& c,unsigned id){
    const auto* self=SelfSkill(id);const auto* attack=OffensiveSkillRule(id);
    const unsigned job=self?self->job:attack->job;
    auto mob=AddActorBytes(5002,101,0);Put32(mob,12,469450);Put32(mob,16,964200);
    EncryptedSend(s,c,mob);
    EncryptedSend(s,c,InventorySet(274,attack&&attack->arrows?2000:job==1?1000:job==3?7000:15));
    if(attack&&attack->arrows)EncryptedSend(s,c,InventorySet(279,8000,20));
    EncryptedSend(s,c,SkillLevels(10,id,1));SkillPoint(s,c,7,10000);SkillPoint(s,c,21,100);
    ActorBarrier(s,c,1);
    ExpectTarget(s,c,5002);EncryptedSend(s,c,TargetBytes(5002,80));ActorBarrier(s,c,2);
    const auto receive=[&](){
        if(id==DarkAuraSkillId){
            const auto fly=EncryptedReceive(s,c,16);
            Check(Get32(fly,4)==0&&Get32(fly,8)==469300&&Get32(fly,12)==955400,"Reset fixture preserves original ground aim");
            const auto motion=EncryptedReceive(s,c,19);
            Check(motion[4]==(0x80|23)&&motion[6]==18,"Reset fixture preserves Dark Aura's PC motion");
            InventoryCommand(s,c,"/aim 83 469300 964600");
        }else ExpectSkill(s,c,id,self?(self->explicitSelfTarget?9001:0):
            attack->delivery==OffensiveDelivery::SelfArea?0:5002,AimsAtCast(id)?469450:0);
    };
    receive();
    if(self){
        SkillPoint(s,c,7,10000-SkillMana(*self,1));
        if(!self->instant)SkillEffect(s,c,id,self->point);
    }
    ActorBarrier(s,c,3);
    for(const unsigned unknown:{0u,255u})EncryptedSend(s,c,Bytes({0x1c,2,5,0,static_cast<unsigned char>(unknown)}));
    const unsigned slot=(id-1)%15+1;
    if(slot!=id)EncryptedSend(s,c,Bytes({0x1c,2,5,0,static_cast<unsigned char>(slot)}));
    ActorBarrier(s,c,4);
    const Bytes reset{0x1c,2,5,0,static_cast<unsigned char>(id)};
    EncryptedSend(s,c,reset);EncryptedSend(s,c,reset);ActorBarrier(s,c,5);
    if(id==FireArrowSkillId||id==DarkStrikeSkillId||id==FlyingTalismanSkillId)receive();
    ActorBarrier(s,c,6);AwaitClose(s);
}
void SkillRangeProtocol(Socket s,ServerCipher& c,Scenario scenario,unsigned id){
    const auto* self=SelfSkill(id);const auto* attack=OffensiveSkillRule(id);
    const bool ally=scenario==Scenario::SkillRangeAlly,huge=scenario==Scenario::SkillRangeHuge,lost=scenario==Scenario::SkillRangeLost;
    const unsigned base=self?self->allyRange:unsigned(attack->castRange);
    const unsigned edge=base+200+(huge?200:0);
    if(id==DragonShotSkillId){
        for(unsigned vid=5003;vid<=5012;++vid){
            auto mob=AddActorBytes(vid,101,0);
            Put32(mob,12,469300+(vid<5007?200:600));Put32(mob,16,964200);
            Put32(mob,30,0);Put32(mob,34,0);EncryptedSend(s,c,mob);
        }
    }
    auto victim=AddActorBytes(5002,ally?3:huge?2493:101,ally?6:0);
    Put32(victim,12,469300+base+10);Put32(victim,16,964200);Put32(victim,30,0);Put32(victim,34,0);
    EncryptedSend(s,c,victim);
    if(ally){auto extra=AdditionalBytes(5002,"RangeAlly",50);Put32(extra,93,0);EncryptedSend(s,c,extra);}
    const unsigned job=self?self->job:attack->job;
    EncryptedSend(s,c,InventorySet(274,attack&&attack->arrows?2000:job==1?1000:job==3?7000:15));
    if(attack&&attack->arrows)EncryptedSend(s,c,InventorySet(279,8000,20));
    EncryptedSend(s,c,SkillLevels(10,id,1));SkillPoint(s,c,7,1000);SkillPoint(s,c,21,100);
    if(id==ArrowShowerSkillId&&!huge){
        for(unsigned vid=5100;vid<=5103;++vid){
            auto mob=AddActorBytes(vid,101,0);
            Put32(mob,12,469300+(vid==5100?600:vid==5101?300:100));
            Put32(mob,16,964200+(vid==5102?500:0));Put32(mob,30,0);Put32(mob,34,0);
            EncryptedSend(s,c,mob);
        }
    }
    ActorBarrier(s,c,1);
    ExpectTarget(s,c,5002);EncryptedSend(s,c,TargetBytes(5002,ally?0:80));ActorBarrier(s,c,2);
    SkillPoint(s,c,34,2);ActorBarrier(s,c,3);
    EncryptedSend(s,c,ActorMoveBytes(5002,469300+edge,964200,0,0));ActorBarrier(s,c,4);
    EncryptedSend(s,c,ActorMoveBytes(5002,469300+edge-1,964200,0,0));
    if(id==LightningCallSkillId||id==LightningClawSkillId){
        for(unsigned i=0;i<8;++i){
            const unsigned vid=5400+i;
            auto remote=AddActorBytes(vid,i%2?3:7,6);
            Put32(remote,30,0);Put32(remote,34,0);EncryptedSend(s,c,remote);
            EncryptedSend(s,c,AdditionalBytes(vid,"Thunder",50));
            const auto motion=ActorMoveBytes(vid,469800,964200,0,0x80|((id==LightningCallSkillId?17:18)+25*(i%4)));
            auto aim=ActorIdBytes(0x0411,vid,20);
            Put32(aim,8,5002);Put32(aim,12,469300+edge-1);Put32(aim,16,964200);
            EncryptedSend(s,c,i<4?aim:motion);
            EncryptedSend(s,c,i<4?motion:aim);
        }
    }
    if(id==PoisonArrowSkillId){
        for(unsigned i=0;i<8;++i){
            const unsigned vid=5300+i;
            auto ninja=AddActorBytes(vid,i<4?1:5,6);
            Put32(ninja,30,0);Put32(ninja,34,0);EncryptedSend(s,c,ninja);
            auto info=AdditionalBytes(vid,"NinjaPoison",50);Put32(info,93,0);EncryptedSend(s,c,info);
            EncryptedSend(s,c,ActorMoveBytes(vid,469800,964200,0,0x80|(20+25*(i%4))));
            auto aim=ActorIdBytes(0x0411,vid,20);
            Put32(aim,8,5002);Put32(aim,12,469300+edge-1);Put32(aim,16,964200);
            EncryptedSend(s,c,aim);
            if(lost)EncryptedSend(s,c,ActorMoveBytes(vid,469700,964200,300,1));
        }
    }
    if(id==ArrowShowerSkillId&&!huge){
        for(unsigned vid:{5200u,5201u}){
            auto ninja=AddActorBytes(vid,1,6);
            Put32(ninja,30,0);Put32(ninja,34,0);EncryptedSend(s,c,ninja);
            auto info=AdditionalBytes(vid,"NinjaFan",50);Put32(info,93,0);EncryptedSend(s,c,info);
            const auto announce=[&](unsigned header,unsigned target){
                auto packet=ActorIdBytes(header,vid,20);Put32(packet,8,target);
                Put32(packet,12,469600);Put32(packet,16,964200);EncryptedSend(s,c,packet);
            };
            auto motion=ActorMoveBytes(vid,469300,964200,0,0x80|17);
            if(vid==5200)EncryptedSend(s,c,motion);
            announce(0x0412,5101);announce(0x0412,5101);announce(0x0411,5002);
            if(vid==5201)EncryptedSend(s,c,motion);
            announce(0x0412,0);announce(0x0412,5002);
        }
    }
    ActorBarrier(s,c,5);
    ExpectSkill(s,c,id,5002,AimsAtCast(id)?469300+edge-1:0);
    SkillPoint(s,c,7,1000-(self?SkillMana(*self,1):OffensiveMana(*attack,1)));
    if(lost)SkillPoint(s,c,34,0);
    ActorBarrier(s,c,6);
    if(id==LightningCallSkillId){
        auto damage=ActorIdBytes(0x0410,5002,13);damage[8]=1;Put32(damage,9,120);
        EncryptedSend(s,c,damage);
        std::this_thread::sleep_for(std::chrono::milliseconds(600));
    }
    if(id==DragonShotSkillId&&!lost){
        auto aim=ActorIdBytes(0x0404,5002,16);
        Put32(aim,8,469300+edge-1);Put32(aim,12,964200);
        Check(EncryptedReceive(s,c,16)==aim,"Dragon Shot primary aim");
        auto shot=Frame(0x0403,5);shot[4]=id;
        Check(EncryptedReceive(s,c,5)==shot,"Single Dragon Shot launch");
        for(unsigned vid=5002;vid<=5011;++vid){
            auto hit=Frame(0x0401,11);hit[4]=id;Put32(hit,5,vid);
            Check(EncryptedReceive(s,c,11)==hit,"Dragon Shot contacts in two waves");
        }
    }
    if(attack&&!lost&&attack->delivery==OffensiveDelivery::Projectile){
        if(!AimsAtCast(id)){auto aim=ActorIdBytes(0x0404,5002,16);Put32(aim,8,469300+edge-1);Put32(aim,12,964200);
            Check(EncryptedReceive(s,c,16)==aim,"Bonus range projectile preserves target coordinates");}
        if(id==ArrowShowerSkillId){
            const auto extra=EncryptedReceive(s,c,16);
            Check(extra[0]==5&&extra[1]==4&&Get32(extra,4)==(huge?0u:5101u),"Closest visible enemy or empty position");
            if(!huge)Check(Get32(extra,8)==469600&&Get32(extra,12)==964200,"Additional fly target coordinates");
        }
        auto shot=Frame(0x0403,5);shot[4]=id;for(unsigned i=0;i<(id==RepeatedShotSkillId?2u:1u);++i)
            Check(EncryptedReceive(s,c,5)==shot,"Bonus range launches the original skill projectile");
        auto damage=ActorIdBytes(0x0410,5002,13);damage[8]=1;Put32(damage,9,120);EncryptedSend(s,c,damage);
    }
    if(id==LightningClawSkillId&&!lost){
        const auto jump=[&](unsigned from,unsigned to){
            auto fly=Frame(0x0413,13);fly[4]=14;Put32(fly,5,from);Put32(fly,9,to);EncryptedSend(s,c,fly);
        };
        jump(5002,5002);jump(5002,99999);jump(0,5002);
        jump(5002,5400);jump(5400,9001);
    }
    if(lost)std::this_thread::sleep_for(std::chrono::milliseconds(2100));
    ActorBarrier(s,c,7);
    SkillPoint(s,c,34,0);ActorBarrier(s,c,8);AwaitClose(s);
}
void AmbushContactProtocol(Socket s,ServerCipher& c,Scenario scenario,unsigned grade){
    const bool duel=scenario==Scenario::AmbushContactDuel,expired=scenario==Scenario::AmbushContactExpired;
    for(unsigned vid=5002;vid<=5011;++vid){
        const bool player=vid==5010||(duel&&(vid==5002||vid==5003));
        auto actor=AddActorBytes(vid,player?4:101,player?6:0);
        Put32(actor,12,469430);Put32(actor,16,964200);Put32(actor,30,0);Put32(actor,34,0);
        EncryptedSend(s,c,actor);
        if(player){auto extra=AdditionalBytes(vid,"AmbushRival",50);Put32(extra,93,0);EncryptedSend(s,c,extra);}
    }
    EncryptedSend(s,c,ActorIdBytes(0x0217,5011));
    EncryptedSend(s,c,InventorySet(274,1000));
    const unsigned level=grade==0?1:grade==1?20:grade==2?30:40;
    auto skills=SkillLevels(10,AmbushSkillId,level);skills[4+10*AmbushSkillId]=grade;
    EncryptedSend(s,c,skills);SkillPoint(s,c,7,1000);SkillPoint(s,c,21,100);
    if(duel){for(const auto vid:{5002u,5003u}){auto pvp=Frame(0x0414,13);Put32(pvp,4,vid);Put32(pvp,8,9001);pvp[12]=2;EncryptedSend(s,c,pvp);}}
    ActorBarrier(s,c,1);
    ExpectTarget(s,c,5002);EncryptedSend(s,c,TargetBytes(5002,duel?0:80));ActorBarrier(s,c,2);
    const auto motion=EncryptedReceive(s,c,19);
    Check(motion[4]==(0x80|(1+grade*25))&&motion[6]==18,"Ambush retains the PC motion index and grade");
    auto use=Frame(0x0402,12);Put32(use,4,AmbushSkillId);Put32(use,8,5002);
    Check(EncryptedReceive(s,c,12)==use,"Ambush use preserves the primary target");
    const auto started=std::chrono::steady_clock::now();
    SkillPoint(s,c,7,1000-OffensiveMana(*OffensiveSkillRule(AmbushSkillId),level));ActorBarrier(s,c,3);
    if(expired){ActorBarrier(s,c,4);AwaitClose(s);return;}
    for(unsigned i=0;i<(duel?1u:AmbushMaxVictims);++i){
        auto hit=Frame(0x0401,11);hit[4]=AmbushSkillId;Put32(hit,5,5002+i);
        Check(EncryptedReceive(s,c,11)==hit,"Ambush contacts send one typed hit per permitted victim");
        const auto seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count();
        Check(seconds>=AmbushImpact-.05&&seconds<=AmbushImpact+AmbushHitWindow+.1,"Ambush packets stay inside the original PC contact event");
    }
    auto damage=ActorIdBytes(0x0410,5002,13);damage[8]=1;Put32(damage,9,120);EncryptedSend(s,c,damage);
    ActorBarrier(s,c,4);AwaitClose(s);
}
void WorldProtocol(Socket socket,ServerCipher& cipher,Scenario scenario,std::uint16_t transferPort=0,const SupportRoutingCase* supportRouting=nullptr,unsigned cooldownSkill=0){
    auto select=EncryptedReceive(socket,cipher,5);Check(select==Bytes({3,2,5,0,0}),"CHARACTER_SELECT frame and slot");
    TPacketGCPhase phase{GC::PHASE,sizeof(phase),4};
    if(scenario!=Scenario::MainOrder)EncryptedSend(socket,cipher,Encode(phase));
    Bytes main(118,0);Put16(main,0,0x0210);Put16(main,2,118);Put32(main,4,9001);Put16(main,8,4);
    std::memcpy(main.data()+10,"GuerreroA",9);Put32(main,104,469300);Put32(main,108,964200);Put32(main,112,75);main[116]=2;main[117]=1;
    const auto buff=std::find_if(ClassBuffCases.begin(),ClassBuffCases.end(),
        [scenario](const auto& entry){return entry.scenario==scenario;});
    if(buff!=ClassBuffCases.end()){Put16(main,8,buff->race);main[117]=buff->group;}
    const auto attack=std::find_if(ClassAttackCases.begin(),ClassAttackCases.end(),
        [scenario](const auto& entry){return entry.scenario==scenario;});
    if(attack!=ClassAttackCases.end()){Put16(main,8,attack->race);main[117]=attack->group;}
    const auto area=std::find_if(DuelAreaCases.begin(),DuelAreaCases.end(),
        [scenario](const auto& entry){return entry.scenario==scenario;});
    if(area!=DuelAreaCases.end()){Put16(main,8,area->race);main[117]=area->group;}
    if(scenario==Scenario::DuelSura||scenario==Scenario::ArenaSura)Put16(main,8,2);
    if(scenario==Scenario::DuelBow||scenario==Scenario::ArenaBow)Put16(main,8,1);
    if(scenario==Scenario::SuraFlameStrike||scenario==Scenario::SuraDarkSummon||scenario==Scenario::SuraDarkAura){
        Put16(main,8,6);main[117]=2;
    }
    if(scenario==Scenario::SuraWeaponCombo)Put16(main,8,2);
    if(scenario==Scenario::NinjaSwordCombo)Put16(main,8,1);
    if(scenario==Scenario::NinjaSwordComboMale)Put16(main,8,5);
    if(scenario==Scenario::NinjaDaggerCombo)Put16(main,8,1);
    if(scenario==Scenario::NinjaDaggerComboMale)Put16(main,8,5);
    if(scenario==Scenario::ShamanDragonRoar){Put16(main,8,3);main[117]=1;}
    if(scenario==Scenario::SuraDragonSwirl)Put16(main,8,2);
    if(scenario==Scenario::SuraMagicCombo){Put16(main,8,6);main[117]=2;}
    if(scenario==Scenario::SupportRouting){
        Check(supportRouting&&SelfSkill(supportRouting->skill),"Support routing fixture configuration");
        Put16(main,8,supportRouting->skill%2?3:7);main[117]=SelfSkill(supportRouting->skill)->group;
    }
    if(scenario==Scenario::SkillCooldownReset||scenario==Scenario::SkillRange||scenario==Scenario::SkillRangeHuge||scenario==Scenario::SkillRangeLost||scenario==Scenario::SkillRangeAlly){
        const auto* self=SelfSkill(cooldownSkill);const auto* attack=OffensiveSkillRule(cooldownSkill);
        Check(self||attack,"Cooldown reset fixture skill");
        Put16(main,8,(self?self->job:attack->job)+(cooldownSkill%2?4:0));main[117]=self?self->group:attack->group;
    }
    if(scenario==Scenario::AmbushContact||scenario==Scenario::AmbushContactDuel||scenario==Scenario::AmbushContactExpired){
        Put16(main,8,cooldownSkill%2?5:1);main[117]=1;
    }
    const bool heal=scenario==Scenario::ShamanHeal||scenario==Scenario::ShamanHealFull;
    const bool ally=scenario==Scenario::ShamanAllyBuff||scenario==Scenario::ShamanAllyHeal;
    if(heal||ally){Put16(main,8,7);main[117]=scenario==Scenario::ShamanAllyBuff?1:2;}
    if(scenario==Scenario::NinjaBow||scenario==Scenario::NinjaBowFast||scenario==Scenario::NinjaBowCancel)Put16(main,8,1);
    if(scenario==Scenario::NinjaBowMale||scenario==Scenario::NinjaBowMaleFast)Put16(main,8,5);
    if(scenario==Scenario::FreeCombo||scenario==Scenario::AssistedFreeCombo||scenario==Scenario::AcquireFreeCombo){
        std::memcpy(main.data()+75,"enter_the_east.mp3",18);
        Put32(main,100,0x3e800000); // 0.25 as an IEEE-754 float.
    }
    if(scenario==Scenario::TransferDestination||scenario==Scenario::QuestPortalDestination){Put32(main,4,9003);Put32(main,104,88000);Put32(main,108,160000);}
    if(scenario==Scenario::MainLength){main.resize(4);Put16(main,2,117);EncryptedSend(socket,cipher,main);return;}
    if(scenario==Scenario::MainTruncated){main.resize(35);EncryptedSend(socket,cipher,main);return;}
    EncryptedSend(socket,cipher,main);if(scenario==Scenario::MainOrder)return;
    Bytes points(1024,0);Put16(points,0,0x0214);Put16(points,2,1024);Put32(points,8,1000);Put32(points,24,50000);Put32(points,28,60000);
    if(scenario==Scenario::Attributes){
        for(auto point:TestAttributePoints)Put32(points,4+4*point,20);
        Put32(points,4+4*13,255); // An effective total above the base cap is legitimate.
        Put32(points,4+4*26,4);
    }
    EncryptedSend(socket,cipher,points);
    auto version=EncryptedReceive(socket,cipher,70);Check(version[0]==13 && version[1]==0 && version[2]==70 && std::strcmp(reinterpret_cast<const char*>(version.data()+37),"1215955205")==0,"CLIENT_VERSION frame and timestamp");
    auto enter=EncryptedReceive(socket,cipher,4);Check(enter==Bytes({4,2,4,0}),"ENTERGAME framing");
    // Entities may precede PHASE_GAME, as in ch->Show in the existing server.
    Bytes actor(38,0);Put16(actor,0,0x0205);Put16(actor,2,38);Put32(actor,4,9002);EncryptedSend(socket,cipher,actor);
    phase.phase=5;EncryptedSend(socket,cipher,Encode(phase));
    // The live 64-bit server reports TIME after entering the world. Exercise
    // both historical and current time_t widths on the active stream.
    EncryptedSend(socket,cipher,Bytes({0x13,0x0b,12,0,1,2,3,4,5,6,7,8}));
    EncryptedSend(socket,cipher,Bytes({0x13,0x0b,8,0,1,2,3,4}));
    if(scenario==Scenario::QuestLength){EncryptedSend(socket,cipher,Bytes({0x12,0x09,9,0,1,0,1,0}));return;}
    if(scenario==Scenario::QuestFlags){EncryptedSend(socket,cipher,Bytes({0x12,0x09,7,0,1,0,0x80}));return;}
    if(scenario==Scenario::QuestTruncated){EncryptedSend(socket,cipher,Bytes({0x12,0x09,7,0,1,0,1}));return;}
    // Actual legacy header length stays seven despite one flagged payload byte.
    EncryptedSend(socket,cipher,Bytes({0x12,0x09,7,0,1,0,1,0}));
    Bytes quest(106,0);Put16(quest,0,0x0912);Put16(quest,2,106);quest[6]=0x7f;
    EncryptedSend(socket,cipher,quest);
    if(scenario==Scenario::WorldUnknown){EncryptedSend(socket,cipher,Bytes({0x99,0x99,4,0}));return;}
    Bytes skills(2554,0);Put16(skills,0,0x021b);Put16(skills,2,2554);EncryptedSend(socket,cipher,skills);
    Bytes item(66,0);Put16(item,0,0x0511);Put16(item,2,66);item[4]=1;Put32(item,7,19);item[11]=1;
    if(scenario==Scenario::InventoryActions){Put32(item,21,0xfffffff9u);item[45]=1;Put16(item,46,0xfffe);}EncryptedSend(socket,cipher,item);
    Bytes affect(25,0);Put16(affect,0,0x0a20);Put16(affect,2,25);EncryptedSend(socket,cipher,affect);
    Bytes chat(12,0);Put16(chat,0,0x0603);Put16(chat,2,12);EncryptedSend(socket,cipher,chat);
    Bytes point(17,0);Put16(point,0,0x0215);Put16(point,2,17);Put32(point,4,9001);point[8]=5;Put32(point,13,49000);EncryptedSend(socket,cipher,point);
    for(unsigned i=0;i<10;++i){TPacketGCPing ping{GC::PING,sizeof(ping),FixtureClock+1000+i};EncryptedSend(socket,cipher,Encode(ping));Check(EncryptedReceive(socket,cipher,4)==Bytes({6,0,4,0}),"world PONG");}
    if(scenario==Scenario::QuestPortalDestination){QuestPortalDestinationProtocol(socket,cipher);return;}
    if(scenario==Scenario::TransferOrigin||scenario==Scenario::TransferOtherHost||scenario==Scenario::QuestPortalOrigin){
        if(scenario==Scenario::QuestPortalOrigin)QuestPortalOriginProtocol(socket,cipher);
        auto warp=Frame(0x0306,18);
        Put32(warp,4,88000);Put32(warp,8,160000);
        warp[12]=127;warp[15]=scenario==Scenario::TransferOtherHost?2:1;
        Put16(warp,16,transferPort);
        EncryptedSend(socket,cipher,warp);
        AwaitClose(socket);
        return;
    }
    if(scenario==Scenario::Movement || scenario==Scenario::MovementCancel){MovementProtocol(socket,cipher,scenario);return;}
    if(scenario>=Scenario::Actors && scenario<=Scenario::ActorBadFunction){ActorProtocol(socket,cipher,scenario);return;}
    if(scenario>=Scenario::Targets && scenario<=Scenario::TargetTruncated){TargetProtocol(socket,cipher,scenario);return;}
    if(scenario==Scenario::Party){
        auto invite=Frame(0x0710,8);Put32(invite,4,5002);EncryptedSend(socket,cipher,invite);
        auto decline=Frame(0x0702,9);Put32(decline,4,5002);
        Check(EncryptedReceive(socket,cipher,9)==decline,"party decline identifies the inviter");
        auto add=Frame(0x0711,73);Put32(add,4,99);add[8]='A';EncryptedSend(socket,cipher,add);
        auto link=Frame(0x0714,12);Put32(link,4,99);Put32(link,8,5002);EncryptedSend(socket,cipher,link);
        auto update=Frame(0x0712,24);Put32(update,4,99);update[8]=1;update[9]=72;EncryptedSend(socket,cipher,update);
        ActorBarrier(socket,cipher,1);
        Put16(link,0,0x0715);EncryptedSend(socket,cipher,link);
        ActorBarrier(socket,cipher,2);
        const std::string peer="TestPeer",body=u8"¿Hola?";
        auto sent=Frame(0x0602,70+body.size());
        std::copy(peer.begin(),peer.end(),sent.begin()+4);
        std::copy(body.begin(),body.end(),sent.begin()+69);
        Check(EncryptedReceive(socket,cipher,sent.size())==sent,"private frame has a padded recipient and terminated UTF-8 body");
        auto reply=Frame(0x0604,70+body.size());
        std::copy(peer.begin(),peer.end(),reply.begin()+5);
        std::copy(body.begin(),body.end(),reply.begin()+70);
        EncryptedSend(socket,cipher,reply);
        reply.resize(70);Put16(reply,2,70);
        for(unsigned char code:{1,2,3,4}){reply[4]=code;EncryptedSend(socket,cipher,reply);}
        {
        for(const char* line:{"WarState 77 1 0 0 0 1 500","WarRoundsClear","WarRoundName 5 2 Lobos_de_Hierro","WarRoundRow 5 3 77 900000004 40 640 1 2 0","WarRoundRow 6 9 0 0 0 0 0 0 0",
            "WarRankClear 77 1 15 2","WarRankRow 1 1 4 2 1050 3 1 25 55 0 Lobos_de_Hierro","WarRankRow 2 0 77 2 1000 0 0 9 9 1 Prueba","WarRankRow 3 1 5 2 10 0 0 1 1 0 Sobra",
            "WarRosterClear 4","WarRosterRow 4 Lyra 1 55 0 60 190","WarRosterRow 4 Mal 9 55 0 60 190","WarRosterRow 8 Nadie 1 55 0 60 190",
            "WarHUD 3 0 255 4 6 0 15 300 0 0","WarRival 2 Lobos_de_Hierro"})InventoryChat(socket,cipher,line);
        InventoryChat(socket,cipher,"CombatPetState 1 1 31 2 10 5 123 0 0");
        InventoryChat(socket,cipher,"CombatPetRow 2 12 0 100 120 200 89 0 2 1 1 1 1 0 0 0 14");
        InventoryChat(socket,cipher,"CombatPetState 0 0 0 5 0 0 0 0 0");
        InventoryChat(socket,cipher,"CombatPetRow 2 99 0");
        InventoryChat(socket,cipher,"CombatPetRow 2 40 0 100 120 200 89 0 2 6 1 1 1 0 0 0 14");
        auto cast=Frame(0x0b10,10);Put32(cast,5,9001);EncryptedSend(socket,cipher,cast);
        cast[4]=2;EncryptedSend(socket,cipher,cast);
        cast[4]=4;Put32(cast,5,5050);EncryptedSend(socket,cipher,cast);
        auto vein=AddActorBytes(7070,20047,1);
        Put32(vein,12,469400);Put32(vein,16,964200);EncryptedSend(socket,cipher,vein);
        auto dig=Frame(0x0308,13);Put32(dig,4,9001);Put32(dig,8,7070);dig[12]=7;EncryptedSend(socket,cipher,dig);
        const std::string skill="/companeros skill 3";
        auto useSkill=Frame(0x0601,6+skill.size());std::copy(skill.begin(),skill.end(),useSkill.begin()+5);
        Check(EncryptedReceive(socket,cipher,useSkill.size())==useSkill,"companion skill command");
        const std::string toggle="/companeros auto 2";
        auto autoPacket=Frame(0x0601,6+toggle.size());std::copy(toggle.begin(),toggle.end(),autoPacket.begin()+5);
        Check(EncryptedReceive(socket,cipher,autoPacket.size())==autoPacket,"toggle pet skill");
        InventoryChat(socket,cipher,"CombatPetRow 2 12 0 100 120 200 89 0 2 1 1 1 1 0 0 0 10");
        Check(EncryptedReceive(socket,cipher,8)==ActorIdBytes(0x0a02,7070),"mine nearby vein");
        Check(EncryptedReceive(socket,cipher,5)==Bytes({1,11,5,0,71}),"cast with heading");
        const std::string ride="/ride";
        auto mount=Frame(0x0601,6+ride.size());std::copy(ride.begin(),ride.end(),mount.begin()+5);
        Check(EncryptedReceive(socket,cipher,mount.size())==mount,"mount toggle");
        auto list=Frame(0x0741,15);list[5]=1;list[6]=8;
        std::copy(peer.begin(),peer.end(),list.begin()+7);EncryptedSend(socket,cipher,list);
        list[6]=9;EncryptedSend(socket,cipher,list);
        std::string request="messenger_auth FriendB";
        auto cmd=Frame(0x0603,10+request.size());cmd[4]=5;
        std::copy(request.begin(),request.end(),cmd.begin()+10);EncryptedSend(socket,cipher,cmd);
        auto invite=Frame(0x0730,21);invite[4]=14;Put32(invite,5,55);invite[9]='G';
        EncryptedSend(socket,cipher,invite);
        const std::string answer="/messenger_auth n FriendB";
        auto auth=Frame(0x0601,6+answer.size());std::copy(answer.begin(),answer.end(),auth.begin()+5);
        Check(EncryptedReceive(socket,cipher,auth.size())==auth,"friend refusal command");
        auto accept=Frame(0x0720,10);accept[4]=11;Put32(accept,5,55);accept[9]=1;
        Check(EncryptedReceive(socket,cipher,10)==accept,"guild acceptance");
        auto info=Frame(0x0730,40);info[4]=8;Put16(info,7,40);Put32(info,9,55);Put32(info,13,101);info[21]=8;info[22]='G';
        EncryptedSend(socket,cipher,info);
        auto member=Frame(0x0730,84);member[4]=2;Put32(member,5,900);member[9]=3;Put16(member,12,301);member[18]=1;
        std::copy(peer.begin(),peer.end(),member.begin()+19);EncryptedSend(socket,cipher,member);
        auto login=Frame(0x0730,9);Put32(login,5,900);EncryptedSend(socket,cipher,login);
        auto visitor=AddActorBytes(5050,0,6,true);Put32(visitor,112,0);Put32(visitor,103,0);Put32(visitor,107,0);
        EncryptedSend(socket,cipher,visitor);
        Check(EncryptedReceive(socket,cipher,8)==ActorIdBytes(0x0a01,5050),"select visitor");
        EncryptedSend(socket,cipher,TargetBytes(5050,0));
        auto outgoing=Frame(0x0720,9);Put32(outgoing,5,5050);
        Check(EncryptedReceive(socket,cipher,9)==outgoing,"guild invite uses selected VID");
        login[4]=1;EncryptedSend(socket,cipher,login);
        auto grade=Frame(0x0720,10);grade[4]=8;Put32(grade,5,900);grade[9]=14;
        Check(EncryptedReceive(socket,cipher,10)==grade,"leader changes grade");
        auto named=Frame(0x0730,21);named[4]=16;Put32(named,5,88);std::memcpy(named.data()+9,"Rival",5);
        EncryptedSend(socket,cipher,named);
        auto war=Frame(0x0730,15);war[4]=15;Put32(war,5,55);Put32(war,9,88);war[13]=1;war[14]=3;
        EncryptedSend(socket,cipher,war);
        Put16(grade,0,0x0730);grade[4]=11;EncryptedSend(socket,cipher,grade);
        const std::string guildText="HolaGremio";
        auto guildWire=Frame(0x0601,guildText.size()+6);
        guildWire[4]=4;
        std::memcpy(guildWire.data()+5,guildText.data(),guildText.size());
        Check(EncryptedReceive(socket,cipher,guildWire.size())==guildWire,"guild text on channel 4 only");
        auto guildEcho=Frame(0x0603,guildText.size()+11);
        guildEcho[4]=4;
        std::memcpy(guildEcho.data()+10,guildText.data(),guildText.size());
        EncryptedSend(socket,cipher,guildEcho);
        const std::string acceptWar="/war Rival 1";
        auto warRequest=Frame(0x0601,acceptWar.size()+6);std::memcpy(warRequest.data()+5,acceptWar.data(),acceptWar.size());
        Check(EncryptedReceive(socket,cipher,warRequest.size())==warRequest,"leader accepts matching war");
        auto carrier=ActorIdBytes(0x0209,9001,38);
        Put32(carrier,23,1u<<3);EncryptedSend(socket,cipher,carrier);
        war[14]=4;EncryptedSend(socket,cipher,war);
        Put32(war,5,88);Put32(war,9,55);war[14]=6;EncryptedSend(socket,cipher,war);
        auto score=Frame(0x0730,17);score[4]=19;Put32(score,5,88);Put32(score,9,55);Put32(score,13,7);
        EncryptedSend(socket,cipher,score);EncryptedSend(socket,cipher,score);
        EncryptedSend(socket,cipher,war);
        Put32(score,5,55);Put32(score,9,88);Put32(score,13,12);EncryptedSend(socket,cipher,score);
        Put32(score,5,77);Put32(score,13,99);EncryptedSend(socket,cipher,score);
        EncryptedSend(socket,cipher,ScriptBytes("[QUESTBUTTON idx;219|name;Pedir permiso para entrar ][DONE]",0));
        auto start=Frame(0x0508,13);Put32(start,5,5050);
        Check(EncryptedReceive(socket,cipher,13)==start,"start exchange");
        Put32(carrier,23,1u<<2);EncryptedSend(socket,cipher,carrier);
        Put32(score,5,55);Put32(score,13,100);EncryptedSend(socket,cipher,score);
        war[14]=7;EncryptedSend(socket,cipher,war);
        Put32(score,13,99);EncryptedSend(socket,cipher,score);
        // An invitation that never becomes active must not replace the completed battle.
        war[14]=3;EncryptedSend(socket,cipher,war);
        war[14]=7;EncryptedSend(socket,cipher,war);
        auto trade=Frame(0x051c,62);Put32(trade,6,5050);EncryptedSend(socket,cipher,trade);
        trade[4]=1;Put32(trade,6,27001);Put32(trade,13,3);EncryptedSend(socket,cipher,trade);
        auto agree=Frame(0x0508,13);agree[4]=4;
        Check(EncryptedReceive(socket,cipher,13)==agree,"accept reviewed exchange");
        war[13]=0;war[14]=6;EncryptedSend(socket,cipher,war);
        Put32(score,5,55);Put32(score,9,88);Put32(score,13,40);EncryptedSend(socket,cipher,score);
        Put32(score,5,88);Put32(score,9,55);Put32(score,13,80);EncryptedSend(socket,cipher,score);
        war[14]=8;EncryptedSend(socket,cipher,war);
        Put32(score,13,120);EncryptedSend(socket,cipher,score);
        trade[4]=5;EncryptedSend(socket,cipher,trade);
        auto cancel=Frame(0x0508,13);cancel[4]=5;
        for(int variation=0;variation<3;++variation){
            auto next=Frame(0x051c,62);Put32(next,6,5050);EncryptedSend(socket,cipher,next);
            next[4]=1;Put32(next,6,27001);Put32(next,13,3);
            if(variation==0)Put32(next,17,55);
            if(variation==1)next[41]=1;
            EncryptedSend(socket,cipher,next);
            if(variation==2){Put16(next,11,1);EncryptedSend(socket,cipher,next);EncryptedSend(socket,cipher,next);}
            Check(EncryptedReceive(socket,cipher,13)==cancel,"unsupported offer can only be cancelled");
            if(variation==0){war[13]=2;war[14]=6;EncryptedSend(socket,cipher,war);}
            next[4]=5;EncryptedSend(socket,cipher,next);
        }
        auto start2=Frame(0x051c,62);Put32(start2,6,5050);EncryptedSend(socket,cipher,start2);
        start2[4]=1;Put32(start2,6,27001);Put32(start2,13,2);EncryptedSend(socket,cipher,start2);
        Put16(start2,11,4);Put32(start2,6,27004);EncryptedSend(socket,cipher,start2);
        start2[4]=3;Put32(start2,6,200);EncryptedSend(socket,cipher,start2);
        Check(EncryptedReceive(socket,cipher,13)==cancel,"cancel multi-item trade");
        Put32(score,5,88);Put32(score,9,55);Put32(score,13,10);EncryptedSend(socket,cipher,score);
        war[14]=8;EncryptedSend(socket,cipher,war);
        start2[4]=5;EncryptedSend(socket,cipher,start2);
        auto storage=Frame(0x0833,5);storage[4]=9;EncryptedSend(socket,cipher,storage);
        auto stored=Frame(0x0830,66);stored[4]=3;Put16(stored,5,23);Put32(stored,7,27001);stored[11]=4;stored[20]=255;
        EncryptedSend(socket,cipher,stored);
        auto checkout=Frame(0x0821,8);checkout[4]=23;checkout[5]=1;Put16(checkout,6,68);
        Check(EncryptedReceive(socket,cipher,8)==checkout,"storage withdrawal");
        auto del=Frame(0x0831,7);del[4]=3;Put16(del,5,23);EncryptedSend(socket,cipher,del);
        auto sign=Frame(0x0811,41);Put32(sign,4,5050);std::memcpy(sign.data()+8,"Tienda",6);EncryptedSend(socket,cipher,sign);
        auto leave=Frame(0x0730,9);leave[4]=5;Put32(leave,5,101);EncryptedSend(socket,cipher,leave);
        EncryptedSend(socket,cipher,Frame(0x0731,4));
        auto found=Frame(0x0721,17);std::memcpy(found.data()+4,"Nuevo",5);
        Check(EncryptedReceive(socket,cipher,17)==found,"found guild after NPC prompt");
        auto offline=Frame(0x0741,14);offline[4]=2;offline[5]=8;
        std::copy(peer.begin(),peer.end(),offline.begin()+6);EncryptedSend(socket,cipher,offline);
        }
        ActorBarrier(socket,cipher,3);
        auto malformed=Frame(0x0712,9);EncryptedSend(socket,cipher,malformed);return;
    }
    if(scenario>=Scenario::NpcInteraction&&scenario<=Scenario::NpcTruncated){NpcProtocol(socket,cipher,scenario);return;}
    if(scenario==Scenario::InventoryActions||scenario==Scenario::InventoryDenied){InventoryProtocol(socket,cipher,scenario==Scenario::InventoryDenied);return;}
    if(scenario==Scenario::InventoryUse){UseProtocol(socket,cipher);return;}
    if(scenario==Scenario::Attributes){AttributeProtocol(socket,cipher);return;}
    if(scenario==Scenario::QuestJournal){QuestJournalProtocol(socket,cipher);return;}
    if(buff!=ClassBuffCases.end()){
        if(buff->drain)SuraToggleProtocol(socket,cipher,*buff);
        else ClassBuffProtocol(socket,cipher,*buff);
        return;
    }
    if(scenario==Scenario::Duel||scenario==Scenario::DuelSura||scenario==Scenario::DuelBow){
        DuelProtocol(socket,cipher,scenario==Scenario::DuelBow);return;
    }
    if(scenario==Scenario::DuelVisibility){DuelVisibilityProtocol(socket,cipher);return;}
    if(scenario==Scenario::Arena||scenario==Scenario::ArenaSura||scenario==Scenario::ArenaBow){
        ArenaProtocol(socket,cipher,scenario==Scenario::ArenaBow);return;
    }
    if(scenario==Scenario::ArenaBadLength){EncryptedSend(socket,cipher,Frame(0x0415,6));AwaitClose(socket);return;}
    if(scenario==Scenario::ArenaTruncated){auto packet=ArenaBytes({5002});packet.resize(6);EncryptedSend(socket,cipher,packet);return;}
    if(scenario==Scenario::ArenaHealthBoard){
        EncryptedSend(socket,cipher,AddActorBytes(5002));ActorBarrier(socket,cipher,1);
        ExpectTarget(socket,cipher,5002);
        EncryptedSend(socket,cipher,TargetBytes(5002,80));EncryptedSend(socket,cipher,ArenaBytes({}));ActorBarrier(socket,cipher,2);
        EncryptedSend(socket,cipher,TargetBytes(5002,70));ActorBarrier(socket,cipher,3);
        EncryptedSend(socket,cipher,ArenaBytes({5003}));EncryptedSend(socket,cipher,TargetBytes(5002,60));ActorBarrier(socket,cipher,4);
        EncryptedSend(socket,cipher,TargetBytes(5002,50));EncryptedSend(socket,cipher,ArenaBytes({}));ActorBarrier(socket,cipher,5);
        AwaitClose(socket);return;
    }
    if(area!=DuelAreaCases.end()){DuelAreaProtocol(socket,cipher,*area);return;}
    if(attack!=ClassAttackCases.end()){ClassAttackProtocol(socket,cipher,*attack);return;}
    if(scenario==Scenario::ShamanDragonRoar){ClassAreaProtocol(socket,cipher,DragonRoarSkillId);return;}
    if(scenario==Scenario::SuraFlameStrike||scenario==Scenario::SuraDragonSwirl){
        ClassAreaProtocol(socket,cipher,scenario==Scenario::SuraDragonSwirl?DragonSwirlSkillId:FlameStrikeSkillId);return;
    }
    if(scenario==Scenario::SuraDarkSummon){DarkSummonProtocol(socket,cipher);return;}
    if(scenario==Scenario::SuraDarkAura){DarkAuraProtocol(socket,cipher);return;}
    if(heal){ShamanHealProtocol(socket,cipher,scenario==Scenario::ShamanHealFull);return;}
    if(scenario==Scenario::SupportRouting){SupportRoutingProtocol(socket,cipher,*supportRouting);return;}
    if(scenario==Scenario::SkillCooldownReset){SkillCooldownResetProtocol(socket,cipher,cooldownSkill);return;}
    if(scenario==Scenario::AmbushContact||scenario==Scenario::AmbushContactDuel||scenario==Scenario::AmbushContactExpired){AmbushContactProtocol(socket,cipher,scenario,cooldownSkill);return;}
    if(scenario==Scenario::SkillRange||scenario==Scenario::SkillRangeHuge||scenario==Scenario::SkillRangeLost||scenario==Scenario::SkillRangeAlly){SkillRangeProtocol(socket,cipher,scenario,cooldownSkill);return;}
    if(ally){AllySupportProtocol(socket,cipher,scenario==Scenario::ShamanAllyHeal);return;}
    if(scenario==Scenario::RemoteBowPackets){RemoteBowPacketsProtocol(socket,cipher);return;}
    if(scenario>=Scenario::NinjaBow&&scenario<=Scenario::NinjaBowCancel){NinjaBowProtocol(socket,cipher,scenario);return;}
    if(scenario>=Scenario::Combat && scenario<=Scenario::CombatTruncated){CombatProtocol(socket,cipher,scenario);return;}
    if(scenario==Scenario::Offensive||scenario==Scenario::TwoHandOffensive){OffensiveProtocol(socket,cipher,scenario==Scenario::TwoHandOffensive);return;}
    if(scenario==Scenario::SpiritPulse){SpiritPulseProtocol(socket,cipher);return;}
    if(scenario==Scenario::MentalStrike){MentalStrikeProtocol(socket,cipher);return;}
    if(scenario==Scenario::MentalStomp){MentalStompProtocol(socket,cipher);return;}
    if(scenario==Scenario::MentalSwordShot){MentalSwordShotProtocol(socket,cipher);return;}
    if(scenario==Scenario::Skills||scenario==Scenario::TwoHandSkills){SkillsProtocol(socket,cipher,scenario==Scenario::TwoHandSkills);return;}
    const bool suraCombo=scenario==Scenario::SuraWeaponCombo||scenario==Scenario::SuraMagicCombo||
        scenario==Scenario::NinjaSwordCombo||scenario==Scenario::NinjaSwordComboMale;
    if(scenario==Scenario::NinjaDaggerCombo||scenario==Scenario::NinjaDaggerComboMale){
        ComboProtocol(socket,cipher,false,false,true);return;
    }
    if(scenario==Scenario::Combo||scenario==Scenario::TwoHandCombo||suraCombo){
        ComboProtocol(socket,cipher,scenario==Scenario::TwoHandCombo,suraCombo);return;
    }
    if(scenario==Scenario::FreeCombo||scenario==Scenario::AssistedFreeCombo||scenario==Scenario::AcquireFreeCombo){FreeComboProtocol(socket,cipher,scenario==Scenario::AssistedFreeCombo,scenario==Scenario::AcquireFreeCombo);return;}
    if(scenario>=Scenario::WorldActions&&scenario<=Scenario::GroundCapacity){WorldActionsProtocol(socket,cipher,scenario);return;}
    AwaitClose(socket);
}
void ManageProtocol(Socket socket,ServerCipher& cipher,Scenario scenario){
    if(scenario==Scenario::ManageCreate || scenario==Scenario::ManageCreateRejected){
        Check(EncryptedReceive(socket,cipher,5)==Bytes({10,1,5,0,1}),"choose empire real framing");
        EncryptedSend(socket,cipher,Bytes({9,1,5,0,1}));EncryptedSend(socket,cipher,RosterBytes(4,true));
        auto create=EncryptedReceive(socket,cipher,77);Check(create[0]==1 && create[1]==2 && create[2]==77 && create[4]==0,"create frame");
        Check(std::strcmp(reinterpret_cast<const char*>(create.data()+5),"Qw001122aabb")==0 && create[70]==0 && create[71]==0 && create[72]==0,"create name/race/shape");
        if(scenario==Scenario::ManageCreateRejected){Bytes failure(13,0);Put16(failure,0,0x020d);Put16(failure,2,13);EncryptedSend(socket,cipher,failure);AwaitClose(socket);return;}
        auto full=RosterBytes(4,false);Bytes created(109,0);Put16(created,0,0x020c);Put16(created,2,109);std::memcpy(created.data()+5,full.data()+4,104);
        std::memset(created.data()+9,0,65);std::memcpy(created.data()+9,"Qw001122aabb",12);created[74]=0;Put16(created,75,1);created[87]=0;
        EncryptedSend(socket,cipher,created);
    }else{
        const auto remove=EncryptedReceive(socket,cipher,13);Check(remove[0]==2 && remove[1]==2 && remove[2]==13 && remove[4]==0,"delete frame");
        Check(std::strcmp(reinterpret_cast<const char*>(remove.data()+5),"1234567")==0,"delete social stdin field");
        EncryptedSend(socket,cipher,scenario==Scenario::ManageDelete?Bytes({14,2,5,0,0}):Bytes({15,2,4,0}));
    }
    AwaitClose(socket);
}
void Protocol(Socket socket,Scenario scenario,bool fixture=false,std::uint16_t transferPort=0,const SupportRoutingCase* supportRouting=nullptr,unsigned cooldownSkill=0){
    if(fixture){
#ifdef _WIN32
        DWORD timeout=60000;setsockopt(socket,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout));
#else
        timeval timeout{60,0};setsockopt(socket,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
#endif
    }
    std::array<unsigned char,32> serverPk{},serverSk{};crypto_kx_keypair(serverPk.data(),serverSk.data());
    TPacketGCPhase phase{GC::PHASE,sizeof(phase),1};TPacketGCKeyChallenge challenge{};
    challenge.header=GC::KEY_CHALLENGE;challenge.length=sizeof(challenge);std::memcpy(challenge.server_pk,serverPk.data(),32);randombytes_buf(challenge.challenge,32);
    challenge.server_time=FixtureClock;
    Bytes opening=Encode(phase);const auto challengeBytes=Encode(challenge);opening.insert(opening.end(),challengeBytes.begin(),challengeBytes.end());Fragment(socket,opening);
    const auto responseBytes=Receive(socket,sizeof(TPacketCGKeyResponse));TPacketCGKeyResponse response{};std::memcpy(&response,responseBytes.data(),sizeof(response));
    Check(response.header==CG::KEY_RESPONSE && response.length==sizeof(response),"key response framing");ServerCipher cipher;
    Check(crypto_kx_server_session_keys(cipher.rx.data(),cipher.tx.data(),serverPk.data(),serverSk.data(),response.client_pk)==0,"server key agreement");
    Check(crypto_auth_verify(response.challenge_response,challenge.challenge,32,cipher.rx.data())==0,"challenge response HMAC");sodium_memzero(serverSk.data(),serverSk.size());
    TPacketGCKeyComplete complete{};complete.header=GC::KEY_COMPLETE;complete.length=sizeof(complete);randombytes_buf(complete.nonce,sizeof(complete.nonce));std::array<unsigned char,32> token{};randombytes_buf(token.data(),token.size());unsigned long long length=0;
    Check(crypto_aead_xchacha20poly1305_ietf_encrypt(complete.encrypted_token,&length,token.data(),token.size(),nullptr,0,nullptr,complete.nonce,cipher.tx.data())==0,"server token encryption");sodium_memzero(token.data(),token.size());
    if(scenario==Scenario::BadToken){complete.encrypted_token[0]^=1;Send(socket,complete);return;}
    phase.phase=scenario==Scenario::WrongEndpoint?10:2;
    Bytes encryptedPhase=Encode(phase);cipher.Apply(encryptedPhase,true);
    Bytes combined=Encode(complete);combined.insert(combined.end(),encryptedPhase.begin(),encryptedPhase.end());Fragment(socket,combined);
    if(scenario==Scenario::WrongEndpoint)return;
    auto login=Receive(socket,39);cipher.Apply(login,false);
    Check(login[0]==1 && login[1]==1 && login[2]==39 && login[3]==0,"encrypted LOGIN2 framing");
    Check(std::memchr(login.data()+4,0,31)!=nullptr,"LOGIN2 terminated account field");
    if(!fixture){Check(std::strcmp(reinterpret_cast<const char*>(login.data()+4),"phase5fixture")==0,"LOGIN2 account field");Check(login[35]==0x78 && login[36]==0x56 && login[37]==0x34 && login[38]==0x12,"LOGIN2 key field");}
    sodium_memzero(login.data(),login.size());
    if(scenario==Scenario::Rejected){Bytes failure(13,0);Put16(failure,0,0x0106);Put16(failure,2,13);std::memcpy(failure.data()+4,"NOID",4);EncryptedSend(socket,cipher,failure);return;}
    const bool worldScenario=scenario==Scenario::World || scenario==Scenario::Movement || scenario==Scenario::MovementCancel || scenario==Scenario::MainLength || scenario==Scenario::MainOrder || scenario==Scenario::MainTruncated || scenario==Scenario::WorldUnknown || scenario==Scenario::QuestLength || scenario==Scenario::QuestFlags || scenario==Scenario::QuestTruncated || (scenario>=Scenario::Actors && scenario<=Scenario::QuestPortalDestination);
    const bool createScenario=scenario==Scenario::ManageCreate || scenario==Scenario::ManageCreateRejected;
    const bool deleteScenario=scenario==Scenario::ManageDelete || scenario==Scenario::ManageDeleteRejected;
    Bytes roster=RosterBytes(scenario==Scenario::ThreeRoster?3:4,scenario==Scenario::EmptyRoster || createScenario);
    const bool selectionSource=scenario==Scenario::SelectionSource||scenario==Scenario::SelectionOtherHost;
    if(worldScenario||selectionSource){
        roster[4+82]=0;
        Put16(roster,4+101,selectionSource?transferPort:0);
        if(scenario==Scenario::SelectionOtherHost)roster[4+100]=2;
    }
    if(deleteScenario){roster[4+69]=0;Put16(roster,4+70,1);roster[4+82]=0;for(unsigned i=1;i<4;++i)Put32(roster,4+104*i,0);}
    if(scenario==Scenario::BadName)std::memset(roster.data()+8,'x',65);
    if(scenario==Scenario::Duplicate)Put32(roster,108,101);
    if(scenario==Scenario::Malformed){Put16(roster,2,495);roster.resize(4);}
    if(scenario==Scenario::Truncated)roster.resize(35);
    Bytes empire{9,1,5,0,2};phase.phase=3;
    if(scenario!=Scenario::OutOfOrder){EncryptedSend(socket,cipher,empire);EncryptedSend(socket,cipher,Encode(phase));}
    EncryptedSend(socket,cipher,roster);
    if(scenario==Scenario::Malformed || scenario==Scenario::Truncated || scenario==Scenario::BadName || scenario==Scenario::Duplicate || scenario==Scenario::OutOfOrder)return;
    if(scenario==Scenario::Disconnect){std::this_thread::sleep_for(std::chrono::milliseconds(80));return;}
    if(selectionSource){AwaitClose(socket);return;}
    if(worldScenario){WorldProtocol(socket,cipher,scenario,transferPort,supportRouting,cooldownSkill);return;}
    if(createScenario || deleteScenario){ManageProtocol(socket,cipher,scenario);return;}
    for(unsigned i=0;i<10;++i){TPacketGCPing ping{GC::PING,sizeof(ping),i};EncryptedSend(socket,cipher,Encode(ping));auto pong=Receive(socket,4);cipher.Apply(pong,false);Check(pong==Bytes({6,0,4,0}),"encrypted post-roster PONG");}
    AwaitClose(socket);
}
void Wait(GameClient& client){const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(5);while(client.Busy() && std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}Check(!client.Busy(),"client poll stalled");}
void TransferTest(){
    Server destination([](Socket s){
        // This fixture must wait longer than the simulated 19 s terrain load.
#ifdef _WIN32
        DWORD timeout=30000;
        setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout));
#else
        timeval timeout{30,0};
        setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
#endif
        Protocol(s,Scenario::TransferDestination);
    },"127.0.0.1",0,15);
    Server source([&](Socket s){Protocol(s,Scenario::TransferOrigin,false,destination.port);});
    GameClient client;
    client.EnableWorldTransfers({source.port,destination.port});
    const auto until=[&](auto predicate){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(6);
        while(!predicate() && client.Connected() && std::chrono::steady_clock::now()<end){
            client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(predicate(),"world transfer reached the expected phase");
    };
    Check(client.Start({"127.0.0.1",source.port},"phase5fixture",0x12345678u,4000),"source channel start");
    Wait(client);
    Check(client.SelectCharacter(0),"source character select");
    Wait(client);
    Check(client.EnterWorld(),"source world entry");
    until([&]{return client.GetState()==GameState::Transferring;});
    const auto& t=client.WorldTransfer();
    Check(t.pending && t.sequence==1 && t.port==destination.port && !client.World().mainCharacterReady && !client.Secure() &&
          !client.SendMove(88000,160000,0) && !destination.accepted.load(),"wait for local map readiness after clearing origin");
    Check(client.ContinueWorldTransfer()&&!client.ContinueWorldTransfer(),"approve transfer once");
    Wait(client);
    Check(client.GetState()==GameState::Loading && client.Secure() && client.World().vid==9003 &&
          client.World().x==88000 && client.World().y==160000 && !client.Actors().count(9002),"fresh authenticated destination MAIN and no origin actors");
    // Keep the authenticated channel alive while Android prepares a large map.
    const auto loadedAt=std::chrono::steady_clock::now();
    while(std::chrono::steady_clock::now()-loadedAt<std::chrono::seconds(19)){
        client.Poll();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    Check(t.pending&&client.GetState()==GameState::Loading&&client.Secure(),"slow asset preparation preserves transfer");
    Check(client.EnterWorld(),"destination enter after terrain preparation");
    until([&]{return t.completed==1&&client.PingsAnswered()>=20;});
    Check(!t.pending && client.GetState()==GameState::World,"destination finish and encrypted ping");
    client.Cancel();
    source.Join();destination.Join();

    Server invalid([](Socket s){Protocol(s,Scenario::TransferOtherHost,false,11011);});
    client.EnableWorldTransfers({11011});
    Check(client.Start({"127.0.0.1",invalid.port},"phase5fixture",0x12345678u,4000),"invalid transfer origin start");
    Wait(client);
    Check(client.SelectCharacter(0),"invalid transfer character select");
    Wait(client);
    Check(client.EnterWorld(),"invalid transfer origin enter");
    until([&]{return client.GetState()==GameState::Failed;});
    Check(client.Code()=="WORLD_TRANSFER_ENDPOINT"&&!client.WorldTransfer().pending&&!client.ContinueWorldTransfer(),"other host never gets a connection");
    invalid.Join();
}
void CharacterCoreTest(){
    Server destination([](Socket s){Protocol(s,Scenario::TransferDestination);},"127.0.0.1",0,10);
    Server source([&](Socket s){Protocol(s,Scenario::SelectionSource,false,destination.port);});
    GameClient client;
    client.EnableWorldTransfers({source.port,destination.port});
    Check(client.Start({"127.0.0.1",source.port},"phase5fixture",0x12345678u),"selection origin start");
    Wait(client);
    Check(client.SelectCharacter(0)&&client.WorldTransfer().fromSelection&&client.WorldTransfer().pending,
          "character selection opens its configured core");
    Wait(client);
    Check(client.GetState()==GameState::Loading&&client.Secure()&&client.World().vid==9003&&
          client.World().x==88000&&client.World().y==160000,"fresh MAIN on the character core");
    Check(client.EnterWorld(),"character core enter");
    Wait(client);
    const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(3);
    while(client.Connected()&&client.PingsAnswered()<10&&std::chrono::steady_clock::now()<end){
        client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    Check(client.GetState()==GameState::World&&!client.WorldTransfer().pending&&client.PingsAnswered()==10&&
          !client.WorldTransfer().sequence&&!client.WorldTransfer().completed,"initial selection and map transfers stay independent");
    client.Cancel();
    source.Join();destination.Join();

    for(const auto scenario:{Scenario::SelectionSource,Scenario::SelectionOtherHost}){
        Server invalid([&](Socket s){Protocol(s,scenario,false,destination.port);});
        client.EnableWorldTransfers(scenario==Scenario::SelectionSource?
            std::vector<std::uint16_t>{invalid.port}:std::vector<std::uint16_t>{invalid.port,destination.port});
        Check(client.Start({"127.0.0.1",invalid.port},"phase5fixture",0x12345678u),"invalid character core start");
        Wait(client);
        Check(!client.SelectCharacter(0)&&client.Code()=="WORLD_TRANSFER_ENDPOINT"&&!client.WorldTransfer().pending,
              "selection refuses a port or host outside the configuration");
        invalid.Join();
    }
}
void QuestPortalTransferTest(bool cancelInTransit){
    using m2::net::QuestRoutePhase;
    Server destination([=](Socket s){Protocol(s,cancelInTransit?Scenario::TransferDestination:Scenario::QuestPortalDestination);},"127.0.0.1",0,15);
    Server source([&](Socket s){Protocol(s,Scenario::QuestPortalOrigin,false,destination.port);});
    GameClient client;
    client.EnableWorldTransfers({source.port,destination.port});
    const auto until=[&](auto predicate){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(6);
        while(!predicate()&&client.Connected()&&std::chrono::steady_clock::now()<end){
            client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(predicate(),"quest portal fixture reached the expected phase");
    };
    Check(client.Start({"127.0.0.1",source.port},"phase5fixture",0x12345678u,4000),"quest portal start");
    Wait(client);Check(client.SelectCharacter(0),"quest portal select");
    Wait(client);Check(client.EnterWorld(),"quest portal enter");
    until([&]{return client.Quests().entries.count(19)!=0;});
    Check(client.ListQuestDestinations(19),"read cross-map destinations");
    const auto& route=client.QuestRoute();
    until([&]{return !route.destinations.empty();});
    Check(client.StartQuestRoute(0),"select cross-map destination");
    until([&]{return route.phase==QuestRoutePhase::Ready;});
    Check(route.portal&&route.goalMap==3&&route.points.size()==1&&!route.targetVid,"portal segment avoids selecting the other map's NPC");
    client.FinishQuestRoute();
    Check(route.phase==QuestRoutePhase::AwaitingPortal,"reaching the portal is not final arrival");
    until([&]{return client.WorldTransfer().pending;});
    Check(route.phase==QuestRoutePhase::Resuming&&route.quest==19&&route.goalVnum==20084&&route.points.empty()&&
          client.Actors().empty()&&client.Quests().entries.empty(),"only route intent crosses channels");
    if(cancelInTransit)client.StopQuestRoute();
    Check(client.ContinueWorldTransfer(),"approve the destination for the quest portal");
    Wait(client);Check(client.EnterWorld(),"quest portal enter the next map");
    until([&]{return client.GetState()==GameState::World;});
    if(cancelInTransit){
        const auto end=std::chrono::steady_clock::now()+std::chrono::milliseconds(1200);
        while(client.Connected()&&std::chrono::steady_clock::now()<end){
            client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(client.Secure()&&route.phase==QuestRoutePhase::Idle,"cancelling in transit prevents resume");
    }else{
        until([&]{return route.phase==QuestRoutePhase::Ready;});
        Check(client.Secure()&&route.token==3&&!route.portal&&route.map==3&&route.targetVid==6002&&
              route.points.size()==1&&route.points[0].x==88250,"resume retries and accepts only the current destination reply");
        client.FinishQuestRoute();
        Check(route.phase==QuestRoutePhase::Idle,"arrival in destination clears the route");
        client.Poll();
    }
    client.Cancel();source.Join();destination.Join();
}
void ScenarioTest(Scenario scenario,GameState expected,const char* code,bool secure){
    Server server([scenario](Socket socket){Protocol(socket,scenario);});GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"fixture client start");Wait(client);
    Check(client.GetState()==expected,"unexpected game state");Check(client.Code()==code,"unexpected stable code");Check(client.Secure()==secure,"secure state proof");
    if(expected==GameState::Roster){
        Check(client.Connected() && !client.Busy(),"ready socket stays connected");Check(client.Empire()==2,"real empire decoded");
        unsigned occupied=0;for(std::size_t i=0;i<4;++i){const auto& c=client.Characters()[i];Check(c.slot==i,"stable slot order");if(c.id)++occupied;}
        Check(occupied==(scenario==Scenario::EmptyRoster?0:scenario==Scenario::ThreeRoster?3:4),"actual occupied slots");
        if(occupied){const auto& c=client.Characters()[0];Check(c.id==101 && c.name=="GuerreroA" && c.job==4 && c.level==1000,"character identity/race/16-bit level");Check(c.strength==250 && c.vitality==249 && c.dexterity==248 && c.intelligence==247,"stat bytes");Check(c.armor==65000 && c.hair==32000 && c.playMinutes==12345 && c.changeName,"appearance and play time");Check(c.x==-123456 && c.y==654321 && c.address==0x0100007f && c.port==11011 && c.skillGroup==2,"positions and world endpoint");Check(c.guildId==201 && c.guildName=="ClanPrueba","guild offsets");Check(client.Characters()[1].guildId==0 && client.Characters()[1].guildName.empty(),"irrelevant unused guild bytes ignored");}
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected() && client.PingsAnswered()<10 && std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        Check(client.PingsAnswered()==10 && client.GetState()==GameState::Roster,"pings remain live after roster");
        // Queue count is observed before flush; one final poll drains PONG10.
        client.Poll();client.Cancel();Check(!client.Connected() && !client.Empire(),"cancel disconnects roster");for(const auto& c:client.Characters())Check(!c.id && c.name.empty(),"cancel erases roster");
    }
    try{server.Join();}catch(const std::exception& error){throw std::runtime_error(std::string(error.what())+"; scenario="+std::to_string(static_cast<int>(scenario))+" client_state="+GameClient::StateName(client.GetState())+" code="+client.Code());}
}
void WorldTest(Scenario scenario){
    Server server([scenario](Socket socket){Protocol(socket,scenario);});GameClient client;
    Check(!client.EnterWorld() && !client.SelectCharacter(0),"world actions rejected before connection");
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"world start");Wait(client);
    Check(client.GetState()==GameState::Roster && !client.EnterWorld(),"cannot enter before selecting and map load");
    Check(!client.SelectCharacter(4) && client.SelectCharacter(0),"occupied bounded slot selected");Wait(client);
    if(scenario==Scenario::MainLength || scenario==Scenario::MainOrder || scenario==Scenario::MainTruncated){
        Check(client.GetState()==GameState::Failed && client.Code()==(scenario==Scenario::MainTruncated?"DISCONNECTED":"PROTOCOL_ERROR"),"invalid loading frame rejected");
        Check(!client.World().mainCharacterReady && client.World().name.empty(),"loading failure erases identity");server.Join();return;
    }
    Check(client.GetState()==GameState::Loading && !client.Busy() && client.Connected(),"loading waits for explicit map readiness");
    const auto& w=client.World();Check(w.mainCharacterReady && w.pointsReady && w.vid==9001 && w.race==4 && w.name=="GuerreroA","main identity/race decoded");
    Check(w.x==469300 && w.y==964200 && w.z==75 && w.empire==2 && w.skillGroup==1,"main coordinates and empire");
    Check(w.points[1]==1000 && w.points[5]==50000 && w.points[6]==60000,"255 fixed-width points decoded");
    Check(client.PlayerHud().ready&&client.PlayerHud().level==1000&&client.PlayerHud().hp.current==50000&&client.PlayerHud().hp.maximum==60000,"HUD receives the real full point packet");
    Check(!client.SelectCharacter(1) && client.EnterWorld() && !client.EnterWorld(),"explicit enter cannot duplicate");Wait(client);
    const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
    while(client.Connected() && client.PingsAnswered()<10 && std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    if(scenario==Scenario::WorldUnknown || scenario==Scenario::QuestLength || scenario==Scenario::QuestFlags || scenario==Scenario::QuestTruncated){Check(client.GetState()==GameState::Failed && client.Code()==(scenario==Scenario::QuestTruncated?"DISCONNECTED":"PROTOCOL_ERROR"),"invalid world/quest frame rejected");Check(!client.World().mainCharacterReady,"world failure clears snapshot");}
    else{
        Check(client.GetState()==GameState::World && client.PingsAnswered()==10,"world phase and continuous encrypted pings");
        Check(client.PacketTrace().size()<=480 && client.PacketTrace().find("2835:12")!=std::string::npos && client.PacketTrace().find("GuerreroA")==std::string::npos,"bounded metadata-only frame trace");
        Check(client.World().entitiesSeen==1 && client.World().itemsSeen==1 && client.World().ignoredPackets>=2 &&
              client.Quests().entries.empty(),"opaque time frames are consumed and empty quest frames create no entry");
        Check(client.World().points[5]==49000&&client.PlayerHud().hp.current==49000,"live point change applied to main character and HUD only");client.Poll();client.Cancel();Check(!client.World().vid && !client.World().mainCharacterReady && client.World().name.empty()&&!client.PlayerHud().ready&&!client.PlayerHud().revision,"cancel erases world and HUD data");
    }
    server.Join();
}
void AttributeTest(){
    actorPermit.store(0);
    Server server([](Socket s){Protocol(s,Scenario::Attributes);});
    GameClient client;
    Check(!client.UpgradeAttribute(CharacterAttribute::Vitality),"attribute upgrade requires a world");
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"attribute start");
    Wait(client);
    Check(client.SelectCharacter(0),"attribute select");
    Wait(client);
    Check(!client.CanUpgradeAttribute() && client.EnterWorld(),"attribute upgrade requires world entry");
    Wait(client);
    const auto stage=[&](unsigned pings){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(3);
        while(client.Connected()&&client.PingsAnswered()<pings&&std::chrono::steady_clock::now()<end){
            client.Poll();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(client.GetState()==GameState::World&&client.PingsAnswered()>=pings,"attribute stage reached");
    };
    stage(10);
    Check(!client.UpgradeAttribute(static_cast<CharacterAttribute>(4)),"unrecognized attribute cannot send a command");
    for(unsigned i=0;i<4;++i){
        const auto attribute=static_cast<CharacterAttribute>(i);
        const auto initial=client.World().points[TestAttributePoints[i]];
        Check(client.CanUpgradeAttribute()&&client.UpgradeAttribute(attribute),"upgrade with unspent point");
        Check(!client.UpgradeAttribute(attribute)&&client.AttributeUpgradeState()==AttributeUpgrade::Pending,"only one attribute upgrade in flight");
        Check(client.World().points[TestAttributePoints[i]]==initial&&client.World().points[26]==int(4-i),"no optimistic attribute or point change");
        if(i==0){
            stage(11);
            Check(client.World().points[13]==256&&client.AttributeUpgradeState()==AttributeUpgrade::Pending,"own attribute requires debit and ignores other actors");
            actorPermit.store(1);
        }
        stage(12+i);
        Check(client.World().points[TestAttributePoints[i]]==initial+1&&client.World().points[26]==int(3-i)&&
              client.AttributeUpgradeState()==AttributeUpgrade::Confirmed,"server confirms one attribute and one point debit");
        actorPermit.store(2+i);
    }
    Check(!client.CanUpgradeAttribute()&&!client.UpgradeAttribute(CharacterAttribute::Strength),"no upgrade without points");
    client.Cancel();
    Check(client.AttributeUpgradeState()==AttributeUpgrade::Idle&&client.World().points[13]==0,"logout clears attributes and result");
    server.Join();
}
void QuestJournalTest(){
    actorPermit.store(0);
    Server server([](Socket s){Protocol(s,Scenario::QuestJournal);});
    GameClient client;
    Check(!client.OpenQuest(19,true),"quest open requires world and a known entry");
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"quest start");
    Wait(client);
    Check(client.SelectCharacter(0),"quest select");
    Wait(client);
    Check(client.EnterWorld(),"quest enter");
    Wait(client);
    const auto stage=[&](unsigned n){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(3);
        while(client.Connected()&&client.PingsAnswered()<10+n&&std::chrono::steady_clock::now()<end){
            client.Poll();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(client.GetState()==GameState::World&&client.PingsAnswered()==10+n,"journal stage reached");
    };
    stage(1);
    const auto& entries=client.Quests().entries;
    Check(entries.size()==1&&entries.at(19).hasInfo&&entries.at(19).letterTitle=="Carta del guardia"&&
          entries.at(19).title=="Caza del bosque"&&entries.at(19).counterName=="Lobos"&&entries.at(19).counter==2,"separate letter and info merge");
    Check(!client.OpenQuest(21,false)&&client.OpenQuest(19,false)&&!client.OpenQuest(19,true),"only a known quest and one request in flight");
    actorPermit.store(1);
    stage(2);
    Check(entries.size()==2&&client.NpcInteraction().questId==19&&client.NpcInteraction().dialogue.next,
          "new background letter does not replace visible quest dialogue");
    Check(client.AnswerDialogue(254),"advance quest dialogue");
    actorPermit.store(2);
    const auto awaitPrompt=[&](m2::net::QuestPrompt kind){
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        const auto& n=client.NpcInteraction();
        while(client.Connected()&&(!n.dialogue.visible||n.dialogue.prompt!=kind)&&std::chrono::steady_clock::now()<deadline)client.Poll();
        Check(n.dialogue.visible&&n.dialogue.prompt==kind,"new quest prompt");
        return n.revision;
    };
    const auto textRev=awaitPrompt(m2::net::QuestPrompt::Text);
    Check(!client.AnswerDialogue(254)&&!client.CloseDialogue()&&!client.SubmitQuestText(textRev-1,"no")&&
          !client.SubmitQuestText(textRev,std::string(65,'x'))&&client.SubmitQuestText(textRev,"Pe\xc3\xb1" "a")&&
          !client.SubmitQuestText(textRev,"duplicate"),"one valid text response");
    const auto itemRev=awaitPrompt(m2::net::QuestPrompt::Item);
    const auto* found=m2::net::FindInventoryItem(client.Inventory(),{1,12});
    Check(found!=nullptr,"quest stone in inventory");
    auto stale=*found;--stale.count;
    Check(!client.SubmitQuestItem(itemRev,0,*found)&&!client.SubmitQuestItem(itemRev,274,*found)&&
          !client.SubmitQuestItem(textRev,12,*found)&&!client.SubmitQuestItem(itemRev,12,stale)&&
          !client.SubmitQuestText(itemRev,"wrong")&&client.SubmitQuestItem(itemRev,12,*found)&&
          !client.SubmitQuestItem(itemRev,12,*found),"inventory and dialogue identity");
    awaitPrompt(m2::net::QuestPrompt::Text);
    Check(client.CancelDialogue()&&!client.CancelDialogue()&&!client.NpcInteraction().answerPending,"cancel leaves world playable");
    stage(3);
    Check(client.NpcInteraction().dialogue.done&&client.CloseDialogue(),"close final quest page normally");
    Check(!client.OpenQuest(20,true)&&client.OpenQuest(19,true),"only known info entries allow details");
    actorPermit.store(3);
    stage(4);
    Check(entries.at(19).counter==3&&entries.at(19).title=="Caza del bosque","partial update retains other quest data");
    Check(client.ListQuestDestinations(19),"request a known mission's destinations");
    actorPermit.store(4);
    stage(5);
    const auto& route=client.QuestRoute();
    Check(route.phase==QuestRoutePhase::Choices&&route.destinations.size()==1&&route.destinations[0].name=="Guardia", "decode real server list framing and hex text");
    Check(!client.StartQuestRoute(1)&&client.StartQuestRoute(0),"only a listed destination can start a route");
    actorPermit.store(5);
    stage(6);
    Check(route.phase==QuestRoutePhase::Ready&&route.points.size()==2&&route.points[0].x==469450&&route.targetVid==5001,
          "matching route token and waypoint count verified");
    Check(client.ReplanQuestRoute({469450,964195})&&route.points.empty(),"discard the old path when blocked");
    actorPermit.store(6);
    stage(7);
    Check(route.phase==QuestRoutePhase::Ready&&route.points.size()==1&&route.points[0].y==964210,"updated route replaces previous steps");
    client.FinishQuestRoute();
    Check(route.phase==QuestRoutePhase::Idle,"arrival clears the active route");
    actorPermit.store(7);
    stage(8);
    actorPermit.store(8);
    stage(9);
    Check(entries.empty()&&!client.OpenQuest(19,true),"quest end and notification close remove entries");
    actorPermit.store(9);
    client.Cancel();
    Check(!client.Quests().revision&&!client.NpcInteraction().questId,"quest session is reset");
    server.Join();
}
void MovementTest(bool cancelQueued){
    const auto scenario=cancelQueued?Scenario::MovementCancel:Scenario::Movement;
    Server server([scenario](Socket socket){Protocol(socket,scenario);});GameClient client;
    Check(!client.SendMove(10,10,0) && !client.SendStop(10,10,0) && !client.SetWalking(true) && !client.ServerTimeMs(),"movement requires a world and synchronized clock");
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"movement client start");Wait(client);
    Check(!client.SendMove(469450,964200,0) && client.Movement().clockReady,"roster has clock but cannot move");
    Check(client.SelectCharacter(0),"movement select");Wait(client);
    Check(!client.SendMove(469450,964200,0) && client.World().positionUpdates==1,"loading cannot move and MAIN position counted");
    Check(client.EnterWorld(),"movement enter");Wait(client);
    unsigned movementWait=0;
    auto pollUntil=[&](const std::function<bool()>& done){
        ++movementWait;const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(3);
        while(client.Connected()&&!done()&&std::chrono::steady_clock::now()<until){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        if(!done()){
            std::string error="movement fixture wait="+std::to_string(movementWait)+" state="+GameClient::StateName(client.GetState())+" code="+client.Code()+" pings="+std::to_string(client.PingsAnswered())+" positions="+std::to_string(client.World().positionUpdates)+" trace="+client.PacketTrace();
            client.Cancel();try{server.Join();}catch(const std::exception& e){error+=" server="+std::string(e.what());}throw std::runtime_error(error);
        }
    };
    pollUntil([&]{return client.PingsAnswered()==10;});client.Poll();
    if(!cancelQueued){
        Check(client.SetWalking(true) && !client.SetWalking(true) && !client.SetWalking(false),"fixed walk commands require World and suppress duplicates or rapid switching");
        Check(client.Movement().walkingRequested && !client.Movement().walkModeReady && client.Movement().walkModePacketsQueued==1 && !client.Movement().walkModePacketsSent,"walking request is not server confirmation");
        pollUntil([&]{return client.Movement().walkModeReady;});
        Check(client.Movement().walking && client.Movement().walkModePacketsSent==1,"only own GC_WALK_MODE confirms walking");
    }
    Check(!client.SendStop(469300,964200,0),"WAIT requires active movement");
    Check(!client.SendMove(-1,964200,0) && !client.SendMove(469300,-1,0) &&
          !client.SendMove(469300,964200,0) && !client.SendMove(469801,964200,0) &&
          !client.SendMove(std::numeric_limits<std::int32_t>::max(),964200,0) &&
          !client.SendMove(469450,964200,std::numeric_limits<float>::quiet_NaN()) &&
          !client.SendMove(469450,964200,std::numeric_limits<float>::infinity()),"movement bounds, zero distance and heading validation");
    Check(client.Movement().movePacketsQueued==0,"invalid movement changes no queue counters");
    Check(client.SendMove(469450,964200,-10),"MOVE queues without blocking");
    Check(client.Movement().movePacketsQueued==1 && client.Movement().movePacketsSent==0 && client.Movement().moving,"queued is distinct from socket sent");
    Check(client.World().x==469300 && client.World().y==964200 && client.World().positionUpdates==1,"queueing never changes server position or implies acknowledgement");
    Check(!client.SendMove(469460,964200,0),"MOVE requests limited to 100 ms cadence");
    if(cancelQueued){
        client.Cancel();Check(!client.Movement().clockReady && !client.Movement().movePacketsQueued && !client.Movement().moving && !client.SendMove(469450,964200,0),"cancel erases pending movement and clock");server.Join();return;
    }
    Check(client.SendStop(469450,964200,725) && !client.SendStop(469450,964200,0),"WAIT immediately stops MOVE once without rate delay");
    pollUntil([&]{return client.World().positionUpdates==2;});
    Check(client.Movement().movePacketsSent==1 && client.Movement().stopPacketsSent==1,"socket send counters account for complete encrypted frames");
    Check(client.World().x==469325 && client.World().y==964225 && client.World().z==80 && !client.Movement().hasRequestedPosition,"only own CHARACTER_ADD corrects the movement origin");
    std::this_thread::sleep_for(std::chrono::milliseconds(110));
    Check(!client.SendMove(469826,964225,0) && client.SendMove(469475,964225,90),"distance guard follows server correction");
    pollUntil([&]{return client.PingsAnswered()==11;});client.Poll();
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
    Check(client.SendStop(469475,964225,90),"STOP after wrapped PING clock");
    pollUntil([&]{return client.World().positionUpdates==3;});
    Check(client.World().x==469475 && client.World().y==964225 && client.Movement().movePacketsSent==2 && client.Movement().stopPacketsSent==2,"own GC_MOVE is received server data and all socket frames drained");
    Check(client.SetWalking(false),"original run command queues");pollUntil([&]{return !client.Movement().walking;});
    Check(client.Movement().walkModePacketsSent==2,"both fixed mode commands drained to socket");
    client.Cancel();Check(!client.World().positionUpdates && !client.ServerTimeMs() && !client.Movement().stopPacketsSent,"cancel resets server snapshot and transport diagnostics");server.Join();
}
void ActorSamplingTest(){
    GameActor actor;actor.startX=100;actor.startY=200;actor.targetX=1100;actor.targetY=-800;actor.z=90;
    actor.rotation=270;actor.durationMs=1000;actor.movementStartedMs=1000;actor.walking=true;
    const auto start=GameClient::SampleActorAt(actor,1000),half=GameClient::SampleActorAt(actor,1500),end=GameClient::SampleActorAt(actor,2000);
    Check(start.x==100 && start.y==200 && start.moving && start.walking,"actor interpolation begins at sampled current position");
    Check(half.x==600 && half.y==-300 && half.z==90 && half.rotation==270 && half.moving,"actor interpolation half interval");
    Check(end.x==1100 && end.y==-800 && !end.moving,"actor interpolation reaches target and stops");
    Check(GameClient::SampleActorAt(actor,999).x==100,"actor monotonic timestamp before start clamps to start");
    actor.startX=0;actor.startY=0;actor.targetX=100;actor.targetY=0;actor.durationMs=100;actor.movementStartedMs=0xfffffff0u;
    Check(std::abs(GameClient::SampleActorAt(actor,16).x-32)<.001f,"actor interpolation tolerates uint32 monotonic wrap");
    actor.dead=true;Check(!GameClient::SampleActorAt(actor,16).moving && GameClient::SampleActorAt(actor,16).dead,"dead actor never reports walking animation");
    actor.dead=false;actor.stunned=true;Check(!GameClient::SampleActorAt(actor,16).moving,"stunned actor never reports walking animation");
    actor.startX=std::numeric_limits<float>::quiet_NaN();actor.x=123;actor.y=456;
    Check(GameClient::SampleActorAt(actor,16).x==123 && !GameClient::SampleActorAt(actor,16).moving,"nonfinite caller sample falls back to received integer coordinates");
}
void ActorTest(Scenario scenario){
    actorPermit.store(0);Server server([scenario](Socket socket){Protocol(socket,scenario);});GameClient client;
    Check(client.Actors().empty() && !client.ActorStats().added,"new client actor table empty");
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"actor client start");Wait(client);
    Check(client.SelectCharacter(0) && client.Actors().empty(),"selection clears actors");Wait(client);Check(client.EnterWorld(),"actor client enter");Wait(client);
    auto stage=[&](unsigned number){const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected() && client.PingsAnswered()<10+number && std::chrono::steady_clock::now()<deadline){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        if(client.GetState()!=GameState::World || client.PingsAnswered()!=10+number){
            std::string error="actor stage="+std::to_string(number)+" scenario="+std::to_string(static_cast<unsigned>(scenario))+" state="+GameClient::StateName(client.GetState())+" code="+client.Code()+" pings="+std::to_string(client.PingsAnswered())+" trace="+client.PacketTrace();
            client.Cancel();try{server.Join();}catch(const std::exception& serverError){error+=" server="+std::string(serverError.what());}
            throw std::runtime_error(error);
        }};
    if(scenario!=Scenario::Actors && scenario!=Scenario::ActorCapacity && scenario!=Scenario::ActorLegacyUnsignedDuration && scenario!=Scenario::ActorActions){
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected() && std::chrono::steady_clock::now()<deadline){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        Check(client.GetState()==GameState::Failed && client.Code()=="PROTOCOL_ERROR","malformed actor data rejected");
        Check(client.Actors().empty() && !client.ActorStats().added,"actor failure clears table and diagnostics");server.Join();return;
    }
    stage(1);
    if(scenario==Scenario::ActorActions){
        const auto& chase=client.Actors().at(5002);
        Check(chase.generation>0&&!chase.attackSerial,"ADD has identity and no invented action");
        const auto halfway=GameClient::SampleActorAt(chase,chase.movementStartedMs+1000);
        Check(chase.moveFunction==0&&chase.durationMs==2000&&halfway.moving&&halfway.x==470150,
              "server FUNC_WAIT with duration moves a monster through its intermediate positions");
        actorPermit.store(1);stage(2);auto mob=client.Actors().at(5002);auto pose=client.SampleActor(mob);
        Check(mob.attackSerial==1&&client.ActorStats().attacks==1&&client.ActorStats().attackApproaches==1&&mob.durationMs>0&&pose.moving&&pose.x<470300,"ATTACK retains the chase from FUNC_WAIT before striking");
        const auto previous=mob;actorPermit.store(2);stage(3);mob=client.Actors().at(5002);pose=client.SampleActor(mob);
        const auto continuous=GameClient::SampleActorAt(previous,mob.movementStartedMs);
        Check(mob.targetX==470400&&mob.targetY==964100&&mob.durationMs==1200&&mob.moveFunction==3&&mob.moveArgument==14,"COMBO accepts its new authoritative destination and duration");
        Check(std::abs(mob.startX-continuous.x)<.001f&&std::abs(mob.startY-continuous.y)<.001f&&pose.moving&&mob.attackStartedMs==mob.movementStartedMs+1200,"redirected attack has no reception snap and delays its strike until arrival");
        Check(client.ActorStats().attackApproaches==3&&GameClient::SampleActorAt(mob,mob.movementStartedMs+1200).x==470400,"attack approach reaches only the received destination");
        const auto& direct=client.Actors().at(5004);
        Check(direct.attackSerial==1&&direct.durationMs>=120&&direct.durationMs<=900&&
              direct.attackStartedMs==direct.movementStartedMs+direct.durationMs&&
              GameClient::SampleActorAt(direct,direct.movementStartedMs+direct.durationMs/2).moving,
              "a nearby attack without a previous MOVE plays an approach first");
        actorPermit.store(3);stage(4);mob=client.Actors().at(5002);
        Check(mob.hitSerial==1&&client.ActorStats().hits==1&&client.Combat().lastDamage.amount==42,"Only received positive damage creates hit reaction");
        actorPermit.store(4);stage(5);mob=client.Actors().at(5002);
        Check(mob.dead&&mob.deathStartedMs&&client.ActorStats().deaths==1&&mob.attackSerial==2&&mob.hitSerial==1,"DEAD retains actor and ignores duplicate death, attack and damage reactions");
        actorPermit.store(5);stage(6);Check(!client.Actors().count(5002),"Only DELETE removes the dead actor");
        actorPermit.store(6);client.Cancel();Check(!client.ActorStats().attacks&&!client.ActorStats().hits&&!client.ActorStats().deaths&&!client.ActorStats().attackApproaches,"Session cancellation clears presentation events");server.Join();return;
    }
    if(scenario==Scenario::ActorLegacyUnsignedDuration){
        Check(client.Actors().size()==1 && client.Actors().find(88888)==client.Actors().end(),"legacy duration does not manufacture unknown actors");
        const auto& actor=client.Actors().at(9002);const auto pose=client.SampleActor(actor);
        Check(actor.x==470500 && actor.y==964500 && actor.durationMs==0 && pose.x==470500 && pose.y==964500 && !pose.moving,"expired unsigned duration snaps to authoritative destination");
        Check(client.GetState()==GameState::World && client.Connected() && client.ActorStats().durationFallbacks==1 && client.ActorStats().unknown==1,"legacy unsigned duration preserves connection and records known-actor fallback");
        Check(GameClient::SampleActorAt(actor,actor.movementStartedMs+60000).x==470500 && !GameClient::SampleActorAt(actor,actor.movementStartedMs+60000).moving,"legacy duration never extrapolates or animates indefinitely");
        Check(client.World().x==469300 && client.World().y==964200,"legacy remote duration does not change own position");
        actorPermit.store(1);client.Cancel();
        Check(client.Actors().empty() && !client.ActorStats().durationFallbacks,"cancel clears duration fallback diagnostics");server.Join();return;
    }
    if(scenario==Scenario::ActorCapacity){
        Check(client.Actors().size()==GameClient::MaxActors && client.ActorStats().dropped==1,"actor capacity drops extra ADD without disconnecting");
        Check(client.ActorStats().synced==5460 && client.Actors().at(10002).x==475459,"split sync preserves all records before the next frame");
        Check(client.Actors().at(10000).race==103 && client.ActorStats().replaced==1,"existing actor can be replaced at capacity");
        Check(client.Actors().find(10001)==client.Actors().end() && client.Actors().find(99999)!=client.Actors().end(),"DELETE frees actor capacity");
        actorPermit.store(1);client.Cancel();server.Join();return;
    }
    Check(client.Actors().size()==3 && client.Actors().find(client.World().vid)==client.Actors().end(),"main actor excluded from remote table");
    const auto& npc=client.Actors().at(5001);const auto& mob=client.Actors().at(5002);const auto& pc=client.Actors().at(5003);
    Check(npc.type==1 && npc.race==9003 && npc.rotation==90 && npc.nameReceived && npc.name=="Vendedora" && npc.level==50,"NPC ADD and interleaved ADDITIONAL decoded by VID");
    Check(mob.type==0 && mob.race==102 && mob.name=="Lobo" && mob.level==12 && mob.walking && mob.movingSpeed==321,"mob metadata, walking and uint16 speed decoded");
    Check(mob.parts[3]==203 && mob.guildId==88 && mob.alignment==-120 && mob.mountVnum==20102 && mob.affects[1]==0x87654321,"actor equipment, flags and signed metadata");
    Check(pc.type==6 && pc.race==5 && pc.name=="LegacyPC" && pc.nameReceived && pc.parts[0]==100 && pc.empire==3 && pc.alignment==-35,"legacy ADD2 fixed offsets decoded");
    Check(mob.x==470200 && mob.y==964250 && client.ActorStats().synced==1 && client.ActorStats().unknown==4,"SYNC_POSITION updates known actors without manufacturing unknowns");
    Check(client.World().x==469300 && client.World().y==964200 && client.World().name=="GuerreroA","own snapshots stay separate from remote metadata");
    actorPermit.store(1);stage(2);
    auto actor=client.Actors().at(5002);auto pose=client.SampleActor(actor);
    Check(actor.x==471200 && actor.targetX==471200 && actor.startX==470200 && actor.durationMs==2000 && actor.moveServerTimeMs==123456,"remote MOVE retains server target separately from sampled source");
    Check(pose.x>=470200 && pose.x<=471200 && pose.y==964250 && pose.moving && pose.walking,"remote MOVE sampled on monotonic clock");
    Check(GameClient::SampleActorAt(actor,actor.movementStartedMs+1000).x==470700,"received MOVE deterministic midpoint");
    actorPermit.store(2);stage(3);actor=client.Actors().at(5002);
    Check(actor.startX>=470200 && actor.startX<471200 && actor.startY==964250 && actor.targetY==965250 && actor.rotation==180,"replacement MOVE starts from currently reached point instead of prior target");
    Check(GameClient::SampleActorAt(actor,actor.movementStartedMs).x==actor.startX,"replacement MOVE is continuous at receipt");
    actorPermit.store(3);stage(4);actor=client.Actors().at(5002);pose=client.SampleActor(actor);
    Check(actor.x==471100 && actor.y==965100 && pose.x==471100 && pose.y==965100 && !pose.moving && pose.stunned && pose.dead,"WAIT, STUN and DEAD stop presentation at received position");
    Check(actor.parts[3]==303 && actor.guildId==99 && actor.alignment==-300 && actor.movingSpeed==150 && actor.mountVnum==20103,"UPDATE2 fields decoded");
    Check(client.Actors().at(5001).race==9001 && !client.Actors().at(5001).nameReceived && client.Actors().at(5001).name.empty(),"duplicate ADD resets stale metadata instead of merging");
    actorPermit.store(4);stage(5);
    Check(client.Actors().size()==2 && client.Actors().find(5002)==client.Actors().end() && client.Actors().find(6000)==client.Actors().end(),"DELETE removes only target and unsupported type is omitted");
    Check(client.Actors().at(5001).race==9003 && !client.Actors().at(5001).dead && !client.Actors().at(5001).stunned && !client.Actors().at(5001).nameReceived,"delete/readd creates a clean actor");
    Check(client.Actors().at(5003).x==470000 && client.ActorStats().dropped==1 && client.ActorStats().replaced==1 && client.ActorStats().removed==3,"ownership packet does not alias position synchronization");
    actorPermit.store(5);stage(6);
    Check(client.Actors().size()==1 && client.Actors().find(5003)==client.Actors().end() && client.ActorStats().dropped==2 && client.ActorStats().removed==4,"unsupported replacement removes stale actor instead of leaving a ghost");
    actorPermit.store(6);client.Cancel();
    Check(client.Actors().empty() && !client.ActorStats().added && !client.ActorStats().moves,"cancel clears remote names, motions and counters");server.Join();
    Check(!client.Start({"bad",0},"fixture",1) && client.Actors().empty(),"failed restart retains no actors");
}
void PartyTest(){
    actorPermit.store(0);
    Server server([](Socket s){Protocol(s,Scenario::Party);});
    GameClient client;
    Check(!client.InviteParty(5002)&&!client.AnswerParty(5002,true)&&!client.LeaveParty(),"no idle party actions");
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"party login");Wait(client);
    Check(client.SelectCharacter(0),"party select");Wait(client);
    Check(client.EnterWorld(),"party enter");Wait(client);
    auto until=[&](auto ready){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(!ready()&&client.Connected()&&std::chrono::steady_clock::now()<end){
            client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(ready(),"party event timeout");
    };
    until([&]{return client.Party().inviter==5002;});
    Check(!client.AnswerParty(5003,true)&&client.AnswerParty(5002,false)&&!client.AnswerParty(5002,true),"reject stale answers");
    Check(!client.SendShoutChat("  ")&&!client.SendShoutChat(" /war Rival 1")&&
          !client.SendShoutChat(std::string(385,'a'))&&!client.ShoutCooldownSeconds(),"invalid shout does not consume cooldown");
    Check(!client.SendGuildChat("hola"),"not a guild member");
    Check(!client.SendPartyChat("hola"),"never send a party message to the map");
    until([&]{return client.Party().members.count(99)&&client.Party().members.at(99).hp==72;});
    const auto& member=client.Party().members.at(99);
    Check(member.name=="A"&&member.vid==5002&&member.role==1,"party link and leader");
    actorPermit.store(1);
    until([&]{return client.Party().members.count(99)&&!client.Party().members.at(99).vid;});
    Check(client.Party().members.at(99).hp==255,"unlink clears health");
    actorPermit.store(2);
    const auto publicCount=client.ChatLines().size();
    Check(!client.SendWhisper(client.World().name,"hola")&&!client.SendWhisper("","hola")&&
          !client.SendWhisper("TestPeer","  ")&&!client.SendWhisper("TestPeer","bad\nbody")&&
          !client.SendWhisper("TestPeer",std::string(255,'a'))&&!client.SendWhisper(std::string(65,'a'),"x"),
          "invalid private messages do not enter the queue");
    Check(client.SendWhisper("TestPeer",u8" ¿Hola? ")&&!client.SendWhisper("TestPeer","again"),"private message throttle");
    // Private messages and public commands share the same 1200 ms throttle.
    const auto nextCommand=std::chrono::steady_clock::now()+std::chrono::milliseconds(1210);
    until([&]{return client.Whispers().size()==6;});
    const auto& messages=client.Whispers();
    Check(messages[0].outgoing&&!messages[1].outgoing&&messages[1].peer=="TestPeer"&&
          messages[1].text==u8"¿Hola?"&&messages[0].text==messages[1].text&&client.ChatLines().size()==publicCount,
          "private history stays out of map and group chat");
    for(unsigned i=1;i<=4;++i)Check(messages[i+1].type==i&&!messages[i+1].text.empty(),"private status");
    const auto& social=client.Social();
    using FAction=m2::net::FieldAction;
    const auto& field=client.Field();
    until([&]{return field.ore==7070;});
    const auto& ladder=client.Ladder();
    Check(ladder.guild==77&&ladder.leader&&ladder.matches.size()==1&&ladder.matches[0].rival=="Lobos de Hierro"&&ladder.matches[0].warmup==40,"guild match with its rival");
    Check(ladder.rows.size()==2&&ladder.rows[0].bot&&ladder.rows[0].high==55&&!ladder.rows[1].bot&&ladder.cleared==1,"ladder rows are bounded by the announced count");
    Check(ladder.rosters.size()==1&&ladder.rosters.at(4).size()==1&&ladder.rosters.at(4)[0].power==190,"roster rejects malformed and unknown guilds");
    Check(ladder.hud.kind==3&&ladder.hud.score[1]==6&&ladder.hud.rival=="Lobos de Hierro","match score");
    Check(field.active==2&&field.unlocked&&field.pets[2].level==12&&field.pets[2].energy==89,"pet snapshot and malformed rows");
    auto training=field;
    Check(training.essence==5&&training.pets[2].ranks[0]==1&&!training.CanTrain(2,0,1,1000000),"level required");
    training.pets[2].level=20;
    Check(training.CanTrain(2,0,1,1000000)&&!training.CanTrain(2,0,1,999999)&&!training.CanTrain(2,0,2,10000000)&&
          !training.CanTrain(5,0,1,1000000)&&!training.CanTrain(2,4,1,1000000),"cost, stale rank and slot checks");
    training.essence=0;
    Check(!training.CanTrain(2,0,1,1000000)&&!training.UpgradeCost(0).gold&&!training.UpgradeCost(5).gold,"essence, locked and max ranks");
    Check(field.swings==7&&field.fishing==m2::net::FieldState::Fishing::Bite,"own gathering events only");
    Check(!client.FieldRequest(FAction::Fish,72)&&!client.FieldRequest(FAction::Mine,999)&&
          !client.FieldRequest(FAction::Skill,4)&&!client.FieldRequest(FAction::Summon,5)&&
          client.FieldRequest(FAction::Skill,3)&&!client.FieldRequest(FAction::Ride),"field validation and debounce");
    Check(field.pets[2].automatic==14&&field.CanToggleAuto(2,2)&&!field.CanToggleAuto(1,2)&&
          !field.CanToggleAuto(2,0)&&!field.CanToggleAuto(2,4)&&!field.CanToggleAuto(5,2),"active pet only");
    training.pets[2].ranks[1]=0;
    Check(!training.CanToggleAuto(2,1),"locked skill");
    std::this_thread::sleep_for(std::chrono::milliseconds(370));
    Check(!client.FieldRequest(FAction::TogglePetAuto,0)&&!client.FieldRequest(FAction::TogglePetAuto,4)&&
          client.FieldRequest(FAction::TogglePetAuto,2)&&!client.FieldRequest(FAction::TogglePetAuto,2),"auto debounce");
    until([&]{return field.pets[2].automatic==10;});
    for(auto action:{FAction::Mine,FAction::Fish,FAction::Ride}){
        std::this_thread::sleep_for(std::chrono::milliseconds(370));
        Check(client.FieldRequest(action,action==FAction::Mine?7070:action==FAction::Fish?71:0),"queue field action");
        client.Poll();
    }
    until([&]{return social.invitation==55;});
    Check(social.friends.size()==1&&social.friends.at("TestPeer")&&social.requests.size()==1,"friend list and request");
    Check(!client.RequestFriend("TestPeer")&&!client.RequestFriend("bad name")&&!client.AnswerFriend("Other",true)&&
          client.AnswerFriend("FriendB",false)&&!client.AnswerFriend("FriendB",false),"answer only pending requests");
    Check(!client.AnswerGuild(99,true)&&client.AnswerGuild(55,true)&&!client.AnswerGuild(55,true),"guild invitation identity");
    until([&]{return social.members.count(900)&&social.members.at(900).online;});
    Check(social.guildName=="G"&&social.level==8&&social.capacity==40&&social.members.at(900).level==301&&
          social.members.at(900).name=="TestPeer","guild info, roster and presence");
    until([&]{return client.Actors().count(5050);});
    Check(!client.InviteGuild(5050)&&client.SendTarget(5050),"guild invitation requires selected player");
    until([&]{return client.Target().vid==5050;});
    Check(!client.InviteGuild(5051)&&client.InviteGuild(5050),"invite selected visitor only");
    until([&]{return !social.members.at(900).online;});
    Check(!client.FoundGuild("Nuevo")&&!client.SetGuildGrade(900,1)&&!client.SetGuildGrade(901,14)&&client.SetGuildGrade(900,14),"leader grade restrictions");
    until([&]{return social.members.at(900).grade==14;});
    Check(social.wars.count(88)&&social.wars.at(88).phase==GuildWarPhase::Received,"incoming war");
    auto regularMember=social;regularMember.leader=false;
    Check(regularMember.WarAction("/war Rival 1").empty()&&regularMember.WarAction("/nowar Rival").empty(),"leader required");
    Check(social.WarAction("/war Otro 0")=="Declarar guerra con Otro"&&
          social.WarAction("/nowar Rival")=="Rechazar guerra con Rival"&&
          social.WarAction("/war Rival 1")=="Aceptar guerra con Rival","war command intent");
    for(const char* invalid:{"/war Rival 2","/war G 1","/war Otro 3","/war Otro 0 x","/nowar Otro","/pvp 123","/war Otro\n 1"})
        Check(!client.SendGuildWarCommand(invalid),"reject invalid war command");
    std::this_thread::sleep_until(nextCommand);
    Check(!client.SendGuildChat("  ")&&!client.SendGuildChat(" /war Rival 1")&&
          !client.SendGuildChat(std::string(385,'a')),"reject invalid guild text");
    Check(client.SendGuildChat("  HolaGremio  "),"member sends trimmed text");
    Check(!client.SendGuildChat("HolaGremio"),"guild rate limit");
    until([&]{return !client.ChatLines().empty()&&client.ChatLines().back().channel==4&&
                     client.ChatLines().back().text=="HolaGremio";});
    std::this_thread::sleep_for(std::chrono::milliseconds(1220));
    Check(!client.SendLocalChat("/war Rival 1"),"plain chat rejects commands");
    Check(client.SendGuildWarCommand("/war Rival 1"),"explicit command path");
    Check(!client.SendGuildWarCommand("/war Rival 1"),"reject immediate duplicate");
    until([&]{return social.wars.count(88)&&social.wars.at(88).ours==12;});
    Check(social.wars.size()==1&&social.wars.at(88).theirs==7&&social.wars.at(88).phase==GuildWarPhase::Active&&
          social.WarAction("/war Otro 0").empty(),"absolute scores, reversed guilds and no second war");
    until([&]{return client.Quests().entries.count(219);});
    static_assert(WarFlagIndex(8)==1 && WarFlagIndex(16)==2 && WarFlagIndex(32)==3 && WarFlagIndex(~56u)==0);
    Check(client.World().carryingWarFlag&&social.ArenaWar("metin2_map_t3")==&social.wars.at(88)&&
          !social.ArenaWar("metin2_map_a1")&&!social.ArenaWar("metin2_map_t4"),"arena HUD matches map and active type");
    Check(!client.LastArenaResult(),"active wars are not history");
    auto fieldWars=social;
    fieldWars.wars.at(88).type=0;
    Check(fieldWars.ArenaWar("metin2_map_a1")==&fieldWars.wars.at(88)&&!fieldWars.ArenaWar("")&&
          !fieldWars.ArenaWar("metin2_map_t3")&&!fieldWars.ArenaWar("metin2_map_t4"),"field scoreboard only outside private arenas");
    fieldWars.wars[99]=fieldWars.wars.at(88);
    Check(!fieldWars.ArenaWar("metin2_map_a1"),"ambiguous field match hides the overlay");
    auto flags=social;
    flags.wars.at(88).type=2;
    Check(flags.ArenaWar("metin2_map_t4")->ours==12,"flag score from our perspective");
    flags.wars[99]=flags.wars.at(88);
    Check(!flags.ArenaWar("metin2_map_t4"),"no ambiguous flag match");
    flags.wars[99].phase=GuildWarPhase::Waiting;
    Check(flags.ArenaWar("metin2_map_t4")==&flags.wars.at(88),"ignore waiting wars");
    Check(client.GuildWarLetter(88)==219&&!client.GuildWarLetter(77),"entry letter matches the active rival");
    Check(!client.StartTrade(999)&&client.StartTrade(5050),"trade with selected player");
    const auto& trade=client.Trade();
    until([&]{return !trade.items[1].empty();});
    Check(!client.World().carryingWarFlag&&!social.ArenaWar("metin2_map_t3"),"polymorph is not a flag and ended war hides score");
    Check(social.wars.empty()&&!client.GuildWarLetter(88),"end clears score, disables entry and ignores late points");
    const auto* endedArena=client.LastArenaResult();
    Check(endedArena&&endedArena->guild==55&&endedArena->rival==88&&endedArena->type==1&&
          endedArena->ours==100&&endedArena->theirs==7,"closed war preserves both scores without late packets");
    Check(trade.items[1].at(0).count==3&&!client.AcceptTrade(trade.revision-1)&&client.AcceptTrade(trade.revision)&&!client.AcceptTrade(trade.revision),"review changed and duplicate acceptance");
    for(int variation=0;variation<3;++variation){
        const auto seen=trade.revision;
        until([&]{return trade.revision!=seen&&trade.unsupported;});
        if(variation==0){
            const auto* fieldResult=client.LastArenaResult();
            Check(fieldResult&&fieldResult->type==0&&fieldResult->ours==40&&fieldResult->theirs==80,
                  "closed field score ignores late updates from either side");
        }
        Check(!client.AcceptTrade(trade.revision)&&client.CancelTrade(),"block socket, attribute and duplicate cell offers");
    }
    until([&]{return trade.gold[1]==200;});
    Check(!client.LastArenaResult()&&social.wars.at(88).type==2,"rematch clears previous battle");
    Check(trade.items[1].size()==2&&trade.items[1].at(4).vnum==27004&&!trade.unsupported&&!client.OfferYang(0)&&client.CancelTrade(),"two offers with gold");
    const auto& market=client.Market();
    until([&]{return market.stored.count(23);});
    const auto* endedFlag=client.LastArenaResult();
    Check(endedFlag&&endedFlag->type==2&&endedFlag->ours==0&&endedFlag->theirs==10,
          "flag loss replaces old result from local guild perspective");
    auto item=market.stored.at(23);
    Check(market.capacity==45&&item.count==4&&!client.MoveStorage(false,68,45,item)&&client.MoveStorage(false,68,23,item),"storage bounds");
    until([&]{return social.canFound;});
    Check(!client.LastArenaResult(),"guild departure clears previous arena");
    Check(market.stored.empty()&&market.signs.at(5050)=="Tienda"&&!client.VisitShop(5050),"sign and exclusive storage");
    Check(!trade.peer&&!social.guildId&&!client.FoundGuild("bad name")&&client.FoundGuild("Nuevo")&&!client.FoundGuild("Nuevo"),"NPC prompt consumed once");
    until([&]{return !social.friends.at("TestPeer");});
    actorPermit.store(3);
    until([&]{return !client.Connected();});
    Check(social.friends.empty()&&social.members.empty()&&!social.guildId,"clear social state");
    Check(client.Whispers().empty(),"logout clears private history");
    Check(client.Code()=="PROTOCOL_ERROR"&&client.Party().members.empty(),"bad update rejected and roster reset");
    server.Join();
}
void TargetTest(Scenario scenario){
    actorPermit.store(0);Server server([scenario](Socket socket){Protocol(socket,scenario);});GameClient client;
    Check(!client.SendTarget(5001) && !client.SendTarget(0) && !client.Target().revision,"target cannot queue outside world");
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"target client start");Wait(client);
    Check(!client.SendTarget(5001) && client.SelectCharacter(0),"target cannot queue from roster");Wait(client);
    Check(!client.SendTarget(5001) && client.EnterWorld(),"target cannot queue before entering world");Wait(client);
    auto until=[&](const std::function<bool()>& ready){const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected() && !ready() && std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        Check(ready(),"target fixture timed out");};
    if(scenario==Scenario::TargetBadLength || scenario==Scenario::TargetTruncated){
        until([&]{return !client.Connected();});
        Check(client.GetState()==GameState::Failed && client.Code()==(scenario==Scenario::TargetBadLength?"PROTOCOL_ERROR":"DISCONNECTED"),"target malformed length/truncated ciphertext rejected");
        Check(!client.Target().requestedVid && !client.Target().updatesReceived && !client.Target().revision,"target failure clears identity and diagnostics");server.Join();return;
    }
    auto stage=[&](unsigned number){until([&]{return client.PingsAnswered()>=10+number;});Check(client.GetState()==GameState::World,"target world kept alive");};
    auto nextRequest=[&](std::uint32_t vid){std::this_thread::sleep_for(std::chrono::milliseconds(110));Check(client.SendTarget(vid),"next target queues");};
    stage(1);
    Check(!client.Target().requestedVid && !client.Target().vid && !client.Target().hpKnown && client.Target().staleUpdates==1,"unsolicited GC_TARGET does not select an actor");
    Check(!client.SendTarget(0) && !client.SendTarget(9001) && !client.SendTarget(88888) && !client.SendTarget(5003) && !client.SendTarget(5004),"target rejects empty clear, self, unknown, player and dead actors");
    if(scenario==Scenario::TargetBadHP){
        Check(client.SendTarget(5002),"bad HP fixture request queues");actorPermit.store(1);until([&]{return !client.Connected();});
        Check(client.GetState()==GameState::Failed && client.Code()=="PROTOCOL_ERROR" && !client.Target().hpKnown && !client.Target().requestsQueued,"HP above one hundred rejected and state erased");server.Join();return;
    }
    Check(client.SendTarget(5001),"NPC target queues");
    Check(client.Target().requestedVid==5001 && !client.Target().vid && !client.Target().hpKnown &&
        client.Target().requestsQueued==1 && !client.Target().requestsSent,"selection queue cannot invent server acknowledgement or HP");
    Check(!client.SendTarget(5001) && !client.SendTarget(5002),"duplicate targets and rapid target changes do not flood the stream");
    actorPermit.store(1);stage(2);
    Check(client.Target().vid==5001 && client.Target().requestedVid==5001 && !client.Target().hpKnown && !client.Target().hpPercent &&
        client.Target().requestsSent==1 && client.Target().updatesReceived==2,"NPC is acknowledged without exposing an HP bar");
    Check(client.Actors().at(5001).name=="Vendedora" && client.Target().revision>=3,"target metadata updates participate in HUD revision");
    nextRequest(5002);Check(!client.Target().vid && !client.Target().hpKnown && !client.Target().hpPercent,"changing target erases prior HP until matching acknowledgement");
    actorPermit.store(2);stage(3);
    Check(client.Target().vid==5002 && client.Target().hpKnown && client.Target().hpPercent==37 && client.Target().staleUpdates==3 && client.Target().updatesReceived==5,
        "only matching real enemy acknowledgement supplies HP, stale and unknown target updates ignored");
    Check(client.SendTarget(0),"clear target queues without cadence delay");
    Check(!client.Target().requestedVid && !client.Target().vid && !client.Target().hpKnown && client.Target().clearRequestsQueued==1 &&
        !client.Target().clearRequestsSent && client.Target().requestsSent==2,"local clear is immediate and differs from socket sent clear");
    actorPermit.store(3);stage(4);
    Check(!client.Target().vid && !client.Target().hpKnown && client.Target().staleUpdates==4 && client.Target().clearRequestsSent==1 && client.Target().requestsSent==3,
        "late acknowledgement after user clear cannot reopen target and clear frame is measured on write");
    nextRequest(5002);actorPermit.store(4);stage(5);
    Check(client.Target().vid==5002 && client.Target().hpKnown && client.Target().hpPercent==0,"real zero HP is known HP rather than a missing response");
    actorPermit.store(5);stage(6);
    Check(!client.Target().vid && !client.Target().requestedVid && !client.Target().hpKnown && client.Target().clears==2 && client.Actors().count(5002),
        "DEL invalidates target even when VID is subsequently reused and late HP arrives");
    nextRequest(5002);actorPermit.store(6);stage(7);
    Check(!client.Target().requestedVid && !client.Target().hpKnown && client.Target().clears==3 && !client.SendTarget(5002),"death clears target and prevents reselection of corpse");
    nextRequest(5001);actorPermit.store(7);stage(8);
    Check(!client.Target().requestedVid && !client.Target().hpKnown && client.Target().clears==4,"replacement ADD invalidates old identity and rejects late HP");
    nextRequest(5001);actorPermit.store(8);stage(9);
    Check(!client.Target().requestedVid && !client.Target().hpKnown && client.Target().clears==5,"server authoritative target zero clears selected NPC without a local request");
    actorPermit.store(9);stage(10);
    const auto& vein=client.Actors().at(5005);
    Check(vein.race==20053&&vein.type==1&&vein.name=="Veta de Jade","original ore vein arrives as a named NPC");
    nextRequest(5005);actorPermit.store(10);stage(11);
    Check(client.Target().vid==5005&&!client.Target().hpKnown,"ore selection never displays enemy health");
    actorPermit.store(11);stage(12);
    Check(!client.Actors().count(5005)&&!client.Target().vid&&!client.Target().requestedVid&&
          !client.SendTarget(5005),"expired ore clears the target, ignoring the stale selection response");
    nextRequest(5001);actorPermit.store(12);client.Cancel();
    Check(!client.Target().requestedVid && !client.Target().vid && !client.Target().hpKnown && !client.Target().requestsQueued && !client.Target().requestsSent &&
        !client.Target().updatesReceived && !client.Target().revision && !client.SendTarget(5001),"cancellation erases pending target packets, server HP and diagnostic counters");server.Join();
    Check(!client.Start({"bad",0},"fixture",1) && !client.Target().requestedVid && !client.Target().revision,"failed restart retains no target identity");
}
void NpcTest(Scenario scenario){
    actorPermit.store(0);Server server([scenario](Socket socket){Protocol(socket,scenario);});GameClient client;
    Check(!client.ClickNpc(1)&&!client.CloseShop()&&!client.CloseDialogue()&&!client.AnswerDialogue(0),"NPC methods reject outside world");
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"NPC fixture start");Wait(client);
    Check(client.SelectCharacter(0),"NPC fixture select");Wait(client);Check(client.EnterWorld(),"NPC fixture enter");Wait(client);
    auto until=[&](const std::function<bool()>& ready){const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);while(client.Connected()&&!ready()&&std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}Check(ready(),"NPC fixture timed out");};
    if(scenario!=Scenario::NpcInteraction&&scenario!=Scenario::NpcGone){until([&]{return !client.Connected();});Check(client.Code()==(scenario==Scenario::NpcTruncated?"DISCONNECTED":"PROTOCOL_ERROR")&&!client.NpcInteraction().revision,"invalid NPC frame fails and clears state");server.Join();return;}
    auto stage=[&](unsigned s){until([&]{return client.PingsAnswered()>=10+s;});Check(client.GetState()==GameState::World,"NPC stays world");};
    stage(1);Check(!client.ClickNpc(9001)&&!client.ClickNpc(5002)&&!client.ClickNpc(5003)&&!client.ClickNpc(55555),"NPC clicks exclude self, enemy, far and unknown");
    Check(client.ClickNpc(5001)&&client.NpcInteraction().awaitingReply&&!client.NpcInteraction().clicksSent&&!client.ClickNpc(5001),"queued click does not invent a reply and duplicate is rejected");actorPermit.store(1);stage(2);
    Check(client.NpcInteraction().dialogue.visible&&client.NpcInteraction().dialogue.choices.size()==2&&client.NpcInteraction().clicksSent==1,"real encrypted dialogue displayed");
    Check(!client.AnswerDialogue(2)&&client.AnswerDialogue(0)&&!client.AnswerDialogue(0),"only a displayed answer can be queued once");actorPermit.store(2);stage(3);
    Check(client.NpcInteraction().dialogue.next&&client.NpcInteraction().answersSent==1&&client.CloseDialogue(),"real next response and original resume action");actorPermit.store(3);stage(4);
    if(scenario==Scenario::NpcGone){
        Check(!client.NpcInteraction().shop.open&&!client.NpcInteraction().dialogue.visible&&client.NpcInteraction().shopClosing&&!client.Actors().count(5001)&&!client.ClickNpc(5001),"NPC removal closes catalog and sends END without retaining actor identity");
    }else{
        Check(client.NpcInteraction().shop.open&&!client.NpcInteraction().dialogue.visible&&client.NpcInteraction().shop.tabs[0].items[0].vnum==27001&&client.NpcInteraction().shop.tabs[0].items[0].price==30,"shop is decoded; invisible DONE cannot close shop");
        Check(client.CloseShop()&&!client.NpcInteraction().shop.open&&!client.NpcInteraction().shopClosesSent&&!client.ClickNpc(5001),"local close differs from sent/acknowledged END");
    }
    actorPermit.store(4);stage(5);
    Check(client.NpcInteraction().shopClosesSent==1&&client.NpcInteraction().shopEnds==1&&!client.NpcInteraction().shopClosing,"real shop end confirmed");
    actorPermit.store(5);client.Cancel();Check(!client.NpcInteraction().revision&&!client.NpcInteraction().shop.open&&client.NpcInteraction().dialogue.text.empty(),"cancellation clears dialogue, catalog, IDs and counters");server.Join();
}
void InventoryActionsTest(bool denied=false){
    actorPermit.store(0);Server server([denied](Socket socket){Protocol(socket,denied?Scenario::InventoryDenied:Scenario::InventoryActions);});GameClient client;
    Check(!client.SyncInventory()&&!client.MoveItem({1,0},{1,1})&&!client.BuyShopItem(0,1,1),"item actions outside world rejected");
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"inventory fixture start");Wait(client);Check(client.SelectCharacter(0),"inventory select");Wait(client);Check(client.EnterWorld(),"inventory enter");Wait(client);
    const auto until=[&](const std::function<bool()>& f){const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);while(client.Connected()&&!f()&&std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}Check(f(),"inventory fixture timed out");};
    const auto stage=[&](unsigned n){until([&]{return client.PingsAnswered()>=10+n;});Check(client.GetState()==GameState::World,"items remain in world");};
    until([&]{return client.World().itemsSeen==1&&client.PingsAnswered()>=10;});Check(client.SyncInventory()&&!client.SyncInventory()&&client.Inventory().action.pending,"one pending sync");stage(1);
    Check(client.Inventory().ready&&!client.Inventory().action.pending&&client.World().points[11]==10000,"real state and gold received");
    if(denied){Check(client.ClickNpc(5001),"denied test opens shop");actorPermit.store(1);stage(2);Check(client.BuyShopItem(0,14000,500),"request denied buy");actorPermit.store(2);stage(3);
        Check(!client.Inventory().action.pending&&client.Inventory().action.rejected==1&&client.World().points[11]==10000&&InventoryItemCount(client.Inventory(),14000)==0,"explicit rejection neither charges nor fabricates item");actorPermit.store(3);client.Cancel();server.Join();return;}
    Check(!client.MoveItem({1,0},{1,0})&&!client.MoveItem({1,0},{1,269})&&client.MoveItem({1,0},{2,274}),"valid empty equipment slot and locked-cell rejection");
    Check(FindInventoryItem(client.Inventory(),{1,0})&&!FindInventoryItem(client.Inventory(),{1,274}),"no optimistic move");actorPermit.store(1);stage(2);
    Check(client.Inventory().action.pending&&!FindInventoryItem(client.Inventory(),{1,274}),"DELETE alone does not confirm destination");actorPermit.store(2);stage(3);
    Check(!client.Inventory().action.pending&&FindInventoryItem(client.Inventory(),{2,274})->vnum==19,"matching SET confirms equipment");
    Check(client.ClickNpc(5001),"open trade NPC");actorPermit.store(3);stage(4);
    Check(!client.BuyShopItem(0,14000,501)&&!client.BuyShopItem(40,14000,500)&&client.BuyShopItem(0,14000,500),"buy rejects stale price and bounds");actorPermit.store(4);stage(5);
    Check(client.Inventory().action.pending&&!FindInventoryItem(client.Inventory(),{1,1}),"gold deduction alone is not purchase confirmation");actorPermit.store(5);stage(6);
    Check(!client.Inventory().action.pending&&FindInventoryItem(client.Inventory(),{1,1})->vnum==14000,"real item and gold confirm purchase");
    Check(!client.QuoteBatchSale({})&&!client.QuoteBatchSale({{1,1},{1,1}})&&
          !client.QuoteBatchSale({{1,1},{1,256}})&&!client.QuoteBatchSale({{1,1},{1,45}})&&
          !client.QuoteBatchSale(std::vector<ItemPosition>(9,{1,1})),"reject invalid batches");
    Check(client.QuoteBatchSale({{1,1},{1,46}}),"request server price for two stacks");actorPermit.store(6);stage(7);
    Check(client.Inventory().sale.valid&&client.Inventory().sale.total==100&&!client.ConfirmSale(90)&&client.ConfirmSale(91),"only matching explicit quote token commits sale");actorPermit.store(7);stage(8);
    Check(client.Inventory().action.pending,"sale waits for server result as well as item/gold");actorPermit.store(8);stage(9);
    Check(!client.Inventory().action.pending&&!client.Inventory().sale.valid&&client.World().points[11]==9600,"sale is received, token consumed");
    Check(!client.ExpandInventory(1)&&client.ExpandInventory(0),"expansion rank checked");actorPermit.store(9);stage(10);
    Check(client.Inventory().capacity==110&&client.World().points[11]==4600&&!client.Inventory().action.pending,"capacity/price/result confirmed");
    Check(client.SortInventory(),"sort fixed command");actorPermit.store(10);stage(11);
    Check(!client.Inventory().action.pending&&client.Inventory().action.completed==7&&client.Inventory().action.sentByKind[3]==1&&client.Inventory().action.sentByKind[5]==1,"separate queued/sent/completed counters");
    Check(client.CloseShop(),"close after commerce");actorPermit.store(11);stage(12);actorPermit.store(12);client.Cancel();Check(client.Inventory().items.empty()&&!client.Inventory().action.sent,"cancel clears all inventory state");server.Join();
}
void ConsumableTest(){
    actorPermit.store(0);Server server([](Socket s){Protocol(s,Scenario::InventoryUse);});GameClient client;
    GameInventory bag;
    bag.items[{1,90}].vnum=29110;bag.items[{1,90}].count=1;
    bag.items[{5,1}].vnum=27800;bag.items[{5,1}].count=1;
    bag.items[{1,274}].vnum=27590;bag.items[{1,274}].count=1;bag.items[{1,274}].sockets[2]=40;
    Check(ProfessionKit(bag).baited&&ProfessionKit(bag).bait==270&&ProfessionKit(bag).pick==270,"equipment and inaccessible tools");
    bag.items[{1,3}].vnum=27802;bag.items[{1,3}].count=7;
    bag.items[{1,4}].vnum=27800;bag.items[{1,4}].count=12;
    bag.items[{1,91}].vnum=27801;bag.items[{1,91}].count=10;
    Check(ProfessionKit(bag).baitTotal==19,"accessible bait stacks only");
    for(unsigned i=0;i<20;++i)Check(IsRod(27400+10*i),"PC rod catalogue");
    for(unsigned i=0;i<10;++i)Check(IsPick(29101+i),"PC pick catalogue");
    for(unsigned i=0;i<3;++i){
        auto bait=bag;
        bait.items[{1,3}].vnum=27800+i;
        Check(ProfessionKit(bait).bait==3&&ProfessionKit(bait).baitTotal==19,"PC bait catalogue");
    }
    Check(!IsPick(29100)&&!IsPick(29111)&&!IsRod(27390)&&!IsRod(27600),"tool range boundaries");
    for(unsigned i=0;i<18;++i)Check(RawOre(i<13?20047+i:30301+i-13)==50601+i,"vein product");
    for(unsigned v:{0,20046,20060,30300,30306})Check(!RawOre(v),"non-vein");
    bag.items[{1,8}].vnum=29101;bag.items[{1,8}].count=1;
    Check(ProfessionKit(bag).baitCount==7&&ProfessionKit(bag).pick==8&&!IsRod(27401)&&!IsVein(20060),"bait and tool limits");
    InventoryItem dummy;dummy.vnum=27001;dummy.count=1;Check(!client.UseItem({1,0},dummy),"USE outside world rejected");
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"use fixture start");Wait(client);Check(client.SelectCharacter(0),"use select");Wait(client);Check(client.EnterWorld(),"use enter");Wait(client);
    const auto until=[&](const std::function<bool()>& f){const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(8);while(client.Connected()&&!f()&&std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}Check(f(),"consumable fixture timed out");};
    const auto stage=[&](unsigned n){until([&]{return client.PingsAnswered()>=10+n;});Check(client.GetState()==GameState::World,"use remains in world");};
    until([&]{return client.PingsAnswered()>=10;});Check(client.SyncInventory(),"use sync");stage(1);
    auto potion=*FindInventoryItem(client.Inventory(),{1,269});auto stale=potion;stale.sockets[0]=1;
    Check(!client.UseItem({5,269},potion)&&!client.UseItem({1,270},potion)&&!client.UseItem({1,269},stale),"wrong windows, equipment and stale complete snapshots rejected");
    Check(client.UseItem({1,269},potion)&&!client.UseItem({1,269},potion),"one pending use only");
    Check(FindInventoryItem(client.Inventory(),{1,269})->count==2,"no optimistic potion consumption");actorPermit.store(1);stage(2);
    Check(client.Inventory().action.pending&&client.Inventory().action.completed==1,"gold and unrelated reward do not confirm use");actorPermit.store(2);stage(3);
    Check(!client.Inventory().action.pending&&FindInventoryItem(client.Inventory(),{1,269})->count==1,"one-unit server decrease confirms use");
    const auto chest=*FindInventoryItem(client.Inventory(),{1,1});Check(client.UseItem({1,1},chest),"chest request");actorPermit.store(3);stage(4);
    Check(client.Inventory().action.pending,"reward alone does not consume chest");actorPermit.store(4);stage(5);
    Check(!client.Inventory().action.pending&&!FindInventoryItem(client.Inventory(),{1,1}),"last unit removal confirms use");
    potion=*FindInventoryItem(client.Inventory(),{1,269});Check(client.UseItem({1,269},potion),"last potion request");actorPermit.store(5);stage(6);
    Check(client.Inventory().action.pending,"different item reusing same cell is not confirmation");actorPermit.store(6);
    until([&]{return !client.Inventory().action.pending;});Check(client.Inventory().action.timeouts==1&&client.Inventory().action.completed==3&&client.Inventory().action.sentByKind[8]==3,"no response releases gate without fake success or automatic retry");
    actorPermit.store(7);client.Cancel();Check(client.Inventory().items.empty()&&client.Inventory().action.sentByKind[8]==0,"use state resets on cancel");server.Join();
}
void NinjaBowTest(Scenario scenario=Scenario::NinjaBow){
    actorPermit.store(0);
    Server server([=](Socket socket){Protocol(socket,scenario);});
    GameClient client;
    Check(!client.SendBowAttack(5002,2000),"bow rejects a shot outside the world");
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"bow test login");
    Wait(client);Check(client.SelectCharacter(0),"bow test selects character");Wait(client);
    Check(client.EnterWorld(),"bow test enters the world");Wait(client);
    const auto stage=[&](unsigned n){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
        while(client.Connected()&&client.PingsAnswered()<10+n&&std::chrono::steady_clock::now()<end){
            client.Poll();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        Check(client.GetState()==GameState::World&&client.PingsAnswered()==10+n,"bow test stage");
    };
    stage(1);Check(client.SendTarget(5002),"bow test requests target");
    actorPermit.store(1);stage(2);
    Check(!client.BeginBowAttack(5002,2000,90),"confirmed enemy is beyond bow range");
    actorPermit.store(2);stage(3);
    Check(!client.BeginBowAttack(5002,2000,90),"bow requires equipped arrows");
    actorPermit.store(3);stage(4);
    Check(!client.BeginBowAttack(5002,2000,90),"dagger group bow shot requires five mana");
    actorPermit.store(4);stage(5);
    Check(!client.BeginBowAttack(5002,2001,90)&&!client.SendMeleeAttack(5002),"bow rejects stale equipment and target is outside melee range");
    Check(!client.SendBowAttack(5002,2000),"bow cannot shoot without its motion");
    Check(client.BeginBowAttack(5002,2000,90)&&!client.BeginBowAttack(5002,2000,90),"one bow windup");
    Check(!client.SendBowAttack(5002,2000),"bow cannot release immediately");
    const bool male=scenario==Scenario::NinjaBowMale||scenario==Scenario::NinjaBowMaleFast;
    const double speed=scenario==Scenario::NinjaBowFast||scenario==Scenario::NinjaBowMaleFast?2.:1.;
    const auto started=std::chrono::steady_clock::now();
    if(scenario==Scenario::NinjaBowCancel){
        client.CancelBowAttack();Check(!client.BeginBowAttack(5002,2000,90),"cancel retains bow recovery");
    }
    const double release=(male?.559611:.85)/speed;
    while(std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count()<release+.006){
        client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    if(scenario==Scenario::NinjaBowCancel){
        Check(!client.SendBowAttack(5002,2000)&&client.Combat().attacksQueued==0,"canceled windup sends no arrow");
        actorPermit.store(5);stage(6);actorPermit.store(6);client.Cancel();server.Join();return;
    }
    Check(client.SendBowAttack(5002,2000)&&!client.SendBowAttack(5002,2000),"one shot at the original release time");
    const auto* arrows=FindInventoryItem(client.Inventory(),{1,279});
    Check(client.Combat().attacksQueued==1&&!client.Combat().attacksSent&&!client.Combat().damagePacketsReceived&&
          arrows&&arrows->count==1&&client.World().points[7]==5,"bow waits for authoritative damage, arrow and mana updates");
    actorPermit.store(5);stage(6);
    Check(client.Combat().attacksSent==1&&client.Combat().damagePacketsReceived==1&&
          !FindInventoryItem(client.Inventory(),{1,279})&&client.World().points[7]==0,"bow accepts live damage and resource changes");
    actorPermit.store(6);client.Cancel();server.Join();
}
void ManageTest(Scenario scenario){
    Server server([scenario](Socket socket){Protocol(socket,scenario);});GameClient client;
    Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u,4000),"manage start");Wait(client);
    if(scenario==Scenario::ManageCreate || scenario==Scenario::ManageCreateRejected){
        Check(!client.ChooseEmpire(0) && !client.ChooseEmpire(4) && client.ChooseEmpire(1),"empire input bounds");Wait(client);
        Check(client.Code()=="EMPIRE_SELECTED" && client.Empire()==1,"empire acknowledged by roster refresh");
        Check(!client.CreateCharacter(4,"Qw001122aabb") && !client.CreateCharacter(0,"bad name") && !client.CreateCharacter(0,"Qw001122aabb",8),"create input bounds");
        Check(client.CreateCharacter(0,"Qw001122aabb"),"create starts");Wait(client);
        Check(client.GetState()==GameState::Roster,"create returns to roster");
        if(scenario==Scenario::ManageCreate)Check(client.Code()=="CHARACTER_CREATED" && client.Characters()[0].name=="Qw001122aabb" && client.Characters()[0].job==0 && client.Characters()[0].level==1,"creation confirmation decoded");
        else Check(client.Code()=="CREATE_REJECTED" && !client.Characters()[0].id,"server creation failure does not create a fake character");
    }else{
        Check(!client.DeleteCharacter(1,"1234567") && !client.DeleteCharacter(0,"12345678") && !client.DeleteCharacter(0,"abc1234"),"delete input bounds");
        Check(client.DeleteCharacter(0,"1234567"),"delete starts");Wait(client);
        Check(client.GetState()==GameState::Roster,"delete returns to roster");
        if(scenario==Scenario::ManageDelete)Check(client.Code()=="CHARACTER_DELETED" && !client.Characters()[0].id,"delete requires confirmed slot");
        else Check(client.Code()=="DELETE_REJECTED" && client.Characters()[0].id==101,"rejected delete preserves character");
    }
    client.Cancel();server.Join();
}
}
#ifndef M2_GAME_FIXTURE_HELPERS_ONLY
int main(int argc,char** argv){
    try{
        {
            GameActor rider{};
            rider.type=6;rider.race=0;rider.nameReceived=true;
            for(unsigned mount=20100;mount<=20110;++mount){
                rider.mountVnum=mount;
                Check(VisibleHorse(rider)==(mount>20100&&mount<20110?mount:0),"remote horse range");
                Check(IsBeginnerHorse(mount)==(mount>=20101&&mount<=20103),"beginner horse combat restrictions");
            }
            rider.mountVnum=20104;rider.dead=true;
            Check(!VisibleHorse(rider),"dead player has no horse");
            rider.dead=false;rider.nameReceived=false;
            Check(!VisibleHorse(rider),"incomplete actor has no horse");
            rider.nameReceived=true;rider.affects[0]=1u<<(2-1);
            Check(!VisibleHorse(rider),"invisible player has no horse");
            rider.affects[0]=0;rider.type=1;
            Check(!VisibleHorse(rider),"NPC packet cannot create a rider");
        }
#ifdef _WIN32
        WSADATA startup;Check(WSAStartup(MAKEWORD(2,2),&startup)==0,"Winsock initialization");
#endif
        Check(sodium_init()>=0,"sodium initialization");
        if(argc==2&&std::string(argv[1])=="--party"){
            PartyTest();
            std::cout<<"PASS party, guild chat, war and trade\n";
            return 0;
        }
        ScenarioTest(Scenario::FourRoster,GameState::Roster,"ROSTER_READY",true);
        ScenarioTest(Scenario::EmptyRoster,GameState::Roster,"ROSTER_READY",true);
        ScenarioTest(Scenario::ThreeRoster,GameState::Roster,"ROSTER_READY",true);
        ScenarioTest(Scenario::Rejected,GameState::Rejected,"NOID",true);
        ScenarioTest(Scenario::BadToken,GameState::Failed,"KEY_EXCHANGE",false);
        ScenarioTest(Scenario::WrongEndpoint,GameState::Failed,"WRONG_ENDPOINT",true);
        ScenarioTest(Scenario::Malformed,GameState::Failed,"PROTOCOL_ERROR",true);
        ScenarioTest(Scenario::Truncated,GameState::Failed,"DISCONNECTED",true);
        ScenarioTest(Scenario::BadName,GameState::Failed,"PROTOCOL_ERROR",true);
        ScenarioTest(Scenario::Duplicate,GameState::Failed,"PROTOCOL_ERROR",true);
        ScenarioTest(Scenario::OutOfOrder,GameState::Failed,"PROTOCOL_ERROR",true);
        WorldTest(Scenario::World);WorldTest(Scenario::MainLength);WorldTest(Scenario::MainOrder);WorldTest(Scenario::MainTruncated);WorldTest(Scenario::WorldUnknown);
        WorldTest(Scenario::QuestLength);WorldTest(Scenario::QuestFlags);WorldTest(Scenario::QuestTruncated);
        MovementTest(false);MovementTest(true);AttributeTest();QuestJournalTest();TransferTest();CharacterCoreTest();QuestPortalTransferTest(false);QuestPortalTransferTest(true);
        ActorSamplingTest();ActorTest(Scenario::ActorActions);ActorTest(Scenario::Actors);ActorTest(Scenario::ActorCapacity);ActorTest(Scenario::ActorLegacyUnsignedDuration);
        for(const auto scenario:{Scenario::ActorBadAngle,Scenario::ActorBadName,Scenario::ActorBadSync,Scenario::ActorBadSpeedFrame,Scenario::ActorBadAddFrame,Scenario::ActorBadWalk,Scenario::ActorBadFunction})ActorTest(scenario);
        for(const auto scenario:{Scenario::Targets,Scenario::TargetBadLength,Scenario::TargetBadHP,Scenario::TargetTruncated})TargetTest(scenario);
        for(const auto scenario:{Scenario::NpcInteraction,Scenario::NpcGone,Scenario::NpcBadScript,Scenario::NpcBadShop,Scenario::NpcTruncated})NpcTest(scenario);
        PartyTest();InventoryActionsTest();InventoryActionsTest(true);ConsumableTest();NinjaBowTest();
        ManageTest(Scenario::ManageCreate);ManageTest(Scenario::ManageCreateRejected);ManageTest(Scenario::ManageDelete);ManageTest(Scenario::ManageDeleteRejected);
        {Server server([](Socket socket){Protocol(socket,Scenario::Disconnect);});GameClient client;Check(client.Start({"127.0.0.1",server.port},"phase5fixture",0x12345678u),"disconnect start");Wait(client);Check(client.GetState()==GameState::Roster,"roster before disconnect");const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(2);while(client.Connected() && std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}Check(client.GetState()==GameState::Failed && client.Code()=="DISCONNECTED","later EOF detected");Check(!client.Empire() && client.Characters()[0].name.empty(),"EOF clears roster");server.Join();}
        {Server server([](Socket){std::this_thread::sleep_for(std::chrono::milliseconds(120));});GameClient client;Check(client.Start({"127.0.0.1",server.port},"phase5fixture",1,40),"timeout start");Wait(client);Check(client.Code()=="TIMEOUT","timeout code");server.Join();}
        {Server server([](Socket){std::this_thread::sleep_for(std::chrono::milliseconds(80));});GameClient client;Check(client.Start({"127.0.0.1",server.port},"phase5fixture",1),"cancel start");const auto end=std::chrono::steady_clock::now()+std::chrono::milliseconds(500);while(!server.accepted.load() && client.Busy() && std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}Check(server.accepted.load(),"cancel connected");client.Cancel();Check(client.GetState()==GameState::Cancelled && !client.Connected(),"cancel state");server.Join();}
        {GameClient client;Check(!client.Start({"localhost",11011},"user",1) && client.Code()=="INVALID_INPUT","DNS not accepted");Check(!client.Start({"127.0.0.1",0},"user",1),"zero port");Check(!client.Start({"127.0.0.1",11011},"user",0),"zero login key");Check(!client.Start({"127.0.0.1",11011},std::string(31,'x'),1),"login bound");Check(!client.Start({"127.0.0.1",11011},std::string("a\0b",3),1),"login NUL bound");}
        std::cout<<"PASS game client: encrypted LOGIN2, rosters, world, attributes and point debits, MOVE/WAIT, remote actors, real target HP/lifecycle, cancellation and encrypted pings\n";return 0;
    }catch(const std::exception& error){std::cerr<<"FAIL game client: "<<error.what()<<'\n';return 1;}
}
#endif
