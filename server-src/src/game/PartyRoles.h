// Party roles as percentages. The roles the leader gives to the members of a party (attacker, tank, support, skill master, defender) used to add
// a FIXED amount (+85 attack, +1,862 life ...) that fell behind as characters grew. With conf/liderazgo.txt (written by configurar-combate.py)
// each role gives a % instead: "<role> <base> <per k>", percent = base + per k * k, where k is the power of the LEADER's leadership level / 100.
// Without the file every role keeps the original fixed amounts.
#pragma once

namespace party_roles
{
void Preload();					// read the file at boot so a mistake in it shows in the log
bool Enabled();					// true when conf/liderazgo.txt exists and has lines
int Percent(int role, float k);	// the % a role gives at leadership power k (0 when the role has no line)
int Bonus(int value, int bonus);	// what a role bonus adds to value: bonus % of value when enabled, bonus itself otherwise
}
