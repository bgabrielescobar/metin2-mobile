#pragma once
#include <array>
#include <chrono>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
namespace m2::net {
struct GameQuestLetter {
    std::uint16_t id=0;
    bool remove=false;
    std::string title;
};
enum class QuestPrompt { None, Text, Item };
bool ValidQuestAnswer(const std::string& text);
struct GameDialogue {
    QuestPrompt prompt=QuestPrompt::None;
    bool visible=false,next=false,done=false,unsupported=false;
    std::uint8_t skin=0;
    std::string text;
    std::vector<std::string> choices;
    std::vector<GameQuestLetter> questLetters;
};
struct GameQuest {
    bool hasInfo=false;
    std::string title,letterTitle,counterName,clockName;
    std::int32_t counter=0;
    std::chrono::steady_clock::time_point clockEnd{};
};
struct GameQuestJournal {
    std::map<std::uint16_t,GameQuest> entries;
    std::uint32_t revision=0;
};
struct GameShopItem {std::uint32_t vnum=0,price=0;std::uint8_t count=0;};
struct GameShopTab {std::string name;std::uint8_t currency=0;std::array<GameShopItem,40> items{};};
struct GameShop {bool open=false;std::uint32_t owner=0,revision=0;std::vector<GameShopTab> tabs;};
struct GameNpcInteraction {
    GameDialogue dialogue;
    GameShop shop;
    bool awaitingReply=false,answerPending=false,shopClosing=false;
    std::uint16_t questId=0;
    std::uint32_t clicksQueued=0,clicksSent=0,answersQueued=0,answersSent=0,shopClosesQueued=0,shopClosesSent=0;
    std::uint32_t scriptPackets=0,shopPackets=0,shopOpens=0,shopEnds=0,revision=0;
};
// Only data is decoded. Quest markup never executes local code or commands.
// Invalid input leaves the supplied state unchanged.
bool DecodeNpcDialogue(const void*,std::size_t,GameDialogue&,std::string& error);
bool DecodeNpcShop(const void*,std::size_t,GameShop&,std::string& error);
std::size_t QuestInfoSize(unsigned flags);
void ApplyQuestInfo(const unsigned char* packet,GameQuestJournal& journal);
void ApplyQuestLetters(const std::vector<GameQuestLetter>& letters,GameQuestJournal& journal);
// A close button must not silently choose an arbitrary quest reward/action.
// Returns a zero-based explicit Cancel/Close choice, or -1 when unavailable.
int DialogueCancelChoice(const GameDialogue&);
}
