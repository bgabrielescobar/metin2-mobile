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
#include <cerrno>
#include <fcntl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <limits>
#include <mutex>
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
constexpr std::uint16_t Login3=0x0102,AuthSuccess=0x0108,LoginFailure=0x0106;
constexpr std::size_t MaxBuffer=65536;
void Erase(std::string& value){if(!value.empty())sodium_memzero(value.data(),value.size());value.clear();}
void Erase(std::vector<unsigned char>& value){if(!value.empty())sodium_memzero(value.data(),value.size());value.clear();}
std::uint16_t Read16(const unsigned char* p){return std::uint16_t(p[0])|(std::uint16_t(p[1])<<8);}
std::uint32_t Read32(const unsigned char* p){return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}
void Write16(unsigned char* p,std::uint16_t value){p[0]=value&255;p[1]=value>>8;}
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

struct AuthClient::Impl {
    Socket socket=Invalid;AuthState state=AuthState::Idle;
    std::string code,message,login,password;
    Clock::time_point deadline{};Cipher cipher;
    std::vector<unsigned char> input,output;
    std::size_t outputOffset=0;
    std::uint32_t loginKey=0;bool secure=false,loginSent=false;
    bool Busy()const{return state==AuthState::Connecting || state==AuthState::Handshake || state==AuthState::Authenticating;}
    void CloseAndErase(){if(socket!=Invalid){Close(socket);socket=Invalid;}Erase(login);Erase(password);Erase(input);Erase(output);outputOffset=0;cipher.Reset();}
    void Finish(AuthState terminal,const char* failure,const char* text){state=terminal;code=failure;message=text;CloseAndErase();}
    void Fail(const char* failure,const char* text){loginKey=0;Finish(AuthState::Failed,failure,text);}
    bool Queue(const void* data,std::size_t size){
        if(output.size()+size>MaxBuffer){Fail("BUFFER_LIMIT","El servidor envió demasiados datos.");return false;}
        const auto old=output.size();output.resize(old+size);std::memcpy(output.data()+old,data,size);if(cipher.active)cipher.Apply(output.data()+old,size,true);return true;
    }
    bool SendLogin(){
        if(!cipher.active || loginSent){Fail("PROTOCOL_ERROR","La autenticación segura no está preparada.");return false;}
        std::array<unsigned char,52> packet{};Write16(packet.data(),Login3);Write16(packet.data()+2,packet.size());
        std::memcpy(packet.data()+4,login.data(),login.size());std::memcpy(packet.data()+35,password.data(),password.size());
        const bool queued=Queue(packet.data(),packet.size());sodium_memzero(packet.data(),packet.size());Erase(login);Erase(password);
        if(queued){loginSent=true;state=AuthState::Authenticating;code="AUTHENTICATING";message="Comprobando la cuenta...";}return queued;
    }
    bool Parse(){
        while(Busy() && input.size()>=4){
            const auto header=Read16(input.data()),size=Read16(input.data()+2);
            std::size_t expected=0;
            switch(header){case GC::PHASE:expected=5;break;case GC::PING:expected=8;break;case GC::KEY_CHALLENGE:expected=72;break;case GC::KEY_COMPLETE:expected=76;break;case AuthSuccess:expected=9;break;case LoginFailure:expected=13;break;default:Fail("PROTOCOL_ERROR","Respuesta desconocida del servidor.");return false;}
            if(size!=expected){Fail("PROTOCOL_ERROR","Respuesta incompleta o incompatible del servidor.");return false;}
            if(input.size()<size)return true;
            std::array<unsigned char,76> packet{};std::memcpy(packet.data(),input.data(),size);
            input.erase(input.begin(),input.begin()+size);
            if(header==GC::KEY_CHALLENGE){
                if(cipher.active || loginSent){Fail("PROTOCOL_ERROR","Intercambio de claves repetido.");return false;}
                TPacketGCKeyChallenge challenge{};TPacketCGKeyResponse response{};std::memcpy(&challenge,packet.data(),sizeof(challenge));
                if(!cipher.Challenge(challenge,response)){Fail("KEY_EXCHANGE","No se pudo negociar una conexión segura.");return false;}
                if(!Queue(&response,sizeof(response)))return false;
            }else if(header==GC::KEY_COMPLETE){
                TPacketGCKeyComplete complete{};std::memcpy(&complete,packet.data(),sizeof(complete));
                if(!cipher.Complete(complete)){Fail("KEY_EXCHANGE","El servidor no completó la conexión segura.");return false;}
                secure=true;
                // The same TCP read can hold plaintext KEY_COMPLETE followed by
                // encrypted PHASE_AUTH. Decrypt just that unread tail once.
                if(!input.empty())cipher.Apply(input.data(),input.size(),false);
            }else if(header==GC::PING){TPacketCGPong pong{CG::PONG,sizeof(TPacketCGPong)};if(!Queue(&pong,sizeof(pong)))return false;
            }else if(header==GC::PHASE){
                const auto phase=packet[4];
                if(phase==0){Fail("SERVER_CLOSED","El servidor cerró la conexión.");return false;}
                if(phase==10){if(!SendLogin())return false;}
                else if(phase!=1 || loginSent){Fail("WRONG_ENDPOINT","Este puerto no corresponde al acceso de cuentas.");return false;}
            }else if(header==AuthSuccess){
                if(!cipher.active || !loginSent){Fail("PROTOCOL_ERROR","Autenticación recibida fuera de orden.");return false;}
                const auto key=Read32(packet.data()+4);
                if(packet[8]!=1 || !key){loginKey=0;Finish(AuthState::Rejected,"BESAMEKEY","El servidor rechazó la sesión.");}
                else{loginKey=key;Finish(AuthState::Authenticated,"AUTHENTICATED","Cuenta verificada. Selección de personaje pendiente.");}
                return false;
            }else if(header==LoginFailure){
                if(!cipher.active || !loginSent){Fail("PROTOCOL_ERROR","Rechazo recibido fuera de orden.");return false;}
                const auto* status=packet.data()+4;const auto* end=static_cast<const unsigned char*>(std::memchr(status,0,9));
                if(!end || end==status || !std::all_of(status,end,[](unsigned char c){return (c>='A'&&c<='Z') || (c>='0'&&c<='9') || c=='_';})){Fail("PROTOCOL_ERROR","Código de respuesta inválido.");return false;}
                const std::string failure(reinterpret_cast<const char*>(status),reinterpret_cast<const char*>(end));
                loginKey=0;Finish(AuthState::Rejected,failure.c_str(),failure=="WRONGPWD"?"Contraseña incorrecta.":failure=="NOID"?"La cuenta no existe.":failure=="ALREADY"?"La cuenta ya está conectada.":"El servidor rechazó el acceso.");return false;
            }
        }
        return Busy();
    }
};

