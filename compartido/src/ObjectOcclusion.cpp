#include <m2/world/ObjectOcclusion.h>
#include <algorithm>
#include <cmath>

namespace m2::world {
namespace {
bool Finite(const ObjectOcclusion::Matrix& camera){
    return std::all_of(camera.begin(),camera.end(),[](float value){return std::isfinite(value);});
}
}
bool ObjectOcclusion::Reset(std::size_t count){
    if(count>MaxObjects)return false;
    states_.clear();states_.resize(count);cursor_=0;return true;
}
bool ObjectOcclusion::Occluded(std::size_t index,const Matrix& camera)const{
    return index<states_.size()&&states_[index].hasResult&&states_[index].occluded&&
           states_[index].resultCamera==camera;
}
std::vector<unsigned> ObjectOcclusion::Requests(const Matrix& camera,const std::vector<bool>& eligible,
                                                const std::vector<bool>& occluder,std::size_t maximum){
    std::vector<unsigned> result;
    const auto count=states_.size();
    if(!maximum||!count||eligible.size()!=count||occluder.size()!=count||!Finite(camera))return result;
    result.reserve(std::min(maximum,count));
    for(std::size_t tested=0;tested<count&&result.size()<maximum;++tested){
        const auto index=(cursor_+tested)%count;const auto& state=states_[index];
        if(!eligible[index]||occluder[index]||state.pending||
           (state.hasResult&&state.resultCamera==camera))continue;
        result.push_back(static_cast<unsigned>(index));
    }
    if(!result.empty())cursor_=(result.back()+1)%count;
    return result;
}
bool ObjectOcclusion::Submitted(std::size_t index,const Matrix& camera){
    if(index>=states_.size()||states_[index].pending||!Finite(camera))return false;
    auto& state=states_[index];state.pending=true;state.submittedCamera=camera;return true;
}
void ObjectOcclusion::Cancel(std::size_t index){
    if(index<states_.size())states_[index].pending=false;
}
bool ObjectOcclusion::Complete(std::size_t index,bool anySamples){
    if(index>=states_.size()||!states_[index].pending)return false;
    auto& state=states_[index];state.pending=false;state.hasResult=true;
    state.occluded=!anySamples;state.resultCamera=state.submittedCamera;return true;
}
std::size_t ObjectOcclusion::Pending()const{
    return static_cast<std::size_t>(std::count_if(states_.begin(),states_.end(),
        [](const State& state){return state.pending;}));
}
}
