// Aimed skills: an area skill the player casts on a point of the ground chosen with the mouse instead of on a selected monster.
// The client sends "/aim <skill> <x> <y>" (global coordinates). The skills that can be aimed are listed in conf/habilidades_punteria.txt
// (written by configurar-combate.py): "<skill vnum> <maximum range in cm> <milliseconds until the hit>".
#pragma once

#include "char.h"

namespace aimed_skills
{
void Preload();		// read the list at boot so a mistake in it shows in the log
void Command(LPCHARACTER ch, const char* argument);
void SendRadii(LPCHARACTER ch);		// tells the client the current radius of each aimed skill the player knows ("AimRadius <skill> <cm> ...")
}
