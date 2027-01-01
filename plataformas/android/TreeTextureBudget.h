#pragma once
#include "MapGpuUpload.h"
#include <atomic>
#include <utility>

namespace m2mapgl {
// Only touch staged images, before the GL thread starts uploading this map.
// Keep the original atlas names so all instances still share the same texture.
inline bool ReserveTreeBytes(std::size_t& used,std::size_t extra,std::size_t limit,
        std::map<std::string,m2::assets::DecodedTexture>& images,const std::atomic_bool* cancelled){
    if(used>limit||extra>limit)return false;
    while(extra>limit-used){
        auto best=images.end();
        for(auto it=images.begin();it!=images.end();++it){
            const auto& img=it->second;
            if(img.width!=img.height||img.width<1024||img.width>2048||img.width%2)continue;
            if(best==images.end()||img.width>best->second.width)best=it;
        }
        if(best==images.end())return false;
        auto& src=best->second;
        const unsigned w=src.width,half=w/2;
        const auto old=MipBytes(w,w);
        if(old>used||src.rgba.size()!=std::size_t(w)*w*4)return false;
        m2::assets::DecodedTexture mip{half,half,{}};
        mip.rgba.resize(std::size_t(half)*half*4);
        for(unsigned y=0;y<half;++y){
            if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
            for(unsigned x=0;x<half;++x){
                const auto* a=src.rgba.data()+8*(y*w+x);
                const auto* b=a+4*w;
                auto* dst=mip.rgba.data()+4*(y*half+x);
                // Alpha-weighted RGB prevents transparent leaf borders from bleeding into opaque pixels.
                const unsigned sum=a[3]+a[7]+b[3]+b[7];
                for(unsigned c=0;c<3;++c){
                    const unsigned rgb=a[c]*a[3]+a[4+c]*a[7]+b[c]*b[3]+b[4+c]*b[7];
                    dst[c]=sum?(rgb+sum/2)/sum:0;
                }
                dst[3]=(sum+2)/4;
            }
        }
        src=std::move(mip);
        used=used-old+MipBytes(half,half);
    }
    used+=extra;
    return true;
}
}
