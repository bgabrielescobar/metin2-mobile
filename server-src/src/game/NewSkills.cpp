#include "stdafx.h"
#include "NewSkills.h"
#include "config.h"
#include "char.h"
#include "char_manager.h"
#include "battle.h"
#include "item.h"
#include "mob_manager.h"
#include "utils.h"
#include "event.h"
#include "dungeon.h"
#include "affect.h"
#include "packet_structs.h"
#include "sectree.h"
#include "sectree_manager.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

extern int passes_per_sec;

namespace new_skills
{
namespace
{
const DWORD SKILL_SUMMON = 82;
const DWORD SKILL_AURA = 83;
const DWORD AFFECT_AURA_DEFENSE = 45010;		// the defense the dark aura takes from a monster (45001-45003 belong to the combat companions)

// a number that grows with the skill power: base + per k * k (k = power / 100: 0.05 at level 1, 0.5 at level 20, 1.25 at level 40)
struct Param
{
	float base = 0.0f;
	float perK = 0.0f;

	Param() {}
	Param(float b, float p) : base(b), perK(p) {}

	float At(float k) const { return base + perK * k; }
};

struct SummonConfig
{
	bool present = false;
	DWORD mob = 0;
	DWORD mobFemale = 0;	// the same dark clone with the body of a female Sura (it is chosen by the body of the caster)
	Param duration;			// seconds
	Param scale;			// % of the normal size of the monster
	Param damage;			// % of the reference blow of the player, per hit
	Param interval = Param(1200.0f, 0.0f);		// ms between two hits (it gets shorter with the level: a negative per k)
	Param hp = Param(50.0f, 0.0f);				// life, % of the maximum life of the owner
	Param defense = Param(50.0f, 0.0f);		// defense, % of the defense of the owner
	int rangeCm = 1800;		// how far from the owner it looks for enemies
};

struct AuraConfig
{
	bool present = false;
	Param radius;			// cm
	Param duration;			// seconds
	Param damage;			// % of the reference blow of the player, per tick
	Param defense;			// % of the defense of the monster that the aura takes
	int lingerSec = 4;		// how long the lost defense lasts after the monster leaves the aura
	int tickMs = 500;
};

SummonConfig summonConfig;
AuraConfig auraConfig;
bool loaded = false;

void ParseParam(const char* text, Param& param)
{
	char* end = NULL;
	param.base = strtof(text, &end);
	param.perK = (end && *end == ',') ? strtof(end + 1, NULL) : 0.0f;
}

void Load()
{
	loaded = true;

	FILE* file = fopen("conf/habilidades_nuevas.txt", "r");
	if (!file)
	{
		sys_log(0, "NewSkills: conf/habilidades_nuevas.txt not found, the new skills do nothing");
		return;
	}

	char line[512];

	while (fgets(line, sizeof(line), file))
	{
		unsigned vnum;
		char kind[32];
		int used = 0;

		if (line[0] == '#' || sscanf(line, "%u %31s %n", &vnum, kind, &used) < 2)
			continue;

		std::unordered_map<std::string, std::string> values;

		for (char* token = strtok(line + used, " \t\r\n"); token; token = strtok(NULL, " \t\r\n"))
		{
			char* equals = strchr(token, '=');

			if (equals)
			{
				*equals = '\0';
				values[token] = equals + 1;
			}
		}

		auto get = [&values](const char* key, Param& param) {
			auto it = values.find(key);

			if (it != values.end())
				ParseParam(it->second.c_str(), param);
		};
		auto getInt = [&values](const char* key, int& value) {
			auto it = values.find(key);

			if (it != values.end())
				value = atoi(it->second.c_str());
		};

		if (vnum == SKILL_SUMMON && !strcmp(kind, "summon"))
		{
			int mob = 0;
			int mobFemale = 0;
			getInt("mob", mob);
			getInt("mobw", mobFemale);
			get("duration", summonConfig.duration);
			get("scale", summonConfig.scale);
			get("damage", summonConfig.damage);
			get("interval", summonConfig.interval);
			get("hp", summonConfig.hp);
			get("defense", summonConfig.defense);
			getInt("range", summonConfig.rangeCm);

			if (mob <= 0)		// the monster table is not loaded yet when this file is read at boot: SpawnMob reports a missing monster when it is cast
			{
				sys_err("NewSkills: the summon needs mob=<vnum>");
				continue;
			}

			summonConfig.mob = mob;
			summonConfig.mobFemale = mobFemale > 0 ? mobFemale : mob;
			summonConfig.rangeCm = std::max(500, std::min(5000, summonConfig.rangeCm));
			summonConfig.present = true;
		}
		else if (vnum == SKILL_AURA && !strcmp(kind, "aura"))
		{
			get("radius", auraConfig.radius);
			get("duration", auraConfig.duration);
			get("damage", auraConfig.damage);
			get("defense", auraConfig.defense);
			getInt("linger", auraConfig.lingerSec);
			getInt("tick", auraConfig.tickMs);
			auraConfig.lingerSec = std::max(1, std::min(30, auraConfig.lingerSec));
			auraConfig.tickMs = std::max(200, std::min(3000, auraConfig.tickMs));
			auraConfig.present = true;
		}
		else
		{
			sys_err("NewSkills: unknown line for skill %u (%s)", vnum, kind);
		}
	}

	fclose(file);
	sys_log(0, "NewSkills: summon %s (monster %u, scale %.0f+%.0fk%%, life %.0f+%.0fk%%), aura %s (radius %.0f+%.0fk cm, defense -%.0f+%.0fk%%)",
			summonConfig.present ? "on" : "off", summonConfig.mob, summonConfig.scale.base, summonConfig.scale.perK, summonConfig.hp.base, summonConfig.hp.perK,
			auraConfig.present ? "on" : "off", auraConfig.radius.base, auraConfig.radius.perK, auraConfig.defense.base, auraConfig.defense.perK);
}

float PowerOf(LPCHARACTER ch, DWORD vnum, BYTE level)
{
	return ch->GetSkillPower(vnum, level) / 100.0f;
}

// what a blow of this player is worth before the skill's own percentage: the same ingredients as the damage formula of the black magic skills
int ReferenceBlow(LPCHARACTER ch)
{
	int mtk = 0;
	LPITEM weapon = ch->GetWear(WEAR_WEAPON);

	if (weapon && weapon->GetType() == ITEM_WEAPON)
		mtk = number(weapon->GetValue(1), weapon->GetValue(2)) + weapon->GetValue(5);

	return 120 + 6 * ch->GetLevel() + 5 * ch->GetPoint(POINT_HT) + 5 * ch->GetPoint(POINT_DX) + 40 * ch->GetPoint(POINT_IQ) + 12 * mtk;
}

int Blow(LPCHARACTER ch, LPCHARACTER victim, float percent)
{
	int damage = static_cast<int>(ReferenceBlow(ch) * percent / 100.0f);
	damage = damage * (100 - victim->GetPoint(POINT_RESIST_MAGIC)) / 100;
	return std::max(1, number(damage * 9 / 10, damage * 11 / 10));
}

// the monsters a player may hurt: not pets, not players, not what the rules of the map protect
bool IsEnemy(LPCHARACTER owner, LPCHARACTER victim)
{
	return victim && !victim->IsPC() && victim->IsMonster() && !victim->IsPet() && !victim->GetCombatPetOwner() && !victim->IsDead() && battle_is_attackable(owner, victim);
}

struct FuncTell
{
	std::string text;

