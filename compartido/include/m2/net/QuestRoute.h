#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace m2::net {

enum class QuestRoutePhase { Idle, Fetching, Choices, Waiting, Receiving, Ready, AwaitingPortal, Resuming, Failed };

struct QuestDestination {
    unsigned index=0;
    int kind=0,map=0;
    std::string name,mapName;
};

struct QuestWaypoint { std::int32_t x=0,y=0; };

struct GameQuestRoute {
    QuestRoutePhase phase=QuestRoutePhase::Idle;
    std::uint16_t quest=0;
    std::uint32_t token=0,targetVid=0;
    int map=0,goalMap=0,goalVnum=0,goalKind=0;
    QuestWaypoint goalPosition;
    bool portal=false;
    std::vector<QuestDestination> destinations;
    std::vector<QuestWaypoint> points;
    std::string title,goal,message;
};

}
