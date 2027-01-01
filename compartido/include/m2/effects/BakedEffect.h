#pragma once
#include <m2/effects/FlatEffect.h>

namespace m2::effects {
struct ParticleFrameEntry {
    std::uint16_t id=0;
    FlatParticle particle;
};

struct BakedEffect {
    unsigned framesPerSecond=0;
    unsigned textureCount=0;
    std::vector<std::vector<ParticleFrameEntry>> frames;
};

bool DecodeBakedEffect(const void*,std::size_t,BakedEffect&,std::string&,bool continuous=false);
std::vector<FlatParticle> SampleBakedEffect(const BakedEffect&,double seconds,bool omitTransparent=true);
}
