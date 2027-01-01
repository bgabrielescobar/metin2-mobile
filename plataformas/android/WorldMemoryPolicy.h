#pragma once
#include <chrono>

// One normal eviction at a time. A memory warning bypasses the age limit,
// but is serviced only outside uploads and never for models still in use.
struct WorldMemoryPolicy {
    using Clock=std::chrono::steady_clock;
    using Time=Clock::time_point;
    static constexpr auto idle=std::chrono::seconds(60);
    Time nextSweep{};
    bool Due(Time now,bool busy,bool pressure){
        if(busy || (!pressure && now<nextSweep))return false;
        nextSweep=now+std::chrono::seconds(2);
        return true;
    }
    static bool Expired(Time now,Time lastUse){
        return now>=lastUse && now-lastUse>=idle;
    }
};
