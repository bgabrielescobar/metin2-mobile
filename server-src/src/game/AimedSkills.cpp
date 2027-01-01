#include "stdafx.h"
#include "AimedSkills.h"
#include "char.h"
#include "utils.h"
#include "skill.h"
#include "CombatTuning.h"
#include "NewSkills.h"

#include <cstdio>
#include <unordered_map>

namespace aimed_skills
{
namespace
{
struct Entry
{
	int range = 0;		// furthest point from the caster, in centimetres
	int delayMs = 0;	// time until the hit lands, so the cast motion can play first
};

std::unordered_map<DWORD, Entry> table;
bool loaded = false;

void Load()
{
	loaded = true;

	FILE* file = fopen("conf/habilidades_punteria.txt", "r");
	if (!file)
	{
		sys_log(0, "AimedSkills: conf/habilidades_punteria.txt not found, no aimed skills");
		return;
	}

	char line[256];
	while (fgets(line, sizeof(line), file))
	{
		unsigned vnum;
		Entry entry;

		if (line[0] == '#' || sscanf(line, "%u %d %d", &vnum, &entry.range, &entry.delayMs) != 3)
			continue;

		if (entry.range < 200 || entry.range > 4000 || entry.delayMs < 0 || entry.delayMs > 3000)
		{
			sys_err("AimedSkills: bad values for skill %u", vnum);
			continue;
		}

		table[vnum] = entry;
	}

	fclose(file);
	sys_log(0, "AimedSkills: %d aimed skills", static_cast<int>(table.size()));
}
}

void Preload()
{
	if (!loaded)
		Load();
}

void SendRadii(LPCHARACTER ch)
{
	if (!loaded)
		Load();

	if (!ch || !ch->IsPC() || !ch->GetDesc())
		return;

	char text[256];
	int length = snprintf(text, sizeof(text), "AimRadius");

	for (const auto& entry : table)
	{
		CSkillProto* skill = CSkillManager::instance().Get(entry.first);

		if (!skill || ch->GetSkillLevel(entry.first) == 0 || length > 220)
			continue;

		length += snprintf(text + length, sizeof(text) - length, " %u %d", static_cast<unsigned>(entry.first),
						   new_skills::Handles(entry.first) ? new_skills::AimRadius(entry.first, ch->GetSkillPower(entry.first)) : combat_tuning::AreaRange(skill->iSplashRange, ch->GetSkillPower(entry.first)));
	}

	// The area skills that hit around the character (they need no target): the client draws their radius for a moment when they are cast.
	for (DWORD vnum = 1; vnum < 100; ++vnum)
	{
		CSkillProto* skill = CSkillManager::instance().Get(vnum);

		if (!skill || skill->iSplashRange <= 0 || length > 220 || ch->GetSkillLevel(vnum) == 0)
			continue;

		if (!IS_SET(skill->dwFlag, SKILL_FLAG_ATTACK) || !IS_SET(skill->dwFlag, SKILL_FLAG_SPLASH) || !IS_SET(skill->dwFlag, SKILL_FLAG_SELFONLY))
			continue;

		length += snprintf(text + length, sizeof(text) - length, " %u %d", static_cast<unsigned>(vnum),
						   combat_tuning::AreaRange(skill->iSplashRange, ch->GetSkillPower(vnum)));
	}

	if (length > 9)
		ch->ChatPacket(CHAT_TYPE_COMMAND, "%s", text);
}

void Command(LPCHARACTER ch, const char* argument)
{
	if (!loaded)
		Load();

	unsigned vnum;
	long x, y;

	if (!ch || !ch->IsPC() || ch->IsDead() || sscanf(argument, "%u %ld %ld", &vnum, &x, &y) != 3)
		return;

	auto entry = table.find(vnum);

	if (entry == table.end())
		return;

	// a little slack: the client clamps the point to the range, the character may have moved a step since
	if (DISTANCE_APPROX(ch->GetX() - x, ch->GetY() - y) > entry->second.range + 300)
		return;

	ch->UseSkillAt(vnum, x, y, entry->second.delayMs);
}
}
