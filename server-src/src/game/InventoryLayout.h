#pragma once
#include <vector>
namespace inventory {
inline bool Fits(int cell,int size,int capacity) {
    if(cell<0 || size<1 || size>3 || cell>=capacity)return false;
    const int last=cell+5*(size-1);
    return last<capacity && cell/45==last/45;
}
inline bool Plan(const std::vector<int>& sizes,int capacity,std::vector<int>& positions) {
    std::vector<bool> occupied(capacity,false);positions.clear();
    for(int size:sizes) {
        int found=-1;
        for(int cell=0;cell<capacity;++cell) {
            if(!Fits(cell,size,capacity))continue;
            bool free=true;for(int k=0;k<size;++k)if(occupied[cell+5*k])free=false;
            if(free) { found=cell;break; }
        }
        if(found<0)return false;
        for(int k=0;k<size;++k)occupied[found+5*k]=true;
        positions.push_back(found);
    }
    return true;
}
}
