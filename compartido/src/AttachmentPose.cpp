#include <m2/model/AttachmentPose.h>
#include <cmath>
#include <cstring>
namespace m2::model {
namespace {
unsigned U32(const unsigned char* p){return unsigned(p[0])|(unsigned(p[1])<<8)|(unsigned(p[2])<<16)|(unsigned(p[3])<<24);}
float F32(const unsigned char* p){auto n=U32(p);float v;std::memcpy(&v,&n,4);return v;}
}
bool DecodeAttachment(const void* bytes,std::size_t size,AttachmentPose& out,std::string& error){
    out={};error.clear();const auto fail=[&](){error="Trayectoria de arma incompatible";return false;};
    if(!bytes||size<32||size>128032)return fail();const auto* p=static_cast<const unsigned char*>(bytes);
    AttachmentPose next;if(std::memcmp(p,"M2ATTACH",8)||U32(p+8)!=1||U32(p+28))return fail();
    next.frames=U32(p+12);next.hands=U32(p+16);next.fps=F32(p+20);next.duration=F32(p+24);
    if(next.frames<2||next.frames>1000||next.hands<1||next.hands>2||!std::isfinite(next.fps)||next.fps<=0||next.fps>240||
        !std::isfinite(next.duration)||next.duration<=0||next.duration>60||size!=32+std::uint64_t(next.frames)*next.hands*64)return fail();
    next.matrices.resize(next.frames*next.hands);unsigned offset=32;
    for(auto& m:next.matrices){for(auto& v:m){v=F32(p+offset);offset+=4;if(!std::isfinite(v)||std::abs(v)>10000)return fail();}
        if(std::abs(m[3])>0.0001f||std::abs(m[7])>0.0001f||std::abs(m[11])>0.0001f||std::abs(m[15]-1)>0.0001f)return fail();}
    out=std::move(next);return true;
}
bool SampleAttachment(const AttachmentPose& pose,const FrameSample& sample,unsigned hand,Matrix4& out){
    if(!pose.frames||hand>=pose.hands||sample.first>=pose.frames||sample.second>=pose.frames||pose.matrices.size()!=std::size_t(pose.frames)*pose.hands||
        !std::isfinite(sample.alpha)||sample.alpha<0||sample.alpha>1)return false;
    const auto& a=pose.matrices[sample.first*pose.hands+hand];const auto& b=pose.matrices[sample.second*pose.hands+hand];
    for(unsigned i=0;i<16;++i)out[i]=a[i]+(b[i]-a[i])*sample.alpha;return true;
}
Matrix4 BlendAttachment(const Matrix4& from,const Matrix4& to,float alpha){
    if(!(alpha>0))return from;
    if(alpha>=1)return to;
    using Vec=std::array<float,3>;
    const auto column=[](const Matrix4& m,unsigned c){return Vec{m[c*4],m[c*4+1],m[c*4+2]};};
    const auto length=[](const Vec& v){return std::hypot(v[0],v[1],v[2]);};
    const auto dot=[](const Vec& a,const Vec& b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
    Matrix4 out;
    for(unsigned i=0;i<out.size();++i)out[i]=from[i]+(to[i]-from[i])*alpha;
    auto x=column(out,0),y=column(out,1);
    const auto xLength=length(x);
    if(xLength>1e-5f){
        for(auto& v:x)v/=xLength;
        const auto projection=dot(x,y);
        for(unsigned i=0;i<3;++i)y[i]-=projection*x[i];
        const auto yLength=length(y);
        if(yLength>1e-5f){
            for(auto& v:y)v/=yLength;
            Vec z{x[1]*y[2]-x[2]*y[1],x[2]*y[0]-x[0]*y[2],x[0]*y[1]-x[1]*y[0]};
            if(dot(z,column(out,2))<0)for(auto& v:z)v=-v;
            // Keep the original hand scale while restoring a rigid basis so
            // the blade does not visibly shrink during a change of pose.
            const std::array<Vec,3> basis{x,y,z};
            for(unsigned c=0;c<3;++c){
                const float a=length(column(from,c)),b=length(column(to,c)),scale=a+(b-a)*alpha;
                for(unsigned r=0;r<3;++r)out[c*4+r]=scale*basis[c][r];
            }
            return out;
        }
    }
    const auto& nearest=alpha<.5f?from:to;
    for(unsigned i=0;i<12;++i)out[i]=nearest[i];
    return out;
}
Matrix4 ComposeAttachment(const Matrix4& a,const Matrix4& b){Matrix4 out{};
    for(unsigned c=0;c<4;++c)for(unsigned r=0;r<4;++r)for(unsigned k=0;k<4;++k)out[c*4+r]+=a[k*4+r]*b[c*4+k];return out;}
}
