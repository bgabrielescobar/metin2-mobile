#pragma once
#include <m2/world/SkyEnvironment.h>
#include <m2/assets/TextureDecoder.h>
#include <memory>
struct SkyViewStats {std::uint64_t draws=0,cloudDraws=0,bytes=0;unsigned vertices=0;std::array<float,2> cloudOffset{};};
class SkyView {
public:
    SkyView();~SkyView();
    bool Load(const m2::world::SkyEnvironment&,const m2::assets::DecodedTexture&,std::string&);
    bool Draw(const std::array<float,16>& worldToClip,int width,int height,double seconds);
    void Destroy();bool Ready()const;const SkyViewStats& Stats()const;
private:struct Impl;std::unique_ptr<Impl> impl_;
};
