#include "TreeView.h"
#include "SceneViewKey.h"
#include "TreeTextureBudget.h"
#include "EffectGlState.h"
#include "FogShader.h"
#include <m2/world/ActorPicking.h>
#include <m2/world/TreeWind.h>
#include <m2/assets/TextureDecoder.h>
#include <EGL/egl.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <stdexcept>
namespace {
using V=std::array<float,3>;
constexpr unsigned MaxInstances=4096;
constexpr float WindStrength=.2f;
constexpr auto InstanceBytes=MaxInstances*sizeof(V);
using Vertex=TreeView::PreparedMesh::Vertex;
static_assert(sizeof(Vertex)==44,"Tree GPU layout changed");
void Need(bool b,const char* message){if(!b)throw std::runtime_error(message);}
struct State {
    m2fxgl::State common;GLint texture1=0,sampler1=0;
    explicit State(const m2fxgl::State* entry=nullptr):common(entry){
        if(common.WorldSurface())return;
        glActiveTexture(GL_TEXTURE1);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture1);
        glGetIntegerv(GL_SAMPLER_BINDING,&sampler1);
        glActiveTexture(GL_TEXTURE0);
    }
    ~State(){glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,texture1);glBindSampler(1,sampler1);glActiveTexture(GL_TEXTURE0);}
};
GLuint Shader(GLenum kind,const std::string& source){auto id=glCreateShader(kind);const auto* text=source.c_str();glShaderSource(id,1,&text,nullptr);glCompileShader(id);GLint ok=0;glGetShaderiv(id,GL_COMPILE_STATUS,&ok);if(!ok){glDeleteShader(id);return 0;}return id;}

}
struct TreeView::Impl {
    struct Part {m2::world::TreePart range;GLuint texture=0,shadow=0;bool leaves=false;};
    struct Mesh {GLuint vao=0,vertices=0,indices=0;std::vector<Part> parts;m2::world::TreeGeometry pose;std::size_t instanceFirst=0;};
    GLuint program=0,instances=0,white=0;GLint camera=-1,diffuse=-1,shadow=-1,useShadow=-1,alpha=-1,leaves=-1,wind=-1;
    m2foggl::Uniforms fog;std::map<std::uint32_t,Mesh> meshes;std::map<std::string,GLuint> textures;
    std::vector<Placement> objects;TreeViewStats stats;V previousDirection{};m2::world::TreeWind windState;float probeScore=-1;
    struct Batch {std::uint32_t id;unsigned lod;std::size_t first,count;};
    m2mapgl::SceneViewKey view;
    std::vector<Batch> batches;
    std::vector<V> positions;
    std::vector<std::array<float,4>> leafOffsets;
    m2mapgl::TextureCursor textureUpload;
    m2mapgl::MeshCursor meshUpload;
    EGLContext context=EGL_NO_CONTEXT;
    EGLDisplay display=EGL_NO_DISPLAY;
    bool OwnsContext()const{
        return context!=EGL_NO_CONTEXT&&context==eglGetCurrentContext()&&display==eglGetCurrentDisplay();
    }
};
TreeView::TreeView():impl_(new Impl){}TreeView::~TreeView(){Destroy();}
TreeView::PreparationBudget::PreparationBudget():gpuBytes(InstanceBytes+4){}
bool TreeView::Ready()const{return impl_->program&&!impl_->objects.empty();}
const TreeViewStats& TreeView::Stats()const{return impl_->stats;}
void TreeView::Destroy(){auto& a=*impl_;if(a.OwnsContext()){for(auto& [id,m]:a.meshes){glDeleteVertexArrays(1,&m.vao);glDeleteBuffers(1,&m.vertices);glDeleteBuffers(1,&m.indices);}for(auto& [name,t]:a.textures)glDeleteTextures(1,&t);glDeleteTextures(1,&a.white);glDeleteBuffers(1,&a.instances);if(a.program)glDeleteProgram(a.program);}a=Impl{};}
bool TreeView::Begin(std::string& error){
    Destroy();error.clear();if(eglGetCurrentContext()==EGL_NO_CONTEXT){error="No hay contexto para los árboles";return false;}State state;auto& a=*impl_;
    a.context=eglGetCurrentContext();a.display=eglGetCurrentDisplay();
    const std::string vertex=std::string(R"(#version 300 es
precision highp float;
layout(location=0) in vec3 position;layout(location=1) in vec2 uv;layout(location=2) in vec2 shadowUv;
layout(location=3) in vec4 color;layout(location=4) in float leaf;layout(location=5) in vec3 translation;
layout(location=6) in float windIndex;layout(location=7) in float windWeight;
uniform mat4 camera;uniform mat4 windMatrices[4];uniform vec4 leafTable[64];out vec2 texCoord;out vec2 shadowCoord;out vec4 vertexColor;
)")+m2foggl::Vertex+R"(
void main(){vec4 wind=windMatrices[int(windIndex)]*vec4(position,1.0);vec3 p=mix(position,wind.xyz,windWeight);if(leaf>=0.0)p+=leafTable[int(leaf)].xyz;gl_Position=camera*vec4(p+translation,1.0);
texCoord=uv;shadowCoord=shadowUv;vertexColor=color;fogVisibility=FogVisibility(gl_Position.w);}
)";
    const std::string fragment=std::string(R"(#version 300 es
precision highp float;
uniform sampler2D diffuseTexture;uniform sampler2D shadowTexture;uniform bool useShadow;uniform float alphaThreshold;
in vec2 texCoord;in vec2 shadowCoord;in vec4 vertexColor;out vec4 outputColor;
)")+m2foggl::Fragment+R"(
void main(){vec4 c=texture(diffuseTexture,texCoord)*vertexColor;if(c.a<=alphaThreshold)discard;
if(useShadow)c.rgb*=texture(shadowTexture,shadowCoord).rgb;outputColor=vec4(ApplyFog(c.rgb),1.0);}
)";
    auto vs=Shader(GL_VERTEX_SHADER,vertex),fs=Shader(GL_FRAGMENT_SHADER,fragment);if(!vs||!fs){if(vs)glDeleteShader(vs);if(fs)glDeleteShader(fs);error="No se compilaron los árboles";return false;}
    a.program=glCreateProgram();glAttachShader(a.program,vs);glAttachShader(a.program,fs);glLinkProgram(a.program);glDeleteShader(vs);glDeleteShader(fs);GLint ok=0;glGetProgramiv(a.program,GL_LINK_STATUS,&ok);
    if(!ok){error="No se enlazaron los árboles";Destroy();return false;}
    a.camera=glGetUniformLocation(a.program,"camera");a.diffuse=glGetUniformLocation(a.program,"diffuseTexture");a.shadow=glGetUniformLocation(a.program,"shadowTexture");a.useShadow=glGetUniformLocation(a.program,"useShadow");a.alpha=glGetUniformLocation(a.program,"alphaThreshold");a.leaves=glGetUniformLocation(a.program,"leafTable[0]");a.wind=glGetUniformLocation(a.program,"windMatrices[0]");a.fog.Find(a.program);
    glGenBuffers(1,&a.instances);glBindBuffer(GL_ARRAY_BUFFER,a.instances);glBufferData(GL_ARRAY_BUFFER,InstanceBytes,nullptr,GL_DYNAMIC_DRAW);a.stats.geometryBytes=InstanceBytes;
    glGenTextures(1,&a.white);glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);glBindTexture(GL_TEXTURE_2D,a.white);const unsigned char white[4]={255,255,255,255};glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,white);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);a.stats.textureBytes=4;
    if(glGetError()!=GL_NO_ERROR){error="No se inició la GPU de árboles";Destroy();return false;}return true;
}
bool TreeView::PrepareMesh(std::uint32_t id,m2::world::TreeGeometry&& data,const CharacterView::TextureReader& read,
    CharacterView::DecodedTextures& images,PreparationBudget& budget,PreparedMesh& output,
    std::string& error,const std::atomic_bool* cancelled){
    error.clear();
    try{
        Need(id&&!data.vertices.empty()&&!data.parts.empty(),"Modelo de árbol incompatible");
        const auto charge=[&](std::size_t bytes){
            Need(m2mapgl::ReserveTreeBytes(budget.gpuBytes,bytes,GpuBudget,images,cancelled),
                 "Árboles fuera de presupuesto");
        };
        charge(data.vertices.size()*sizeof(Vertex)+data.indices.size()*sizeof(std::uint32_t));
        budget.leafBytes+=data.leafTables.size()*sizeof(float);
        Need(budget.leafBytes<=4u*1024u*1024u,"Tablas de hojas fuera de presupuesto");
        const auto prepareTexture=[&](const std::string& name){
            if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
            if(name.empty()||images.count(name))return true;
            std::vector<std::uint8_t> bytes;
            m2::assets::DecodedTexture image;
            if(!read||!read(name,bytes,error)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,error,16u*1024u*1024u,cancelled))return false;
            Need(image.width>0&&image.height>0&&image.width<=2048&&image.height<=2048,"Textura de árbol incompatible");
            charge(m2mapgl::MipBytes(image.width,image.height));
            images.emplace(name,std::move(image));
            return true;
        };
        PreparedMesh mesh;
        mesh.id=id;
        for(const auto& part:data.parts){
            if(!prepareTexture(data.textures[part.texture])||(part.shadow&&!prepareTexture(data.textures[2])))return false;
            const auto first=data.indices.begin()+part.first;
            mesh.leaves.push_back(std::any_of(first,first+part.count,[&](std::uint32_t index){
                return data.vertices[index].leaf>=0;
            }));
        }
        mesh.vertices.reserve(data.vertices.size());
        for(const auto& v:data.vertices){
            if((mesh.vertices.size()&1023u)==0&&cancelled&&cancelled->load(std::memory_order_relaxed))return false;
            Need(v.windMatrix<4&&std::isfinite(v.windWeight)&&v.windWeight>=0&&v.windWeight<=1,"Viento de árbol inválido");
            const auto c=v.color;
            mesh.vertices.push_back({{v.position[0],v.position[1],v.position[2]},
                {v.uv[0],v.uv[1]},{v.shadowUv[0],v.shadowUv[1]},
                ((c>>16)&255)|(c&0xff00)|((c&255)<<16)|(c&0xff000000),
                float(v.leaf),float(v.windMatrix),v.windWeight});
            if(v.windWeight>0)++mesh.weightedVertices;
            const float score=v.windWeight*std::sqrt(v.position[0]*v.position[0]+v.position[1]*v.position[1]+v.position[2]*v.position[2]);
            if(score>mesh.probeScore){mesh.probeScore=score;mesh.probe=v;}
        }
        std::vector<m2::world::TreeVertex>{}.swap(data.vertices);
        mesh.data=std::move(data);
        output=std::move(mesh);
        return true;
    }catch(const std::exception& cause){error=cause.what();return false;}
}
m2mapgl::Progress TreeView::StepTextures(CharacterView::DecodedTextures& images,m2mapgl::TransferBudget& budget,std::string& error){
    auto& a=*impl_;
    if(!a.OwnsContext()||!a.program){
        error="No hay contexto para las texturas del mapa";
        return m2mapgl::Progress::Failed;
    }
    return a.textureUpload.Step(images,a.textures,a.stats,GpuBudget,budget,error);
}
m2mapgl::Progress TreeView::StepMesh(PreparedMesh& prepared,m2mapgl::TransferBudget& budget,std::string& error){
    using m2mapgl::Progress;
    auto& a=*impl_;
    auto& data=prepared.data;
    error.clear();
    if(!a.OwnsContext()||!a.program||!prepared.id||
       (a.meshUpload.property&&a.meshUpload.property!=prepared.id)){
        error="Modelo de árbol incompatible";
        return Progress::Failed;
    }
    m2mapgl::MeshBindings state;
    try{
        const auto vertexBytes=prepared.vertices.size()*sizeof(Vertex);
        const auto indexBytes=data.indices.size()*sizeof(std::uint32_t);
        const auto leafBytes=data.leafTables.size()*sizeof(float);
        if(!a.meshUpload.property){
            Need(!a.meshes.count(prepared.id)&&!prepared.vertices.empty()&&!data.parts.empty()&&
                 prepared.leaves.size()==data.parts.size(),"Modelo de árbol incompatible");
            Need(a.stats.geometryBytes+a.stats.textureBytes+vertexBytes+indexBytes<=GpuBudget&&
                 a.stats.leafTableBytes+leafBytes<=4*1024*1024,"Árboles fuera de presupuesto");
            auto& mesh=a.meshes[prepared.id];
            const auto texture=[&](const std::string& name){
                if(name.empty())return a.white;
                const auto found=a.textures.find(name);
                Need(found!=a.textures.end(),"Falta textura preparada de árbol");
                return found->second;
            };
            for(std::size_t i=0;i<data.parts.size();++i){
                const auto& part=data.parts[i];
                mesh.parts.push_back({part,texture(data.textures[part.texture]),
                                      part.shadow?texture(data.textures[2]):a.white,prepared.leaves[i]});
            }
            glGenVertexArrays(1,&mesh.vao);glBindVertexArray(mesh.vao);glGenBuffers(1,&mesh.vertices);glBindBuffer(GL_ARRAY_BUFFER,mesh.vertices);glBufferData(GL_ARRAY_BUFFER,prepared.vertices.size()*sizeof(Vertex),nullptr,GL_STATIC_DRAW);
            for(unsigned i=0;i<8;++i)glEnableVertexAttribArray(i);
            glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,uv)));glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,shadow)));glVertexAttribPointer(3,4,GL_UNSIGNED_BYTE,GL_TRUE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,color)));glVertexAttribPointer(4,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,leaf)));glVertexAttribPointer(6,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,windIndex)));glVertexAttribPointer(7,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,windWeight)));
            glBindBuffer(GL_ARRAY_BUFFER,a.instances);glVertexAttribPointer(5,3,GL_FLOAT,GL_FALSE,sizeof(V),nullptr);glVertexAttribDivisor(5,1);
            glGenBuffers(1,&mesh.indices);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,mesh.indices);glBufferData(GL_ELEMENT_ARRAY_BUFFER,data.indices.size()*4,nullptr,GL_STATIC_DRAW);
            Need(mesh.vao&&mesh.vertices&&mesh.indices&&glGetError()==GL_NO_ERROR,"No se pudo reservar la geometría del árbol");
            a.meshUpload.property=prepared.id;
        }

        auto& mesh=a.meshes.at(prepared.id);
        m2mapgl::StepBuffer(mesh.vertices,prepared.vertices.data(),vertexBytes,a.meshUpload.vertexBytes,budget);
        m2mapgl::StepBuffer(mesh.indices,data.indices.data(),indexBytes,a.meshUpload.indexBytes,budget);
        Need(glGetError()==GL_NO_ERROR,"Falló la carga de árboles en GPU");
        if(a.meshUpload.vertexBytes!=vertexBytes||a.meshUpload.indexBytes!=indexBytes)return Progress::Pending;

        mesh.pose.tableFloats=data.tableFloats;mesh.pose.pitchSamples=data.pitchSamples;
        mesh.pose.pitchStep=data.pitchStep;mesh.pose.leafScalar=data.leafScalar;
        mesh.pose.leafTables=std::move(data.leafTables);mesh.pose.levels=std::move(data.levels);
        a.stats.windVertices+=prepared.vertices.size();
        a.stats.windWeightedVertices+=prepared.weightedVertices;
        if(prepared.probeScore>a.probeScore){
            a.probeScore=prepared.probeScore;
            a.stats.windProbeRest=prepared.probe.position;
            a.stats.windProbeWeight=prepared.probe.windWeight;
            a.stats.windProbeMatrix=prepared.probe.windMatrix;
        }
        a.meshUpload={};
        a.stats.geometryBytes+=vertexBytes+indexBytes;
        a.stats.leafTableBytes+=leafBytes;
        ++a.stats.models;
        return Progress::Complete;
    }catch(const std::exception& cause){
        error=cause.what();
        Destroy();
        return Progress::Failed;
    }
}
bool TreeView::PreparePlacements(const std::vector<m2::world::WorldObject>& objects,const std::vector<PreparedMesh>& meshes,
                               std::vector<Placement>& placements,std::string& error,const std::atomic_bool* cancelled){
    if(objects.empty()||objects.size()>MaxInstances){
        error="Escena de árboles incompatible";
        return false;
    }
    std::map<std::uint32_t,const PreparedMesh*> models;
    for(const auto& model:meshes)models.emplace(model.id,&model);
    placements.reserve(objects.size());
    for(const auto& object:objects){
        if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
        const auto found=models.find(object.property);
        if(found==models.end()||object.rotation!=V{}){
            error="Árbol sin modelo o con rotación ajena al original";
            return false;
        }
        const auto& model=found->second->data;
        Placement placement{};
        placement.object=object;
        if(!m2::world::WorldObjectBounds(object,model.minimum,model.maximum,placement.minimum,placement.maximum)){
            error="Límites de árboles inválidos";
            return false;
        }
        placements.push_back(placement);
    }
    return true;
}
bool TreeView::PublishPlacements(std::vector<Placement>&& placements,std::string& error){
    auto& a=*impl_;
    if(!a.OwnsContext()||!a.program||placements.empty()||a.meshUpload.property){
        error="Escena de árboles incompleta";
        return false;
    }
    a.view={};
    a.objects=std::move(placements);
    a.stats.placements=a.objects.size();
    return true;
}
bool TreeView::Draw(const std::array<float,16>& camera,const m2::world::TerrainScene::CellMap& cells,int width,int height,const m2::world::FogEnvironment& fog,const V& eye,float time,const m2fxgl::State* entry){
    auto& a=*impl_;a.stats.drawnIndices=0;a.stats.lodIndices.fill(0);if(!Ready()||width<=0||height<=0||a.wind<0||!m2::world::ValidFog(fog))return false;
    for(float f:camera)if(!std::isfinite(f))return false;
    if(!a.windState.Update(time,WindStrength))return false;++a.stats.windUpdates;if(a.stats.windMatrices!=a.windState.Matrices())++a.stats.windChanges;a.stats.windMatrices=a.windState.Matrices();a.stats.windTime=time;a.stats.windProbeCurrent=m2::world::TreeWindPosition(a.stats.windProbeRest,a.stats.windProbeMatrix,a.stats.windProbeWeight,a.stats.windMatrices);
    V direction{camera[3],camera[7],camera[11]};if(direction!=a.previousDirection){++a.stats.poseChanges;a.previousDirection=direction;}
    const auto view=m2mapgl::SceneViewKey::Make(camera,cells,width,height,eye);
    const bool rebuild=!a.view.Matches(view);
    if(rebuild){
        ++a.stats.visibilityBuilds;
        a.view={};
        a.stats.visible=a.stats.cellCulls=a.stats.frustumCulls=0;
        a.stats.lodInstances.fill(0);
        std::map<std::pair<std::uint32_t,unsigned>,std::vector<V>> groups;
        for(auto& p:a.objects){
            if(!cells.count({p.object.cellX,p.object.cellY})){++a.stats.cellCulls;continue;}
            m2::world::ActorPickCandidate b;
            b.id=p.object.property;b.minimum=p.minimum;b.maximum=p.maximum;
            if(!m2::world::ActorIntersectsFrustum(camera,b)){++a.stats.frustumCulls;continue;}
            unsigned lod=0;
            const auto& mesh=a.meshes.at(p.object.property);
            if(!m2::world::TreeLodLevel(mesh.pose,eye,p.object.position,lod)||lod>=TreeViewStats::MaxLods)return false;
            if(p.hasLod&&p.lod!=lod)++a.stats.lodChanges;
            p.lod=lod;p.hasLod=true;
            groups[{p.object.property,lod}].push_back(p.object.position);
            ++a.stats.visible;++a.stats.lodInstances[lod];
        }
        if(a.stats.visible>MaxInstances)return false;
        a.positions.clear();a.batches.clear();
        a.positions.reserve(a.stats.visible);
        for(const auto& [key,positions]:groups){
            a.batches.push_back({key.first,key.second,a.positions.size(),positions.size()});
            a.positions.insert(a.positions.end(),positions.begin(),positions.end());
        }
    }else ++a.stats.visibilityHits;
    for(unsigned i=0;i<TreeViewStats::MaxLods;++i)a.stats.lodInstanceTotals[i]+=a.stats.lodInstances[i];
    State state(entry);glViewport(0,0,width,height);glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_RASTERIZER_DISCARD);glDisable(GL_POLYGON_OFFSET_FILL);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);glDepthRangef(0,1);
    glUseProgram(a.program);glUniformMatrix4fv(a.camera,1,GL_FALSE,camera.data());glUniformMatrix4fv(a.wind,4,GL_FALSE,a.stats.windMatrices[0].data());a.fog.Bind(fog);glUniform1i(a.diffuse,0);glUniform1i(a.shadow,1);glBindSampler(0,0);glBindSampler(1,0);
    // A single contiguous upload replaces repeated writes to the same GPU range.
    glBindBuffer(GL_ARRAY_BUFFER,a.instances);
    if(rebuild&&!a.positions.empty()){
        glBufferSubData(GL_ARRAY_BUFFER,0,a.positions.size()*sizeof(V),a.positions.data());
        ++a.stats.instanceUploads;
    }
    a.stats.instanceBatches+=a.batches.size();
    for(const auto& batch:a.batches){
        const auto lod=batch.lod;
        auto& mesh=a.meshes.at(batch.id);
        if(!m2::world::TreeLeafOffsets(mesh.pose,direction,a.leafOffsets,lod))return false;
        glUniform4fv(a.leaves,GLsizei(a.leafOffsets.size()),a.leafOffsets.empty()?nullptr:a.leafOffsets.front().data());
        glBindVertexArray(mesh.vao);
        if(mesh.instanceFirst!=batch.first){
            glVertexAttribPointer(5,3,GL_FLOAT,GL_FALSE,sizeof(V),reinterpret_cast<void*>(batch.first*sizeof(V)));
            mesh.instanceFirst=batch.first;
        }
        const auto& level=mesh.pose.levels[lod];for(unsigned part=level.firstPart;part<level.firstPart+level.partCount;++part){const auto& p=mesh.parts[part];glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,p.texture);glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,p.shadow);glUniform1i(a.useShadow,p.range.shadow);glUniform1f(a.alpha,p.range.alpha/255.f);glDrawElementsInstanced(GL_TRIANGLES,GLsizei(p.range.count),GL_UNSIGNED_INT,reinterpret_cast<void*>(std::size_t(p.range.first)*4),GLsizei(batch.count));++a.stats.draws;++a.stats.fogDraws;a.stats.instances+=batch.count;const auto indices=std::uint64_t(p.range.count)*batch.count;a.stats.drawnIndices+=indices;a.stats.lodIndices[lod]+=indices;if(p.leaves)++a.stats.leafDraws;if(p.range.shadow)++a.stats.shadowDraws;}
    }
    if(glGetError()!=GL_NO_ERROR){a.view={};return false;}
    a.view=view;
    ++a.stats.frames;
    return true;
}
