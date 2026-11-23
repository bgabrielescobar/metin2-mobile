#include <m2/net/AuthClient.h>
#include <sodium.h>
#include <chrono>
#include <iostream>
#include <thread>
#include <string>
int main(int argc,char** argv){
    // Optional nonsecret host/port arguments; credentials always use stdin.
    std::string address,port; m2::net::AuthCredentials credentials;
    if(argc==3){address=argv[1];port=argv[2];}
    else if(argc!=1 || !std::getline(std::cin,address)||!std::getline(std::cin,port))return 2;
    if(!std::getline(std::cin,credentials.login)||!std::getline(std::cin,credentials.password))return 2;
    unsigned long number=0;try{std::size_t used=0;number=std::stoul(port,&used);if(used!=port.size() || number>65535)return 2;}catch(...){return 2;}
    m2::net::AuthClient client;client.Start({address,static_cast<std::uint16_t>(number)},credentials);
    if(!credentials.password.empty())sodium_memzero(credentials.password.data(),credentials.password.size());credentials.password.clear();
    if(!credentials.login.empty())sodium_memzero(credentials.login.data(),credentials.login.size());credentials.login.clear();
    while(client.Busy()){client.Poll();std::this_thread::sleep_for(std::chrono::milliseconds(2));}
    std::cout<<"{\"state\":\""<<m2::net::AuthClient::StateName(client.GetState())<<"\",\"code\":\""<<client.Code()<<"\",\"success\":"<<(client.GetState()==m2::net::AuthState::Authenticated?"true":"false")<<",\"secure\":"<<(client.Secure()?"true":"false")<<",\"has_login_key\":"<<(client.LoginKey()?"true":"false")<<"}\n";
    return client.GetState()==m2::net::AuthState::Authenticated || client.GetState()==m2::net::AuthState::Rejected?0:1;
}
