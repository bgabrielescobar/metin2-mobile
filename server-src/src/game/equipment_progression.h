// Overflow-safe reward helpers shared by the three character upgrades.
#pragma once
#include <climits>
#include <cstdint>

namespace equipment_progression
{
inline int IncreaseReward(int amount, int bonusPercent)
{
    if (amount <= 0 || bonusPercent <= 0)
        return amount;
    const std::int64_t result = amount + static_cast<std::int64_t>(amount) * bonusPercent / 100;
    return result > INT_MAX ? INT_MAX : static_cast<int>(result);
}

// Change the random range rather than multiplying drop-table thresholds.
// This also avoids overflowing the existing 32-bit threshold calculations.
inline int IncreaseDropChance(int randomRange, int bonusPercent)
{
    if (randomRange <= 1 || bonusPercent <= 0)
        return randomRange;
    const std::int64_t result = static_cast<std::int64_t>(randomRange) * 100 / (100LL + bonusPercent);
    return result < 1 ? 1 : static_cast<int>(result);
}

// A drop-table entry gives one copy at most before the drop bonus. The bonus multiplies that expectation, so an
// entry that already drops every time turns the bonus into extra copies instead of wasting it, and what is left
// over is the chance of one more copy: 180% means one copy for sure and an 80% chance of a second.
//   threshold : the entry's chance out of baseRange, before the progression drop bonus
//   baseRange : the size of the roll before the progression drop bonus
struct DropCopies
{
    int guaranteed;          // copies that always drop
    std::int64_t chance;     // one more copy drops when a roll of 1..range is <= chance
    std::int64_t range;
};

inline DropCopies CountDropCopies(std::int64_t threshold, std::int64_t baseRange, int bonusPercent, int maxCopies)
{
    DropCopies result = {0, 0, 1};
    if (threshold <= 0 || baseRange <= 0 || maxCopies <= 0)
        return result;
    const std::int64_t capped = threshold < baseRange ? threshold : baseRange;
    const std::int64_t total = capped * (100LL + (bonusPercent > 0 ? bonusPercent : 0));
    const std::int64_t span = baseRange * 100LL;
    const std::int64_t whole = total / span;
    result.range = span;
    if (whole >= maxCopies)
    {
        result.guaranteed = maxCopies;
        return result;
    }
    result.guaranteed = static_cast<int>(whole);
    result.chance = total % span;
    return result;
}
}
