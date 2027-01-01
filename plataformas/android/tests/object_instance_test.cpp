#include "ObjectInstancePlan.h"
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <random>
#include <vector>
#include <map>
#include <algorithm>

using Plan=m2mapgl::ObjectInstancePlan;
void Check(bool ok){
    if(!ok){std::cerr<<"Incorrect object instance layout\n";std::exit(1);}
}

int main(){
    Plan plan;
    Check(plan.Build(0)&&plan.entries.empty());
    Check(!plan.Build(Plan::Capacity+1));
    plan.entries={{0,1,true},{0,3,false}};
    Check(!plan.Build(2));
    plan.entries={{1,1,true}};
    Check(!plan.Build(1));
    plan.entries={{1,5,false},{2,5,true},{0,5,false}};
    Check(plan.Build(4)&&plan.slots==std::vector<unsigned>{2,1,0,Plan::Capacity});
    Check(plan.occluders.size()==1&&plan.remaining.size()==1);
    Check(plan.remaining[0].first==1&&plan.remaining[0].count==2);
    // Hide a candidate, then rebuild the same placement count with other indices.
    plan.entries={{0,5,false},{2,5,true}};
    Check(plan.Build(4)&&plan.slots[1]==Plan::Capacity&&plan.slots[0]==1);
    plan.entries.clear();
    Check(plan.Build(4)&&plan.remaining.empty()&&plan.occluders.empty());
    std::mt19937 random(341);
    for(unsigned pass=0;pass<256;++pass){
        const unsigned n=pass?random()%Plan::Capacity:Plan::Capacity;
        std::vector<unsigned> order(n);
        std::iota(order.begin(),order.end(),0u);
        std::shuffle(order.begin(),order.end(),random);
        // Compare with the original per-property groups in stable depth order.
        std::map<unsigned,std::vector<unsigned>> first,second;
        std::vector<unsigned> blended;
        plan.entries.clear();
        for(auto index:order){
            if(pass&&random()%5==0)continue;
            const unsigned property=1+random()%80;
            const bool alpha=property%7==0;
            const bool occluder=!alpha&&index%9==0;
            (occluder?first:second)[property].push_back(index);
            if(alpha)blended.push_back(index);
            plan.entries.push_back({index,property,occluder});
        }
        Check(plan.Build(n));
        unsigned offset=0;
        auto compare=[&](const auto& groups,const auto& batches){
            Check(groups.size()==batches.size());
            unsigned i=0;
            for(const auto& [key,ids]:groups){
                const auto& batch=batches[i++];
                Check(batch.property==key&&batch.first==offset&&batch.count==ids.size());
                for(unsigned index:ids){
                    Check(plan.entries[offset].index==index&&plan.slots[index]==offset);
                    ++offset;
                }
            }
        };
        compare(first,plan.occluders);
        compare(second,plan.remaining);
        Check(offset==plan.entries.size());
        for(auto it=blended.rbegin();it!=blended.rend();++it){
            const auto slot=plan.slots[*it];
            Check(slot<offset&&!plan.entries[slot].occluder&&plan.entries[slot].index==*it);
        }
    }
}
