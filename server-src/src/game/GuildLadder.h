#pragma once
#include "SquadAI.h"
#include <map>
// The ladder of guild fights: guilds of fighters with their own mind, sorted by division, and the guilds of the players who challenge them.
// Guilds, members and rules come from conf/gremios-ia.txt (configurar-gremios-ia.py); points and results live in player.war_ai_rank.
namespace ladder {
constexpr DWORD BASE=900000000;                          // ids of these guilds in war_round, far from the real ones
struct Member {std::string name;int job=0,level=1,tone=0,skill=50,power=100;};
struct Guild {int id=0,division=1,points=1000;std::string name;std::vector<Member> members;};
struct Rules {int warmup=60,battle=600,target=15,field=3,lock=1,hp=100,damage=100,prize=5000000;};
struct Standing {int points=1000,wins=0,losses=0,cleared=0;};
struct Result {int delta=0,rivalDelta=0,prize=0;bool unlocked=false;};
bool Load();                                             // once; false when there is no ladder
const Rules& Rule();
const std::map<int,Guild>& Guilds();
const Guild* Find(int id);
const char* Division(int division);
std::vector<squads::Fighter> Roster(const Guild& guild);
squads::Fighter Ordinary(int level,int job,int power=100);
Standing Get(int side,DWORD id);                         // side 0: guild of players, 1: of the ladder
bool Open(const Guild& guild,const Standing& mine);
void Show(LPCHARACTER ch);
void ShowRoster(LPCHARACTER ch,int id);
Result Settle(DWORD playerGuild,const Guild& rival,int winner);
}
