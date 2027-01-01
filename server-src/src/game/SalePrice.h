// What an NPC pays for an inventory item. Header only so the arithmetic can be checked on its own (pruebas/precio-venta-test.cpp).
#pragma once
#include <algorithm>
#include <cstdint>

namespace sale_price
{
// Every sale (one inventory stack) pays this much more than the item's own value.
inline constexpr long long FLAT_BONUS = 1000;

// The original game's price: the item's shop value (per unit, or the units per Yang for COUNT_PER_1GOLD items),
// a fifth of it, minus 3% tax.
inline long long Base(long long shopValue, bool countPer1Gold, int count)
{
    long long price = shopValue;
    if (countPer1Gold)
        price = price == 0 ? count : count / price;
    else
        price *= count;
    price /= 5;
    price -= price * 3 / 100;
    return price;
}

// Selling from anywhere (not at an NPC's shop) costs this share of what the NPC would have paid.
inline constexpr int REMOTE_COMMISSION_PERCENT = 25;

// What a sale from anywhere pays: the NPC price less the commission (the commission is rounded down, so the player never loses more than the share).
inline long long Remote(long long price)
{
    return price - price * REMOTE_COMMISSION_PERCENT / 100;
}

// The base plus the character's Yang bonus (a percentage of the base) plus the flat bonus.
// `ceiling` is what the cheapest NPC offer of the same item would let you earn back (95% of its price): the result never
// goes above it, so buying from a shop and reselling can never make Yang, and never goes below the base.
inline long long Final(long long base, int yangBonusPercent, long long ceiling, long long goldMax)
{
    const long long price = base + base * yangBonusPercent / 100 + FLAT_BONUS;
    return std::min(goldMax, std::clamp(price, base, std::max(base, ceiling)));
}
}
