#pragma once
#include <cstdint>
#include <deque>
#include <map>
namespace m2::net {
enum class GroundOwnership:std::uint8_t {Unspecified,Free,Mine,Other};
struct GroundItem {std::uint32_t vid=0,vnum=0;std::int32_t x=0,y=0,z=0;GroundOwnership ownership=GroundOwnership::Unspecified;};
struct GroundReward {
    std::uint32_t vid=0,vnum=0,amount=0;
};
struct GameGroundItems {
    std::map<std::uint32_t,GroundItem> items;
    std::uint32_t added=0,removed=0,ownershipUpdates=0,unknown=0,dropped=0,revision=0;
    // DEL alone is not receipt. This protocol has no unique pickup ACK token.
    bool pending=false,removedPending=false;
    std::uint32_t requestsQueued=0,requestsSent=0,rewardsObserved=0,timeouts=0,invalidated=0;
    GroundReward lastReward;
    std::deque<GroundReward> recentRewards;
};
struct GameRevival {
    bool pending=false,atTown=false;
    std::uint32_t requestsQueued=0,requestsSent=0,closeCommands=0,confirmed=0,timeouts=0,revision=0;
};
}
