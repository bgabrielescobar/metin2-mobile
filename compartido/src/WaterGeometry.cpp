#include <m2/world/WaterGeometry.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
namespace m2::world {
namespace {
void Need(bool b,const char* e){if(!b)throw std::runtime_error(e);}
std::uint16_t U16(const unsigned char* b){return std::uint16_t(b[0])|(std::uint16_t(b[1])<<8);}
std::uint32_t U32(const unsigned char* b){return std::uint32_t(b[0])|(std::uint32_t(b[1])<<8)|(std::uint32_t(b[2])<<16)|(std::uint32_t(b[3])<<24);}
}
bool DecodeWaterMap(const void* bytes,std::size_t size,WaterMap& out,std::string& error){
    out={};error.clear();try{
        Need(bytes&&size>=7+128*128&&size<=7+128*128+255*4,"Tamaño WTR inválido");const auto* p=static_cast<const unsigned char*>(bytes);
        Need(U16(p)==5426&&U16(p+2)==128&&U16(p+4)==128,"Cabecera WTR incompatible");
        const unsigned count=p[6];const auto rest=size-7-128*128;Need(rest==count*4||rest==count*2,"Alturas WTR truncadas o sobrantes");const unsigned width=count&&rest==count*2?2:4;
        WaterMap map;map.layers.assign(p+7,p+7+128*128);const auto* h=p+7+128*128;
        for(unsigned i=0;i<count;++i){std::int32_t value;if(width==2)value=U16(h+i*2);else{const auto bits=U32(h+i*4);std::memcpy(&value,&bits,4);}Need(value>=-1&&value<=2000000,"Altura WTR fuera de límites");map.heights.push_back(value);}
        for(auto id:map.layers)Need(id==255||id<map.heights.size(),"Capa WTR inexistente");out=std::move(map);return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
std::uint8_t WaterAlpha(std::int32_t level,std::uint16_t terrain,float opaque){
    if(!std::isfinite(opaque)||opaque<.0001f||opaque>100000)return 0;
    float depth=float(std::int64_t(level)-terrain);depth=std::clamp(depth,0.f,.8f*opaque);
    // Same float operation order and truncation as native PR_FLOAT_TO_INT.
    return std::uint8_t(std::clamp(int(depth*(1.f/opaque)*255.f),0,255));
}
bool BuildWaterCell(const WaterMap& map,const void* heights,std::size_t size,unsigned cellX,unsigned cellY,float scale,WaterCell& out,std::string& error,float opaque){
    out={};error.clear();try{
        Need(heights&&size==131*131*2&&map.layers.size()==128*128&&map.heights.size()<=255&&cellX<64&&cellY<64&&std::isfinite(scale)&&scale>0&&scale<=100&&std::isfinite(opaque)&&opaque>=.0001f&&opaque<=100000,"Entrada de agua inválida");
        const auto* raw=static_cast<const unsigned char*>(heights);WaterCell d;
        for(unsigned py=0;py<8;++py)for(unsigned px=0;px<8;++px){WaterPatch patch;patch.x=px;patch.y=py;patch.first=unsigned(d.vertices.size());patch.minimum.fill(2000000);patch.maximum.fill(-2000000);
            for(unsigned y=py*16;y<(py+1)*16;++y)for(unsigned x=px*16;x<(px+1)*16;++x){
                const auto id=map.layers[y*128+x];Need(id==255||id<map.heights.size(),"Capa de agua inválida");if(id==255||map.heights[id]==-1)continue;++d.wetQuads;
                const auto level=map.heights[id];const float z=level*scale;Need(std::isfinite(z)&&std::abs(z)<=2000000,"Altura de agua transformada inválida");
                const auto at=(y+1)*131+x+1;const std::array<unsigned,4> offsets{at,at+131,at+1,at+132};std::array<std::uint8_t,4> alpha{};
                for(unsigned j=0;j<4;++j)alpha[j]=WaterAlpha(level,U16(raw+offsets[j]*2),opaque);
                if(std::all_of(alpha.begin(),alpha.end(),[](auto a){return a==0;})){++d.dryQuads;continue;}
                const float fx=float(cellX*25600+x*200),fy=-float(cellY*25600+y*200);
                const std::array<WaterVertex,4> corners{{{fx,fy,z,(std::uint32_t(alpha[0])<<24)|0x000000ffu},{fx,fy-200,z,(std::uint32_t(alpha[1])<<24)|0x00ffffffu},{fx+200,fy,z,(std::uint32_t(alpha[2])<<24)|0x00ffffffu},{fx+200,fy-200,z,(std::uint32_t(alpha[3])<<24)|0x00ffffffu}}};
                for(unsigned corner:{0u,1u,2u,2u,1u,3u})d.vertices.push_back(corners[corner]);
                for(const auto& v:corners){const std::array<float,3> p{v.x,v.y,v.z};for(unsigned j=0;j<3;++j){patch.minimum[j]=std::min(patch.minimum[j],p[j]);patch.maximum[j]=std::max(patch.maximum[j],p[j]);}}
            }
            patch.count=unsigned(d.vertices.size())-patch.first;
            if(patch.count){patch.minimum[2]-=15;d.patches.push_back(patch);}
        }
        Need(d.vertices.size()<=128*128*6&&d.patches.size()<=64,"Agua fuera de presupuesto");out=std::move(d);return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
std::array<float,2> WaterUv(float x,float y){return {x*(1.f/800),y*(-1.f/800)};}
unsigned WaterFrame(std::uint64_t ms){return unsigned((ms/70)%30);}
unsigned WaterAnimation::Next(unsigned lo,unsigned hi){random_^=random_<<13;random_^=random_>>17;random_^=random_<<5;return lo+random_%(hi-lo+1);}
void WaterAnimation::Reset(){random_=seed_;last_=previous_=0;duration_=300;begin_=end_=0;initialized_=false;pose_={};}
WaterPose WaterAnimation::Update(std::uint64_t ms){
    if(initialized_&&ms<previous_)Reset();previous_=ms;pose_.frame=WaterFrame(ms);pose_.blend=float(ms%70)/70.f;
    if(!initialized_){initialized_=true;last_=ms;return pose_;}
    if(ms-last_>duration_){duration_=Next(1000,3000);end_=end_==0?-float(Next(0,15)):0;begin_=pose_.height;last_=ms;++pose_.transitions;}
    pose_.height=begin_+(end_-begin_)*(float(ms-last_)/duration_);return pose_;
}
}
