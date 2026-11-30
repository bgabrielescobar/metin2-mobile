#include <m2/model/ModelData.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>

namespace m2::model {
namespace {
static_assert(sizeof(float)==4 && std::numeric_limits<float>::is_iec559,"M2MODEL requires IEEE754 binary32");
void Need(bool value,const char* message){if(!value)throw std::runtime_error(message);}
struct Reader {
    const std::uint8_t* bytes;std::size_t size,position=0;
    void Available(std::size_t count)const{Need(position<=size && count<=size-position,"Modelo truncado.");}
    std::uint32_t U32(){Available(4);const auto* p=bytes+position;position+=4;return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}
    float Float(){const auto bits=U32();float value;std::memcpy(&value,&bits,4);Need(std::isfinite(value),"Número no finito en modelo.");return value;}
    std::string String(std::size_t count){Available(count);std::string value(reinterpret_cast<const char*>(bytes+position),count);position+=count;return value;}
};
bool TextureName(const std::string& value){
    if(value.empty())return true;
    if(value.size()>512 || value.front()=='/' || value.back()=='/')return false;
    std::size_t begin=0;
    for(std::size_t i=0;i<value.size();++i){
        const auto c=static_cast<unsigned char>(value[i]);
        if(c<32 || c==127 || c=='\\' || c==':')return false;
        if(c=='/'){
            const auto part=value.substr(begin,i-begin);if(part.empty() || part=="." || part=="..")return false;begin=i+1;
        }
    }
    const auto part=value.substr(begin);return !part.empty() && part!="." && part!="..";
}
}
bool DecodeModel(const void* bytes,std::size_t size,ModelData& output,std::string& error,std::size_t maxBytes,
                 const std::atomic_bool* cancelled){
    output={};error.clear();
    try {
        const auto checkCancellation=[cancelled]{
            Need(!cancelled||!cancelled->load(std::memory_order_relaxed),"Lectura del modelo cancelada.");
        };
        checkCancellation();
        Need(bytes && size>=48 && size<=maxBytes && maxBytes<=DefaultModelByteLimit,"Tamaño de modelo no permitido.");
        Reader read{static_cast<const std::uint8_t*>(bytes),size};
        Need(read.String(8)==std::string("M2MODEL\0",8),"Firma de modelo incompatible.");
        Need(read.U32()==1,"Versión de modelo incompatible.");
        ModelData data;data.vertexCount=read.U32();const auto indexCount=read.U32(),materialCount=read.U32();
        data.frameCount=read.U32();data.fps=read.Float();data.duration=read.Float();
        Need(read.U32()==0 && read.U32()==0 && read.U32()==0,"Campos reservados de modelo incompatibles.");
        Need(data.vertexCount>=3 && data.vertexCount<=100000 && indexCount>=3 && indexCount<=600000 && indexCount%3==0,
             "Geometría de modelo fuera de límites.");
        Need(materialCount>=1 && materialCount<=128 && data.frameCount>=2 && data.frameCount<=1000,
             "Cantidad de materiales o cuadros fuera de límites.");
        Need(data.fps>0 && data.fps<=240 && data.duration>0 && data.duration<=3600,"Duración de animación incompatible.");
        const auto poseCount=std::uint64_t(data.vertexCount)*data.frameCount;
        const auto minimum=std::uint64_t(48)+std::uint64_t(data.vertexCount)*8+std::uint64_t(indexCount)*4+
            std::uint64_t(materialCount)*12+poseCount*24;
        Need(minimum<=size,"Cuadros de modelo truncados o fuera de límites.");
        data.texCoords.reserve(data.vertexCount);
        for(std::uint32_t i=0;i<data.vertexCount;++i){
            if((i&1023u)==0)checkCancellation();
            TexCoord uv{read.Float(),read.Float()};Need(std::abs(uv.u)<=10000 && std::abs(uv.v)<=10000,"Coordenada de textura fuera de límites.");data.texCoords.push_back(uv);
        }
        data.indices.reserve(indexCount);std::vector<bool> referenced(data.vertexCount,false);
        for(std::uint32_t i=0;i<indexCount;++i){
            if((i&1023u)==0)checkCancellation();
            const auto index=read.U32();Need(index<data.vertexCount,"Índice de modelo fuera de límites.");
            data.indices.push_back(index);referenced[index]=true;
        }
        data.materials.reserve(materialCount);std::uint64_t covered=0;
        for(std::uint32_t i=0;i<materialCount;++i){
            MaterialRange material;material.firstIndex=read.U32();material.indexCount=read.U32();const auto count=read.U32();
            Need(count<=512 && material.indexCount>0 && material.indexCount%3==0 && material.firstIndex==covered,
                 "Rango de material incompatible.");
            covered+=material.indexCount;Need(covered<=indexCount,"Rango de material fuera de límites.");
            material.texture=read.String(count);Need(TextureName(material.texture),"Ruta de textura incompatible.");data.materials.push_back(std::move(material));
        }
        Need(covered==indexCount,"Faltan materiales para parte del modelo.");
        Need(poseCount<=(size-read.position)/24 && poseCount*24==size-read.position,"Cuadros de modelo truncados o datos adicionales.");
        data.poses.reserve(static_cast<std::size_t>(poseCount));
        data.minX=data.minY=data.minZ=std::numeric_limits<float>::max();
        data.maxX=data.maxY=data.maxZ=std::numeric_limits<float>::lowest();
        for(std::uint64_t i=0;i<poseCount;++i){
            if((i&1023u)==0)checkCancellation();
            PoseVertex vertex{read.Float(),read.Float(),read.Float(),read.Float(),read.Float(),read.Float()};
            Need(std::abs(vertex.x)<=10000000 && std::abs(vertex.y)<=10000000 && std::abs(vertex.z)<=10000000,
                 "Posición de modelo fuera de límites.");
            const auto normal=double(vertex.nx)*vertex.nx+double(vertex.ny)*vertex.ny+double(vertex.nz)*vertex.nz;
            // Some original meshes retain an unused vertex with a zero normal.
            // It never reaches the GPU index stream. Drawn normals must remain
            // nonzero; no source vertex or sampled animation is modified.
            Need(normal<=100 && (!referenced[static_cast<std::size_t>(i%data.vertexCount)] || normal>=1e-12),"Normal de modelo incompatible.");
            data.minX=std::min(data.minX,vertex.x);data.maxX=std::max(data.maxX,vertex.x);
            data.minY=std::min(data.minY,vertex.y);data.maxY=std::max(data.maxY,vertex.y);
            data.minZ=std::min(data.minZ,vertex.z);data.maxZ=std::max(data.maxZ,vertex.z);
            data.poses.push_back(vertex);
        }
        Need(read.position==size,"Datos adicionales después del modelo.");
        checkCancellation();
        output=std::move(data);return true;
    } catch(const std::exception& failure){output={};error=failure.what();return false;}
}
bool SampleExternalFrames(std::uint32_t frames,float duration,double seconds,bool loop,FrameSample& output){
    output={};
    if(frames<2||!std::isfinite(duration)||duration<=0||!std::isfinite(seconds))return false;
    if(!loop)seconds=std::min(seconds,std::max(0.,double(duration)-.00001));
    double local=std::fmod(seconds,double(duration));
    if(local<0)local+=duration;
    const double frame=local/duration*(frames-1);
    output.first=std::min<std::uint32_t>(static_cast<std::uint32_t>(frame),frames-2);
    output.second=output.first+1;output.alpha=static_cast<float>(std::clamp(frame-output.first,0.0,1.0));return true;
}
bool SampleFrames(const ModelData& data,double seconds,FrameSample& output){
    return SampleExternalFrames(data.frameCount,data.duration,seconds,true,output);
}
}
