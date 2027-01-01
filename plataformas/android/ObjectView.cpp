#include "ObjectView.h"
#include "SceneViewKey.h"
#include "ObjectInstancePlan.h"
#include "EffectGlState.h"
#include "FogShader.h"
#include "EnvironmentLightShader.h"
#include <m2/world/ActorPicking.h>
#include <m2/world/ObjectOcclusion.h>
#include <m2/assets/TextureDecoder.h>
#include <EGL/egl.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <stdexcept>
namespace {
using Matrix=m2::world::ObjectMatrix;
using Vertex=ObjectView::PreparedMesh::Vertex;
constexpr unsigned MaxInstances=m2mapgl::ObjectInstancePlan::Capacity,MaxOccluders=16,MaxQueriesPerFrame=16;
constexpr std::size_t InstanceBytes=MaxInstances*sizeof(Matrix);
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
void Need(bool b,const char* message){if(!b)throw std::runtime_error(message);}

}
struct ObjectView::Impl {
    struct Material {unsigned first=0,count=0;GLuint texture=0;bool blend=false;};
    struct Mesh {GLuint vao=0,vertices=0,indices=0;std::vector<Material> materials;unsigned instanceFirst=0;};
    GLuint program=0,instances=0,dynamicTexture=0,queryVao=0,queryVertices=0,queryIndices=0;GLint camera=-1,diffuse=-1,alpha=-1,dynamicSampler=-1,dynamicTransform=-1,dynamicEnabled=-1;
    Matrix dynamicMatrix{};m2foggl::Uniforms fog;m2lightgl::Uniforms lighting;
    m2::world::TerrainShadowLight light;bool lightingReady=false;struct Candidate {std::size_t index;float depth;bool opaque;bool hidden=false;};
    m2mapgl::ObjectInstancePlan plan;
    std::vector<Matrix> matrices;
    bool batchesDirty=true,searchQueries=true;
    GLuint queryProgram=0;
    GLint queryCamera=-1,queryBox=-1;
    m2mapgl::SceneViewKey view,queryWindow;
    std::vector<Candidate> candidates,transparent;
    std::vector<bool> eligible,occluder;
    unsigned cellCulls=0,frustumCulls=0;
    std::map<std::uint32_t,Mesh> meshes;std::map<std::string,GLuint> textures;std::vector<Placement> objects;ObjectViewStats stats;
    m2::world::ObjectOcclusion occlusion;
    Matrix lastOpaqueCamera{};
    bool haveOpaqueCamera=false;
    m2mapgl::TextureCursor textureUpload;
    m2mapgl::MeshCursor meshUpload;
    EGLContext context=EGL_NO_CONTEXT;
    EGLDisplay display=EGL_NO_DISPLAY;
    bool OwnsContext()const{
        return context!=EGL_NO_CONTEXT&&context==eglGetCurrentContext()&&display==eglGetCurrentDisplay();
    }
};
ObjectView::ObjectView():impl_(new Impl){}ObjectView::~ObjectView(){Destroy();}
std::size_t ObjectView::PreparedMesh::GeometryBytes()const{
    return vertices.size()*sizeof(Vertex)+indices.size()*sizeof(std::uint32_t);
}
bool ObjectView::PrepareMesh(std::uint32_t property,m2::model::ModelData&& data,std::vector<bool>&& blend,
    const CharacterView::TextureReader& read,CharacterView::DecodedTextures& images,std::size_t& gpuBytes,
    PreparedMesh& output,std::string& error,const std::atomic_bool* cancelled){
    error.clear();
    try{
        Need(property&&blend.size()==data.materials.size()&&data.frameCount==2&&data.vertexCount>=3&&
             data.poses.size()==std::size_t(data.vertexCount)*2&&data.texCoords.size()==data.vertexCount,
             "Modelo estático incompatible");
        const auto charge=[&](std::size_t bytes){
            Need(gpuBytes<=GpuBudget&&bytes<=GpuBudget-gpuBytes,"Los edificios exceden el presupuesto GPU");
            gpuBytes+=bytes;
        };
        charge(std::size_t(data.vertexCount)*sizeof(Vertex)+data.indices.size()*sizeof(std::uint32_t));
        for(const auto& material:data.materials){
            if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
            Need(material.firstIndex<=data.indices.size()&&material.indexCount<=data.indices.size()-material.firstIndex,
                 "Material de edificio fuera de límites");
            if(images.count(material.texture))continue;
            m2::assets::DecodedTexture image;
            std::vector<std::uint8_t> bytes;
            if(material.texture.empty())image={1,1,{255,255,255,255}};
            else if(!read||!read(material.texture,bytes,error)||
                    !m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,error,16u*1024u*1024u,cancelled))return false;
            Need(image.width>0&&image.height>0&&image.width<=2048&&image.height<=2048,"Textura de edificio incompatible");
            charge(m2mapgl::MipBytes(image.width,image.height));
            images.emplace(material.texture,std::move(image));
        }
        PreparedMesh mesh;
        mesh.property=property;
        mesh.minimum={data.minX,data.minY,data.minZ};
        mesh.maximum={data.maxX,data.maxY,data.maxZ};
        mesh.vertices.reserve(data.vertexCount);
        for(unsigned i=0;i<data.vertexCount;++i){
            if((i&1023u)==0&&cancelled&&cancelled->load(std::memory_order_relaxed))return false;
            const auto& p=data.poses[i];
            const auto& uv=data.texCoords[i];
            mesh.vertices.push_back({p.x,p.y,p.z,p.nx,p.ny,p.nz,uv.u,uv.v});
        }
        mesh.indices=std::move(data.indices);
        mesh.materials=std::move(data.materials);
        mesh.blend=std::move(blend);
        output=std::move(mesh);
        return true;
    }catch(const std::exception& cause){error=cause.what();return false;}
}
void ObjectView::Destroy(){auto& a=*impl_;if(a.OwnsContext()){
    for(auto& row:a.meshes){auto& m=row.second;if(m.vao)glDeleteVertexArrays(1,&m.vao);if(m.vertices)glDeleteBuffers(1,&m.vertices);if(m.indices)glDeleteBuffers(1,&m.indices);}
    for(auto& p:a.objects)if(p.query)glDeleteQueries(1,&p.query);
    for(const auto& row:a.textures)if(row.second)glDeleteTextures(1,&row.second);if(a.program)glDeleteProgram(a.program);if(a.instances)glDeleteBuffers(1,&a.instances);
    if(a.queryProgram)glDeleteProgram(a.queryProgram);
    if(a.queryVao)glDeleteVertexArrays(1,&a.queryVao);if(a.queryVertices)glDeleteBuffers(1,&a.queryVertices);if(a.queryIndices)glDeleteBuffers(1,&a.queryIndices);
}a=Impl{};}
const ObjectViewStats& ObjectView::Stats()const{return impl_->stats;}
bool ObjectView::Ready()const{return impl_->program&&!impl_->objects.empty();}
bool ObjectView::SetLighting(const m2::world::TerrainShadowLight& light){if(!m2::world::ValidTerrainShadow(light))return false;impl_->light=light;impl_->lightingReady=true;return true;}
bool ObjectView::Begin(std::string& error){
    Destroy();error.clear();if(eglGetCurrentContext()==EGL_NO_CONTEXT){error="No hay contexto para los edificios";return false;}State state;auto& a=*impl_;
    a.context=eglGetCurrentContext();a.display=eglGetCurrentDisplay();
    const std::string vs=std::string("#version 300 es\n")+m2foggl::Vertex+m2lightgl::Vertex+R"(
layout(location=0) in vec3 position;layout(location=1) in vec3 normal;layout(location=2) in vec2 uv;
layout(location=3) in mat4 model;uniform mat4 camera;uniform mat4 dynamicMatrix;
out vec2 textureUV;out vec2 dynamicUV;out vec3 light;
void main(){vec4 world=model*vec4(position,1.0);gl_Position=camera*world;fogVisibility=FogVisibility(gl_Position.w);textureUV=uv;dynamicUV=(dynamicMatrix*world).xy;
vec3 n=normalize(mat3(model)*normal);light=OriginalDirectionalLight(n);}
)",fs=std::string("#version 300 es\nprecision highp float;\n")+m2foggl::Fragment+R"(
uniform sampler2D diffuse;uniform sampler2D dynamicShadow;uniform bool dynamicEnabled;uniform int transparent;
in vec2 textureUV;in vec2 dynamicUV;in vec3 light;out vec4 result;
void main(){vec4 texel=texture(diffuse,textureUV);if(transparent!=0&&texel.a<=0.0)discard;vec3 base=texel.rgb*light;
// PC uses a second receiver pass with white fog and multiplicative blending.
// Keep the same result in this pass: no darkening where white fog is opaque.
if(dynamicEnabled)base*=mix(vec3(1.0),texture(dynamicShadow,dynamicUV).rgb,clamp(fogVisibility,0.0,1.0));
result=vec4(ApplyFog(base),transparent!=0?texel.a:1.0);}
)";
    auto v=Shader(GL_VERTEX_SHADER,vs),f=Shader(GL_FRAGMENT_SHADER,fs);
    if(!v||!f){if(v)glDeleteShader(v);if(f)glDeleteShader(f);error="No se pudo compilar el shader de edificios";return false;}
    a.program=glCreateProgram();glAttachShader(a.program,v);glAttachShader(a.program,f);glLinkProgram(a.program);glDeleteShader(v);glDeleteShader(f);GLint ok=0;glGetProgramiv(a.program,GL_LINK_STATUS,&ok);
    if(!ok){Destroy();error="No se pudo enlazar el shader de edificios";return false;}
    a.camera=glGetUniformLocation(a.program,"camera");a.diffuse=glGetUniformLocation(a.program,"diffuse");a.alpha=glGetUniformLocation(a.program,"transparent");a.fog.Find(a.program);a.lighting.Find(a.program);
    a.dynamicSampler=glGetUniformLocation(a.program,"dynamicShadow");a.dynamicTransform=glGetUniformLocation(a.program,"dynamicMatrix");a.dynamicEnabled=glGetUniformLocation(a.program,"dynamicEnabled");
    // A depth-only program lets queries run without touching the instance data
    // or sampling diffuse and shadow textures.
    v=Shader(GL_VERTEX_SHADER,R"(#version 300 es
layout(location=0) in vec3 position;
uniform mat4 camera;
uniform mat4 box;
void main(){gl_Position=camera*(box*vec4(position,1.0));}
)");
    f=Shader(GL_FRAGMENT_SHADER,R"(#version 300 es
precision mediump float;
out vec4 color;
void main(){color=vec4(0.0);}
)");
    if(v&&f){
        a.queryProgram=glCreateProgram();
        glAttachShader(a.queryProgram,v);
        glAttachShader(a.queryProgram,f);
        glLinkProgram(a.queryProgram);
    }
    if(v)glDeleteShader(v);
    if(f)glDeleteShader(f);
    ok=0;
    if(a.queryProgram)glGetProgramiv(a.queryProgram,GL_LINK_STATUS,&ok);
    if(!ok){Destroy();error="No se pudo iniciar la prueba de profundidad";return false;}
    a.queryCamera=glGetUniformLocation(a.queryProgram,"camera");
    a.queryBox=glGetUniformLocation(a.queryProgram,"box");
    glGenBuffers(1,&a.instances);glBindBuffer(GL_ARRAY_BUFFER,a.instances);glBufferData(GL_ARRAY_BUFFER,InstanceBytes,nullptr,GL_DYNAMIC_DRAW);a.stats.geometryBytes=InstanceBytes;
    const Vertex cube[]={
        {0,0,0,0,0,1,0,0},{1,0,0,0,0,1,0,0},{0,1,0,0,0,1,0,0},{1,1,0,0,0,1,0,0},
        {0,0,1,0,0,1,0,0},{1,0,1,0,0,1,0,0},{0,1,1,0,0,1,0,0},{1,1,1,0,0,1,0,0}};
    const std::uint32_t cubeIndices[]={0,2,3,0,3,1,4,5,7,4,7,6,0,1,5,0,5,4,2,6,7,2,7,3,0,4,6,0,6,2,1,3,7,1,7,5};
    glGenVertexArrays(1,&a.queryVao);glBindVertexArray(a.queryVao);
    glGenBuffers(1,&a.queryVertices);glBindBuffer(GL_ARRAY_BUFFER,a.queryVertices);glBufferData(GL_ARRAY_BUFFER,sizeof(cube),cube,GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);
    glGenBuffers(1,&a.queryIndices);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,a.queryIndices);glBufferData(GL_ELEMENT_ARRAY_BUFFER,sizeof(cubeIndices),cubeIndices,GL_STATIC_DRAW);
    a.stats.geometryBytes+=sizeof(cube)+sizeof(cubeIndices);if(glGetError()!=GL_NO_ERROR){Destroy();error="No se pudo preparar la oclusión de edificios";return false;}return true;
}
m2mapgl::Progress ObjectView::StepTextures(CharacterView::DecodedTextures& images,m2mapgl::TransferBudget& budget,std::string& error){
    auto& a=*impl_;
    if(!a.OwnsContext()||!a.program){
        error="No hay contexto para las texturas del mapa";
        return m2mapgl::Progress::Failed;
    }
    return a.textureUpload.Step(images,a.textures,a.stats,GpuBudget,budget,error);
}
m2mapgl::Progress ObjectView::StepMesh(const PreparedMesh& data,m2mapgl::TransferBudget& budget,std::string& error){
    using m2mapgl::Progress;
    auto& a=*impl_;
    error.clear();
    if(!a.OwnsContext()||!a.program||!data.property||
       (a.meshUpload.property&&a.meshUpload.property!=data.property)){
        error="Modelo estático incompatible";
        return Progress::Failed;
    }
    m2mapgl::MeshBindings state;
    try{
        const auto geometry=data.GeometryBytes();
        if(!a.meshUpload.property){
            Need(!a.meshes.count(data.property)&&a.meshes.size()<512&&
                 data.blend.size()==data.materials.size()&&data.vertices.size()>=3,"Modelo estático incompatible");
            Need(a.stats.geometryBytes+a.stats.textureBytes+geometry<=GpuBudget,"Los edificios exceden el presupuesto GPU");
            auto& out=a.meshes[data.property];
            for(unsigned i=0;i<data.materials.size();++i){
                const auto& material=data.materials[i];
                Need(material.firstIndex<=data.indices.size()&&material.indexCount<=data.indices.size()-material.firstIndex,
                     "Material de edificio fuera de límites");
                const auto texture=a.textures.find(material.texture);
                Need(texture!=a.textures.end(),"Falta textura preparada de edificio");
                out.materials.push_back({material.firstIndex,material.indexCount,texture->second,data.blend[i]});
            }
            glGenVertexArrays(1,&out.vao);glBindVertexArray(out.vao);glGenBuffers(1,&out.vertices);glBindBuffer(GL_ARRAY_BUFFER,out.vertices);glBufferData(GL_ARRAY_BUFFER,data.vertices.size()*sizeof(Vertex),nullptr,GL_STATIC_DRAW);
            for(unsigned i=0;i<3;++i)glEnableVertexAttribArray(i);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,nx)));glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,u)));
            glBindBuffer(GL_ARRAY_BUFFER,a.instances);for(unsigned i=0;i<4;++i){glEnableVertexAttribArray(3+i);glVertexAttribPointer(3+i,4,GL_FLOAT,GL_FALSE,sizeof(Matrix),reinterpret_cast<void*>(i*4*sizeof(float)));glVertexAttribDivisor(3+i,1);}
            glGenBuffers(1,&out.indices);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,out.indices);glBufferData(GL_ELEMENT_ARRAY_BUFFER,data.indices.size()*4,nullptr,GL_STATIC_DRAW);
            Need(out.vao&&out.vertices&&out.indices&&glGetError()==GL_NO_ERROR,"No se pudo reservar la geometría del edificio");
            a.meshUpload.property=data.property;
        }
        const auto& out=a.meshes.at(data.property);
        const auto vertexBytes=data.vertices.size()*sizeof(Vertex);
        const auto indexBytes=data.indices.size()*sizeof(std::uint32_t);
        m2mapgl::StepBuffer(out.vertices,data.vertices.data(),vertexBytes,a.meshUpload.vertexBytes,budget);
        m2mapgl::StepBuffer(out.indices,data.indices.data(),indexBytes,a.meshUpload.indexBytes,budget);
        Need(glGetError()==GL_NO_ERROR,"Falló la carga de edificios en GPU");
        if(a.meshUpload.vertexBytes!=vertexBytes||a.meshUpload.indexBytes!=indexBytes)return Progress::Pending;
        a.meshUpload={};
        a.stats.geometryBytes+=geometry;
        ++a.stats.models;
        return Progress::Complete;
    }catch(const std::exception& cause){
        error=cause.what();
        Destroy();
        return Progress::Failed;
    }
}
bool ObjectView::PreparePlacements(const std::vector<m2::world::WorldObject>& objects,const std::vector<PreparedMesh>& meshes,
                               std::vector<Placement>& placements,std::string& error,const std::atomic_bool* cancelled){
    if(objects.empty()||objects.size()>MaxInstances){
        error="Escena de objetos incompatible";
        return false;
    }
    std::map<std::uint32_t,const PreparedMesh*> models;
    for(const auto& model:meshes)models.emplace(model.property,&model);
    placements.reserve(objects.size());
    for(const auto& object:objects){
        if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
        const auto found=models.find(object.property);
        if(found==models.end()){
            error="Objeto sin modelo original";
            return false;
        }
        const auto& model=*found->second;
        Placement placement{};
        placement.object=object;
        if(!m2::world::WorldObjectBounds(object,model.minimum,model.maximum,placement.minimum,placement.maximum)){
            error="Límites de objetos inválidos";
            return false;
        }
        placement.matrix=m2::world::WorldObjectMatrix(object);
        placements.push_back(placement);
    }
    return true;
}
bool ObjectView::PublishPlacements(std::vector<Placement>&& placements,std::string& error){
    auto& a=*impl_;
    if(!a.OwnsContext()||!a.program||placements.empty()||a.meshUpload.property){
        error="Escena de objetos incompleta";
        return false;
    }
    for(auto& p:a.objects)if(p.query)glDeleteQueries(1,&p.query);
    a.occlusion.Reset(placements.size());
    a.view={};a.queryWindow={};a.haveOpaqueCamera=false;
    a.batchesDirty=true;a.searchQueries=true;
    a.objects=std::move(placements);
    a.stats.placements=a.objects.size();
    return true;
}
void ObjectView::SetDynamicShadow(std::uint32_t texture,const std::array<float,16>& matrix){
    if(std::all_of(matrix.begin(),matrix.end(),[](float f){return std::isfinite(f);})){impl_->dynamicTexture=texture;impl_->dynamicMatrix=matrix;}
}
bool ObjectView::Draw(const Matrix& camera,const m2::world::TerrainScene::CellMap& cells,int width,int height,const m2::world::FogEnvironment& fog,bool transparentOnly,const m2fxgl::State* entry){
    auto& a=*impl_;if(!transparentOnly)a.stats.visible=a.stats.cellCulls=a.stats.frustumCulls=a.stats.occlusionCulls=a.stats.occluders=0;
    if(!Ready()||!a.lightingReady||width<=0||height<=0||!m2::world::ValidFog(fog))return false;
    for(float f:camera)if(!std::isfinite(f))return false;
    const auto view=m2mapgl::SceneViewKey::Make(camera,cells,width,height);
    if(!transparentOnly){
        if(!a.queryWindow.SameWindow(view)){
            for(auto& p:a.objects)if(p.query){glDeleteQueries(1,&p.query);p.query=0;}
            a.occlusion.Reset(a.objects.size());a.haveOpaqueCamera=false;a.queryWindow=view;
            a.batchesDirty=true;a.searchQueries=true;
        }
        for(std::size_t i=0;i<a.objects.size();++i){auto& p=a.objects[i];if(!p.query||!a.occlusion.Waiting(i))continue;GLuint available=0;
            glGetQueryObjectuiv(p.query,GL_QUERY_RESULT_AVAILABLE,&available);
            if(available){GLuint samples=0;glGetQueryObjectuiv(p.query,GL_QUERY_RESULT,&samples);a.occlusion.Complete(i,samples!=0);a.searchQueries=true;}
        }
    }
    // Both passes share the same frustum and sort order. Occlusion results
    // remain live and must be evaluated separately on every opaque pass.
    auto& candidates=a.candidates;
    auto& transparent=a.transparent;
    auto& eligible=a.eligible;
    auto& occluder=a.occluder;
    if(!a.view.Matches(view)){
        ++a.stats.visibilityBuilds;
        a.cellCulls=a.frustumCulls=0;
        candidates.clear();transparent.clear();
        eligible.assign(a.objects.size(),false);
        occluder.assign(a.objects.size(),false);
        for(std::size_t index=0;index<a.objects.size();++index){
            const auto& p=a.objects[index];
            if(!cells.count({p.object.cellX,p.object.cellY})){++a.cellCulls;continue;}
            m2::world::ActorPickCandidate bounds;
            bounds.id=p.object.property;bounds.minimum=p.minimum;bounds.maximum=p.maximum;
            if(!m2::world::ActorIntersectsFrustum(camera,bounds)){++a.frustumCulls;continue;}
            const auto& materials=a.meshes.at(p.object.property).materials;
            const bool blended=std::any_of(materials.begin(),materials.end(),[](const auto& m){return m.blend;});
            const auto& xyz=p.object.position;
            const float depth=camera[3]*xyz[0]+camera[7]*xyz[1]+camera[11]*xyz[2]+camera[15];
            candidates.push_back({index,depth,!blended});
            eligible[index]=!blended;
            if(blended)transparent.push_back(candidates.back());
        }
        std::stable_sort(candidates.begin(),candidates.end(),[](const auto& x,const auto& y){return x.depth<y.depth;});
        std::stable_sort(transparent.begin(),transparent.end(),[](const auto& x,const auto& y){return x.depth>y.depth;});
        unsigned selected=0;
        for(const auto& candidate:candidates)if(candidate.opaque&&candidate.depth>1){
            occluder[candidate.index]=true;
            if(++selected==MaxOccluders)break;
        }
        a.view=view;
        a.batchesDirty=true;a.searchQueries=true;
    }else ++a.stats.visibilityHits;
    if(transparentOnly&&transparent.empty())return true;
    if(!transparentOnly){
        a.stats.cellCulls=a.cellCulls;
        a.stats.frustumCulls=a.frustumCulls;
    }
    // Only query completion can change visibility without moving the camera.
    // Test the current results before reusing grouped matrices.
    if(!transparentOnly)for(auto& candidate:candidates){
        const bool blocker=occluder[candidate.index];
        const bool hidden=!blocker&&a.occlusion.Occluded(candidate.index,camera);
        if(candidate.hidden!=hidden){
            candidate.hidden=hidden;
            a.batchesDirty=true;
        }
        if(hidden){++a.stats.occlusionCulls;continue;}
        ++a.stats.visible;
        if(blocker)++a.stats.occluders;
    }
    auto& plan=a.plan;
    if(a.batchesDirty){
        plan.entries.clear();
        for(const auto& candidate:candidates){
            if(candidate.hidden)continue;
            const auto& p=a.objects[candidate.index];
            plan.entries.push_back({unsigned(candidate.index),p.object.property,occluder[candidate.index]});
        }
        if(!plan.Build(unsigned(a.objects.size())))return false;
        a.matrices.clear();
        a.matrices.reserve(plan.entries.size());
        for(const auto& item:plan.entries)a.matrices.push_back(a.objects[item.index].matrix);
    }
    State state(entry);glViewport(0,0,width,height);glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_RASTERIZER_DISCARD);glDisable(GL_POLYGON_OFFSET_FILL);glDisable(GL_CULL_FACE);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);glDepthRangef(0,1);glDisable(GL_BLEND);
    glUseProgram(a.program);glUniformMatrix4fv(a.camera,1,GL_FALSE,camera.data());a.fog.Bind(fog);a.lighting.Bind(a.light);glUniform1i(a.diffuse,0);glBindSampler(0,0);glBindBuffer(GL_ARRAY_BUFFER,a.instances);
    glUniform1i(a.dynamicSampler,1);glUniform1i(a.dynamicEnabled,a.dynamicTexture!=0);glUniformMatrix4fv(a.dynamicTransform,1,GL_FALSE,a.dynamicMatrix.data());
    glActiveTexture(GL_TEXTURE1);glBindSampler(1,0);glBindTexture(GL_TEXTURE_2D,a.dynamicTexture);glActiveTexture(GL_TEXTURE0);
    if(a.batchesDirty){
        if(!a.matrices.empty()){
            glBufferSubData(GL_ARRAY_BUFFER,0,a.matrices.size()*sizeof(Matrix),a.matrices.data());
            if(glGetError()!=GL_NO_ERROR)return false;
            ++a.stats.instanceUploads;
        }
        a.batchesDirty=false;
        ++a.stats.batchBuilds;
    }
    auto draw=[&](Impl::Mesh& mesh,unsigned first,unsigned count,bool blended){
        glBindVertexArray(mesh.vao);
        if(mesh.instanceFirst!=first){
            for(unsigned column=0;column<4;++column){
                const auto offset=first*sizeof(Matrix)+column*4*sizeof(float);
                glVertexAttribPointer(3+column,4,GL_FLOAT,GL_FALSE,sizeof(Matrix),reinterpret_cast<void*>(offset));
            }
            mesh.instanceFirst=first;
        }
        glUniform1i(a.alpha,blended?1:0);
        ++a.stats.instanceBatches;
        for(const auto& material:mesh.materials)if(material.blend==blended){
            glBindTexture(GL_TEXTURE_2D,material.texture);
            glDrawElementsInstanced(GL_TRIANGLES,material.count,GL_UNSIGNED_INT,
                                    reinterpret_cast<void*>(std::size_t(material.first)*4),count);
            ++a.stats.draws;++a.stats.lightingDraws;
            if(a.dynamicTexture)++a.stats.dynamicShadowDraws;
            if(fog.mode!=m2::world::FogMode::Disabled)++a.stats.fogDraws;
        }
    };
    if(!transparentOnly){
        for(const auto& row:plan.occluders)draw(a.meshes.at(row.property),row.first,row.count,false);
        // A query can only cull for an identical view on a later frame.
        // During camera motion draw conservatively and avoid GPU round trips.
        const bool stable=a.haveOpaqueCamera&&a.lastOpaqueCamera==camera;
        a.lastOpaqueCamera=camera;
        a.haveOpaqueCamera=true;
        const auto requests=stable&&a.searchQueries?a.occlusion.Requests(camera,eligible,occluder,MaxQueriesPerFrame)
                                  :std::vector<unsigned>{};
        if(stable&&a.searchQueries){
            ++a.stats.queryScans;
            a.searchQueries=!requests.empty();
        }
        if(!requests.empty()){
            glUseProgram(a.queryProgram);
            glUniformMatrix4fv(a.queryCamera,1,GL_FALSE,camera.data());
            glBindVertexArray(a.queryVao);
            glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);glDepthMask(GL_FALSE);glDepthFunc(GL_LEQUAL);
            for(unsigned index:requests){auto& p=a.objects[index];if(!p.query)glGenQueries(1,&p.query);if(!p.query||!a.occlusion.Submitted(index,camera))continue;
                const Matrix box={p.maximum[0]-p.minimum[0],0,0,0,0,p.maximum[1]-p.minimum[1],0,0,0,0,p.maximum[2]-p.minimum[2],0,p.minimum[0],p.minimum[1],p.minimum[2],1};
                glUniformMatrix4fv(a.queryBox,1,GL_FALSE,box.data());glBeginQuery(GL_ANY_SAMPLES_PASSED,p.query);
                glDrawElements(GL_TRIANGLES,36,GL_UNSIGNED_INT,nullptr);glEndQuery(GL_ANY_SAMPLES_PASSED);
                ++a.stats.occlusionQueries;++a.stats.occlusionQueryDraws;
            }
            glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glDepthMask(GL_TRUE);
            glUseProgram(a.program);
        }
        for(const auto& row:plan.remaining)draw(a.meshes.at(row.property),row.first,row.count,false);
        ++a.stats.frames;a.stats.instances+=a.stats.visible;return true;
    }
    glEnable(GL_BLEND);glBlendEquationSeparate(GL_FUNC_ADD,GL_FUNC_ADD);glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    for(const auto& candidate:transparent){
        const auto& p=a.objects[candidate.index];
        const auto slot=plan.slots[candidate.index];
        if(slot>=plan.entries.size())return false;
        draw(a.meshes.at(p.object.property),slot,1,true);
    }
    return true;
}
