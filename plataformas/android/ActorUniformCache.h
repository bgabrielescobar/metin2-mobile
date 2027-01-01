#pragma once
#include <m2/world/FogEnvironment.h>
#include <m2/world/TerrainShadow.h>
#include <array>

// Valid for uninterrupted CharacterView draws in one DrawPass. A different
// shader owns different uniform locations, even for the same camera and light.
class ActorUniformCache {
    unsigned program=0;
    m2::world::FogEnvironment fog{};
    m2::world::TerrainShadowLight light{};
    std::array<float,16> camera{};
public:
    struct Changes {bool program,fog,light,camera;};
    Changes Update(unsigned next,const m2::world::FogEnvironment& f,
                   const m2::world::TerrainShadowLight& l,const std::array<float,16>& view){
        const bool change=!program||program!=next;
        const bool atmosphere=change||fog.mode!=f.mode||fog.color!=f.color||
            fog.density!=f.density||fog.nearDistance!=f.nearDistance||fog.farDistance!=f.farDistance;
        const bool illumination=change||light.enabled!=l.enabled||light.direction!=l.direction||
            light.ambient!=l.ambient||light.diffuse!=l.diffuse||light.materialDiffuse!=l.materialDiffuse||
            light.materialAmbient!=l.materialAmbient||light.emissive!=l.emissive;
        const bool projection=change||camera!=view;
        if(atmosphere)fog=f;
        if(illumination)light=l;
        if(projection)camera=view;
        program=next;
        return {change,atmosphere,illumination,projection};
    }
};
