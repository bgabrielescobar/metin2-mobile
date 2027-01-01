#pragma once
namespace m2fxgl {struct State;}
#include <m2/world/SkyEnvironment.h>
#include <m2/assets/TextureDecoder.h>
#include <memory>
struct SkyViewStats {std::uint64_t draws=0,cloudDraws=0,bytes=0;unsigned vertices=0,faces=0;std::array<float,2> cloudOffset{};};
class SkyView {
public:
    SkyView();~SkyView();
    struct Geometry {
        m2::world::SkyEnvironment environment;
        std::vector<m2::world::SkyVertex> vertices;
        unsigned skyVertices=0;
        std::array<std::vector<std::uint8_t>,5> faces{};
        bool SetFace(unsigned index,const m2::assets::DecodedTexture& image,std::string& error);
    };
    enum class LoadProgress { Pending, Complete, Failed };
    static bool PrepareGeometry(m2::world::SkyEnvironment,Geometry&,std::string&);
    LoadProgress StepLoad(const Geometry&,const m2::assets::DecodedTexture&,std::string&);
    bool Draw(const std::array<float,16>& worldToClip,int width,int height,double seconds,const m2fxgl::State* entry=nullptr);
    void Destroy();bool Ready()const;const SkyViewStats& Stats()const;
private:
    bool UploadGeometry(const Geometry&,std::string&);
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
