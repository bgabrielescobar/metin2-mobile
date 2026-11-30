#include <m2/world/TreeGeometry.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace m2::world {
namespace {
void Need(bool v,const char* e){if(!v)throw std::runtime_error(e);}
struct Reader {
    const unsigned char* data;std::size_t size,at=0;
    void Skip(std::size_t n){Need(at<=size&&n<=size-at,"Árbol truncado");at+=n;}
    std::uint32_t U(){const auto a=at;Skip(4);return std::uint32_t(data[a])|(std::uint32_t(data[a+1])<<8)|(std::uint32_t(data[a+2])<<16)|(std::uint32_t(data[a+3])<<24);}
    float F(){const auto u=U();float f;std::memcpy(&f,&u,4);Need(std::isfinite(f)&&std::abs(f)<=100000,"Valor de árbol inválido");return f;}
    std::string Text(){const auto n=U();Need(n<=512,"Ruta de árbol demasiado larga");const auto begin=at;Skip(n);return {reinterpret_cast<const char*>(data+begin),n};}
};
bool Texture(const std::string& n){
    if(n.empty())return true;
    if(n.rfind("ymir work/tree/",0)!=0||n.size()<19||n.substr(n.size()-4)!=".dds")return false;
    std::size_t at=0;for(std::size_t i=0;i<=n.size();++i){if(i==n.size()||n[i]=='/'){const auto part=n.substr(at,i-at);if(part.empty()||part=="."||part=="..")return false;at=i+1;}else if(static_cast<unsigned char>(n[i])<32||n[i]=='\\'||n[i]==':')return false;}return true;
}
}
bool DecodeTree(const void* bytes,std::size_t size,TreeGeometry& out,std::string& error,const std::atomic_bool* cancelled){
    out={};error.clear();try{
        const auto checkCancellation=[cancelled]{
            Need(!cancelled||!cancelled->load(std::memory_order_relaxed),"Preparación de árboles cancelada");
        };
        checkCancellation();
        Need(bytes&&size>=80&&size<=16*1024*1024,"Tamaño de árbol inválido");Reader r{static_cast<const unsigned char*>(bytes),size};
        const bool v3=std::memcmp(bytes,"M2TREE03",8)==0,v2=v3||std::memcmp(bytes,"M2TREE02",8)==0;Need(v2||std::memcmp(bytes,"M2TREE01",8)==0,"Firma de árbol inválida");r.Skip(8);
        const auto vertices=r.U(),indices=r.U(),parts=r.U(),levels=v2?r.U():1;TreeGeometry d;d.tableFloats=r.U();d.pitchSamples=r.U();d.pitchStep=r.F();d.leafScalar=r.F();
        Need(vertices>=3&&vertices<=100000&&indices>=3&&indices<=600000&&indices%3==0&&parts>=1&&parts<=24&&levels>=1&&levels<=8,"Geometría de árbol fuera de límites");
        Need(d.tableFloats<=256&&d.tableFloats%16==0&&d.pitchSamples==181&&d.pitchStep==.5f&&d.leafScalar>0&&d.leafScalar<=10,"Tabla de hojas incompatible");
        for(auto& v:d.minimum)v=r.F();for(auto& v:d.maximum)v=r.F();for(unsigned j=0;j<3;++j)Need(d.minimum[j]<=d.maximum[j],"Límites de árbol invertidos");
        for(auto& n:d.textures){n=r.Text();Need(Texture(n),"Textura de árbol inválida");}
        if(v2){
            std::uint32_t covered=0;float previous=0;
            for(unsigned i=0;i<levels;++i){TreeLod lod;lod.firstPart=r.U();lod.partCount=r.U();lod.maxDistance=r.F();lod.leafScalar=r.F();
                Need(lod.firstPart==covered&&lod.partCount>0&&lod.maxDistance>previous&&lod.leafScalar>0&&lod.leafScalar<=10,"Nivel LOD de árbol inválido");
                covered+=lod.partCount;Need(covered<=parts,"Partes LOD fuera de límites");d.levels.push_back(lod);previous=lod.maxDistance;
            }Need(covered==parts&&d.levels.front().leafScalar==d.leafScalar,"Niveles LOD de árbol incompletos");
        }else d.levels.push_back({0,parts,100000,d.leafScalar});
        std::uint64_t covered=0;
        for(unsigned i=0;i<parts;++i){TreePart p;p.first=r.U();p.count=r.U();p.texture=r.U();p.shadow=r.U();p.alpha=r.U();
            Need(p.first==covered&&p.count>0&&p.count%3==0&&p.texture<=1&&p.shadow<=1&&p.alpha<=255&&!d.textures[p.texture].empty(),"Parte de árbol inválida");
            covered+=p.count;Need(covered<=indices&&(!p.shadow||!d.textures[2].empty()),"Material de árbol incompleto");d.parts.push_back(p);
        }Need(covered==indices,"Índices de árbol sin material");
        d.vertices.reserve(vertices);bool leaves=false;
        for(unsigned i=0;i<vertices;++i){
            if((i&1023u)==0)checkCancellation();
            TreeVertex v;for(auto& a:v.position)a=r.F();for(auto& a:v.uv)a=r.F();for(auto& a:v.shadowUv)a=r.F();v.color=r.U();const auto leaf=r.U();
            Need(leaf==0xffffffffu||leaf<d.tableFloats/4,"Índice de hoja inválido");v.leaf=leaf==0xffffffffu?-1:std::int32_t(leaf);leaves|=v.leaf>=0;
            if(v3){v.windMatrix=r.U();v.windWeight=r.F();Need(v.windMatrix<4&&v.windWeight>=0&&v.windWeight<=1,"Peso de viento inválido");}
            for(unsigned j=0;j<3;++j)Need(v.position[j]>=d.minimum[j]-1&&v.position[j]<=d.maximum[j]+1,"Vértice fuera del árbol");d.vertices.push_back(v);
        }
        Need(!leaves||d.tableFloats>0,"Hojas sin tabla");d.indices.reserve(indices);
        for(unsigned i=0;i<indices;++i){
            if((i&1023u)==0)checkCancellation();
            auto n=r.U();Need(n<vertices,"Índice de árbol fuera de límites");d.indices.push_back(n);
        }
        d.leafTables.reserve(std::size_t(d.pitchSamples)*d.tableFloats);
        for(unsigned i=0;i<d.pitchSamples*d.tableFloats;++i){const auto f=r.F();Need(i%4!=3||f==0,"Componente homogénea de hoja inválida");d.leafTables.push_back(f);}
        checkCancellation();
        Need(r.at==size,"Bytes sobrantes de árbol");out=std::move(d);return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
bool TreeLodLevel(const TreeGeometry& d,std::array<float,3> eye,std::array<float,3> translation,unsigned& level){
    level=0;if(d.levels.empty()||d.levels.size()>8)return false;
    double squared=0;for(unsigned i=0;i<3;++i){if(!std::isfinite(eye[i])||!std::isfinite(translation[i]))return false;const double delta=double(eye[i])-translation[i];squared+=delta*delta;}
    if(!std::isfinite(squared))return false;const double distance=std::sqrt(squared);float previous=0;
    for(unsigned i=0;i<d.levels.size();++i){const auto& lod=d.levels[i];if(!std::isfinite(lod.maxDistance)||lod.maxDistance<=previous||lod.partCount==0)return false;previous=lod.maxDistance;if(distance<lod.maxDistance){level=i;return true;}}
    level=unsigned(d.levels.size()-1);return true;
}
bool TreeLeafOffsets(const TreeGeometry& d,std::array<float,3> dir,std::vector<std::array<float,4>>& out,unsigned level){
    out.clear();for(float v:dir)if(!std::isfinite(v))return false;
    if(level>=d.levels.size())return false;const float scalar=d.levels[level].leafScalar;if(!std::isfinite(scalar)||scalar<=0||scalar>10)return false;
    const double horizontal=std::hypot(double(dir[0]),double(dir[1])),length=std::hypot(horizontal,double(dir[2]));
    if(length<.000001||d.pitchSamples!=181||d.pitchStep!=.5f||d.tableFloats>256||d.tableFloats%16||d.leafTables.size()!=d.pitchSamples*d.tableFloats)return false;
    // The supported camera stays above its target. Refuse unsupported inverted
    // directions instead of silently presenting an incorrect authored pose.
    if(dir[2]>.000001f)return false;
    const double pitch=std::clamp(std::atan2(-double(dir[2]),horizontal)*180/3.141592653589793,0.0,90.0)/d.pitchStep;
    const unsigned first=unsigned(pitch),second=std::min(first+1,d.pitchSamples-1);const float alpha=float(pitch-first);
    const float cosine=horizontal>.000001?float(dir[1]/horizontal):1,sine=horizontal>.000001?float(-dir[0]/horizontal):0;
    out.reserve(d.tableFloats/4);
    for(unsigned i=0;i<d.tableFloats;i+=4){std::array<float,4> v{};for(unsigned j=0;j<3;++j){const float a=d.leafTables[first*d.tableFloats+i+j],b=d.leafTables[second*d.tableFloats+i+j];v[j]=(a+(b-a)*alpha)*scalar;}
        const float x=v[0],y=v[1];v[0]=cosine*x-sine*y;v[1]=sine*x+cosine*y;out.push_back(v);
    }return true;
}
}
