#include "stdafx.h"
#include "PartyRoles.h"
#include "char.h"
#include "party.h"

#include <cstdio>
#include <cstring>

namespace party_roles
{
namespace
{
struct Line
{
	bool present = false;
	float base = 0.0f;
	float perK = 0.0f;
};

Line lines[PARTY_ROLE_MAX_NUM];
bool loaded = false;
bool enabled = false;

int RoleOf(const char* name)
{
	if (!strcmp(name, "ATTACKER"))
		return PARTY_ROLE_ATTACKER;
	if (!strcmp(name, "TANKER"))
		return PARTY_ROLE_TANKER;
	if (!strcmp(name, "BUFFER"))
		return PARTY_ROLE_BUFFER;
	if (!strcmp(name, "SKILL_MASTER"))
		return PARTY_ROLE_SKILL_MASTER;
	if (!strcmp(name, "DEFENDER"))
		return PARTY_ROLE_DEFENDER;

	return -1;
}

void Load()
{
	loaded = true;

	FILE* file = fopen("conf/liderazgo.txt", "r");
	if (!file)
	{
		sys_log(0, "PartyRoles: conf/liderazgo.txt not found, party roles keep their fixed amounts");
		return;
	}

	char text[256];
	int count = 0;

	while (fgets(text, sizeof(text), file))
	{
		char name[64];
		float base, perK;

		if (text[0] == '#' || sscanf(text, "%63s %f %f", name, &base, &perK) != 3)
			continue;

		const int role = RoleOf(name);

		if (role < 0 || base < 0.0f || base > 100.0f || perK < 0.0f || perK > 100.0f)
		{
			sys_err("PartyRoles: bad line '%s'", name);
			continue;
		}

		lines[role].present = true;
		lines[role].base = base;
		lines[role].perK = perK;
		++count;
	}

	fclose(file);
	enabled = count > 0;
	sys_log(0, "PartyRoles: %d roles in percent (attacker %.1f+%.1fk%%, tanker %.1f+%.1fk%%)", count,
			lines[PARTY_ROLE_ATTACKER].base, lines[PARTY_ROLE_ATTACKER].perK, lines[PARTY_ROLE_TANKER].base, lines[PARTY_ROLE_TANKER].perK);
}
}

void Preload()
{
	if (!loaded)
		Load();
}

bool Enabled()
{
	if (!loaded)
		Load();

	return enabled;
}

int Percent(int role, float k)
{
	if (!Enabled() || role < 0 || role >= PARTY_ROLE_MAX_NUM || !lines[role].present)
		return 0;

	const int percent = static_cast<int>(lines[role].base + lines[role].perK * k + 0.5f);
	return percent < 0 ? 0 : (percent > 300 ? 300 : percent);
}

int Bonus(int value, int bonus)
{
	if (!Enabled())
		return bonus;

	return static_cast<int>(static_cast<long long>(value) * bonus / 100);
}
}
