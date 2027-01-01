// Replay measured frame-start intervals without sleeping or rendering.
// Input: positive integer microseconds, one per sample. Output: previous and
// current visual steps in microseconds for identical elapsed times.
#include "WorldFrameGate.h"
#include <algorithm>
#include <cstdint>
#include <iostream>

int main(){
    WorldFrameGate gate;
    std::int64_t now=1000000,lag=0,dt;
    auto shown=gate.Step(now);
    while(std::cin>>dt){
        if(dt<=0 || dt>60000000)return 2;
        now+=dt;
        const auto previousLag=lag;
        lag=dt>50000?0:std::min<std::int64_t>((dt+lag)/2,20000);
        const auto oldStep=dt>50000?0:dt+previousLag-lag;
        const auto current=gate.Step(now);
        if(current>now || current<=shown || now-current>20000)return 3;
        if(gate.DeltaUs()!=(dt>50000?0:current-shown))return 4;
        std::cout<<oldStep<<' '<<gate.DeltaUs()<<'\n';
        shown=current;
    }
    return std::cin.eof() && now>1000000 ? 0 : 1;
}
