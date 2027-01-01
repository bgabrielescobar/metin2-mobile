#include "stdafx.h"
#include "CombatTuning.h"

#include <cstdio>
#include <cstring>

namespace combat_tuning
{
namespace
{
Settings settings;
bool loaded = false;

int Clamp(int value, int low, int high)
{
	return value < low ? low : (value > high ? high : value);
}

void Load()
{
	loaded = true;

	FILE* file = fopen("conf/combate.txt", "r");
	if (!file)
	{
		sys_log(0, "CombatTuning: conf/combate.txt not found, original combat speeds");
		return;
	}

	char line[256];
	while (fgets(line, sizeof(line), file))
	{
		char key[64];
		int value;

		if (line[0] == '#' || sscanf(line, "%63s %d", key, &value) != 2)
			continue;

		if (!strcmp(key, "ATT_SPEED_BONUS"))
			settings.attSpeedBonus = Clamp(value, -50, 150);
		else if (!strcmp(key, "CAST_SPEED_BONUS"))
			settings.castSpeedBonus = Clamp(value, -50, 300);
		else if (!strcmp(key, "MOVE_SPEED_BONUS"))
			settings.moveSpeedBonus = Clamp(value, -50, 150);
		else if (!strcmp(key, "ATT_SPEED_CAP"))
			settings.attSpeedCap = Clamp(value, 100, 250);		// the client receives it in one byte
		else if (!strcmp(key, "MOVE_SPEED_CAP"))
			settings.moveSpeedCap = Clamp(value, 100, 250);
		else if (!strcmp(key, "AREA_GROWTH_PCT"))
			settings.areaGrowthPct = Clamp(value, 0, 300);
		else if (!strcmp(key, "AIMED_DAMAGE_PCT"))
			settings.aimedDamagePct = Clamp(value, 10, 300);
		else if (!strcmp(key, "AIMED_MAX_TARGETS"))
			settings.aimedMaxTargets = Clamp(value, 0, 50);
		else if (!strcmp(key, "BASIC_SPLASH_PCT"))
			settings.basicSplashPct = Clamp(value, 0, 200);
		else if (!strcmp(key, "BASIC_SPLASH_RANGE"))
			settings.basicSplashRange = Clamp(value, 0, 600);
		else if (!strcmp(key, "BASIC_SPLASH_MAX_TARGETS"))
			settings.basicSplashMaxTargets = Clamp(value, 0, 20);
		else
			sys_err("CombatTuning: unknown key %s", key);
	}

	fclose(file);

	sys_log(0, "CombatTuning: attack +%d (cap %d), casting +%d, movement +%d (cap %d), area growth +%d%%, aimed skills %d%% damage on at least %d targets, basic attack splash %d%% within %d cm on up to %d monsters", settings.attSpeedBonus, settings.attSpeedCap,
			settings.castSpeedBonus, settings.moveSpeedBonus, settings.moveSpeedCap, settings.areaGrowthPct, settings.aimedDamagePct, settings.aimedMaxTargets, settings.basicSplashPct, settings.basicSplashRange, settings.basicSplashMaxTargets);
}
}

int AreaRange(int baseRange, int skillPower)
{
	const int power = skillPower < 0 ? 0 : (skillPower > 150 ? 150 : skillPower);
	return baseRange * (100 + Get().areaGrowthPct * power / 150) / 100;
}

const Settings& Get()
{
	if (!loaded)
		Load();

	return settings;
}
}
