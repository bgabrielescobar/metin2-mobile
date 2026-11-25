#pragma once
#include <m2/effects/FlatEffect.h>
#include <array>
namespace m2::effects {
// Attached particles use the current effect matrix; detached particles use the
// emission matrix. Callers choose that matrix before transforming position and
// displacement together, preserving the original stretched billboard direction.
inline void AttachParticle(FlatParticle& particle,const std::array<float,16>& matrix){
    const auto rotate=[&](const std::array<float,3>& v){
        return std::array<float,3>{matrix[0]*v[0]+matrix[4]*v[1]+matrix[8]*v[2],
                                   matrix[1]*v[0]+matrix[5]*v[1]+matrix[9]*v[2],
                                   matrix[2]*v[0]+matrix[6]*v[1]+matrix[10]*v[2]};
    };
    const auto p=rotate({particle.x,particle.y,particle.z});
    particle.x=p[0]+matrix[12];particle.y=p[1]+matrix[13];particle.z=p[2]+matrix[14];
    particle.displacement=rotate(particle.displacement);
}
}
