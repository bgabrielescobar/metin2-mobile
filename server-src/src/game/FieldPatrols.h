#pragma once
#include "PatrolConfig.h"
// Hostile patrols of player-like bots (warrior, ninja, sura, shaman) that roam the field maps. See configurar-patrullas.py.
namespace patrols {
void Tick();
void Shutdown();
bool IsBot(LPCHARACTER ch);
// -1: not a patrol fight (use the native rules); 0: refuse; 1: allow.
int Rule(LPCHARACTER attacker,LPCHARACTER victim);
// True when the victim is a patrol bot: the damage (and the death, with its rewards) is fully handled here.
bool Damage(LPCHARACTER victim,LPCHARACTER attacker,int damage);
}
