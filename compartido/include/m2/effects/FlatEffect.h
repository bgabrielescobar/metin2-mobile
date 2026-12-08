#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace m2::effects {
// Bounded portable subset of MSE: stationary point emitters, attached lying
// billboards, MODULATE and SRCALPHA/ONE. No gameplay or graphics dependencies.
struct Key {float time=0,value=0;};
struct FlatEmitter {
    unsigned maximum=0,texture=0;
    float start=0,cycle=0,rate=0,life=0,halfX=0,halfY=0,z=0,rotation=0;
    std::array<float,3> color{};
    float initialRotation=0;
    std::vector<Key> scaleX,scaleY,alpha;
};
struct FlatEffect {float event=0;std::vector<FlatEmitter> emitters;};
inline constexpr unsigned MaxEffectParticles=160;
inline constexpr unsigned MaxEffectTextures=16;
enum class ParticleFacing : std::uint8_t { Ground, Camera, Stretch, Vertical, TwoFaces, TwoFaceStretch, ThreeFaces, ThreeFaceStretch };
struct FlatParticle {
    unsigned texture=0;
    float x=0,y=0,z=0,halfX=0,halfY=0,rotation=0;
    std::array<float,4> color{};
    ParticleFacing facing=ParticleFacing::Ground;
    std::array<float,3> displacement{};
    bool modulate2x=false;
    unsigned birthFrame=0;
};
bool DecodeFlatEffect(const void*,std::size_t,FlatEffect&,std::string&);
// Stateless sampling avoids framerate-dependent emission and late bursts.
// Births are scheduled at n/rate; emissions at the live-particle cap are lost,
// as in the original emitter. Curves use normalized particle lifetime.
std::vector<FlatParticle> SampleFlatEffect(const FlatEffect&,double clipSeconds);
float Curve(const std::vector<Key>&,float normalizedLife);
}
