// Boss phases: when a monster's life falls under a threshold it can announce itself, get angry (faster and stronger), call helpers,
// heal, or prepare a telegraphed strike on the ground that players must walk out of.
// The phases of each boss are in conf/jefes_fases.txt (written by configurar-combate.py); a monster that is not listed behaves as always.
#pragma once

#include "char.h"

namespace boss_phases
{
void Preload();						// read conf/jefes_fases.txt at boot so a mistake in it shows in the log before the first fight
void OnDamaged(LPCHARACTER boss);		// call after the boss lost life
void OnDead(LPCHARACTER boss);			// call when the boss dies: its helpers go with it
}
