#pragma once
#include <cstdint>
#include <memory>
#include <string>

namespace m2::net {
struct AuthEndpoint { std::string address; std::uint16_t port=0; };
struct AuthCredentials { std::string login,password; };
enum class AuthState { Idle,Connecting,Handshake,Authenticating,Authenticated,Rejected,Failed,Cancelled };

// One polling thread owns the client. Start/Poll never wait for network I/O or
// DNS: the endpoint must be a numeric IPv4 address. No credentials are logged
// or saved; callers must erase their own input strings when no longer needed.
class AuthClient {
public:
    using Endpoint=AuthEndpoint;
    using Credentials=AuthCredentials;
    using State=AuthState;
    AuthClient();
    ~AuthClient();
    AuthClient(const AuthClient&)=delete;
    AuthClient& operator=(const AuthClient&)=delete;
    bool Start(const Endpoint& endpoint,const Credentials& credentials,std::uint32_t timeoutMs=10000);
    void Poll();
    void Cancel();
    State GetState() const;
    bool Busy() const;
    // True after the last attempt completed encrypted key exchange, including
    // terminal rejection/success. Terminal states close the socket and erase keys.
    bool Secure() const;
    const std::string& Code() const;
    const std::string& Message() const;
    // Secret, short-lived auth key for the later game connection. Do not log.
    std::uint32_t LoginKey() const;
    // Transfer ownership to the game connection, erasing the stored copy while
    // preserving the authentication result. The caller must erase its copy.
    std::uint32_t TakeLoginKey();
    static const char* StateName(State state);
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
