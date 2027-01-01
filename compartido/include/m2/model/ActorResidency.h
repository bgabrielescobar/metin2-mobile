#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <set>
#include <string>
#include <vector>

namespace m2::model {
struct ActorModelRequest {
    std::string key;
    float priority;
    std::uint64_t bytes;
};

// Plan whole models in draw priority order. Multiple instances share one
// allocation and oversized requests leave room for smaller visible models.
inline std::vector<std::string> PlanActorModels(std::vector<ActorModelRequest> requests,std::uint64_t budget,
                                                std::size_t maxModels=std::numeric_limits<std::size_t>::max()){
    std::sort(requests.begin(),requests.end(),[](const auto& a,const auto& b){
        return a.priority==b.priority?a.key<b.key:a.priority<b.priority;
    });
    std::vector<std::string> plan;
    std::set<std::string> chosen;
    for(const auto& request:requests){
        if(plan.size()==maxModels)break;
        if(!request.bytes||request.bytes>budget||!chosen.insert(request.key).second)continue;
        budget-=request.bytes;
        plan.push_back(request.key);
    }
    return plan;
}
}
