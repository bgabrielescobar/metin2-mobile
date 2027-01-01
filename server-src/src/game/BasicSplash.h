// Basic attack splash: when the basic melee attack of a player hits a monster, the monsters standing next to it take a share of the blow too.
// The circle is centred on the first monster hit by each swing of the weapon; the monsters the weapon reached by itself take the whole blow
// as before and are not hit twice. Tuned by BASIC_SPLASH_* in conf/combate.txt (CombatTuning.h, written by configurar-combate.py).
#pragma once

#include "char.h"

namespace basic_splash
{
void OnHit(LPCHARACTER ch, LPCHARACTER victim);		// the basic attack of the player ch has just hit victim
}
