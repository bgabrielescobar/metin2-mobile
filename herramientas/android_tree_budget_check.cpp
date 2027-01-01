// Run on Android with the atlas dimensions and draw buffer sizes from the APK.
#include "TreeTextureBudget.h"
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <vector>

using Image=m2::assets::DecodedTexture;
using Images=std::map<std::string,Image>;
using m2mapgl::MipBytes;
using m2mapgl::ReserveTreeBytes;

void check(bool ok){if(!ok)throw std::runtime_error("Tree budget regression");}

int main(){
    constexpr std::size_t limit=32u*1024*1024;
    {
        Images images;
        auto& image=images["leaf"];
        image={1024,1024,std::vector<std::uint8_t>(1024*1024*4)};
        image.rgba[0]=255;image.rgba[3]=255;image.rgba[5]=255;
        auto bytes=MipBytes(1024,1024);
        const auto old=bytes;
        std::atomic_bool stop{true};
        check(!ReserveTreeBytes(bytes,1,old,images,&stop));
        check(bytes==old&&image.width==1024);
        check(ReserveTreeBytes(bytes,0,old,images,nullptr)&&image.width==1024);
        check(ReserveTreeBytes(bytes,1,old,images,nullptr));
        check(bytes==1+MipBytes(512,512)&&image.width==512&&image.height==512);
        check(image.rgba[0]==255&&image.rgba[1]==0&&image.rgba[3]==64);
        check(!ReserveTreeBytes(bytes,old,old,images,nullptr));
        check(!ReserveTreeBytes(bytes,old+1,old,images,nullptr));
    }
    std::ifstream inputs("trees.txt");
    std::string name;unsigned count,total=0,limited=0;
    while(inputs>>name>>count){
        Images images;
        std::map<std::string,unsigned> original;
        std::size_t bytes=49156,prior=bytes;
        for(unsigned i=0;i<count;++i){
            std::size_t geom;unsigned n;
            check(bool(inputs>>geom>>n));
            check(ReserveTreeBytes(bytes,geom,limit,images,nullptr));
            prior+=geom;
            for(unsigned j=0;j<n;++j){
                std::string path;unsigned w,h;
                check(bool(inputs>>path>>w>>h)&&w&&h&&w<=2048&&h<=2048);
                if(images.count(path))continue;
                const auto extra=MipBytes(w,h);
                check(ReserveTreeBytes(bytes,extra,limit,images,nullptr));
                prior+=extra;
                images[path]={w,h,std::vector<std::uint8_t>(w*h*4)};
                original[path]=w;
            }
        }
        unsigned reduced=0;
        for(const auto& item:images)if(item.second.width!=original.at(item.first))++reduced;
        check(bytes<=limit);
        if(prior<=limit)check(bytes==prior&&reduced==0);
        if(reduced)++limited;
        std::cout<<name<<" "<<count<<" "<<prior<<" "<<bytes<<" "<<reduced<<"\n";
        ++total;
    }
    check(total==69&&limited==1);
    return 0;
}
