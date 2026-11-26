#define M2_GAME_FIXTURE_HELPERS_ONLY
#include "game_client_test.cpp"
int main(){try{
#ifdef _WIN32
    WSADATA startup;Check(WSAStartup(MAKEWORD(2,2),&startup)==0,"Winsock initialization");
#endif
    Check(sodium_init()>=0,"sodium initialization");
    for(auto scenario:{Scenario::NinjaBow,Scenario::NinjaBowMale,Scenario::NinjaBowFast,
                       Scenario::NinjaBowMaleFast,Scenario::NinjaBowCancel})NinjaBowTest(scenario);
    std::cout<<"PASS original Ninja bow: both release times, speed scaling, motion/aim/shot, cancel and authoritative resources\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
