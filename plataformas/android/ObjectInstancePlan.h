#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace m2mapgl {
// Sort a copy of the depth-ordered visible indices, keeping the order within
// each model. Blended parts use the inverse map for back-to-front drawing.
struct ObjectInstancePlan {
    static constexpr unsigned Capacity=8192;
    struct Entry { unsigned index; std::uint32_t property; bool occluder; };
    struct Batch { std::uint32_t property; unsigned first,count; };
    std::vector<Entry> entries;
    std::vector<Batch> occluders,remaining;
    std::vector<unsigned> slots;

    bool Build(unsigned placements){
        occluders.clear();
        remaining.clear();
        if(placements>Capacity||entries.size()>placements)return false;
        slots.assign(placements,Capacity);
        std::stable_sort(entries.begin(),entries.end(),[](const Entry& a,const Entry& b){
            if(a.occluder!=b.occluder)return a.occluder;
            return a.property<b.property;
        });
        for(unsigned i=0;i<entries.size();++i){
            const auto& item=entries[i];
            if(item.index>=placements||slots[item.index]!=Capacity)return false;
            slots[item.index]=i;
            auto& groups=item.occluder?occluders:remaining;
            if(groups.empty()||groups.back().property!=item.property)
                groups.push_back({item.property,i,1});
            else ++groups.back().count;
        }
        return true;
    }
};
}