AuthClient::AuthClient():impl_(new Impl){}
AuthClient::~AuthClient(){sodium_memzero(&impl_->loginKey,sizeof(impl_->loginKey));impl_->CloseAndErase();}
bool AuthClient::Start(const Endpoint& endpoint,const Credentials& credentials,std::uint32_t timeoutMs){
    auto& a=*impl_;a.CloseAndErase();a.state=State::Idle;a.code.clear();a.message.clear();a.loginKey=0;a.secure=false;a.loginSent=false;
    if(sodium_init()<0 || !SocketInit()){a.Fail("INITIALIZATION","No se pudo preparar la conexión.");return false;}
    sockaddr_in address{};address.sin_family=AF_INET;address.sin_port=htons(endpoint.port);
    if(!endpoint.port || !timeoutMs || timeoutMs>60000 || endpoint.address.size()>15 || endpoint.address.find('\0')!=std::string::npos || !ValidText(credentials.login,30) || !ValidText(credentials.password,16) || inet_pton(AF_INET,endpoint.address.c_str(),&address.sin_addr)!=1){a.Fail("INVALID_INPUT","Revisa el servidor, usuario y contraseña.");return false;}
    a.socket=::socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(a.socket==Invalid || !Nonblocking(a.socket)){a.Fail("CONNECT_FAILED","No se pudo abrir la conexión.");return false;}
#ifndef _WIN32
    if(a.socket>=FD_SETSIZE){a.Fail("SOCKET_LIMIT","No se pudo reservar una conexión segura.");return false;}
#endif
    a.login=credentials.login;a.password=credentials.password;a.deadline=Clock::now()+std::chrono::milliseconds(timeoutMs);
    const int connected=::connect(a.socket,reinterpret_cast<const sockaddr*>(&address),sizeof(address));
    if(connected!=0 && !WouldBlock()){a.Fail("CONNECT_FAILED","No se pudo conectar al servidor.");return false;}
    a.state=connected==0?State::Handshake:State::Connecting;a.code=connected==0?"HANDSHAKE":"CONNECTING";a.message="Conectando al servidor...";return true;
}
void AuthClient::Poll(){
    auto& a=*impl_;if(!a.Busy())return;
    if(Clock::now()>=a.deadline){a.Fail("TIMEOUT","El servidor tardó demasiado en responder.");return;}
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
    if(FD_ISSET(a.socket,&readable))for(unsigned attempt=0;attempt<8 && a.Busy();++attempt){
        std::array<unsigned char,4096> buffer{};
        const int count=::recv(a.socket,reinterpret_cast<char*>(buffer.data()),static_cast<int>(buffer.size()),0);
        if(count==0){a.Fail("DISCONNECTED","El servidor cerró la conexión.");return;}
        if(count<0){if(!WouldBlock())a.Fail("SOCKET_ERROR","No se pudo recibir la respuesta.");break;}
        if(a.input.size()+static_cast<std::size_t>(count)>MaxBuffer){a.Fail("BUFFER_LIMIT","El servidor envió demasiados datos.");return;}
        if(a.cipher.active)a.cipher.Apply(buffer.data(),count,false);
        a.input.insert(a.input.end(),buffer.begin(),buffer.begin()+count);
        if(!a.Parse())return;
    }
    if(a.Busy() && a.outputOffset<a.output.size()){
#ifdef MSG_NOSIGNAL
        constexpr int flags=MSG_NOSIGNAL;
#else
        constexpr int flags=0;
#endif
        const int sent=::send(a.socket,reinterpret_cast<const char*>(a.output.data()+a.outputOffset),static_cast<int>(a.output.size()-a.outputOffset),flags);
        if(sent<0){if(!WouldBlock())a.Fail("SOCKET_ERROR","No se pudo enviar la solicitud.");return;}
        if(!sent){a.Fail("DISCONNECTED","El servidor cerró la conexión.");return;}
        a.outputOffset+=sent;
        if(a.outputOffset==a.output.size()){Erase(a.output);a.outputOffset=0;}
    }
}
void AuthClient::Cancel(){auto& a=*impl_;a.loginKey=0;a.Finish(State::Cancelled,"CANCELLED","Conexión cancelada.");}
AuthClient::State AuthClient::GetState()const{return impl_->state;}
bool AuthClient::Busy()const{return impl_->Busy();}
bool AuthClient::Secure()const{return impl_->secure;}
const std::string& AuthClient::Code()const{return impl_->code;}
const std::string& AuthClient::Message()const{return impl_->message;}
std::uint32_t AuthClient::LoginKey()const{return impl_->loginKey;}
std::uint32_t AuthClient::TakeLoginKey(){const auto key=impl_->loginKey;sodium_memzero(&impl_->loginKey,sizeof(impl_->loginKey));return key;}
const char* AuthClient::StateName(State state){switch(state){case State::Idle:return "idle";case State::Connecting:return "connecting";case State::Handshake:return "handshake";case State::Authenticating:return "authenticating";case State::Authenticated:return "authenticated";case State::Rejected:return "rejected";case State::Failed:return "failed";case State::Cancelled:return "cancelled";}return "failed";}
}
