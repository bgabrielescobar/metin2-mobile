#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

namespace m2::world {

// A draw may skip a prefix and suffix of the original row-major triangle
// list. Keep one draw per visible cell, including any gaps in the middle.
struct TerrainBands {
    static constexpr unsigned Count=32, IndicesPerBand=128*128*6/Count;
    static_assert(IndicesPerBand%3==0);
    struct Box { std::array<float,3> lo{},hi{}; };
    struct Range { unsigned first,count; };
    std::array<Box,Count> bounds{};

    // The caller validates the indices. Use the actual vertices sent to GL,
    // after applying map offsets and the spider dungeon's stair underlay.
    template<class Vertex>
    void Build(const Vertex* vertices,const std::uint16_t* indices){
        for(auto& box:bounds){
            const auto& v=vertices[*indices++];
            box.lo=box.hi={v.x,v.y,v.z};
            for(unsigned i=1;i<IndicesPerBand;++i){
                const auto& p=vertices[*indices++];
                box.lo[0]=std::min(box.lo[0],p.x);box.hi[0]=std::max(box.hi[0],p.x);
                box.lo[1]=std::min(box.lo[1],p.y);box.hi[1]=std::max(box.hi[1],p.y);
                box.lo[2]=std::min(box.lo[2],p.z);box.hi[2]=std::max(box.hi[2],p.z);
            }
        }
    }
};

class TerrainClip {
    friend class TerrainVisibility;
    using Box=TerrainBands::Box;
    std::array<float,16> camera;
    struct Plane { std::array<double,4> p; };
    std::array<Plane,6> planes{};
    std::array<double,4> error{};
public:
    explicit TerrainClip(const std::array<float,16>& m):camera(m){
        // Column-major OpenGL clip inequalities, -w <= x,y,z <= w.
        for(unsigned j=0;j<4;++j){
            for(unsigned i=0;i<3;++i){
                const double w=m[4*j+3],v=m[4*j+i];
                planes[2*i].p[j]=w+v;
                planes[2*i+1].p[j]=w-v;
                // Bound rounding in the original dot products even if w
                // and z almost cancel at the far plane.
                error[j]=std::max(error[j],std::abs(w)+std::abs(v));
            }
        }
    }
    bool Visible(const Box& b)const{
        double scale=error[3];
        for(unsigned j=0;j<3;++j)
            scale+=error[j]*std::max(std::abs(b.lo[j]),std::abs(b.hi[j]));
        const double margin=std::max(1.,scale)*32*std::numeric_limits<float>::epsilon();
        for(const auto& plane:planes){
            const auto& p=plane.p;
            double upper=p[3];
            for(unsigned j=0;j<3;++j)upper+=p[j]*(p[j]<0?b.lo[j]:b.hi[j]);
            if(upper < -margin)return false;
        }
        return true;
    }
    TerrainBands::Range DrawRange(const TerrainBands& cell)const{
        unsigned first=0,end=TerrainBands::Count;
        while(first<end&&!Visible(cell.bounds[first]))++first;
        while(end>first&&!Visible(cell.bounds[end-1]))--end;
        return {first*TerrainBands::IndicesPerBand,(end-first)*TerrainBands::IndicesPerBand};
    }
};

// Owned by a single render cell. The box rejects whole cells while panning.
// A stationary camera can also reuse the previous result, including a miss.
class TerrainVisibility {
    TerrainBands bands;
    TerrainBands::Box whole{};
    std::array<float,16> previous{};
    TerrainBands::Range range{};
    bool valid=false;
public:
    template<class Vertex>
    void Build(const Vertex* vertices,const std::uint16_t* indices){
        valid=false;
        bands.Build(vertices,indices);
        whole=bands.bounds.front();
        for(const auto& b:bands.bounds){
            for(unsigned j=0;j<3;++j){
                whole.lo[j]=std::min(whole.lo[j],b.lo[j]);
                whole.hi[j]=std::max(whole.hi[j],b.hi[j]);
            }
        }
    }

    TerrainBands::Range Resolve(const TerrainClip& clip){
        if(!valid||previous!=clip.camera){
            previous=clip.camera;
            range=clip.Visible(whole)?clip.DrawRange(bands):TerrainBands::Range{};
            valid=true;
        }
        return range;
    }
};
}
