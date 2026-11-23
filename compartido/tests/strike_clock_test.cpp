#include <m2/input/StrikeClock.h>
#include <limits>
#include <stdexcept>
#include <iostream>
void Check(bool good){if(!good)throw std::runtime_error("strike clock contract failed");}
int main(){try{
    m2::input::StrikeClock c;
    Check(!c.Start(0,0,1,.2)&&!c.Start(1,0,1,1)&&!c.Start(1,-1,1,.2));
    Check(c.Start(5,10,1,.2)&&!c.Start(6,10,1,.2));
    Check(!c.Tick(10.1,true)&&c.Tick(10.21,true)&&!c.Tick(10.3,true)&&c.Victim()==5);
    Check(!c.Tick(11.1,true)&&!c.Active()&&!c.Victim());
    Check(c.Start(6,20,1,.2)&&!c.Tick(20.1,false)&&!c.Active());
    Check(c.Start(7,30,1,.2)&&!c.Tick(30.7,true)&&!c.Tick(30.8,true));c.Cancel();
    Check(c.Start(8,40,1,.2)&&!c.Tick(std::numeric_limits<double>::quiet_NaN(),true)&&!c.Active());
    std::cout<<"PASS strike clock: single impact, cadence, cancellation, stale frame and invalid clocks\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