	void operator () (LPENTITY ent)
	{
		if (!ent->IsType(ENTITY_CHARACTER))
			return;

		LPCHARACTER ch = (LPCHARACTER) ent;

		if (ch->IsPC() && ch->GetDesc())
			ch->ChatPacket(CHAT_TYPE_COMMAND, "%s", text.c_str());
	}
};

// a command for the clients of every player near a sectree
void TellTree(LPSECTREE tree, const char* text)
{
	if (!tree)
		return;

	FuncTell tell;
	tell.text = text;
	tree->ForEachAround(tell);
}

// a command for the clients of every player near the character
void TellAround(LPCHARACTER ch, const char* format, ...)
{
	char text[200];
	va_list args;
	va_start(args, format);
	vsnprintf(text, sizeof(text), format, args);
	va_end(args);

	TellTree(ch->GetSectree(), text);
}

// ---------------------------------------------------------------- summon
struct SummonState
{
	DWORD mob = 0;
	DWORD until = 0;
	DWORD nextHit = 0;
	DWORD serial = 0;
	DWORD corpseUntil = 0;		// it died: it lies there until this moment
	float k = 0.0f;
};

std::unordered_map<DWORD, SummonState> summons;		// by the VID of the owner
std::unordered_map<DWORD, DWORD> summonOwners;		// the VID of the owner by the VID of the summoned monster
DWORD summonSerial = 0;

EVENTINFO(summon_event_info)
{
	DWORD owner;
	DWORD serial;

	summon_event_info() : owner(0), serial(0) {}
};

int SummonInterval(float k)
{
	return std::max(250, std::min(5000, static_cast<int>(summonConfig.interval.At(k))));
}

void DropSummon(DWORD ownerVid)
{
	auto it = summons.find(ownerVid);

	if (it == summons.end())
		return;

	LPCHARACTER mob = CHARACTER_MANAGER::instance().Find(it->second.mob);
	summonOwners.erase(it->second.mob);
	summons.erase(it);

	if (mob)
	{
		mob->SetCombatPetOwner(NULL);		// the pointer to the owner must not outlive the owner
		M2_DESTROY_CHARACTER(mob);
	}
}

struct FuncEnemies
{
	FuncEnemies(LPCHARACTER owner, LPCHARACTER mob, int range) : m_owner(owner), m_mob(mob), m_range(range) {}

