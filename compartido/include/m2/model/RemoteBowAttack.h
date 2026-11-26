#pragma once
#include <m2/input/BowAttack.h>
#include <m2/net/GameClient.h>
#include <algorithm>
namespace m2::model {
// Consumes the authored event once per received attack. A target packet alone
// never creates an arrow; a movement/skill/weapon change cancels the windup.
class RemoteBowAttack {
public:
    bool Update(const m2::net::GameActor& actor,std::uint32_t now,bool bowEquipped){
        const auto& swing=actor.basicSwing;
        if(generation_!=actor.generation||serial_!=swing.serial||started_!=swing.startedMs){
            generation_=actor.generation;serial_=swing.serial;started_=swing.startedMs;
            weapon_=swing.weapon;handled_=false;
        }
        if(handled_)return false;
        if(!bowEquipped||!m2::net::IsPlayerActor(actor)||(actor.race!=1&&actor.race!=5)||
           actor.mountVnum||actor.dead||actor.stunned||swing.step!=1||weapon_!=actor.parts[1]){
            handled_=true;return false;
        }
        const auto age=std::uint32_t(now-started_);
        if(age>0x7fffffffu)return false; // An attack may start after an approach.
        const double elapsed=age/1000.*std::clamp(actor.attackSpeed/100.,.5,2.);
        const double release=m2::input::NinjaBowRelease(actor.race);
        if(elapsed<release)return false;
        handled_=true;
        return elapsed<m2::input::NinjaBowDuration&&elapsed<=release+.2&&actor.flyTarget.valid;
    }
private:
    std::uint32_t generation_=0,serial_=0,started_=0,weapon_=0;
    bool handled_=false;
};
}
