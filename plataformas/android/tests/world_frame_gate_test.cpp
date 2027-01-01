#include "WorldFrameGate.h"
#include "WorldMemoryPolicy.h"
#include <stdexcept>
static void check(bool ok){if(!ok)throw std::runtime_error("Unexpected visual clock");}
int main(){
    WorldMemoryPolicy memory;
    using namespace std::chrono;
    const auto origin=WorldMemoryPolicy::Time{};
    check(memory.Due(origin,false,false));
    check(!memory.Due(origin+milliseconds(1999),false,false));
    check(memory.Due(origin+seconds(2),false,false));
    check(!memory.Due(origin+seconds(3),true,true));
    check(memory.Due(origin+seconds(3),false,true));
    check(!WorldMemoryPolicy::Expired(origin+milliseconds(59999),origin));
    check(WorldMemoryPolicy::Expired(origin+seconds(60),origin));
    check(!WorldMemoryPolicy::Expired(origin,origin+seconds(1)));
    // Repeated use refreshes the residency period, including across hours.
    auto lastUse=origin;
    for(int i=0;i<14400;++i){
        auto now=origin+seconds(i);
        check(!WorldMemoryPolicy::Expired(now,lastUse));
        if(i%45==0)lastUse=now;
    }
    check(WorldMemoryPolicy::Expired(origin+seconds(14460),lastUse));
    WorldFrameGate gate;
    for(int hz:{60,90,120,144}){
        gate.Reset();
        auto now=30000000000LL;
        const auto period=1000000LL/hz;
        auto shown=gate.Step(now);
        check(shown==now&&gate.DeltaUs()==0);
        for(int i=0;i<500;++i){
            now+=period;
            const auto value=gate.Step(now);
            check(value>shown&&value<=now&&now-value<=20000);
            check(gate.DeltaUs()==value-shown);
            if(i>=20)check(gate.DeltaUs()==period);
            shown=value;
        }
        now+=70000;
        check(gate.Step(now)==now&&gate.DeltaUs()==0);
        check(gate.Step(20000)==20000&&gate.DeltaUs()==0);
    }
    // Alternate short and long frames for one minute. No timeline drift.
    gate.Reset();
    auto now=1000000LL;
    auto shown=gate.Step(now);
    for(int i=0;i<3600;++i){
        now+=(i%2?30000:3333);
        const auto value=gate.Step(now);
        check(value>shown&&value<=now&&now-value<=20000);
        if(i>=20)check(gate.DeltaUs()>=9000&&gate.DeltaUs()<=24000);
        shown=value;
    }
    check(gate.Step(now)==now&&gate.DeltaUs()==0);
    // A zero origin is valid. Alternating stalls must average out, even
    // across a long session and when the refresh rate changes mid-scene.
    gate.Reset();
    shown=now=0;
    check(gate.Step(0)==0);
    for(int i=0;i<432000;++i){
        const auto period=(i/3600)%2?8333LL:16667LL;
        const auto jitter=period-1200;
        now+=period+(i%2?jitter:-jitter);
        const auto value=gate.Step(now);
        check(value>shown && value<=now && now-value<=20000);
        check(value-shown==gate.DeltaUs());
        if(i%3600>=12)check(gate.DeltaUs()==period);
        shown=value;
    }
    now+=50001;
    check(gate.Step(now)==now&&gate.DeltaUs()==0);
    check(gate.Step(now+1)==now+1);
    gate.Reset();
    check(gate.Step(0)==0 && gate.DeltaUs()==0);
}
