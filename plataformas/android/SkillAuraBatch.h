#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace m2::effects {
// All rings in the aura pass share a texture and blend mode. Two repeated
// endpoints between strips yield only degenerate triangles, even on a turn.
template<class Vertex> class AuraBatch {
    static constexpr unsigned segments=32;
    struct Point {float x,y;};
    static const auto& circle(){
        static const auto table=[]{
            std::array<Point,segments> points{};
            for(unsigned i=0;i<segments;++i){
                const float a=float(i)*6.283185307f/segments;
                points[i]={std::cos(a),std::sin(a)};
            }
            return points;
        }();
        return table;
    }
    std::vector<Vertex> vertices;
public:
    void Clear(){vertices.clear();}
    const auto& Data()const{return vertices;}
    template<class Project>
    bool Ring(Project&& project,float radius,float thickness,std::uint32_t color,
              unsigned lobes=0,float phase=0){
        if(!(color>>24))return false;
        const auto base=vertices.size();
        constexpr unsigned count=(segments+1)*2;
        const auto first=base+(base?2:0);
        if(!base&&vertices.capacity()==0)vertices.reserve(8*(count+2));
        vertices.resize(first+count);
        const auto& table=circle();
        // Rotating highlights use one sine/cosine pair per aura, never per vertex.
        const float c=lobes?std::cos(phase):1.f,s=lobes?std::sin(phase):0.f;
        for(unsigned i=0;i<segments;++i){
            const auto& p=table[i];
            auto inner=color;
            if(lobes){
                const auto& q=table[(i*lobes)%segments];
                const float wave=.65f+.35f*(c*q.x+s*q.y);
                inner=(color&0xffffffu)|(std::uint32_t((color>>24)*wave)<<24);
            }
            for(unsigned edge=0;edge<2;++edge){
                const float r=radius+(edge?thickness:0.f);
                auto& v=vertices[first+i*2+edge];
                if(!project(r*p.x,r*p.y,v)){vertices.resize(base);return false;}
                v.color=edge?(color&0xffffffu):inner;
            }
        }
        vertices[first+count-2]=vertices[first];
        vertices[first+count-1]=vertices[first+1];
        if(base){
            vertices[base]=vertices[base-1];
            vertices[base+1]=vertices[first];
        }
        return true;
    }
};
}

