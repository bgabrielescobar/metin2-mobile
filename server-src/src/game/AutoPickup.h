#pragma once
// Optional automatic pickup of loot lying near the player ("/recoger on|off|toggle|sync"). Per character, saved as a quest flag.
namespace autopickup {
void Tick();
void Command(LPCHARACTER ch,const char* argument);
// Items a player drops on purpose are never picked up automatically (otherwise discarding would be impossible).
void NoteDrop(LPITEM item);
}
