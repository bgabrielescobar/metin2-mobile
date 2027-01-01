#pragma once
#include "EnemyBalanceConfig.h"
#include "../common/length.h"
#include <algorithm>
#include <cstdint>
#include <climits>

namespace enemy_balance {
template<class Mob> constexpr bool Scaled(const Mob& mob) {
    return mob.bLevel>=FROM_LEVEL && (mob.bType==CHAR_TYPE_MONSTER || mob.bType==CHAR_TYPE_STONE);
}
// 100 below FROM_LEVEL; from there on STEP_PERCENT more for every STEP_LEVELS levels (26-35 -> 110, 36-45 -> 120, ...).
template<class Mob> constexpr int Percent(const Mob& mob) {
    return Scaled(mob)?100+STEP_PERCENT*((static_cast<int>(mob.bLevel)-FROM_LEVEL)/STEP_LEVELS+1):100;
}
// Expand before multiplying: prototype stats use bytes and signed chars, but
// runtime points are ints. Never wrap e.g. STR 150 -> 44 or resistance 90 -> -76.
// Rounded to the nearest whole point, halves away from zero; 100% returns the original untouched.
template<class Mob> constexpr int Value(const Mob& mob,int original) {
    const std::int64_t scaled=static_cast<std::int64_t>(original)*Percent(mob);
    const std::int64_t rounded=(scaled>=0?scaled+50:scaled-50)/100;
    return static_cast<int>(std::clamp<std::int64_t>(rounded,INT_MIN,INT_MAX));
}
// A resistance of 100 is immunity and anything above would make the hit heal, so scaling never pushes
// a resistance past 90 (or past what the prototype already had). Weaknesses are not made deeper.
template<class Mob> constexpr int Resist(const Mob& mob,int original) {
    return original<=0?original:std::min(Value(mob,original),std::max(original,90));
}
template<class Mob> constexpr int Speed(const Mob& mob,int original) {
    // Metin speed fields contain the IDs of summoned groups, not actual speeds.
    return mob.bType==CHAR_TYPE_MONSTER?Value(mob,original):original;
}
}

