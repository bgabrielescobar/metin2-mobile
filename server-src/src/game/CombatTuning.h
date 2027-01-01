// Speed tuning of the players' combat, read once from conf/combate.txt (written by configurar-combate.py).
// Without the file every value keeps the original game rule, so the server still starts.
#pragma once

namespace combat_tuning
{
struct Settings
{
	int attSpeedBonus = 0;		// added to the base 100 attack speed of every player
	int castSpeedBonus = 0;		// added to the base 100 casting speed: skill cooldowns are divided by (100 + bonus) / 100
	int moveSpeedBonus = 0;		// added to the base 100 movement speed of every player
	int attSpeedCap = 170;		// highest attack speed a player can reach (original rule: 170)
	int moveSpeedCap = 200;		// highest movement speed a player can reach (original rule: 200)
	int areaGrowthPct = 0;		// extra % of radius an area skill of a player gets at the highest skill power (150); 0 = the skill's own radius
	int aimedDamagePct = 100;		// % of the skill's damage every monster in the circle of an aimed skill takes (a skill cast on a selected monster hits the others for less)
	int aimedMaxTargets = 0;		// an aimed skill can hit at least this many monsters per cast, even when its own hit limit is lower (0 = the skill's own limit)
	int basicSplashPct = 0;		// % of a basic melee blow the monsters next to the one that was hit take (0 = the blow hits only what the weapon reaches)
	int basicSplashRange = 200;	// radius in cm of that circle, centred on the first monster hit by each swing
	int basicSplashMaxTargets = 5;	// how many monsters next to it can take a share per swing
};

const Settings& Get();

// Radius of an area skill for a player: the skill's own radius, grown in proportion to the skill power (1 = first level, 150 = perfect).
int AreaRange(int baseRange, int skillPower);
}
