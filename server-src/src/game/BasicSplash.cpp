#include "stdafx.h"
#include "BasicSplash.h"
#include "config.h"
#include "battle.h"
#include "char.h"
#include "char_manager.h"
#include "sectree.h"
#include "utils.h"
#include "event.h"
#include "CombatTuning.h"

#include <algorithm>
#include <unordered_map>
#include <utility>
#include <vector>

namespace basic_splash
{
namespace
{
const DWORD SWING_MS = 300;			// hits that reach the server within this time of the first one belong to the same swing of the weapon
const DWORD GATHER_MS = 100;		// the splash lands this long after the first hit, when the monsters the weapon reaches itself have been hit
const size_t MAX_DIRECT = 32;
const size_t MAX_SWINGS = 64;

struct Swing
{
	DWORD start = 0;
	long x = 0;						// where the first monster of the swing stood: the centre of the circle
	long y = 0;
	bool done = false;
	std::vector<DWORD> hit;			// the monsters the weapon hit by itself: they took the whole blow
};

std::unordered_map<DWORD, Swing> swings;	// by the VID of the player

EVENTINFO(splash_event_info)
{
	DWORD attacker;

	splash_event_info() : attacker(0) {}
};

// monsters and metin stones only: never players, doors, buildings or the pets of a player
bool Splashable(LPCHARACTER victim)
{
	return !victim->IsPC() && (victim->IsMonster() || victim->IsStone()) && !victim->GetCombatPetOwner();
}

struct FuncNear
{
	FuncNear(LPCHARACTER ch, long x, long y, int range, const std::vector<DWORD>& skip) : m_ch(ch), m_x(x), m_y(y), m_range(range), m_skip(skip) {}

	void operator () (LPENTITY ent)
	{
		if (!ent->IsType(ENTITY_CHARACTER))
			return;

		LPCHARACTER victim = (LPCHARACTER) ent;

		if (!Splashable(victim) || victim->IsDead() || std::find(m_skip.begin(), m_skip.end(), victim->GetVID()) != m_skip.end())
			return;

		const int distance = DISTANCE_APPROX(m_x - victim->GetX(), m_y - victim->GetY());

		if (distance > m_range || !battle_is_attackable(m_ch, victim))
			return;

		found.push_back(std::make_pair(distance, victim->GetVID()));
	}

	std::vector<std::pair<int, DWORD>> found;		// distance to the centre, VID

private:
	LPCHARACTER m_ch;
	long m_x, m_y;
	int m_range;
	const std::vector<DWORD>& m_skip;
};

EVENTFUNC(basic_splash_event)
{
	splash_event_info* info = dynamic_cast<splash_event_info*>(event->info);

	if (!info)
		return 0;

	auto it = swings.find(info->attacker);

	if (it == swings.end() || it->second.done)
		return 0;

	Swing& swing = it->second;
	swing.done = true;

	LPCHARACTER ch = CHARACTER_MANAGER::instance().Find(info->attacker);

	if (!ch || ch->IsDead() || !ch->GetSectree())
		return 0;

	const combat_tuning::Settings& tuning = combat_tuning::Get();

	FuncNear circle(ch, swing.x, swing.y, tuning.basicSplashRange, swing.hit);
	ch->GetSectree()->ForEachAround(circle);

	std::sort(circle.found.begin(), circle.found.end());		// the closest ones first when there are more than the limit

	int hits = 0;

	for (const auto& entry : circle.found)
	{
		if (hits >= tuning.basicSplashMaxTargets)
			break;

		LPCHARACTER victim = CHARACTER_MANAGER::instance().Find(entry.second);

		if (!victim || victim->IsDead())
			continue;

		if (victim->CanBeginFight())
			victim->BeginFight(ch);

		battle_splash_hit(ch, victim, tuning.basicSplashPct);
		++hits;
	}

	if (hits > 0)
		sys_log(0, "BasicSplash: %s hit %d monsters next to the first one (%d hit by the weapon)", ch->GetName(), hits, static_cast<int>(swing.hit.size()));

	return 0;
}

void Forget(DWORD now)
{
	for (auto it = swings.begin(); it != swings.end();)
	{
		if (now - it->second.start > 10000)
			it = swings.erase(it);
		else
			++it;
	}
}
}

void OnHit(LPCHARACTER ch, LPCHARACTER victim)
{
	const combat_tuning::Settings& tuning = combat_tuning::Get();

	if (tuning.basicSplashPct <= 0 || tuning.basicSplashRange <= 0 || tuning.basicSplashMaxTargets <= 0)
		return;

	if (!ch || !victim || !ch->IsPC() || !Splashable(victim))
		return;

	const DWORD now = get_dword_time();
	auto it = swings.find(ch->GetVID());

	// another monster hit by the same swing: it took the whole blow and must not take a share too
	if (it != swings.end() && now - it->second.start < SWING_MS)
	{
		if (it->second.hit.size() < MAX_DIRECT)
			it->second.hit.push_back(victim->GetVID());

		return;
	}

	if (swings.size() > MAX_SWINGS)
		Forget(now);

	Swing& swing = swings[ch->GetVID()];
	swing.start = now;
	swing.x = victim->GetX();
	swing.y = victim->GetY();
	swing.done = false;
	swing.hit.assign(1, victim->GetVID());

	splash_event_info* info = AllocEventInfo<splash_event_info>();
	info->attacker = ch->GetVID();
	event_create(basic_splash_event, info, MAX(1, PASSES_PER_SEC(GATHER_MS) / 1000));
}
}