	void operator () (LPENTITY ent)
	{
		if (!ent->IsType(ENTITY_CHARACTER))
			return;

		LPCHARACTER victim = (LPCHARACTER) ent;

		if (!IsEnemy(m_owner, victim) || DISTANCE_APPROX(m_owner->GetX() - victim->GetX(), m_owner->GetY() - victim->GetY()) > m_range)
			return;

		const int distance = DISTANCE_APPROX(m_mob->GetX() - victim->GetX(), m_mob->GetY() - victim->GetY());

		if (!best || distance < bestDistance)
		{
			best = victim;
			bestDistance = distance;
		}
	}

	LPCHARACTER best = NULL;
	int bestDistance = 0;

private:
	LPCHARACTER m_owner;
	LPCHARACTER m_mob;
	int m_range;
};

void MoveToward(LPCHARACTER mob, long x, long y, int stopDistance)
{
	const int dx = x - mob->GetX();
	const int dy = y - mob->GetY();
	const float length = std::max(1.0f, static_cast<float>(DISTANCE_APPROX(dx, dy)));

	if (length <= stopDistance || mob->IsStateMove())
		return;

	const long goalX = x - static_cast<long>(dx * stopDistance / length);
	const long goalY = y - static_cast<long>(dy * stopDistance / length);

	if (!SECTREE_MANAGER::instance().IsMovablePosition(mob->GetMapIndex(), goalX, goalY))
		return;

	mob->SetNowWalking(false);
	mob->SetRotationToXY(goalX, goalY);

	if (mob->Goto(goalX, goalY))
		mob->SendMovePacket(FUNC_WAIT, 0, 0, 0, 0);
}

EVENTFUNC(summon_tick)
{
	summon_event_info* info = dynamic_cast<summon_event_info*>(event->info);

	if (!info)
		return 0;

	auto it = summons.find(info->owner);

	if (it == summons.end() || it->second.serial != info->serial)
		return 0;

	SummonState& state = it->second;
	LPCHARACTER owner = CHARACTER_MANAGER::instance().Find(info->owner);
	LPCHARACTER mob = CHARACTER_MANAGER::instance().Find(state.mob);
	const DWORD now = get_dword_time();
	const int period = std::max(1, passes_per_sec / 4);

	if (!owner || !mob || owner->IsDead() || owner->GetMapIndex() != mob->GetMapIndex() || !owner->GetSectree())
	{
		DropSummon(info->owner);
		return 0;
	}

	if (mob->IsDead() && !state.corpseUntil)
		state.corpseUntil = now + 2500;

	if (state.corpseUntil)		// it fell: the body stays a moment so the death can be seen, then it is gone
	{
		if (static_cast<int>(now - state.corpseUntil) >= 0)
		{
			DropSummon(info->owner);
			return 0;
		}

		return period;
	}

	if (now >= state.until)
	{
		DropSummon(info->owner);
		return 0;
	}

	// too far behind (the owner ran, rode, teleported inside the map): it appears next to the owner again
	if (DISTANCE_APPROX(owner->GetX() - mob->GetX(), owner->GetY() - mob->GetY()) > 3500)
	{
		mob->Show(owner->GetMapIndex(), owner->GetX() + 100, owner->GetY() + 100, owner->GetZ());
		return period;
	}

	FuncEnemies enemies(owner, mob, summonConfig.rangeCm);
	owner->GetSectree()->ForEachAround(enemies);
	LPCHARACTER target = enemies.best;

	if (target)
	{
		const int distance = DISTANCE_APPROX(mob->GetX() - target->GetX(), mob->GetY() - target->GetY());

		if (distance > 220)
			MoveToward(mob, target->GetX(), target->GetY(), 160);
		else if (static_cast<int>(now - state.nextHit) >= 0)
		{
			mob->SetRotationToXY(target->GetX(), target->GetY());
			mob->SendMovePacket(FUNC_ATTACK, 0, mob->GetX(), mob->GetY(), 0);
			owner->UpdateLastCombatTime();

			// the monster turns on the summon: it is the one that hurts it (the damage is credited to the owner: the summon is a pet of the owner)
			if (target->CanBeginFight())
				target->BeginFight(mob);

			target->Damage(mob, Blow(owner, target, summonConfig.damage.At(state.k)), DAMAGE_TYPE_SPECIAL);
			state.nextHit = now + SummonInterval(state.k);
		}
	}
	else
		MoveToward(mob, owner->GetX(), owner->GetY(), 250);

	return period;
}

void Summon(LPCHARACTER ch, float k)
{
	DropSummon(ch->GetVID());		// a new call replaces the old one

	PIXEL_POSITION position;

	if (!SECTREE_MANAGER::instance().GetMovablePosition(ch->GetMapIndex(), ch->GetX() + 150, ch->GetY() + 150, position))
	{
		position.x = ch->GetX();
		position.y = ch->GetY();
	}

	const DWORD mobVnum = (ch->GetRaceNum() == MAIN_RACE_SURA_W && summonConfig.mobFemale) ? summonConfig.mobFemale : summonConfig.mob;
	LPCHARACTER mob = CHARACTER_MANAGER::instance().SpawnMob(mobVnum, ch->GetMapIndex(), position.x, position.y, 0, false, -1, false);

	if (!mob)
	{
		ch->ChatPacket(CHAT_TYPE_INFO, "No hay espacio para invocar aquí.");
		return;
	}

	mob->SetPet();							// the monster AI never picks it as a victim by itself: this module moves it
	mob->SetCombatPetOwner(ch);				// the rules of the companions: only monsters can hit it, its blows count for the owner
	summonOwners[mob->GetVID()] = ch->GetVID();
	mob->SetEmpire(ch->GetEmpire());
	mob->SetLevel(ch->GetLevel());

	const int life = std::max(300, static_cast<int>(ch->GetMaxHP() * summonConfig.hp.At(k) / 100.0f));
	mob->SetMaxHP(life);
	mob->SetHP(life);
	mob->SetPoint(POINT_DEF_GRADE, std::max(0, static_cast<int>(ch->GetPoint(POINT_DEF_GRADE) * summonConfig.defense.At(k) / 100.0f)));
	mob->SetPoint(POINT_ATT_SPEED, std::max(100, std::min(200, 120000 / SummonInterval(k))));		// the speed of its swing animation: 100 is one blow every 1.2 seconds

	if (!mob->Show(ch->GetMapIndex(), position.x, position.y, 0))
	{
		summonOwners.erase(mob->GetVID());
		mob->SetCombatPetOwner(NULL);
		M2_DESTROY_CHARACTER(mob);
		ch->ChatPacket(CHAT_TYPE_INFO, "No se pudo invocar aquí.");
		return;
	}

	if (ch->GetDungeon())
		mob->SetDungeon(ch->GetDungeon());

	mob->UpdatePacket();

	const float seconds = std::max(3.0f, summonConfig.duration.At(k));
	SummonState state;
	state.mob = mob->GetVID();
	state.k = k;
	state.until = get_dword_time() + static_cast<DWORD>(seconds * 1000.0f);
	state.nextHit = get_dword_time() + 800;
	state.serial = ++summonSerial;
	summons[ch->GetVID()] = state;

	summon_event_info* info = AllocEventInfo<summon_event_info>();
	info->owner = ch->GetVID();
	info->serial = state.serial;
	event_create(summon_tick, info, std::max(1, passes_per_sec / 4));

	const int percent = static_cast<int>(summonConfig.scale.At(k) + 0.5f);
	TellAround(ch, "SummonScale %u %d", static_cast<unsigned>(mob->GetVID()), percent);
	ch->ChatPacket(CHAT_TYPE_INFO, "Invocación oscura: %d de vida, dura %.0f s.", life, seconds);
	sys_log(0, "NewSkills: %s summons monster %u, size %d%%, %d life, a blow every %d ms, %.0f seconds", ch->GetName(), mobVnum, percent, life, SummonInterval(k), seconds);
}

// ---------------------------------------------------------------- aura
struct AuraState
{
	DWORD owner = 0;
	long map = 0;
	long x = 0, y = 0;
	long radius = 0;
	DWORD until = 0;
	float k = 0.0f;
};

std::unordered_map<DWORD, AuraState> auras;
DWORD auraSerial = 0;

EVENTINFO(aura_event_info)
{
	DWORD id;

	aura_event_info() : id(0) {}
};

// the aura ends before its time (a new one replaces it, its owner died or left): the clients of the players around stop drawing it
void EndAura(DWORD id)
{
	auto it = auras.find(id);

	if (it == auras.end())
		return;

	char text[64];
	snprintf(text, sizeof(text), "DarkAuraEnd %u", static_cast<unsigned>(id));
	TellTree(SECTREE_MANAGER::instance().Get(it->second.map, it->second.x, it->second.y), text);
	auras.erase(it);
}

struct FuncInAura
{
	FuncInAura(LPCHARACTER owner, const AuraState& aura) : m_owner(owner), m_aura(aura) {}

