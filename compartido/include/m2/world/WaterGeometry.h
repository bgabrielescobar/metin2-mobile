#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
namespace m2::world {
struct WaterMap {std::vector<std::uint8_t> layers;std::vector<std::int32_t> heights;};
struct WaterVertex {float x=0,y=0,z=0;std::uint32_t color=0;};
struct WaterPatch {
    unsigned x=0,y=0,first=0,count=0;
    std::array<float,3> minimum{},maximum{};
};
struct WaterCell {
    std::vector<WaterVertex> vertices;
    std::vector<WaterPatch> patches;
    unsigned wetQuads=0,dryQuads=0;
};
// Original 7-byte WTR header, 128x128 layer IDs, 16/32-bit LE heights.
// Height -1 and layer 255 mean no surface. Every failure clears output.
bool DecodeWaterMap(const void*,std::size_t,WaterMap&,std::string&);
// Original 131x131 raw heights, padding 1, 16x16 patches and 200-unit quads.
bool BuildWaterCell(const WaterMap&,const void* rawHeights,std::size_t,unsigned cellX,unsigned cellY,float heightScale,WaterCell&,std::string&,float opaqueDepth=400);
std::uint8_t WaterAlpha(std::int32_t level,std::uint16_t terrain,float opaqueDepth=400);
std::array<float,2> WaterUv(float renderX,float renderY);
unsigned WaterFrame(std::uint64_t milliseconds);
struct WaterPose {unsigned frame=0;float height=0;std::uint64_t transitions=0;float blend=0;};
class WaterAnimation {
public:
    explicit WaterAnimation(std::uint32_t seed=0x4d325754u):seed_(seed?seed:1),random_(seed_){}
    WaterPose Update(std::uint64_t milliseconds);
    WaterPose Pose()const{return pose_;}
    void Reset();
private:
    unsigned Next(unsigned low,unsigned high);
    std::uint32_t seed_,random_;
    std::uint64_t last_=0,previous_=0;unsigned duration_=300;
    float begin_=0,end_=0;bool initialized_=false;WaterPose pose_{};
};
}
