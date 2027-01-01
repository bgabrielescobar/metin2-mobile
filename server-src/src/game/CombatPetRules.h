#pragma once
#include "CombatPetConfig.h"
#include <algorithm>
#include <array>
#include <cstdint>

namespace combat_pet {
struct State {
    int level = 1, exp = 0, hp = 0, energy = 100, recoverAt = 0, restAt = 0;
    std::array<int, 4> ranks{1, 0, 0, 0};
    std::array<int, 3> readyAt{};
    int automatic = 14;
};
inline int MaxHP(int role, int level) { return PROFILES[role].hp + PROFILES[role].hpGrowth * (level - 1); }
inline int Attack(int role, int level) { return PROFILES[role].attack + PROFILES[role].attackGrowth * (level - 1); }
inline int NextExp(int level) { return 100 + 40 * level + 10 * level * level; }
inline int Scale(int first, int last, int rank) { return first + (last - first) * (rank - 1) / 4; }
inline int Points(const State& s) { int n = s.level / 5; for (int rank : s.ranks) n -= std::max(0, rank - 1); return n; }
inline void Unlock(State& s) {
    const int levels[4] = {1, 5, 20, 40};
    for (int i = 0; i < 4; ++i) if (s.level >= levels[i] && s.ranks[i] == 0) s.ranks[i] = 1;
}
inline void Rest(State& s, int role, int now, bool fighting) {
    if (s.recoverAt) {
        if (now < s.recoverAt) return;
        s.hp = MaxHP(role, s.level) / 2; s.restAt = s.recoverAt; s.recoverAt = 0;
    }
    if (fighting) { s.restAt = now + 10; return; }
    if (!s.restAt) s.restAt = now;
    const int ticks = std::clamp((now - s.restAt) / 5, 0, 100);
    if (ticks) { s.hp = std::min(MaxHP(role, s.level), s.hp + ticks * std::max(1, MaxHP(role, s.level) / 50)); s.energy = std::min(100, s.energy + ticks * 25); s.restAt += ticks * 5; }
}
inline bool AddExp(State& s, int role, int amount, int ownerLevel) {
    const int cap = std::min(MAX_LEVEL, ownerLevel);
    if (s.level >= cap || s.recoverAt || amount <= 0) return false;
    const int oldHP = MaxHP(role, s.level);
    s.exp = static_cast<int>(std::min<std::int64_t>(INT32_MAX, static_cast<std::int64_t>(s.exp) + amount));
    while (s.level < cap && s.exp >= NextExp(s.level)) { s.exp -= NextExp(s.level); ++s.level; Unlock(s); }
    if (s.level == cap) s.exp = 0;
    s.hp = static_cast<int>(static_cast<std::int64_t>(s.hp) * MaxHP(role, s.level) / oldHP);
    return true;
}
inline bool CanUpgrade(const State& s, int skill) {
    if (skill < 0 || skill >= 4 || s.ranks[skill] < 1 || s.ranks[skill] >= 5 || Points(s) <= 0) return false;
    return s.level >= 20 * s.ranks[skill];
}
}
