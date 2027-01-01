#pragma once
#include <array>
#include <cstddef>
#include <vector>

namespace m2::world {
// CPU-side lifetime and camera validation for asynchronous GPU occlusion queries.
// A zero-sample result is only reusable with the exact same world-to-clip matrix.
class ObjectOcclusion {
public:
    using Matrix=std::array<float,16>;
    static constexpr std::size_t MaxObjects=8192;
    bool Reset(std::size_t count);
    std::size_t Size()const{return states_.size();}
    bool Occluded(std::size_t index,const Matrix& camera)const;
    std::vector<unsigned> Requests(const Matrix& camera,const std::vector<bool>& eligible,
                                   const std::vector<bool>& occluder,std::size_t maximum);
    bool Submitted(std::size_t index,const Matrix& camera);
    void Cancel(std::size_t index);
    bool Complete(std::size_t index,bool anySamples);
    bool Waiting(std::size_t index)const{
        return index<states_.size()&&states_[index].pending;
    }
    std::size_t Pending()const;
private:
    struct State {
        bool pending=false,hasResult=false,occluded=false;
        Matrix submittedCamera{},resultCamera{};
    };
    std::vector<State> states_;
    std::size_t cursor_=0;
};
}
