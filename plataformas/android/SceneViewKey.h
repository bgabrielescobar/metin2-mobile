#pragma once
#include <array>
#include <cstddef>
#include <utility>

namespace m2mapgl {
// Visibility depends on the keys in TerrainScene's 3x3 window, never
// the addresses of its streamed cells. Larger windows bypass the cache.
struct SceneViewKey {
    using Matrix=std::array<float,16>;
    using Position=std::array<float,3>;
    Matrix camera{};
    Position eye{};
    int width=0,height=0;
    std::array<std::pair<unsigned,unsigned>,9> window{};
    std::size_t count=0;
    bool valid=false;

    template<class Cells>
    static SceneViewKey Make(const Matrix& camera,const Cells& cells,int width,int height,
                             const Position& eye={}) {
        SceneViewKey key;
        if(cells.size()>key.window.size())return key;
        key.camera=camera;
        key.eye=eye;
        key.width=width;
        key.height=height;
        for(const auto& cell:cells)key.window[key.count++]=cell.first;
        key.valid=true;
        return key;
    }
    bool SameWindow(const SceneViewKey& other)const{
        return valid&&other.valid&&width==other.width&&height==other.height&&
               count==other.count&&window==other.window;
    }
    bool Matches(const SceneViewKey& other)const{
        return SameWindow(other)&&camera==other.camera&&eye==other.eye;
    }
};
}
