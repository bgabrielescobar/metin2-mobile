#pragma once
#include <string>
#include <vector>
// Raiding squads of the three empires and the guilds of fighters that wait in the war ladder. Every member decides with its own neural network
// (SquadBrain.h) and speaks with another one (SquadVoice.h). This file only gives them a body: senses, movement, blows, appearing and leaving.
namespace squads {
struct Fighter {
    std::string name;int job=0,level=1,hp=1,att=1,def=0,armor=0,weapon=0,rank=1;
    int hpRef=1,attRef=1;                                // an ordinary fighter of that level, to weigh blows between bots
    int temperature=80,thinkMs=500,tone=0;float brave=.5f,loyal=.5f;
};
void Tick();
void Shutdown();
void Command(LPCHARACTER ch,const char* argument);
bool IsBot(LPCHARACTER ch);
// -1: not one of the raiders; 0: refuse; 1: allow.
int Rule(LPCHARACTER attacker,LPCHARACTER victim);
bool Damage(LPCHARACTER victim,LPCHARACTER attacker,int damage);
void PlayerKilled(LPCHARACTER player,LPCHARACTER killer);
void Heard(LPCHARACTER speaker,const char* text);

// Guild wars. WarSystems owns the match (score, time, rules); the squads only fight and talk in it.
bool WarReady();
void Character(Fighter& f,int tone);                     // courage and companionship that go with a tone
void Enlist(int round,int team,int empire,long map,long x,long y,const std::string& guild,const std::string& rival,const std::vector<Fighter>& roster,int field);
void Fight(int round,bool on);
void Lead(int round,int score0,int score1);
void Finale(int round,int winner);
void Dismiss(int round);
int WarTeam(LPCHARACTER ch,int round);                   // -1: not in that match
void WarKill(LPCHARACTER killer,LPCHARACTER player);
}
