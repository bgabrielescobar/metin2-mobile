#pragma once
#include <m2/world/TreeGeometry.h>
#include <array>

namespace m2::world {
using TreeWindMatrices=std::array<std::array<float,16>,4>;
// Original CSpeedTreeForest::SetupWindMatrices state, including its per-matrix
// time rescaling when strength changes. Matrices are column-major for GLES.
class TreeWind {
public:
    bool Update(float time,float strength);
    const TreeWindMatrices& Matrices()const{return matrices_;}
    const std::array<float,4>& Times()const{return times_;}
private:
    TreeWindMatrices matrices_{};
    std::array<float,4> times_{};
    float lastTime_=0,oldStrength_=0;
    bool initialized_=false;
};
std::array<float,3> TreeWindPosition(const std::array<float,3>& position,unsigned matrix,float weight,const TreeWindMatrices&);
// Expand only visual culling bounds. Collision geometry remains unchanged.
bool ExpandTreeWindBounds(TreeGeometry&,float strength,float* margin=nullptr);
}
