#pragma once
#include "WarConfig.h"
namespace wars {
void Tick();
void Shutdown();
void Command(LPCHARACTER ch,const char* argument);
void Disconnect(LPCHARACTER ch);
// -1: use native rules; 0: refuse; 1: allow within this match.
int AttackRule(LPCHARACTER attacker,LPCHARACTER victim);
bool IsArena(LPCHARACTER ch);
bool Lethal(LPCHARACTER victim,LPCHARACTER attacker);
bool BotDamage(LPCHARACTER victim,LPCHARACTER attacker,int damage);
int EmpireBonus(LPCHARACTER ch);
void NativeMapEnded(long map);
// Fights against the guilds of the ladder (kind 3): the bodies live in SquadAI.
int TeamOf(LPCHARACTER ch,int round);
void BotFallen(int round,LPCHARACTER killer);
}
