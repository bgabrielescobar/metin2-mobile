#include <m2/world/WorldCollision.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace m2::world {
namespace {
using V=CollisionVec;
constexpr float Cell=1024,Contact=.025f;
void Need(bool b,const char* e){if(!b)throw std::runtime_error(e);}
V Sub(V a,V b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
V Add(V a,V b){return {a[0]+b[0],a[1]+b[1],a[2]+b[2]};}
V Mul(V a,float b){return {a[0]*b,a[1]*b,a[2]*b};}
float Dot(V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
float Length(V a){return std::sqrt(Dot(a,a));}
bool Valid(V v){for(float x:v)if(!std::isfinite(x)||std::abs(x)>2000000)return false;return true;}
V Point(const ObjectMatrix& m,V v){V p;for(unsigned r=0;r<3;++r)p[r]=m[r]*v[0]+m[4+r]*v[1]+m[8+r]*v[2]+m[12+r];return p;}
V Direction(const ObjectMatrix& m,V v){V p;for(unsigned r=0;r<3;++r)p[r]=m[r]*v[0]+m[4+r]*v[1]+m[8+r]*v[2];return p;}
struct Reader {
    const unsigned char* data;std::size_t size,at=0;
    void Skip(std::size_t n){Need(at<=size&&n<=size-at,"MDATR truncado");at+=n;}
    unsigned U32(){const auto p=at;Skip(4);return unsigned(data[p])|(unsigned(data[p+1])<<8)|(unsigned(data[p+2])<<16)|(unsigned(data[p+3])<<24);}
    float F(){auto u=U32();float f;std::memcpy(&f,&u,4);Need(std::isfinite(f)&&std::abs(f)<=2000000,"Valor MDATR inválido");return f;}
    V Vec(){return {F(),F(),F()};}
};
// Exact Euclidean distance to each convex primitive. Planes remain finite,
// two-sided rectangles, never the whole model's enclosing box.
float Distance(const CollisionShape& s,V p){
    auto v=Sub(p,s.center);
    if(s.type==2)return Length(v)-s.half[0];
    if(s.type==3){
        const float radial=std::hypot(v[0],v[1])-s.half[0],vertical=std::abs(v[2])-s.half[1];
        return std::hypot(std::max(radial,0.f),std::max(vertical,0.f))+std::min(std::max(radial,vertical),0.f);
    }
    V q;for(unsigned i=0;i<3;++i)q[i]=std::abs(Dot(v,s.axes[i]))-s.half[i];
    V outside{std::max(q[0],0.f),std::max(q[1],0.f),std::max(q[2],0.f)};
    return Length(outside)+(s.type==0?0:std::min(std::max({q[0],q[1],q[2]}),0.f));
}
template<class Index> void IndexBounds(Index& index,V lo,V hi,unsigned id,std::size_t& entries){
    const int x0=int(std::floor(lo[0]/Cell)),x1=int(std::floor(hi[0]/Cell)),y0=int(std::floor(lo[1]/Cell)),y1=int(std::floor(hi[1]/Cell));
    Need(x1-x0<=256&&y1-y0<=256,"Colisión demasiado extensa");
    for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){Need(++entries<=1000000,"Índice de colisiones fuera de presupuesto");index[{x,y}].push_back(id);}
}
}
bool DecodeAttribute(const void* bytes,std::size_t size,AttributeData& out,std::string& error){
    out={};error.clear();try{
        Need(bytes&&size>=22&&size<=8*1024*1024,"Tamaño MDATR inválido");
        Need(std::memcmp(bytes,"AttributeData\0",14)==0,"Firma MDATR inválida");
        Reader r{static_cast<const unsigned char*>(bytes),size,14};const auto count=r.U32(),heights=r.U32();
        Need(count<=4096&&heights<=4096,"Demasiados registros MDATR");AttributeData d;
        for(unsigned i=0;i<count;++i){AttributeShape s;s.type=r.U32();Need(s.type<=5&&s.type!=1,"Tipo MDATR incompatible");r.Skip(32);s.position=r.Vec();
            const unsigned n=s.type==2?1:(s.type==0||s.type==3)?2:3;
            for(unsigned j=0;j<n;++j){s.dimensions[j]=r.F();Need(s.dimensions[j]>=0&&s.dimensions[j]<=100000,"Dimensión MDATR inválida");}
            float norm=0;for(auto& q:s.rotation){q=r.F();norm+=q*q;}Need(std::abs(norm-1)<.001f,"Rotación MDATR inválida");d.shapes.push_back(s);
        }
        for(unsigned i=0;i<heights;++i){r.Skip(32);const auto n=r.U32();Need(n%3==0&&n<=300000&&d.heights.size()+n<=300000,"Alturas MDATR inválidas");for(unsigned j=0;j<n;++j)d.heights.push_back(r.Vec());}
        Need(r.at==size,"Bytes sobrantes en MDATR");out=std::move(d);return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
CollisionShape TransformCollision(const AttributeShape& a,const WorldObject& object){
    CollisionShape s;s.type=a.type;s.property=object.property;const auto m=WorldObjectMatrix(object);s.center=Point(m,a.position);s.half=a.dimensions;
    s.axes={V{1,0,0},V{0,1,0},V{0,0,1}};
    if(a.type==0){
        s.half={a.dimensions[0]*.5f,a.dimensions[1]*.5f,0};const auto& q=a.rotation;const float x=q[0],y=q[1],z=q[2],w=q[3];
        s.axes={V{1-2*y*y-2*z*z,2*x*y+2*w*z,2*x*z-2*w*y},V{2*x*y-2*w*z,1-2*x*x-2*z*z,2*y*z+2*w*x},V{2*x*z+2*w*y,2*y*z-2*w*x,1-2*x*x-2*y*y}};
        for(auto& axis:s.axes){axis=Direction(m,axis);axis=Mul(axis,1/Length(axis));}
    }else if(a.type==3){s.center[2]+=a.dimensions[1]*.5f;s.half={a.dimensions[0],a.dimensions[1]*.5f,0};}
    else if(a.type==5){for(auto& axis:s.axes)axis=Direction(m,axis);} // Native OBB ignores the attribute quaternion.
    else if(a.type==4){const auto lo=Point(m,Sub(a.position,a.dimensions)),hi=Point(m,Add(a.position,a.dimensions));for(unsigned i=0;i<3;++i)s.half[i]=std::abs(hi[i]-lo[i])*.5f;}
    V extent{};
    if(a.type==2)extent={s.half[0],s.half[0],s.half[0]};
    else if(a.type==3)extent={s.half[0],s.half[0],s.half[1]};
    else for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)extent[r]+=std::abs(s.axes[c][r])*s.half[c];
    s.minimum=Sub(s.center,extent);s.maximum=Add(s.center,extent);return s;
}
void WorldCollision::Clear(){shapes_.clear();triangles_.clear();index_.clear();heightIndex_.clear();entries_=0;ready_=false;}
bool WorldCollision::Build(const std::vector<WorldObject>& objects,const std::map<std::uint32_t,AttributeData>& attributes,
                           std::string& error,const std::atomic_bool* cancelled){
    error.clear();try{WorldCollision next;Need(objects.size()<=8192,"Demasiados objetos de colisión");
        for(const auto& object:objects){
            Need(!cancelled||!cancelled->load(std::memory_order_relaxed),"Preparación de colisiones cancelada");
            auto it=attributes.find(object.property);Need(it!=attributes.end(),"Falta atributo de edificio");const auto m=WorldObjectMatrix(object);
            for(const auto& a:it->second.shapes){Need(next.shapes_.size()<65536,"Demasiadas colisiones");auto s=TransformCollision(a,object);Need(Valid(s.minimum)&&Valid(s.maximum),"Colisión transformada inválida");IndexBounds(next.index_,s.minimum,s.maximum,unsigned(next.shapes_.size()),next.entries_);next.shapes_.push_back(s);}
            const auto& h=it->second.heights;Need(h.size()%3==0,"Triángulo de altura incompleto");
            for(std::size_t i=0;i<h.size();i+=3){Need(next.triangles_.size()<131072,"Demasiadas alturas");Triangle t{Point(m,h[i]),Point(m,h[i+1]),Point(m,h[i+2])};V lo,hi;for(unsigned j=0;j<3;++j){lo[j]=std::min({t.a[j],t.b[j],t.c[j]});hi[j]=std::max({t.a[j],t.b[j],t.c[j]});}Need(Valid(lo)&&Valid(hi),"Altura transformada inválida");IndexBounds(next.heightIndex_,lo,hi,unsigned(next.triangles_.size()),next.entries_);next.triangles_.push_back(t);}
        }
        Need(!cancelled||!cancelled->load(std::memory_order_relaxed),"Preparación de colisiones cancelada");
        next.ready_=true;*this=std::move(next);return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
std::vector<std::uint32_t> WorldCollision::Candidates(V a,V b,float radius)const{
    std::vector<std::uint32_t> ids;if(!Valid(a)||!Valid(b)||!std::isfinite(radius)||radius<0||radius>10000)return ids;
    V lo,hi;for(unsigned j=0;j<3;++j){lo[j]=std::min(a[j],b[j])-radius;hi[j]=std::max(a[j],b[j])+radius;}
    int x0=int(std::floor(lo[0]/Cell)),x1=int(std::floor(hi[0]/Cell)),y0=int(std::floor(lo[1]/Cell)),y1=int(std::floor(hi[1]/Cell));
    if(x1-x0>256||y1-y0>256){for(unsigned i=0;i<shapes_.size();++i)ids.push_back(i);return ids;}
    for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){auto it=index_.find({x,y});if(it!=index_.end())ids.insert(ids.end(),it->second.begin(),it->second.end());}
    std::sort(ids.begin(),ids.end());ids.erase(std::unique(ids.begin(),ids.end()),ids.end());return ids;
}
bool WorldCollision::Sweep(V a,V b,float radius,CollisionHit& hit)const{
    hit={};if(!Valid(a)||!Valid(b)||!std::isfinite(radius)||radius<0||radius>10000){hit.fraction=0;return true;}
    const auto delta=Sub(b,a);const float length=Length(delta);bool found=false;
    for(auto id:Candidates(a,b,radius)){
        const auto& s=shapes_[id];bool outside=false;for(unsigned j=0;j<3;++j)if(std::min(a[j],b[j])-radius>s.maximum[j]||std::max(a[j],b[j])+radius<s.minimum[j])outside=true;if(outside)continue;
        const float initial=Distance(s,a)-radius;
        if(initial<=Contact&&length>0){
            // At a finite wall face, motion along its plane cannot cross the wall.
            // Compare endpoints in the wall frame, never a rounded one-unit probe.
            if(s.type==0 && radius>0){
                const auto n=s.axes[2];
                const float start=Dot(Sub(a,s.center),n),end=Dot(Sub(b,s.center),n);
                if(std::abs(start)>=radius-Contact && start*end>0 &&
                   std::abs(end)>=std::abs(start)-.0001f && std::abs(end)>=radius-Contact)
                    continue;
            }
            // Convex distance is increasing along an outward ray; permit escape,
            // but never use the far endpoint to justify crossing a wall.
            const auto probe=Add(a,Mul(delta,std::min(1.f,1.f/length)));
            if(Distance(s,probe)-radius>initial+.00001f)continue;
        }
        float t=0;bool contact=false;
        for(unsigned step=0;step<128;++step){const float gap=Distance(s,Add(a,Mul(delta,t)))-radius;
            if(gap<=Contact){contact=true;break;}
            if(length<.00001f)break;
            const float advance=gap/length;if(t+advance>hit.fraction)break;t+=advance;
            if(step==127)contact=true; // Conservative bound for grazing contact.
        }
        if(contact&&t<=hit.fraction){hit={std::max(0.f,t-Contact/std::max(length,1.f)),s.property};found=true;}
    }return found;
}
bool WorldCollision::Height(float x,float y,float& height)const{
    if(!std::isfinite(x)||!std::isfinite(y)||std::abs(x)>2000000||std::abs(y)>2000000)return false;
    auto it=heightIndex_.find({int(std::floor(x/Cell)),int(std::floor(y/Cell))});if(it==heightIndex_.end())return false;bool found=false;
    for(auto id:it->second){const auto& t=triangles_[id];const auto u=Sub(t.b,t.a),v=Sub(t.c,t.a);const float det=u[0]*v[1]-u[1]*v[0];if(std::abs(det)<.00001f)continue;
        const float dx=x-t.a[0],dy=y-t.a[1],s=(dx*v[1]-dy*v[0])/det,r=(u[0]*dy-u[1]*dx)/det;
        if(s>=-.00001f&&r>=-.00001f&&s+r<=1.00001f){height=std::max(height,t.a[2]+s*u[2]+r*v[2]);found=true;}
    }return found;
}
}