	void operator () (LPENTITY ent)
	{
		if (!ent->IsType(ENTITY_CHARACTER))
			return;

		LPCHARACTER victim = (LPCHARACTER) ent;

		if (!IsEnemy(m_owner, victim))
			return;

		const float dx = static_cast<float>(victim->GetX() - m_aura.x);
		const float dy = static_cast<float>(victim->GetY() - m_aura.y);
		const float radius = static_cast<float>(m_aura.radius);

		if (dx * dx + dy * dy <= radius * radius)
			found.push_back(victim->GetVID());
	}

	std::vector<DWORD> found;

private:
	LPCHARACTER m_owner;
	const AuraState& m_aura;
};

// takes a percentage of the defense the monster has (without counting what this same aura already took)
void LowerDefense(LPCHARACTER victim, float percent)
{
	CAffect* old = victim->FindAffect(AFFECT_AURA_DEFENSE);

	if (old && old->lDuration >= auraConfig.lingerSec)		// refreshed less than a second ago
		return;

	const int base = victim->GetPoint(POINT_DEF_GRADE) - (old ? old->lApplyValue : 0);
	const int value = std::max(1, static_cast<int>(base * percent / 100.0f));

	victim->AddAffect(AFFECT_AURA_DEFENSE, POINT_DEF_GRADE, -value, 0, auraConfig.lingerSec, 0, true);
}

EVENTFUNC(aura_tick)
{
	aura_event_info* info = dynamic_cast<aura_event_info*>(event->info);

	if (!info)
		return 0;

	auto it = auras.find(info->id);

	if (it == auras.end())
		return 0;

	const AuraState aura = it->second;
	LPCHARACTER owner = CHARACTER_MANAGER::instance().Find(aura.owner);
	LPSECTREE tree = SECTREE_MANAGER::instance().Get(aura.map, aura.x, aura.y);

	if (!tree)
	{
		auras.erase(it);
		return 0;
	}

	if (static_cast<int>(get_dword_time() - aura.until) >= 0)		// the clients end it by themselves at the same moment
	{
		auras.erase(it);
		return 0;
	}

	if (!owner || owner->IsDead() || owner->GetMapIndex() != aura.map)
	{
		EndAura(info->id);
		return 0;
	}

	FuncInAura inAura(owner, aura);
	tree->ForEachAround(inAura);

	for (DWORD vid : inAura.found)
	{
		LPCHARACTER victim = CHARACTER_MANAGER::instance().Find(vid);

		if (!victim || victim->IsDead())
			continue;

		if (victim->CanBeginFight())
			victim->BeginFight(owner);

		owner->UpdateLastCombatTime();
		LowerDefense(victim, auraConfig.defense.At(aura.k));
		victim->Damage(owner, Blow(owner, victim, auraConfig.damage.At(aura.k)), DAMAGE_TYPE_MAGIC);
	}

	return std::max(1, passes_per_sec * auraConfig.tickMs / 1000);
}

void RaiseAura(LPCHARACTER ch, const PIXEL_POSITION& pos, float k)
{
	if (!ch->GetSectree() || !SECTREE_MANAGER::instance().Get(ch->GetMapIndex(), pos.x, pos.y))
		return;

	// one aura of each player at once: a new one takes the place of the old one
	std::vector<DWORD> mine;

	for (const auto& entry : auras)
		if (entry.second.owner == ch->GetVID())
			mine.push_back(entry.first);

	for (DWORD id : mine)
		EndAura(id);

	AuraState aura;
	aura.owner = ch->GetVID();
	aura.map = ch->GetMapIndex();
	aura.x = pos.x;
	aura.y = pos.y;
	aura.radius = static_cast<long>(std::max(100.0f, auraConfig.radius.At(k)));
	aura.k = k;
	const float seconds = std::max(2.0f, auraConfig.duration.At(k));
	aura.until = get_dword_time() + static_cast<DWORD>(seconds * 1000.0f);

	const DWORD id = ++auraSerial;
	auras[id] = aura;

	aura_event_info* info = AllocEventInfo<aura_event_info>();
	info->id = id;
	event_create(aura_tick, info, std::max(1, passes_per_sec * auraConfig.tickMs / 1000));

	TellAround(ch, "DarkAura %u %ld %ld %ld %d", static_cast<unsigned>(id), aura.x, aura.y, aura.radius, static_cast<int>(seconds * 10.0f));
	sys_log(0, "NewSkills: %s leaves a dark aura of %ld cm radius for %.1f seconds at %ld %ld (defense -%.1f%%)", ch->GetName(), aura.radius, seconds, pos.x, pos.y,
			auraConfig.defense.At(k));
}
}

void Preload()
{
	if (!loaded)
		Load();
}

bool Handles(DWORD vnum)
{
	if (!loaded)
		Load();

	return (vnum == SKILL_SUMMON && summonConfig.present) || (vnum == SKILL_AURA && auraConfig.present);
}

int ComputeSelf(LPCHARACTER ch, DWORD vnum, BYTE level)
{
	if (vnum == SKILL_SUMMON && ch && ch->IsPC() && !ch->IsDead())
		Summon(ch, PowerOf(ch, vnum, level));

	return 0;
}

int ComputeAt(LPCHARACTER ch, DWORD vnum, const PIXEL_POSITION& pos, BYTE level, int* piTargets)
{
	if (piTargets)
		*piTargets = 0;

	if (vnum == SKILL_AURA && ch && ch->IsPC() && !ch->IsDead())
		RaiseAura(ch, pos, PowerOf(ch, vnum, level));

	return 0;
}

int AimRadius(DWORD vnum, int skillPower)
{
	if (!Handles(vnum) || vnum != SKILL_AURA)
		return 0;

	return static_cast<int>(std::max(100.0f, auraConfig.radius.At(skillPower / 100.0f)));
}

void OnOwnerGone(LPCHARACTER ch)
{
	if (!ch || !ch->IsPC())
		return;

	DropSummon(ch->GetVID());

	std::vector<DWORD> mine;

	for (const auto& entry : auras)
		if (entry.second.owner == ch->GetVID())
			mine.push_back(entry.first);

	for (DWORD id : mine)
		EndAura(id);
}

bool IsSummon(LPCHARACTER ch)
{
	return ch && !summonOwners.empty() && summonOwners.find(ch->GetVID()) != summonOwners.end();
}

// A monster hit the summon. The summon's life is its own (the normal damage flow, with its drops, experience and quest credit, never runs for it).
bool OnSummonDamaged(LPCHARACTER summon, LPCHARACTER attacker, int damage)
{
	auto owner = summonOwners.find(summon->GetVID());

	if (owner == summonOwners.end() || summon->IsDead())
		return false;

	if (!attacker || attacker->IsPC() || damage <= 0)		// nobody but monsters can hurt it
		return false;

	summon->PointChange(POINT_HP, -damage);

	if (summon->GetHP() > 0)
		return false;

	summon->SetPosition(POS_DEAD);

	TPacketGCDead packet{};
	packet.header = GC::DEAD;
	packet.length = sizeof(packet);
	packet.vid = summon->GetVID();
	summon->PacketAround(&packet, sizeof(packet));

	if (attacker->GetVictim() == summon)
		attacker->SetVictim(NULL);

	auto state = summons.find(owner->second);

	if (state != summons.end())
		state->second.corpseUntil = get_dword_time() + 2500;

	LPCHARACTER master = CHARACTER_MANAGER::instance().Find(owner->second);

	if (master)
		master->ChatPacket(CHAT_TYPE_INFO, "Tu invocación oscura ha caído.");

	sys_log(0, "NewSkills: the summon of %s was killed by %s", master ? master->GetName() : "?", attacker->GetName());
	return true;
}
}
