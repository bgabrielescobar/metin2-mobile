#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <random>

namespace m2::world {
struct CameraWaveCue {
    double seconds;
    unsigned durationMs,power,range;
};

inline constexpr std::array<CameraWaveCue,4> FlameStrikeCameraCues{{
    {0.,0,0,0},{0.,0,0,0},{.667883,200,100,200},{.664234,200,300,200}
}};

inline bool InCameraWaveRange(const CameraWaveCue& cue,double dx,double dy,double dz){
    return dx*dx+dy*dy+dz*dz<=double(cue.range)*cue.range;
}

inline bool CrossedCameraWaveCue(const CameraWaveCue& cue,std::uint32_t ageMs,std::uint32_t frameMs){
    // Ceiling of the original MSA time because this clock advances in milliseconds.
    const auto cueMs=static_cast<std::uint32_t>(std::ceil(cue.seconds*1000.));
    return cue.power&&ageMs>=cueMs&&ageMs-cueMs<frameMs;
}

class CameraWave {
public:
    void Start(const CameraWaveCue& cue,std::uint32_t now){
        started_=now;
        duration_=cue.durationMs;
        power_=cue.power;
    }
    void Reset(){power_=duration_=0;}
    std::array<float,3> Offset(std::uint32_t now){
        if(!power_||std::uint32_t(now-started_)>=duration_)return {};
        // The PC renderer offsets the camera center on all three axes in tenths of a world unit.
        const auto axis=[&](){return float(random_()%power_)/10.f;};
        return {axis(),axis(),axis()};
    }
private:
    std::uint32_t started_=0;
    unsigned duration_=0,power_=0;
    std::minstd_rand random_;
};
}
