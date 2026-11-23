#include <m2/effects/FlatEffect.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace m2::effects {
namespace {
unsigned U32(const unsigned char* p){return unsigned(p[0])|(unsigned(p[1])<<8)|(unsigned(p[2])<<16)|(unsigned(p[3])<<24);}
float F32(const unsigned char* p){auto bits=U32(p);float v;std::memcpy(&v,&bits,4);return v;}
bool Range(float v,float low,float high){return std::isfinite(v)&&v>=low&&v<=high;}
}
float Curve(const std::vector<Key>& keys,float time){
    if(keys.empty()||!std::isfinite(time))return 0;
    if(time<=keys.front().time)return keys.front().value;
    for(std::size_t i=1;i<keys.size();++i)if(time<=keys[i].time){
        const auto& a=keys[i-1];const auto& b=keys[i];
        return a.value+(b.value-a.value)*(time-a.time)/(b.time-a.time);
    }
    return keys.back().value;
}
bool DecodeFlatEffect(const void* bytes,std::size_t size,FlatEffect& out,std::string& error){
    out={};error.clear();const auto fail=[&](){error="Efecto plano incompatible";return false;};
    if(!bytes||size<24||size>16384)return fail();const auto* p=static_cast<const unsigned char*>(bytes);
    if(std::memcmp(p,"M2FXFLAT",8)||U32(p+8)!=1||U32(p+20))return fail();
    const unsigned count=U32(p+12);FlatEffect next;next.event=F32(p+16);
    if(!count||count>8||!Range(next.event,0,10))return fail();
    std::size_t offset=24;unsigned total=0;
    for(unsigned i=0;i<count;++i){
        if(size-offset<68)return fail();FlatEmitter e;e.maximum=U32(p+offset);e.texture=U32(p+offset+4);
        float* values[]={&e.start,&e.cycle,&e.rate,&e.life,&e.halfX,&e.halfY,&e.z,&e.rotation,&e.color[0],&e.color[1],&e.color[2],&e.initialRotation};
        for(unsigned j=0;j<12;++j)*values[j]=F32(p+offset+8+j*4);
        const unsigned counts[]={U32(p+offset+56),U32(p+offset+60),U32(p+offset+64)};offset+=68;
        total+=e.maximum;
        if(!e.maximum||e.maximum>64||total>128||e.texture>7||!Range(e.start,0,10)||!Range(e.cycle,.001f,10)||
           !Range(e.rate,.001f,1000)||e.rate*e.cycle>512||!Range(e.life,.001f,10)||!Range(e.halfX,.001f,1024)||!Range(e.halfY,.001f,1024)||
           !Range(e.z,-1000,1000)||!Range(e.rotation,-10000,10000)||!Range(e.initialRotation,-10000,10000))return fail();
        for(auto c:e.color)if(!Range(c,0,1))return fail();
        std::vector<Key>* curves[]={&e.scaleX,&e.scaleY,&e.alpha};
        for(unsigned j=0;j<3;++j){
            if(!counts[j]||counts[j]>16||size-offset<counts[j]*8)return fail();
            for(unsigned k=0;k<counts[j];++k){
                Key key{F32(p+offset),F32(p+offset+4)};offset+=8;
                if(!Range(key.time,0,1)||!Range(key.value,0,j==2?1.f:16.f)||(!curves[j]->empty()&&key.time<=curves[j]->back().time))return fail();
                curves[j]->push_back(key);
            }
        }
        next.emitters.push_back(std::move(e));
    }
    if(offset!=size)return fail();out=std::move(next);return true;
}
std::vector<FlatParticle> SampleFlatEffect(const FlatEffect& effect,double clipSeconds){
    std::vector<FlatParticle> result;
    if(!std::isfinite(clipSeconds)||clipSeconds<0||clipSeconds>30||effect.emitters.size()>8)return result;
    for(const auto& e:effect.emitters){
        if(!e.maximum||e.maximum>64||!Range(e.rate,.001f,1000)||!Range(e.cycle,.001f,10)||e.rate*e.cycle>512||!Range(e.life,.001f,10))continue;
        const double local=clipSeconds-effect.event-e.start;
        if(local<0||local>e.cycle+e.life)continue;
        std::vector<double> births;
        for(unsigned n=1;n<=512;++n){
            const double birth=double(n)/e.rate;
            if(birth>=e.cycle||birth>local)break;
            births.erase(std::remove_if(births.begin(),births.end(),[&](double t){return birth-t>e.life;}),births.end());
            if(births.size()<e.maximum)births.push_back(birth);
        }
        for(double birth:births){
            const double age=local-birth;if(age<0||age>e.life)continue;
            const auto fraction=float(age/e.life);FlatParticle q;
            q.texture=e.texture;q.z=e.z;q.halfX=e.halfX*Curve(e.scaleX,fraction);q.halfY=e.halfY*Curve(e.scaleY,fraction);
            q.rotation=e.initialRotation+e.rotation*float(age);q.color={e.color[0],e.color[1],e.color[2],Curve(e.alpha,fraction)};
            if(result.size()<128)result.push_back(q);
        }
    }
    return result;
}
}
