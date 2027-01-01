#pragma once

// Battle Royale: queue (level 35+, one minute, empty places filled with AI bots), a private instance of the empire war map,
// equal stats for everybody (the real equipment stays where it is and is only ignored), barrels with temporary loot,
// a closing safe zone and 5,000,000 Yang for the last one alive. Settings: conf/battle_royale.txt (read at boot).
namespace br {
void Tick();
void Shutdown();
void Command(LPCHARACTER ch,const char* argument);
void Disconnect(LPCHARACTER ch);

bool IsArena(LPCHARACTER ch);                                   // on a battle royale instance: items, skills, mounts and regeneration are locked
int Rule(LPCHARACTER attacker,LPCHARACTER victim);              // -1 not a battle royale case, 0 not allowed, 1 allowed
bool Damage(LPCHARACTER victim,LPCHARACTER attacker,int type,bool& dead);   // true when the battle royale took the blow (dead tells the result)
void OverridePoints(LPCHARACTER ch);                            // end of CHARACTER::ComputePoints: battle royale life, speed and look
}
