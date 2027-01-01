// New player skills that need their own mechanics (see conf/habilidades_nuevas.txt, written by configurar-habilidades-nuevas.py):
//   82 "Invocacion oscura" (Sura, black magic): calls a skeleton that follows and fights for the Sura. Its size, duration, life, speed and damage grow with the
//                          skill level. It has life of its own: the monsters it hurts hit back at it and it can die.
//   83 "Aura oscura"      (Sura, black magic): an aimed skill that leaves a black aura on the ground for a few seconds; the monsters inside it take a little
//                          damage and lose a percentage of their defense. Its radius, duration and the defense it takes grow with the skill level.
// The skills are ordinary skill_proto rows (cost, cooldown, flags); only what they DO lives here.
#pragma once

#include "char.h"

namespace new_skills
{
void Preload();									// read the file at boot so a mistake in it shows in the log
bool Handles(DWORD vnum);
int ComputeSelf(LPCHARACTER ch, DWORD vnum, BYTE level);		// the skill was cast (no target): the summon
int ComputeAt(LPCHARACTER ch, DWORD vnum, const PIXEL_POSITION& pos, BYTE level, int* piTargets);	// an aimed skill reached its point: the aura
int AimRadius(DWORD vnum, int skillPower);		// radius in cm of the circle the client draws while aiming (the radius of the aura)
void OnOwnerGone(LPCHARACTER ch);				// the player left, died or changed map: the summon goes away and the auras end
bool IsSummon(LPCHARACTER ch);					// the monster of a summon (CHARACTER::Damage and Dead leave it to this module)
bool OnSummonDamaged(LPCHARACTER summon, LPCHARACTER attacker, int damage);	// a monster hit the summon: true when it died
}
