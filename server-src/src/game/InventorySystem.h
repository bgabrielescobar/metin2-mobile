#pragma once
namespace inventory {
bool Ready(LPCHARACTER ch);
int Rank(LPCHARACTER ch);
int Capacity(LPCHARACTER ch);
bool FitsUnlocked(LPCHARACTER ch,int cell,int size);
void Command(LPCHARACTER ch,const char* argument);
}
