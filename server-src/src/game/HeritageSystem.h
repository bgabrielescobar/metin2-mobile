#pragma once
namespace heritage {
void Login(LPCHARACTER ch);
void Disconnect(LPCHARACTER ch);
void ApplyPrimary(LPCHARACTER ch);
void ApplySecondary(LPCHARACTER ch);
void Kill(LPCHARACTER ch,LPCHARACTER victim);
// Adds hunting-soul experience to the character's active improvement (used by kills and by patrol bots).
void Gain(LPCHARACTER ch,int experience);
int RewardPercent(LPCHARACTER ch,int kind);
void Command(LPCHARACTER ch,const char* argument);
}
