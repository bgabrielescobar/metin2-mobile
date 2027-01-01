#include "stdafx.h"
#include "BossPhases.h"
#include "char.h"
#include "char_manager.h"
#include "sectree.h"
#include "sectree_manager.h"
#include "utils.h"
#include "config.h"
#include "event.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace boss_phases
{
namespace
{
enum Kind { NOTICE, RAGE, SUMMON, HEAL, SLAM };

struct Action
{
	Kind kind = NOTICE;
	std::string text;					// NOTICE: {n} becomes the boss name
	int attSpeed = 0, movSpeed = 0, damage = 0;	// RAGE: points added, and % more damage
	DWORD vnum = 0;						// SUMMON: monster to call
	int count = 0;						// SUMMON: how many
	int radius = 0;						// SUMMON: spread / SLAM: radius of the strike (centimetres)
	int pct = 0;						// HEAL: % of the boss's maximum life / SLAM: % of each victim's maximum life
	int warn = 3, repeats = 0, interval = 10;	// SLAM: seconds of warning, extra strikes, seconds between strikes
};

struct Phase
{
	int hp = 100;						// the phase starts when the boss is at this % of life or less
	std::vector<Action> actions;
};

struct State
{
	size_t next = 0;					// next phase to trigger
	std::vector<DWORD> helpers;			// monsters this boss called (they leave with it)
};

constexpr int ANNOUNCE_RANGE = 7000;	// players this close (70 m) hear the boss
constexpr size_t MAX_HELPERS = 8;

std::unordered_map<DWORD, std::vector<Phase>> table;		// boss vnum -> phases, highest % first
std::unordered_map<DWORD, State> states;				// boss VID -> progress
bool loaded = false;

int Int(const std::string& value, int fallback = 0)
{
	return value.empty() ? fallback : atoi(value.c_str());
}

void Load()
{
	loaded = true;

	FILE* file = fopen("conf/jefes_fases.txt", "r");
	if (!file)
	{
		sys_log(0, "BossPhases: conf/jefes_fases.txt not found, bosses without phases");
		return;
	}

	char buffer[512];
	int lines = 0;

	while (fgets(buffer, sizeof(buffer), file))
	{
		std::string line(buffer);
		while (!line.empty() && (line.back() == '\n' || line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
			line.pop_back();

		if (line.empty() || line[0] == '#')
			continue;

		std::istringstream in(line);
		DWORD vnum = 0;
		int hp = 0;
		std::string word;

		if (!(in >> vnum >> hp >> word))
		{
			sys_err("BossPhases: bad line '%s'", line.c_str());
			continue;
		}

		Action action;

		if (word == "notice")
		{
			action.kind = NOTICE;
			std::getline(in, action.text);
			size_t start = action.text.find_first_not_of(" \t");
			action.text = start == std::string::npos ? "" : action.text.substr(start);
		}
		else
		{
			std::map<std::string, std::string> args;
			std::string token;
			std::vector<std::string> loose;

			while (in >> token)
			{
				size_t eq = token.find('=');
				if (eq == std::string::npos)
					loose.push_back(token);
				else
					args[token.substr(0, eq)] = token.substr(eq + 1);
			}

			if (word == "rage")
			{
				action.kind = RAGE;
				action.attSpeed = Int(args["att_speed"]);
				action.movSpeed = Int(args["mov_speed"]);
				action.damage = Int(args["damage"]);
			}
			else if (word == "summon" && loose.size() >= 2)
			{
				action.kind = SUMMON;
				action.vnum = static_cast<DWORD>(Int(loose[0]));
				action.count = Int(loose[1]);
				action.radius = loose.size() >= 3 ? Int(loose[2]) : 600;
			}
			else if (word == "heal" && !loose.empty())
			{
				action.kind = HEAL;
				action.pct = Int(loose[0]);
			}
			else if (word == "slam")
			{
				action.kind = SLAM;
				action.radius = Int(args["radius"], 800);
				action.pct = Int(args["damage"], 20);
				action.warn = Int(args["warn"], 3);
				action.repeats = Int(args["repeats"], 0);
				action.interval = Int(args["interval"], 10);
			}
			else
			{
				sys_err("BossPhases: unknown action '%s'", line.c_str());
				continue;
			}
		}

		std::vector<Phase>& phases = table[vnum];
		auto found = std::find_if(phases.begin(), phases.end(), [hp](const Phase& p) { return p.hp == hp; });

		if (found == phases.end())
		{
			Phase phase;
			phase.hp = hp;
			phases.push_back(phase);
			found = phases.end() - 1;
		}

		found->actions.push_back(action);
		++lines;
	}

	fclose(file);

	for (auto& entry : table)
		std::sort(entry.second.begin(), entry.second.end(), [](const Phase& a, const Phase& b) { return a.hp > b.hp; });

	sys_log(0, "BossPhases: %d actions for %d bosses", lines, static_cast<int>(table.size()));
}

LPCHARACTER Find(DWORD vid)
{
	return vid ? CHARACTER_MANAGER::instance().Find(vid) : nullptr;
}

struct FuncNearbyPlayers
{
	long x, y;
	int range;
	std::vector<LPCHARACTER>* out;

	void operator () (LPENTITY ent)
	{
		if (!ent->IsType(ENTITY_CHARACTER))
			return;

		LPCHARACTER ch = (LPCHARACTER) ent;

		if (!ch->IsPC() || ch->IsDead() || ch->IsObserverMode())
			return;

		if (DISTANCE_APPROX(ch->GetX() - x, ch->GetY() - y) > range)
			return;

		out->push_back(ch);
	}
};

std::vector<LPCHARACTER> Nearby(LPCHARACTER boss, long x, long y, int range)
{
	std::vector<LPCHARACTER> found;
	FuncNearbyPlayers f = { x, y, range, &found };

	if (boss->GetSectree())
		boss->GetSectree()->ForEachAround(f);

	return found;
}

void Tell(LPCHARACTER boss, BYTE type, const std::string& text)
{
	std::string message = text;
	size_t at;

	while ((at = message.find("{n}")) != std::string::npos)
		message.replace(at, 3, boss->GetName());

	for (LPCHARACTER pc : Nearby(boss, boss->GetX(), boss->GetY(), ANNOUNCE_RANGE))
		pc->ChatPacket(type, "%s", message.c_str());
}

void Rage(LPCHARACTER boss, const Action& a)
{
	if (a.attSpeed)
		boss->PointChange(POINT_ATT_SPEED, a.attSpeed);

	if (a.movSpeed)
		boss->PointChange(POINT_MOV_SPEED, a.movSpeed);

	if (a.damage > 0)
	{
		// monster damage is (min..max) * 2 plus the attack grade, so min + max is twice the average roll
		const int base = static_cast<int>(boss->GetMobDamageMin() + boss->GetMobDamageMax());
		boss->PointChange(POINT_ATT_GRADE, base * a.damage / 100);
	}

	boss->UpdatePacket();
}

void Prune(std::vector<DWORD>& helpers)
{
	helpers.erase(std::remove_if(helpers.begin(), helpers.end(), [](DWORD vid) {
		LPCHARACTER ch = Find(vid);
		return !ch || ch->IsDead();
	}), helpers.end());
}

void Summon(LPCHARACTER boss, State& state, const Action& a)
{
	Prune(state.helpers);

	for (int i = 0; i < a.count && state.helpers.size() < MAX_HELPERS; ++i)
	{
		PIXEL_POSITION pos;
		const long x = boss->GetX() + number(-a.radius, a.radius);
		const long y = boss->GetY() + number(-a.radius, a.radius);

		if (!SECTREE_MANAGER::instance().GetMovablePosition(boss->GetMapIndex(), x, y, pos))
		{
			pos.x = boss->GetX();
			pos.y = boss->GetY();
		}

		LPCHARACTER helper = CHARACTER_MANAGER::instance().SpawnMob(a.vnum, boss->GetMapIndex(), pos.x, pos.y, 0, true);

		if (!helper)
			continue;

		if (boss->GetDungeon())
			helper->SetDungeon(boss->GetDungeon());

		helper->SetAggressive();

		if (boss->GetVictim())
			helper->SetVictim(boss->GetVictim());

		state.helpers.push_back(helper->GetVID());
	}
}

EVENTINFO(slam_event_info)
{
	DWORD boss;
	long x, y;			// where the strike lands (fixed when the warning is given)
	Action action;
	int repeatsLeft;
	bool striking;		// true: waiting for the strike; false: waiting for the next warning

	slam_event_info() : boss(0), x(0), y(0), action(), repeatsLeft(0), striking(true) {}
};

void Warn(LPCHARACTER boss, slam_event_info* info)
{
	info->x = boss->GetX();
	info->y = boss->GetY();

	char text[160];
	snprintf(text, sizeof(text), "CUIDADO: {n} prepara un golpe en el suelo. Alejate %d metros en %d segundos!", info->action.radius / 100, info->action.warn);
	Tell(boss, CHAT_TYPE_BIG_NOTICE, text);
}

void Strike(LPCHARACTER boss, slam_event_info* info)
{
	for (LPCHARACTER pc : Nearby(boss, info->x, info->y, info->action.radius))
	{
		const int damage = std::max(1, static_cast<int>(static_cast<long long>(pc->GetMaxHP()) * info->action.pct / 100));
		pc->Damage(boss, damage, DAMAGE_TYPE_NORMAL);
	}
}

EVENTFUNC(slam_event)
{
	slam_event_info* info = dynamic_cast<slam_event_info*>(event->info);

	if (!info)
		return 0;

	LPCHARACTER boss = Find(info->boss);

	if (!boss || boss->IsDead())
		return 0;

	if (info->striking)
	{
		Strike(boss, info);

		if (info->repeatsLeft <= 0)
			return 0;

		--info->repeatsLeft;
		info->striking = false;
		return PASSES_PER_SEC(std::max(1, info->action.interval));
	}

	Warn(boss, info);
	info->striking = true;
	return PASSES_PER_SEC(std::max(1, info->action.warn));
}

void Slam(LPCHARACTER boss, const Action& a)
{
	slam_event_info* info = AllocEventInfo<slam_event_info>();
	info->boss = boss->GetVID();
	info->action = a;
	info->repeatsLeft = a.repeats;
	info->striking = true;
	Warn(boss, info);
	event_create(slam_event, info, PASSES_PER_SEC(std::max(1, a.warn)));
}

void Run(LPCHARACTER boss, State& state, const Phase& phase)
{
	for (const Action& a : phase.actions)
	{
		switch (a.kind)
		{
			case NOTICE:
				Tell(boss, CHAT_TYPE_NOTICE, a.text);
				break;
			case RAGE:
				Rage(boss, a);
				break;
			case SUMMON:
				Summon(boss, state, a);
				break;
			case HEAL:
				boss->PointChange(POINT_HP, static_cast<int>(static_cast<long long>(boss->GetMaxHP()) * a.pct / 100));
				break;
			case SLAM:
				Slam(boss, a);
				break;
		}
	}
}

void ForgetGone()
{
	for (auto it = states.begin(); it != states.end();)
	{
		if (!Find(it->first))
			it = states.erase(it);
		else
			++it;
	}
}
}

void Preload()
{
	if (!loaded)
		Load();
}

void OnDamaged(LPCHARACTER boss)
{
	if (!loaded)
		Load();

	// the blow that kills the boss must not start its last phases: with no life left it is already as good as dead
	if (!boss || boss->IsPC() || boss->IsDead() || boss->GetHP() <= 0)
		return;

	auto phases = table.find(boss->GetRaceNum());

	if (phases == table.end())
		return;

	const int maxHp = boss->GetMaxHP();

	if (maxHp <= 0)
		return;

	const int percent = static_cast<int>(static_cast<long long>(boss->GetHP()) * 100 / maxHp);

	if (states.size() > 256)
		ForgetGone();

	State& state = states[boss->GetVID()];

	while (state.next < phases->second.size() && percent <= phases->second[state.next].hp)
	{
		const size_t index = state.next++;
		Run(boss, state, phases->second[index]);
	}
}

void OnDead(LPCHARACTER boss)
{
	auto it = states.find(boss->GetVID());

	if (it == states.end())
		return;

	for (DWORD vid : it->second.helpers)
	{
		LPCHARACTER helper = Find(vid);

		if (helper && !helper->IsDead())
			M2_DESTROY_CHARACTER(helper);
	}

	states.erase(it);
}
}
