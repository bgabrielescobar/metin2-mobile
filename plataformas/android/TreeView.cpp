#include "TreeView.h"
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
struct Vertex {float position[3],uv[2],shadow[2];std::uint32_t color;float leaf,windIndex,windWeight;};
static_assert(sizeof(Vertex)==44,"Tree GPU layout changed");
void Need(bool b,const char* message){if(!b)throw std::runtime_error(message);}
struct State {
    m2fxgl::State common;GLint texture1=0,sampler1=0;
    State(){glActiveTexture(GL_TEXTURE1);glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture1);glGetIntegerv(GL_SAMPLER_BINDING,&sampler1);glActiveTexture(GL_TEXTURE0);}
    ~State(){glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,texture1);glBindSampler(1,sampler1);glActiveTexture(GL_TEXTURE0);}
};
GLuint Shader(GLenum kind,const std::string& source){auto id=glCreateShader(kind);const auto* text=source.c_str();glShaderSource(id,1,&text,nullptr);glCompileShader(id);GLint ok=0;glGetShaderiv(id,GL_COMPILE_STATUS,&ok);if(!ok){glDeleteShader(id);return 0;}return id;}
std::size_t MipBytes(unsigned w,unsigned h){std::size_t bytes=0;for(;;){bytes+=std::size_t(w)*h*4;if(w==1&&h==1)return bytes;w=std::max(1u,w/2);h=std::max(1u,h/2);}}
}
struct TreeView::Impl {
    struct Part {m2::world::TreePart range;GLuint texture=0,shadow=0;bool leaves=false;};
    struct Mesh {GLuint vao=0,vertices=0,indices=0;V minimum{},maximum{};std::vector<Part> parts;m2::world::TreeGeometry pose;};
    struct Placement {m2::world::WorldObject object;V minimum{},maximum{};unsigned lod=0;bool hasLod=false;};
    GLuint program=0,instances=0,white=0;GLint camera=-1,diffuse=-1,shadow=-1,useShadow=-1,alpha=-1,leaves=-1,wind=-1;
    m2foggl::Uniforms fog;std::map<std::uint32_t,Mesh> meshes;std::map<std::string,GLuint> textures;
    std::vector<Placement> objects;TreeViewStats stats;V previousDirection{};m2::world::TreeWind windState;float probeScore=-1;
};
TreeView::TreeView():impl_(new Impl){}TreeView::~TreeView(){Destroy();}
bool TreeView::Ready()const{return impl_->program&&!impl_->objects.empty();}
const TreeViewStats& TreeView::Stats()const{return impl_->stats;}
void TreeView::Destroy(){auto& a=*impl_;if(eglGetCurrentContext()!=EGL_NO_CONTEXT){for(auto& [id,m]:a.meshes){glDeleteVertexArrays(1,&m.vao);glDeleteBuffers(1,&m.vertices);glDeleteBuffers(1,&m.indices);}for(auto& [name,t]:a.textures)glDeleteTextures(1,&t);glDeleteTextures(1,&a.white);glDeleteBuffers(1,&a.instances);glDeleteProgram(a.program);}a=Impl{};}
bool TreeView::Begin(std::string& error){
    Destroy();error.clear();if(eglGetCurrentContext()==EGL_NO_CONTEXT){error="No hay contexto para los árboles";return false;}State state;auto& a=*impl_;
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
bool TreeView::AddMesh(std::uint32_t id,const m2::world::TreeGeometry& data,const CharacterView::TextureReader& read,std::string& error){
    auto& a=*impl_;error.clear();if(!a.program||!id||a.meshes.count(id)||data.vertices.empty()||data.parts.empty()){error="Modelo de árbol incompatible";return false;}State state;
    try{
        const auto geometry=data.vertices.size()*sizeof(Vertex)+data.indices.size()*4;
        Need(a.stats.geometryBytes+a.stats.textureBytes+geometry<=GpuBudget&&a.stats.leafTableBytes+data.leafTables.size()*4<=4*1024*1024,"Árboles fuera de presupuesto");
        auto& mesh=a.meshes[id];mesh.minimum=data.minimum;mesh.maximum=data.maximum;
        mesh.pose.tableFloats=data.tableFloats;mesh.pose.pitchSamples=data.pitchSamples;mesh.pose.pitchStep=data.pitchStep;mesh.pose.leafScalar=data.leafScalar;mesh.pose.leafTables=data.leafTables;mesh.pose.levels=data.levels;
        const auto texture=[&](const std::string& name){
            if(name.empty())return a.white;auto it=a.textures.find(name);if(it!=a.textures.end())return it->second;
            std::vector<std::uint8_t> bytes;m2::assets::DecodedTexture image;
            if(!read||!read(name,bytes,error)||!m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,error,16u*1024u*1024u))throw std::runtime_error(error);
            const auto size=MipBytes(image.width,image.height);Need(image.width<=2048&&image.height<=2048&&a.stats.geometryBytes+a.stats.textureBytes+geometry+size<=GpuBudget,"Texturas de árboles fuera de presupuesto");
            GLuint t=0;glGenTextures(1,&t);a.textures[name]=t;glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);glBindTexture(GL_TEXTURE_2D,t);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,image.width,image.height,0,GL_RGBA,GL_UNSIGNED_BYTE,image.rgba.data());glGenerateMipmap(GL_TEXTURE_2D);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);a.stats.textureBytes+=size;++a.stats.textures;return t;
        };
        for(const auto& range:data.parts){bool leaf=false;for(unsigned i=range.first;i<range.first+range.count;++i)leaf|=data.vertices[data.indices[i]].leaf>=0;mesh.parts.push_back({range,texture(data.textures[range.texture]),range.shadow?texture(data.textures[2]):a.white,leaf});}
        std::vector<Vertex> vertices;vertices.reserve(data.vertices.size());for(const auto& v:data.vertices){Need(v.windMatrix<4&&std::isfinite(v.windWeight)&&v.windWeight>=0&&v.windWeight<=1,"Viento de árbol inválido");Vertex p{};std::copy(v.position.begin(),v.position.end(),p.position);std::copy(v.uv.begin(),v.uv.end(),p.uv);std::copy(v.shadowUv.begin(),v.shadowUv.end(),p.shadow);const auto c=v.color;p.color=((c>>16)&255)|(c&0xff00)|((c&255)<<16)|(c&0xff000000);p.leaf=float(v.leaf);p.windIndex=float(v.windMatrix);p.windWeight=v.windWeight;vertices.push_back(p);++a.stats.windVertices;if(v.windWeight>0)++a.stats.windWeightedVertices;const float score=v.windWeight*std::sqrt(v.position[0]*v.position[0]+v.position[1]*v.position[1]+v.position[2]*v.position[2]);if(score>a.probeScore){a.probeScore=score;a.stats.windProbeRest=v.position;a.stats.windProbeWeight=v.windWeight;a.stats.windProbeMatrix=v.windMatrix;}}
        glGenVertexArrays(1,&mesh.vao);glBindVertexArray(mesh.vao);glGenBuffers(1,&mesh.vertices);glBindBuffer(GL_ARRAY_BUFFER,mesh.vertices);glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STATIC_DRAW);
        for(unsigned i=0;i<8;++i)glEnableVertexAttribArray(i);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,uv)));glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,shadow)));glVertexAttribPointer(3,4,GL_UNSIGNED_BYTE,GL_TRUE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,color)));glVertexAttribPointer(4,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,leaf)));glVertexAttribPointer(6,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,windIndex)));glVertexAttribPointer(7,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,windWeight)));
        glBindBuffer(GL_ARRAY_BUFFER,a.instances);glVertexAttribPointer(5,3,GL_FLOAT,GL_FALSE,sizeof(V),nullptr);glVertexAttribDivisor(5,1);
        glGenBuffers(1,&mesh.indices);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,mesh.indices);glBufferData(GL_ELEMENT_ARRAY_BUFFER,data.indices.size()*4,data.indices.data(),GL_STATIC_DRAW);
        Need(glGetError()==GL_NO_ERROR,"Falló la carga de árboles en GPU");a.stats.geometryBytes+=geometry;a.stats.leafTableBytes+=data.leafTables.size()*4;++a.stats.models;return true;
    }catch(const std::exception& e){error=e.what();Destroy();return false;}
}
bool TreeView::SetObjects(const std::vector<m2::world::WorldObject>& objects,std::string& error){
    error.clear();auto& a=*impl_;std::vector<Impl::Placement> next;if(!a.program||objects.empty()||objects.size()>MaxInstances){error="Escena de árboles incompatible";return false;}
    for(const auto& o:objects){auto it=a.meshes.find(o.property);if(it==a.meshes.end()||o.rotation!=V{}){error="Árbol sin modelo o con rotación ajena al original";return false;}Impl::Placement p;p.object=o;if(!m2::world::WorldObjectBounds(o,it->second.minimum,it->second.maximum,p.minimum,p.maximum)){error="Límites de árbol inválidos";return false;}next.push_back(p);}
    a.objects=std::move(next);a.stats.placements=a.objects.size();return true;
}
bool TreeView::Draw(const std::array<float,16>& camera,const m2::world::TerrainScene::CellMap& cells,int width,int height,const m2::world::FogEnvironment& fog,const V& eye,float time){
    auto& a=*impl_;a.stats.visible=a.stats.cellCulls=a.stats.frustumCulls=0;a.stats.drawnIndices=0;a.stats.lodInstances.fill(0);a.stats.lodIndices.fill(0);if(!Ready()||width<=0||height<=0||a.wind<0||!m2::world::ValidFog(fog))return false;
    for(float f:camera)if(!std::isfinite(f))return false;
    if(!a.windState.Update(time,WindStrength))return false;++a.stats.windUpdates;if(a.stats.windMatrices!=a.windState.Matrices())++a.stats.windChanges;a.stats.windMatrices=a.windState.Matrices();a.stats.windTime=time;a.stats.windProbeCurrent=m2::world::TreeWindPosition(a.stats.windProbeRest,a.stats.windProbeMatrix,a.stats.windProbeWeight,a.stats.windMatrices);
    V direction{camera[3],camera[7],camera[11]};if(direction!=a.previousDirection){++a.stats.poseChanges;a.previousDirection=direction;}
    std::map<std::pair<std::uint32_t,unsigned>,std::vector<V>> groups;
    for(auto& p:a.objects){
        if(!cells.count({p.object.cellX,p.object.cellY})){++a.stats.cellCulls;continue;}m2::world::ActorPickCandidate b;b.id=p.object.property;b.minimum=p.minimum;b.maximum=p.maximum;if(!m2::world::ActorIntersectsFrustum(camera,b)){++a.stats.frustumCulls;continue;}
        unsigned lod=0;const auto& mesh=a.meshes.at(p.object.property);if(!m2::world::TreeLodLevel(mesh.pose,eye,p.object.position,lod)||lod>=TreeViewStats::MaxLods)return false;
        if(p.hasLod&&p.lod!=lod)++a.stats.lodChanges;p.lod=lod;p.hasLod=true;groups[{p.object.property,lod}].push_back(p.object.position);++a.stats.visible;++a.stats.lodInstances[lod];++a.stats.lodInstanceTotals[lod];
    }
    State state;glViewport(0,0,width,height);glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_RASTERIZER_DISCARD);glDisable(GL_POLYGON_OFFSET_FILL);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);glDepthRangef(0,1);
    glUseProgram(a.program);glUniformMatrix4fv(a.camera,1,GL_FALSE,camera.data());glUniformMatrix4fv(a.wind,4,GL_FALSE,a.stats.windMatrices[0].data());a.fog.Bind(fog);glUniform1i(a.diffuse,0);glUniform1i(a.shadow,1);glBindSampler(0,0);glBindSampler(1,0);
    std::vector<std::array<float,4>> offsets;
    for(const auto& [key,positions]:groups){const auto& [id,lod]=key;const auto& mesh=a.meshes.at(id);if(!m2::world::TreeLeafOffsets(mesh.pose,direction,offsets,lod))return false;glUniform4fv(a.leaves,GLsizei(offsets.size()),offsets.empty()?nullptr:offsets.front().data());glBindVertexArray(mesh.vao);glBindBuffer(GL_ARRAY_BUFFER,a.instances);glBufferSubData(GL_ARRAY_BUFFER,0,positions.size()*sizeof(V),positions.data());
        const auto& level=mesh.pose.levels[lod];for(unsigned part=level.firstPart;part<level.firstPart+level.partCount;++part){const auto& p=mesh.parts[part];glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,p.texture);glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,p.shadow);glUniform1i(a.useShadow,p.range.shadow);glUniform1f(a.alpha,p.range.alpha/255.f);glDrawElementsInstanced(GL_TRIANGLES,GLsizei(p.range.count),GL_UNSIGNED_INT,reinterpret_cast<void*>(std::size_t(p.range.first)*4),GLsizei(positions.size()));++a.stats.draws;++a.stats.fogDraws;a.stats.instances+=positions.size();const auto indices=std::uint64_t(p.range.count)*positions.size();a.stats.drawnIndices+=indices;a.stats.lodIndices[lod]+=indices;if(p.leaves)++a.stats.leafDraws;if(p.range.shadow)++a.stats.shadowDraws;}
    }
    ++a.stats.frames;return glGetError()==GL_NO_ERROR;
}
