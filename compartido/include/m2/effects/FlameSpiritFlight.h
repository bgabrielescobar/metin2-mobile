#pragma once
#include <m2/effects/ShamanProjectileFlight.h>

namespace m2::effects {
inline constexpr HomingEffectProfile FlameSpiritFlightProfile{1000.f,0.f,3.141592654f,1.02,1000.f,true,.001f};
inline constexpr float FlameSpiritLaunchHeight=100.f;

// muyeong_fly.msf uses a sine attachment with roll 30, amplitude 30 and period .4.
class FlameSpiritProjectileAttachment {
    ProjectileAttachmentFrame frame_{{1,0,0},{0,0,1}};
public:
    m2::model::Matrix4 Update(const SwordShotFlight& flight){
        auto matrix=frame_.Update(flight);
        const float wave=-30.f*std::sin(float(flight.Age())*6.283185307f/.4f);
        for(unsigned i=0;i<3;++i)matrix[12+i]+=wave*(.5f*matrix[i]+.866025404f*matrix[8+i]);
        return matrix;
    }
};
}
