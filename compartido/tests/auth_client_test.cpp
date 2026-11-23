#include <m2/net/AuthClient.h>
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
#include <cstring>
#include <exception>
#include <functional>
#include <iostream>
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
    unsigned i=0;while(offset<bytes.size()){const auto amount=std::min(pieces[i++%7],bytes.size()-offset);Send(socket,bytes.data()+offset,amount);offset+=amount;std::this_thread::sleep_for(std::chrono::milliseconds(1));}
}
Bytes Receive(Socket socket,std::size_t count){Bytes bytes(count);std::size_t offset=0;
    while(offset<count){const int received=recv(socket,reinterpret_cast<char*>(bytes.data()+offset),static_cast<int>(count-offset),0);Check(received>0,"fixture receive failed");offset+=received;}
    return bytes;
}
struct Server {
    Socket listener=Invalid;std::uint16_t port=0;std::thread thread;std::exception_ptr error;std::atomic<bool> accepted{false};
    explicit Server(std::function<void(Socket)> run){
        listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);Check(listener!=Invalid,"fixture socket failed");
        sockaddr_in address{};address.sin_family=AF_INET;address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        Check(bind(listener,reinterpret_cast<const sockaddr*>(&address),sizeof(address))==0,"fixture bind failed");Check(listen(listener,1)==0,"fixture listen failed");
#ifdef _WIN32
        int size=sizeof(address);
#else
        socklen_t size=sizeof(address);
#endif
        Check(getsockname(listener,reinterpret_cast<sockaddr*>(&address),&size)==0,"fixture getsockname failed");port=ntohs(address.sin_port);
        thread=std::thread([this,run]{fd_set ready;FD_ZERO(&ready);FD_SET(listener,&ready);timeval limit{3,0};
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
enum class Scenario { Success,Rejected,BadToken,WrongEndpoint,MalformedEncrypted,Disconnect };
void Protocol(Socket socket,Scenario scenario){
    std::array<unsigned char,32> serverPk{},serverSk{};crypto_kx_keypair(serverPk.data(),serverSk.data());
    TPacketGCPhase phase{GC::PHASE,sizeof(phase),1};TPacketGCKeyChallenge challenge{};
    challenge.header=GC::KEY_CHALLENGE;challenge.length=sizeof(challenge);std::memcpy(challenge.server_pk,serverPk.data(),32);randombytes_buf(challenge.challenge,32);
    Bytes opening=Encode(phase);const auto challengeBytes=Encode(challenge);opening.insert(opening.end(),challengeBytes.begin(),challengeBytes.end());Fragment(socket,opening);
    const auto responseBytes=Receive(socket,sizeof(TPacketCGKeyResponse));TPacketCGKeyResponse response{};std::memcpy(&response,responseBytes.data(),sizeof(response));
    Check(response.header==CG::KEY_RESPONSE && response.length==sizeof(response),"key response framing");ServerCipher cipher;
    Check(crypto_kx_server_session_keys(cipher.rx.data(),cipher.tx.data(),serverPk.data(),serverSk.data(),response.client_pk)==0,"server key agreement");
    Check(crypto_auth_verify(response.challenge_response,challenge.challenge,32,cipher.rx.data())==0,"challenge response HMAC");sodium_memzero(serverSk.data(),serverSk.size());
    TPacketGCKeyComplete complete{};complete.header=GC::KEY_COMPLETE;complete.length=sizeof(complete);randombytes_buf(complete.nonce,sizeof(complete.nonce));std::array<unsigned char,32> token{};randombytes_buf(token.data(),token.size());unsigned long long length=0;
    Check(crypto_aead_xchacha20poly1305_ietf_encrypt(complete.encrypted_token,&length,token.data(),token.size(),nullptr,0,nullptr,complete.nonce,cipher.tx.data())==0,"server token encryption");sodium_memzero(token.data(),token.size());
    if(scenario==Scenario::BadToken){complete.encrypted_token[0]^=1;Send(socket,complete);return;}
    phase.phase=scenario==Scenario::WrongEndpoint?2:10;
    Bytes encryptedPhase=Encode(phase);cipher.Apply(encryptedPhase,true);
    // Deliberately coalesce plaintext KEY_COMPLETE and the beginning of the
    // encrypted stream; Fragment crosses both the packet and cipher boundary.
    Bytes combined=Encode(complete);combined.insert(combined.end(),encryptedPhase.begin(),encryptedPhase.end());Fragment(socket,combined);
    if(scenario==Scenario::WrongEndpoint)return;
    auto login=Receive(socket,52);cipher.Apply(login,false);
    Check(login[0]==2 && login[1]==1 && login[2]==52 && login[3]==0,"encrypted LOGIN3 framing");
    Check(std::memchr(login.data()+4,0,31) && std::strcmp(reinterpret_cast<const char*>(login.data()+4),"phase4fixture")==0,"LOGIN3 account field");
    Check(std::memchr(login.data()+35,0,17) && std::strcmp(reinterpret_cast<const char*>(login.data()+35),"fixture_pw45")==0,"LOGIN3 password field");sodium_memzero(login.data(),login.size());
    if(scenario==Scenario::Disconnect)return;
    // Cross 64-byte boundaries with multiple ping/pong packets and fragmented
    // reads, proving counters are continuous rather than one nonce per recv.
    for(unsigned i=0;i<10;++i){TPacketGCPing ping{GC::PING,sizeof(ping),i};auto bytes=Encode(ping);cipher.Apply(bytes,true);Fragment(socket,bytes);auto pong=Receive(socket,4);cipher.Apply(pong,false);Check(pong[0]==6 && pong[1]==0 && pong[2]==4 && pong[3]==0,"encrypted PONG");}
    Bytes outcome;
    if(scenario==Scenario::MalformedEncrypted)outcome={8,1,255,255};
    else if(scenario==Scenario::Rejected){outcome.assign(13,0);outcome[0]=6;outcome[1]=1;outcome[2]=13;std::memcpy(outcome.data()+4,"WRONGPWD",8);}
    else{outcome={8,1,9,0,0x78,0x56,0x34,0x12,1};}
    cipher.Apply(outcome,true);Fragment(socket,outcome);
}
void Wait(AuthClient& client){const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(5);while(client.Busy() && std::chrono::steady_clock::now()<end){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}Check(!client.Busy(),"client poll stalled");}
void ScenarioTest(Scenario scenario,AuthState expected,const char* code,bool secure){
    Server server([scenario](Socket socket){Protocol(socket,scenario);});AuthClient client;
    Check(client.Start({"127.0.0.1",server.port},{"phase4fixture","fixture_pw45"},4000),"fixture client start");Wait(client);
    try{server.Join();}catch(const std::exception& error){throw std::runtime_error(std::string(error.what())+"; scenario="+std::to_string(static_cast<int>(scenario))+" client_state="+AuthClient::StateName(client.GetState())+" code="+client.Code());}
    Check(client.GetState()==expected,"unexpected auth state");Check(client.Code()==code,"unexpected stable code");Check(client.Secure()==secure,"secure state proof");
    Check(client.LoginKey()==(expected==AuthState::Authenticated?0x12345678u:0u),"secret result key state");
    const auto transferred=client.TakeLoginKey();
    Check(transferred==(expected==AuthState::Authenticated?0x12345678u:0u),"key ownership transfer");
    Check(client.LoginKey()==0 && client.TakeLoginKey()==0 && client.GetState()==expected,"key transfer erased storage and kept result");
}
}
int main(){
    try{
#ifdef _WIN32
        WSADATA startup;Check(WSAStartup(MAKEWORD(2,2),&startup)==0,"Winsock initialization");
#endif
        Check(sodium_init()>=0,"sodium initialization");
        ScenarioTest(Scenario::Success,AuthState::Authenticated,"AUTHENTICATED",true);
        ScenarioTest(Scenario::Rejected,AuthState::Rejected,"WRONGPWD",true);
        ScenarioTest(Scenario::BadToken,AuthState::Failed,"KEY_EXCHANGE",false);
        ScenarioTest(Scenario::WrongEndpoint,AuthState::Failed,"WRONG_ENDPOINT",true);
        ScenarioTest(Scenario::MalformedEncrypted,AuthState::Failed,"PROTOCOL_ERROR",true);
        ScenarioTest(Scenario::Disconnect,AuthState::Failed,"DISCONNECTED",true);
        {Server server([](Socket){std::this_thread::sleep_for(std::chrono::milliseconds(120));});AuthClient client;Check(client.Start({"127.0.0.1",server.port},{"phase4fixture","fixture_pw45"},40),"timeout start");Wait(client);Check(client.Code()=="TIMEOUT","timeout code");server.Join();}
        {Server server([](Socket){std::this_thread::sleep_for(std::chrono::milliseconds(80));});AuthClient client;Check(client.Start({"127.0.0.1",server.port},{"phase4fixture","fixture_pw45"}),"cancel start");
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(500);
            while(!server.accepted.load() && client.Busy() && std::chrono::steady_clock::now()<deadline){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
            Check(server.accepted.load(),"cancel fixture did not connect");client.Cancel();Check(client.GetState()==AuthState::Cancelled && !client.Busy() && !client.LoginKey(),"cancel state");server.Join();}
        {AuthClient client;Check(!client.Start({"localhost",11000},{"user","password"}) && client.Code()=="INVALID_INPUT","DNS not accepted");Check(!client.Start({"127.0.0.1",0},{"user","password"}),"zero port");Check(!client.Start({"127.0.0.1",11000},{"user",std::string(17,'x')}),"password bound");Check(!client.Start({"127.0.0.1",11000},{std::string(31,'x'),"password"}),"login bound");Check(!client.Start({"127.0.0.1",11000},{"user",std::string("a\0b",3)}),"credential NUL bound");}
        std::cout<<"PASS auth client: encrypted fragmented success/rejection, continuous counters, bad token, wrong endpoint, malformed packets, disconnect, timeout, cancellation and input bounds\n";return 0;
    }catch(const std::exception& error){std::cerr<<"FAIL auth client: "<<error.what()<<'\n';return 1;}
}
