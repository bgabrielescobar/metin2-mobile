#pragma once
#include <m2/world/WorldObjects.h>
#include <atomic>
#include <map>

namespace m2::world {
using CollisionVec=std::array<float,3>;
struct AttributeShape {
    unsigned type=0; // Original MDATR: plane, box (unsupported), sphere, cylinder, AABB, OBB.
    CollisionVec position{},dimensions{};
    std::array<float,4> rotation{0,0,0,1};
};
struct AttributeData {
    std::vector<AttributeShape> shapes;
    std::vector<CollisionVec> heights; // Original consecutive triangle vertices.
};
// Bounded, little-endian original AttributeData\0 reader; failure clears output.
bool DecodeAttribute(const void*,std::size_t,AttributeData&,std::string&);
struct CollisionShape {
    unsigned type=0;std::uint32_t property=0;
    CollisionVec center{},half{},minimum{},maximum{};
    std::array<CollisionVec,3> axes{};
};
CollisionShape TransformCollision(const AttributeShape&,const WorldObject&);
struct CollisionHit {float fraction=1;std::uint32_t property=0;};
// All coordinates are render/world-local X,-Y,Z. Index is CPU-only and shared.
class WorldCollision {
public:
    bool Build(const std::vector<WorldObject>&,const std::map<std::uint32_t,AttributeData>&,std::string&,
               const std::atomic_bool* cancelled=nullptr);
    void Clear();
    bool Ready()const{return ready_;}
    std::size_t Shapes()const{return shapes_.size();}
    std::size_t Triangles()const{return triangles_.size();}
    std::size_t IndexEntries()const{return entries_;}
    // Continuous sphere sweep, including edges/corners. Initial overlap may
    // leave a shape only in an outward direction, so a server correction cannot trap a player.
    bool Sweep(CollisionVec from,CollisionVec to,float radius,CollisionHit&)const;
    bool Height(float renderX,float renderY,float& maximumHeight)const;
private:
    using Key=std::pair<int,int>;
    struct Triangle {CollisionVec a,b,c;};
    std::vector<std::uint32_t> Candidates(CollisionVec,CollisionVec,float)const;
    std::vector<CollisionShape> shapes_;
    std::vector<Triangle> triangles_;
    std::map<Key,std::vector<std::uint32_t>> index_,heightIndex_;
    std::size_t entries_=0;bool ready_=false;
};
}
