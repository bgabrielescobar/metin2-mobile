#include <m2/model/Skinning.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>
namespace m2::model {
namespace {
void Need(bool v,const char* why){if(!v)throw std::runtime_error(why);}
struct Reader {
    const unsigned char* p;std::size_t size,at=0;
    void Available(std::size_t n){Need(at<=size&&n<=size-at,"Recurso esquelético truncado.");}
    unsigned U8(){Available(1);return p[at++];}
    unsigned U16(){auto a=U8();return a|(U8()<<8);}
    std::uint32_t U32(){auto a=U16();return a|(std::uint32_t(U16())<<16);}
    float F(){auto n=U32();float f;std::memcpy(&f,&n,4);Need(std::isfinite(f),"Número esquelético no finito.");return f;}
    std::string S(std::size_t n){Available(n);std::string s(reinterpret_cast<const char*>(p+at),n);at+=n;return s;}
};
bool Texture(const std::string& s){
    if(s.empty())return true;if(s.size()>512||s.front()=='/'||s.back()=='/')return false;
    std::size_t at=0;for(std::size_t i=0;i<=s.size();++i){
        if(i<s.size()){const unsigned char c=s[i];if(c<32||c==127||c=='\\'||c==':')return false;}
        if(i==s.size()||s[i]=='/'){const auto part=s.substr(at,i-at);if(part.empty()||part=="."||part=="..")return false;at=i+1;}}
    return true;
}
std::vector<bool> ValidateMesh(const SkinMesh& m){
    Need(m.vertices.size()>=3&&m.vertices.size()<=100000&&m.indices.size()>=3&&m.indices.size()<=600000&&m.indices.size()%3==0&&m.boneCount>0&&m.boneCount<=512&&m.materials.size()>0&&m.materials.size()<=128,"Dimensiones de malla esquelética inválidas.");
    std::vector<bool> referenced(m.vertices.size(),false);
    for(auto i:m.indices){Need(i<m.vertices.size(),"Índice esquelético fuera de límites.");referenced[i]=true;}
    std::size_t covered=0;
    for(const auto& r:m.materials){Need(r.firstIndex==covered&&r.indexCount&&r.indexCount%3==0&&r.indexCount<=m.indices.size()-covered&&Texture(r.texture),"Material esquelético incompatible.");covered+=r.indexCount;}
    Need(covered==m.indices.size(),"Materiales esqueléticos incompletos.");
    std::size_t i=0;for(const auto& v:m.vertices){const auto& p=v.bind;
        for(float f:{p.x,p.y,p.z,p.nx,p.ny,p.nz,v.uv.u,v.uv.v})Need(std::isfinite(f),"Vértice esquelético no finito.");
        Need(std::abs(p.x)<=1e7f&&std::abs(p.y)<=1e7f&&std::abs(p.z)<=1e7f&&std::abs(v.uv.u)<=10000&&std::abs(v.uv.v)<=10000,"Vértice esquelético fuera de límites.");
        const double n=double(p.nx)*p.nx+double(p.ny)*p.ny+double(p.nz)*p.nz;Need(n<=100&&(!referenced[i]||n>=1e-12),"Normal esquelética inválida.");
        unsigned sum=0;for(unsigned k=0;k<4;++k){sum+=v.weights[k];Need(v.bones[k]<m.boneCount,"Hueso de vértice fuera de límites.");}Need(sum==255,"Pesos esqueléticos no normalizados.");++i;}
    return referenced;
}
void ValidateBones(const BoneAnimation& b,const std::atomic_bool* cancelled){
    Need(b.frames>=2&&b.frames<=1000&&b.bones>=1&&b.bones<=512&&std::isfinite(b.fps)&&b.fps>0&&b.fps<=240&&std::isfinite(b.duration)&&b.duration>0&&b.duration<=3600&&std::uint64_t(b.frames)*b.bones==b.matrices.size(),"Animación esquelética incompatible.");
    std::size_t index=0;
    for(const auto& m:b.matrices){
        if((index++&1023u)==0)Need(!cancelled||!cancelled->load(std::memory_order_relaxed),"Validación del esqueleto cancelada.");
        for(float f:m)Need(std::isfinite(f)&&std::abs(f)<=1e7f,"Matriz esquelética inválida.");
        Need(std::abs(m[3])<1e-4f&&std::abs(m[7])<1e-4f&&std::abs(m[11])<1e-4f&&std::abs(m[15]-1)<1e-4f,"Matriz esquelética no afín.");}
}
}
bool DecodeSkinMesh(const void* bytes,std::size_t size,SkinMesh& out,std::string& error){
    out={};error.clear();try{
        Need(bytes&&size>=32&&size<=8u*1024*1024,"Tamaño de malla esquelética inválido.");Reader r{static_cast<const unsigned char*>(bytes),size};
        Need(r.S(8)==std::string("M2SKIN\0\0",8)&&r.U32()==1,"Formato de malla esquelética incompatible.");
        const auto vertices=r.U32(),indices=r.U32(),materials=r.U32();SkinMesh m;m.boneCount=r.U32();Need(r.U32()==0,"Campo esquelético reservado inválido.");
        Need(vertices>=3&&vertices<=100000&&indices>=3&&indices<=600000&&indices%3==0&&materials>0&&materials<=128&&m.boneCount>0&&m.boneCount<=512,"Cabecera esquelética fuera de límites.");
        Need(std::uint64_t(32)+std::uint64_t(vertices)*44+std::uint64_t(indices)*4+std::uint64_t(materials)*12<=size,"Malla esquelética truncada.");
        m.vertices.reserve(vertices);for(unsigned i=0;i<vertices;++i){SkinVertex v;v.bind={r.F(),r.F(),r.F(),r.F(),r.F(),r.F()};v.uv={r.F(),r.F()};for(auto& w:v.weights)w=std::uint8_t(r.U8());for(auto& b:v.bones)b=std::uint16_t(r.U16());m.vertices.push_back(v);}
        m.indices.reserve(indices);for(unsigned i=0;i<indices;++i)m.indices.push_back(r.U32());
        for(unsigned i=0;i<materials;++i){MaterialRange row;row.firstIndex=r.U32();row.indexCount=r.U32();auto n=r.U32();Need(n<=512,"Ruta esquelética demasiado larga.");row.texture=r.S(n);m.materials.push_back(std::move(row));}
        Need(r.at==size,"Datos adicionales tras malla esquelética.");ValidateMesh(m);out=std::move(m);return true;
    }catch(const std::exception& e){out={};error=e.what();return false;}
}
bool DecodeBoneAnimation(const void* bytes,std::size_t size,BoneAnimation& out,std::string& error,
                          const std::atomic_bool* cancelled){
    out={};error.clear();try{
        Need(bytes&&size>=32&&size<=32u*1024*1024,"Tamaño de poses esqueléticas inválido.");Reader r{static_cast<const unsigned char*>(bytes),size};
        Need(r.S(8)==std::string("M2BONES\0",8)&&r.U32()==1,"Formato de poses esqueléticas incompatible.");
        BoneAnimation b;b.frames=r.U32();b.bones=r.U32();b.fps=r.F();b.duration=r.F();Need(r.U32()==0,"Campo de poses reservado inválido.");
        Need(b.frames>=2&&b.frames<=1000&&b.bones>0&&b.bones<=512&&std::uint64_t(32)+std::uint64_t(b.frames)*b.bones*64==size,"Poses esqueléticas truncadas o fuera de límites.");
        const auto checkCancellation=[cancelled]{
            Need(!cancelled||!cancelled->load(std::memory_order_relaxed),"Lectura del esqueleto cancelada.");
        };
        checkCancellation();
        b.matrices.resize(std::size_t(b.frames)*b.bones);
        for(std::size_t i=0;i<b.matrices.size();++i){
            if((i&1023u)==0)checkCancellation();
            for(float& f:b.matrices[i])f=r.F();
        }
        ValidateBones(b,cancelled);
        checkCancellation();
        out=std::move(b);return true;
    }catch(const std::exception& e){out={};error=e.what();return false;}
}
namespace {
template<typename Vertex,typename VisitInfluences>
void DeformValidatedMesh(const std::vector<Vertex>& vertices,const std::vector<bool>& drawn,
                         std::uint32_t boneCount,const std::vector<std::array<float,16>>& matrices,
                         std::vector<PoseVertex>& out,VisitInfluences visitInfluences){
        Need(!vertices.empty()&&drawn.size()==vertices.size()&&boneCount>0&&matrices.size()==boneCount,
             "Malla y pose local no coinciden.");
        for(const auto& matrix:matrices)for(float v:matrix)Need(std::isfinite(v)&&std::abs(v)<=1e6f,"Matriz local inválida.");
        out.reserve(vertices.size());
        for(const auto& v:vertices){PoseVertex p{};p.nz=0;
            visitInfluences(v,[&](std::uint16_t bone,float w){
                const auto& a=matrices[bone];
                p.x+=w*(v.bind.x*a[0]+v.bind.y*a[4]+v.bind.z*a[8]+a[12]);
                p.y+=w*(v.bind.x*a[1]+v.bind.y*a[5]+v.bind.z*a[9]+a[13]);
                p.z+=w*(v.bind.x*a[2]+v.bind.y*a[6]+v.bind.z*a[10]+a[14]);
                p.nx+=w*(v.bind.nx*a[0]+v.bind.ny*a[4]+v.bind.nz*a[8]);
                p.ny+=w*(v.bind.nx*a[1]+v.bind.ny*a[5]+v.bind.nz*a[9]);
                p.nz+=w*(v.bind.nx*a[2]+v.bind.ny*a[6]+v.bind.nz*a[10]);
            });
            for(float f:{p.x,p.y,p.z,p.nx,p.ny,p.nz})Need(std::isfinite(f),"Vértice local no finito.");
            Need(std::abs(p.x)<=1e7f&&std::abs(p.y)<=1e7f&&std::abs(p.z)<=1e7f,"Vértice local fuera de límites.");
            const double norm=double(p.nx)*p.nx+double(p.ny)*p.ny+double(p.nz)*p.nz;
            Need(norm<=100&&(!drawn[out.size()]||norm>=1e-12),"Normal local inválida.");out.push_back(p);
        }
}
}
bool DeformSkinPose(const SkinMesh& mesh,const std::vector<std::array<float,16>>& matrices,std::vector<PoseVertex>& out,std::string& error){
    out.clear();
    error.clear();
    try{
        const auto drawn=ValidateMesh(mesh);
        DeformValidatedMesh(mesh.vertices,drawn,mesh.boneCount,matrices,out,[](const SkinVertex& v,auto apply){
            for(unsigned k=0;k<4;++k)
                if(v.weights[k])apply(v.bones[k],v.weights[k]/255.f);
        });
        return true;
    }catch(const std::exception& e){out.clear();error=e.what();return false;}
}
bool PreparedSkinMesh::Prepare(const SkinMesh& mesh,std::string& error){
    error.clear();
    try{
        auto drawn=ValidateMesh(mesh);
        std::vector<Vertex> vertices;
        vertices.reserve(mesh.vertices.size());
        for(const auto& source:mesh.vertices){
            Vertex vertex;
            vertex.bind=source.bind;
            for(unsigned k=0;k<4;++k){
                if(source.weights[k]==0)continue;
                vertex.weights[vertex.influences]=source.weights[k]/255.f;
                vertex.bones[vertex.influences]=source.bones[k];
                ++vertex.influences;
            }
            vertices.push_back(vertex);
        }
        vertices_=std::move(vertices);
        drawn_=std::move(drawn);
        boneCount_=mesh.boneCount;
        return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
bool PreparedSkinMesh::Deform(const std::vector<std::array<float,16>>& matrices,
                              std::vector<PoseVertex>& out,std::string& error)const{
    out.clear();
    error.clear();
    try{
        DeformValidatedMesh(vertices_,drawn_,boneCount_,matrices,out,[](const Vertex& v,auto apply){
            for(unsigned k=0;k<v.influences;++k)apply(v.bones[k],v.weights[k]);
        });
        return true;
    }catch(const std::exception& e){out.clear();error=e.what();return false;}
}
bool BakeSkinAnimation(const SkinMesh& mesh,const BoneAnimation& bones,ModelData& out,std::string& error,
                       const std::atomic_bool* cancelled){
    out={};error.clear();try{
        const auto checkCancellation=[cancelled]{
            Need(!cancelled||!cancelled->load(std::memory_order_relaxed),"Reconstrucción de animación cancelada.");
        };
        checkCancellation();
        const auto drawn=ValidateMesh(mesh);ValidateBones(bones,cancelled);Need(mesh.boneCount==bones.bones,"Malla y esqueleto no coinciden.");
        const auto count=std::uint64_t(mesh.vertices.size())*bones.frames;std::uint64_t bytes=48+count*sizeof(PoseVertex)+mesh.vertices.size()*8+mesh.indices.size()*4;
        for(const auto& r:mesh.materials)bytes+=12+r.texture.size();Need(bytes<=DefaultModelByteLimit,"Reconstrucción esquelética supera el presupuesto.");
        ModelData m;m.vertexCount=std::uint32_t(mesh.vertices.size());m.frameCount=bones.frames;m.fps=bones.fps;m.duration=bones.duration;m.indices=mesh.indices;m.materials=mesh.materials;
        m.completeEndpoint=bones.completeEndpoint;
        for(const auto& v:mesh.vertices)m.texCoords.push_back(v.uv);m.poses.reserve(std::size_t(count));
        m.minX=m.minY=m.minZ=std::numeric_limits<float>::max();m.maxX=m.maxY=m.maxZ=std::numeric_limits<float>::lowest();
        for(unsigned frame=0;frame<bones.frames;++frame)for(std::size_t vi=0;vi<mesh.vertices.size();++vi){
            if((vi&1023u)==0)checkCancellation();
            const auto& v=mesh.vertices[vi];float p[3]{},n[3]{};
            for(unsigned k=0;k<4;++k)if(v.weights[k]){const auto& a=bones.matrices[std::size_t(frame)*bones.bones+v.bones[k]];const float w=v.weights[k]/255.f;
                for(unsigned axis=0;axis<3;++axis){p[axis]+=w*(v.bind.x*a[axis]+v.bind.y*a[4+axis]+v.bind.z*a[8+axis]+a[12+axis]);n[axis]+=w*(v.bind.nx*a[axis]+v.bind.ny*a[4+axis]+v.bind.nz*a[8+axis]);}}
            for(float f:{p[0],p[1],p[2],n[0],n[1],n[2]})Need(std::isfinite(f),"Reconstrucción no finita.");
            Need(std::abs(p[0])<=1e7f&&std::abs(p[1])<=1e7f&&std::abs(p[2])<=1e7f,"Reconstrucción fuera de límites.");
            const double nn=double(n[0])*n[0]+double(n[1])*n[1]+double(n[2])*n[2];Need(nn<=100&&(!drawn[vi]||nn>=1e-12),"Normal reconstruida inválida.");
            m.poses.push_back({p[0],p[1],p[2],n[0],n[1],n[2]});m.minX=std::min(m.minX,p[0]);m.minY=std::min(m.minY,p[1]);m.minZ=std::min(m.minZ,p[2]);m.maxX=std::max(m.maxX,p[0]);m.maxY=std::max(m.maxY,p[1]);m.maxZ=std::max(m.maxZ,p[2]);}
        checkCancellation();
        out=std::move(m);return true;
    }catch(const std::exception& e){out={};error=e.what();return false;}
}
}
