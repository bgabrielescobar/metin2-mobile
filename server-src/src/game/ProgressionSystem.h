#pragma once
#include "ProgressionConfig.h"
#include "StoneRules.h"
namespace progression {
enum Bonus { EXP, DROP, YANG };
int Rank(LPCHARACTER ch, int kind);
int Percent(LPCHARACTER ch, int kind);
void Open(LPCHARACTER ch, LPCHARACTER npc);
void Command(LPCHARACTER ch, const char* argument);
bool StoneEquipment(LPITEM item);
void EnsureSockets(LPITEM item);
LPITEM RecoverStone(LPCHARACTER ch, LPITEM item, int slot);
}
