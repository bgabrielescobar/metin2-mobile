// Standalone NDK test of the motion profiles selected in DarkStrikeEffects.inc.
#include <m2/effects/ShamanProjectileFlight.h>
#include "FlightLifetime.h"
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <cstdio>

using namespace m2::effects;

static HomingEffectProfile profile(unsigned id,unsigned grade){
    switch(id){
    case 35:case 50:return PoisonCloudFlightProfile(grade);
    case 66:return DispelFlightProfile(grade);
    case 76:return DarkStrikeFlightProfile;
    case 80:return SpiritStrikeFlightProfile;
    case 81:return DarkOrbFlightProfile;
    case 91:case 106:return ShamanProjectileFlightProfile;
    case 108:return LightningClawProfile;
    default:std::abort();
    }
}

int main(){
    using Pos=SwordShotFlight::Position;
    constexpr Pos start{455000,-948400,155};
    constexpr Pos goal{455600,-948400,60};
    unsigned hits=0;
    for(unsigned skill:{35,50,66,76,80,81,91,106,108}){
        for(unsigned lag:{300u,560u,1000u}){
            SwordShotFlight remote;
            remote.Start(start,goal,profile(skill,0));
            const auto update=[&](unsigned ms){
                remote.Advance(m2::flight::RemoteSampleMs(ms,remote.Age()>0.)/1000.,goal);
            };
            update(2);
            assert(remote.Age()==0.);
            update(lag);
            assert(remote.Flying()&&remote.Trail().size()>1&&remote.Age()<=.051);
            update(lag+17);
            assert(remote.Impacted()||remote.Age()>=lag/1000.-SwordShotFlight::Step);
            update(1500);
            assert(remote.Impacted());
        }
    }
    std::puts("PASS 27 delayed launches, first flight sample then catch-up");
    for(unsigned skill:{35,50,66,76,80,81,91,106,108}){
        for(unsigned grade=0;grade<4;++grade){
            for(unsigned hz:{20,30,60,90}){
                SwordShotFlight flight;
                flight.Start(start,goal,profile(skill,grade));
                for(unsigned frame=1;flight.Flying()&&frame<6*hz;++frame)
                    flight.Advance(double(frame)/hz,goal);
                assert(flight.Impacted()&&!flight.Flying());
                ++hits;
            }
        }
    }
    std::printf("PASS stationary: %u impacts, 9 skills x 4 grades x 4 update rates\n",hits);
    for(unsigned hz:{20,30,60,90}){
        SwordShotFlight claw,homing;
        claw.Start(start,goal,LightningClawProfile);
        homing.Start(start,goal,ShamanProjectileFlightProfile);
        for(unsigned frame=1;frame<=4*hz;++frame){
            const double t=double(frame)/hz;
            Pos target=goal;
            target[1]+=float(240.*std::min(t,.5));
            claw.Advance(t,target);
            homing.Advance(t,target);
            assert(std::abs(claw.Location()[1]-start[1])<.1f);
        }
        assert(!claw.Flying()&&!claw.Impacted());
        assert(!homing.Flying()&&homing.Impacted());
    }
    std::puts("PASS lateral movement: straight claw expires without fabricated hit, homing shot connects");
}

