#pragma once
#include <m2/effects/EffectMesh.h>
#include <m2/assets/TextureDecoder.h>
#include <m2/model/AttachmentPose.h>
#include <memory>
struct EffectViewStats {unsigned draws=0,quads=0,textureMask=0,live=0,meshDraws=0,meshTriangles=0,liveMeshes=0;std::size_t textureBytes=0;};
enum class ParticleSourceBlend {Alpha,Zero,One,Color};
struct EffectOverlayVertex {
    std::array<float,3> position;
    std::array<float,4> color;
};
class EffectView {
public:
    EffectView();~EffectView();
    bool Load(const std::vector<m2::assets::DecodedTexture>&,std::string&);
    void Destroy();bool Ready()const;
    bool Draw(const std::vector<m2::effects::FlatParticle>&,const m2::model::Matrix4& camera,
              const std::array<float,3>& position,float heading,const m2::model::Matrix4& bone,int width,int height,
              bool alphaBlend=false,ParticleSourceBlend source=ParticleSourceBlend::Alpha,
              float colorMultiplier=1.f,bool destinationAlpha=false,bool destinationSourceAlpha=false);
    bool DrawMeshes(const std::vector<m2::effects::EffectMeshInstance>&,unsigned texture,
                    const m2::model::Matrix4& camera,const m2::model::Matrix4& world,int width,int height,
                    bool alphaBlend=false,ParticleSourceBlend source=ParticleSourceBlend::Color,bool inverseDestinationAlpha=false,bool opaque=false);
    bool DrawTrail(const std::vector<std::array<float,3>>& points,unsigned texture,
                   const m2::model::Matrix4& camera,int width,int height);
    void DrawOverlay(const std::vector<EffectOverlayVertex>& triangles,unsigned whiteTexture,
                     const m2::model::Matrix4& camera,int width,int height,bool depth,bool additive=false);
    const EffectViewStats& Stats()const;
    void ResetStats();
private:
    struct Impl;std::unique_ptr<Impl> impl_;
};
