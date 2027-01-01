#pragma once
namespace m2fxgl {struct State;}
#include <m2/world/DynamicShadow.h>
#include <GLES3/gl3.h>
#include <memory>
#include <string>
struct DynamicShadowPass {
    GLint model=-1,blend=-1,previousBlend=-1,previousWeight=-1;
    m2::world::DynamicShadowProjection projection;
    m2::world::DynamicShadowConfig config;
    bool Active()const{return active_;}
private:
    friend class DynamicShadowView;
    bool active_=false;
};
struct DynamicShadowStats {
    std::uint64_t frames=0,draws=0,readbacks=0,maskChanges=0,gpuBytes=0,errors=0;
    std::uint64_t bodyDraws=0,weaponDraws=0,enemyDraws=0,npcDraws=0;
    unsigned casters=0,bodyCasters=0,weaponCasters=0,enemyCasters=0,npcCasters=0,budgetCulls=0;
    unsigned bodyFrame=0,weaponFrame=0;
    m2::world::ShadowPixels pixels;
};
class DynamicShadowView {
public:
    DynamicShadowView();~DynamicShadowView();
    bool Load(const m2::world::DynamicShadowConfig&,std::string&);
    bool Begin(std::array<float,3> focus,const m2fxgl::State* entry=nullptr);
    bool End(bool inspect);
    void Count(unsigned kind,unsigned frame=0);
    void BudgetCull();
    // Projection and configuration can be read at any time. Draw only between Begin and End.
    const DynamicShadowPass& Pass()const;
    const DynamicShadowStats& Stats()const;
    GLuint Texture()const;
    bool Ready()const;
    void Destroy();
private:struct Impl;std::unique_ptr<Impl> impl_;
};
