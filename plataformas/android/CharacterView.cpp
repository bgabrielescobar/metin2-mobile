#include "CharacterView.h"
#include <m2/model/GpuPose.h>
#include "DynamicShadowView.h"
#include "EffectGlState.h"
#include <m2/assets/TextureDecoder.h>
#include <m2/model/AttachmentPose.h>
#include <m2/model/BowLocomotion.h>
#include "FogShader.h"
#include "EnvironmentLightShader.h"
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <cstddef>
#include <limits>
#include <map>
#include <optional>
#include <stdexcept>
#include <utility>

namespace {
void Enabled(GLenum state,GLboolean value){if(value)glEnable(state);else glDisable(state);}
// d3dlite caches GL state. Each scope restores the state its operation writes.
struct ArrayBufferBinding {
    GLint buffer=0;
    explicit ArrayBufferBinding(bool world=false){if(!world)glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&buffer);}
    ~ArrayBufferBinding(){glBindBuffer(GL_ARRAY_BUFFER,buffer);}
};
struct VertexBindings {
    ArrayBufferBinding array;
    GLint vao=0;
    explicit VertexBindings(bool world=false):array(world){if(!world)glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);}
    ~VertexBindings(){glBindVertexArray(vao);} // The VAO also restores its index buffer.
};
struct TextureUnitZeroBinding {
    GLint active=0,texture=0,sampler=0;
    explicit TextureUnitZeroBinding(bool world=false){
        if(world){active=GL_TEXTURE0;return;}
        glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture);
        glGetIntegerv(GL_SAMPLER_BINDING,&sampler);
    }
    ~TextureUnitZeroBinding(){
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D,texture);
        glBindSampler(0,sampler);
        glActiveTexture(active);
    }
};
void SetCharacterTextureSampling(){
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
}
GLuint Shader(GLenum type,const char* source,std::string& error){
    const auto shader=glCreateShader(type);if(!shader){error="No se pudo reservar el shader del personaje.";return 0;}
    glShaderSource(shader,1,&source,nullptr);glCompileShader(shader);GLint okay=0;glGetShaderiv(shader,GL_COMPILE_STATUS,&okay);
    if(!okay){std::array<char,1024> log{};glGetShaderInfoLog(shader,log.size(),nullptr,log.data());error="Shader del personaje: "+std::string(log.data());glDeleteShader(shader);return 0;}return shader;
}
std::array<float,16> ModelMatrix(const std::array<float,3>& position,float angle){
    const float radians=angle*3.141592654f/180.f,c=std::cos(radians),s=std::sin(radians);
    return {c,s,0,0,-s,c,0,0,0,0,1,0,position[0],position[1],position[2],1};
}
}
CharacterView::DrawPass::DrawPass(int width,int height,const m2fxgl::State* entry){
    if(width<=0||height<=0||eglGetCurrentContext()==EGL_NO_CONTEXT)return;
    width_=width;
    height_=height;
    if(entry){
        program_=entry->program;vao_=entry->vao;array_=entry->array;
        activeTexture_=entry->active;texture_=entry->texture;sampler_=entry->sampler;
        std::copy_n(entry->viewport,4,viewport_);
        std::copy_n(entry->colorMask,4,colorMask_);
        std::copy_n(entry->depthRange,2,depthRange_);
        depthFunction_=entry->depthFunction;depthMask_=entry->depthMask;
        depth_=entry->depth;blend_=entry->blend;cull_=entry->cull;
        scissor_=entry->scissorTest;stencil_=entry->stencil;
        discard_=entry->discard;offset_=entry->offset;
        glActiveTexture(GL_TEXTURE0);
    }else{
        glGetIntegerv(GL_CURRENT_PROGRAM,&program_);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao_);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&array_);
        glGetIntegerv(GL_ACTIVE_TEXTURE,&activeTexture_);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture_);
        glGetIntegerv(GL_SAMPLER_BINDING,&sampler_);
        glGetIntegerv(GL_VIEWPORT,viewport_);
        glGetIntegerv(GL_DEPTH_FUNC,&depthFunction_);
        glGetBooleanv(GL_DEPTH_WRITEMASK,&depthMask_);
        glGetBooleanv(GL_COLOR_WRITEMASK,colorMask_);
        glGetFloatv(GL_DEPTH_RANGE,depthRange_);
        depth_=glIsEnabled(GL_DEPTH_TEST);
        blend_=glIsEnabled(GL_BLEND);
        cull_=glIsEnabled(GL_CULL_FACE);
        scissor_=glIsEnabled(GL_SCISSOR_TEST);
        stencil_=glIsEnabled(GL_STENCIL_TEST);
        discard_=glIsEnabled(GL_RASTERIZER_DISCARD);
        offset_=glIsEnabled(GL_POLYGON_OFFSET_FILL);
    }
    glViewport(0,0,width,height);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_RASTERIZER_DISCARD);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDepthRangef(0,1);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glBindSampler(0,0);
}
CharacterView::DrawPass::~DrawPass(){
    if(!width_)return;
    glUseProgram(program_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER,array_);
    glBindTexture(GL_TEXTURE_2D,texture_);
    glBindSampler(0,sampler_);
    glActiveTexture(activeTexture_);
    glViewport(viewport_[0],viewport_[1],viewport_[2],viewport_[3]);
    glDepthFunc(depthFunction_);
    glDepthMask(depthMask_);
    glDepthRangef(depthRange_[0],depthRange_[1]);
    glColorMask(colorMask_[0],colorMask_[1],colorMask_[2],colorMask_[3]);
    Enabled(GL_DEPTH_TEST,depth_);
    Enabled(GL_BLEND,blend_);
    Enabled(GL_CULL_FACE,cull_);
    Enabled(GL_SCISSOR_TEST,scissor_);
    Enabled(GL_STENCIL_TEST,stencil_);
    Enabled(GL_RASTERIZER_DISCARD,discard_);
    Enabled(GL_POLYGON_OFFSET_FILL,offset_);
}
bool CharacterView::DrawPass::Matches(int width,int height)const{
    return width_>0&&width_==width&&height_==height;
}
struct CharacterView::Program {
    EGLDisplay display=eglGetCurrentDisplay();
    EGLContext context=eglGetCurrentContext();
    GLuint id=0;
    GLint camera=-1,model=-1,blend=-1,previousBlend=-1,previousWeight=-1,diffuse=-1,alphaCutout=-1,tint=-1;
    m2foggl::Uniforms fog;
    m2lightgl::Uniforms lighting;

    bool MatchesContext()const{
        return context!=EGL_NO_CONTEXT&&context==eglGetCurrentContext()&&display==eglGetCurrentDisplay();
    }
    ~Program(){if(id&&MatchesContext())glDeleteProgram(id);}
    static std::shared_ptr<const Program> Create(std::string& error);
};
struct CharacterView::Impl {
    double transitionClock=-1;
    static double RealTime(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
    double TransitionTime()const{return transitionClock>=0?transitionClock:RealTime();}
    struct Material {std::uint32_t first=0,count=0;GLuint texture=0;bool cutout=true;};
    std::shared_ptr<const Program> program;
    GLuint vao=0,uv=0,indices=0;
    std::vector<GLuint> textures;std::vector<Material> materials;
    std::map<std::string,GLuint> poseBuffers;
    m2::model::PreparedSkinMesh skin;
    std::map<std::string,m2::model::LocalPoseAnimation> localClips;
    GLuint localBuffer=0;
    m2::model::LocalFramePose localFrame;
    std::vector<m2::model::PoseVertex> localVertices;
    const m2::model::LocalPoseAnimation* localCurrent=nullptr;
    const m2::model::LocalPoseAnimation* localPrevious=nullptr;
    m2::model::FrameSample localSample{},localBefore{};
    float localWeight=-1;bool localDirty=false;
    bool PrepareLocalFrame(double seconds,const m2::model::FrameSample& sample);
    void BindLocalFrame(bool normals);
    m2::model::AnimationSet animations;CharacterViewStats stats;
    m2::world::FogEnvironment fog;
    m2::world::TerrainShadowLight light;bool lightingReady=false;
    std::uint32_t previousFrame=std::numeric_limits<std::uint32_t>::max();
    Transition GetTransition(double seconds)const;
    Transition GetTransition(const m2::model::ActorPoseBlend* previous)const;
    bool SampleExternalClip(const std::string& name,double seconds,bool loop,m2::model::FrameSample&)const;
    void BindPose(GLuint buffer,const m2::model::FrameSample&,unsigned first,unsigned second,bool normals)const;
    void BindTransition(const Transition&,GLint alpha,GLint weight,bool normals)const;
    void UnbindTransition(const Transition&,bool normals)const;
    bool DrawSample(const std::string& name,const std::array<float,16>& worldToClip,
                    const std::array<float,3>& position,float headingDegrees,
                    const m2::model::FrameSample&,int width,int height,const std::array<float,16>* attachment,
                    const std::array<float,3>& tint,const Transition&,bool skeletal=false,const DrawPass* pass=nullptr);
    bool ShadowSample(const std::string&,const DynamicShadowPass&,const std::array<float,3>&,float,const m2::model::FrameSample&,const std::array<float,16>* attachment,const Transition&,bool skeletal=false);
    static void UploadPacked(const m2::model::ModelData& data,std::size_t offset,std::size_t bytes){
        m2::model::PackPoseRange(data.poses.data(),offset,bytes,[](auto start,auto size,const auto* block){
            glBufferSubData(GL_ARRAY_BUFFER,start,size,block);
        });
    }
    // The caller owns the GL state scope and has validated this clip.
    bool UploadPoseBuffer(const std::string& name,const m2::model::ModelData& data,std::string& error){
        const auto [entry,inserted]=poseBuffers.emplace(name,0);
        if(!inserted){error="El clip ya tiene un buffer de poses.";return false;}
        GLuint poses=0;
        glGenBuffers(1,&poses);
        if(poses){
            glBindBuffer(GL_ARRAY_BUFFER,poses);
            glBufferData(GL_ARRAY_BUFFER,data.poses.size()*sizeof(m2::model::GpuPose),nullptr,GL_STATIC_DRAW);
            UploadPacked(data,0,data.poses.size()*sizeof(m2::model::PoseVertex));
        }
        const auto status=glGetError();
        if(!poses||status!=GL_NO_ERROR){
            if(poses)glDeleteBuffers(1,&poses);
            poseBuffers.erase(entry);
            error="No se pudo cargar la animación en el presupuesto gráfico.";
            return false;
        }
        entry->second=poses;
        return true;
    }
    void UpdateStats(){
        stats.motion=animations.Current();stats.motionChanges=animations.Changes();
        stats.animations=static_cast<std::uint32_t>(animations.Count());stats.poseBytes=animations.PoseBytes();
        stats.staticPoseGpuBytes=stats.poseBytes/sizeof(m2::model::PoseVertex)*sizeof(m2::model::GpuPose);
        if(const auto* clip=animations.CurrentClip()){stats.frames=clip->frames;stats.duration=clip->duration;}
    }
    void Destroy(){
        if(program&&program->MatchesContext()){
            if(!textures.empty())glDeleteTextures(static_cast<GLsizei>(textures.size()),textures.data());
            if(indices)glDeleteBuffers(1,&indices);if(uv)glDeleteBuffers(1,&uv);
            if(localBuffer)glDeleteBuffers(1,&localBuffer);
            for(const auto& clip:poseBuffers)if(clip.second)glDeleteBuffers(1,&clip.second);
            if(vao)glDeleteVertexArrays(1,&vao);
        }
        program.reset();
        vao=uv=indices=0;textures.clear();materials.clear();poseBuffers.clear();animations=m2::model::AnimationSet{};
        stats={};previousFrame=std::numeric_limits<std::uint32_t>::max();light={};lightingReady=false;transitionClock=-1;
        localCurrent=localPrevious=nullptr;
        skin={};localClips.clear();localBuffer=0;localFrame={};localVertices.clear();localWeight=-1;localDirty=false;
    }
};
CharacterView::CharacterView():impl_(new Impl){}
void CharacterView::Swap(CharacterView& other){impl_.swap(other.impl_);}
CharacterView::~CharacterView(){impl_->Destroy();}
bool CharacterView::Load(const m2::model::ModelData& data,const TextureReader& read,std::string& error,const std::vector<bool>& alphaCutouts){
    const auto decode=[&read](const std::string& name,m2::assets::DecodedTexture& image,std::string& failure){
        std::vector<std::uint8_t> bytes;
        return read&&read(name,bytes,failure)&&
               m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,failure,16u*1024u*1024u);
    };
    return LoadDecoded(data,decode,error,alphaCutouts);
}
bool CharacterView::BeginPreparedUpload(const m2::model::ModelData& idle,m2::model::AnimationSet animations,
                                        const std::vector<bool>& cutouts,const CharacterView& previous,std::string& error){
    auto program=previous.impl_->program;
    return LoadDecoded(idle,{},error,cutouts,std::move(animations),{},&program,true);
}
bool CharacterView::InheritPlayback(const CharacterView& previous,std::string& error){
    if(!Ready()||!impl_->animations.InheritPlayback(previous.impl_->animations)){
        error="La armadura no contiene la animación activa compatible.";
        return false;
    }
    impl_->transitionClock=previous.impl_->transitionClock;
    impl_->UpdateStats();
    return true;
}
std::shared_ptr<const CharacterView::Program> CharacterView::Program::Create(std::string& error){
    auto program=std::make_shared<Program>();
    const std::string vertex=std::string("#version 300 es\n")+m2foggl::Vertex+m2lightgl::Vertex+R"(
layout(location=0) in vec3 positionA;
layout(location=1) in vec3 normalA;
layout(location=2) in vec2 uv;
layout(location=3) in vec3 positionB;
layout(location=4) in vec3 normalB;
layout(location=5) in vec3 previousA;
layout(location=6) in vec3 previousNormalA;
layout(location=7) in vec3 previousB;
layout(location=8) in vec3 previousNormalB;
uniform mat4 camera;
uniform mat4 model;
uniform float frameBlend,previousBlend,previousWeight;
out vec2 textureUV;
out vec3 light;
void main(){
    vec3 p=mix(positionA,positionB,frameBlend);
    vec3 n=mix(normalA,normalB,frameBlend);
    if(previousWeight>0.0){
        p=mix(p,mix(previousA,previousB,previousBlend),previousWeight);
        n=mix(n,mix(previousNormalA,previousNormalB,previousBlend),previousWeight);
    }
    n=normalize(mat3(model)*n);
    light=OriginalDirectionalLight(n);
    textureUV=uv;gl_Position=camera*model*vec4(p,1.0);fogVisibility=FogVisibility(gl_Position.w);
}
)";
    const std::string fragment=std::string("#version 300 es\nprecision highp float;\n")+m2foggl::Fragment+R"(
uniform sampler2D diffuse;
uniform int alphaCutout;
uniform vec3 tint;
in vec2 textureUV;
in vec3 light;
out vec4 color;
void main(){vec4 texel=texture(diffuse,textureUV);if(alphaCutout!=0 && texel.a<0.3)discard;color=vec4(ApplyFog(texel.rgb*light*tint),alphaCutout!=0?texel.a:1.0);}
)";
    const auto vs=Shader(GL_VERTEX_SHADER,vertex.c_str(),error);if(!vs)return {};
    const auto fs=Shader(GL_FRAGMENT_SHADER,fragment.c_str(),error);if(!fs){glDeleteShader(vs);return {};}
    const auto id=program->id=glCreateProgram();
    if(!id){
        glDeleteShader(vs);
        glDeleteShader(fs);
        error="No se pudo reservar el programa gráfico del personaje.";
        return {};
    }
    glAttachShader(id,vs);glAttachShader(id,fs);glLinkProgram(id);glDeleteShader(vs);glDeleteShader(fs);
    GLint okay=0;
    glGetProgramiv(id,GL_LINK_STATUS,&okay);
    if(!okay){error="No se pudo enlazar el shader del personaje.";return {};}
    program->camera=glGetUniformLocation(id,"camera");
    program->model=glGetUniformLocation(id,"model");
    program->blend=glGetUniformLocation(id,"frameBlend");
    program->diffuse=glGetUniformLocation(id,"diffuse");
    program->previousBlend=glGetUniformLocation(id,"previousBlend");
    program->previousWeight=glGetUniformLocation(id,"previousWeight");
    program->alphaCutout=glGetUniformLocation(id,"alphaCutout");
    program->tint=glGetUniformLocation(id,"tint");
    program->fog.Find(id);
    program->lighting.Find(id);
    return program;
}
bool CharacterView::LoadDecoded(const m2::model::ModelData& data,const DecodedTextureReader& read,
                                std::string& error,const std::vector<bool>& alphaCutouts,
                                m2::model::AnimationSet animations,const ClipModels& clips,
                                std::shared_ptr<const Program>* sharedProgram,bool deferResources){
    auto& a=*impl_;a.Destroy();error.clear();
    if(!alphaCutouts.empty()&&alphaCutouts.size()!=data.materials.size()){error="Opacidad de material incompatible.";return false;}
    if(eglGetCurrentContext()==EGL_NO_CONTEXT){error="No hay contexto gráfico para el personaje.";return false;}
    if(!animations.Count()&&!animations.Reset(data,error))return false;
    a.textures.reserve(data.materials.size());
    a.materials.reserve(data.materials.size());
    VertexBindings vertices;
    if(sharedProgram&&*sharedProgram&&(*sharedProgram)->MatchesContext()){
        a.program=*sharedProgram;
    }else{
        a.program=Program::Create(error);
        if(!a.program)return false;
        if(sharedProgram)*sharedProgram=a.program;
    }
    glGenVertexArrays(1,&a.vao);
    glGenBuffers(1,&a.uv);
    glGenBuffers(1,&a.indices);
    if(!a.vao||!a.uv||!a.indices){
        error="No se pudieron reservar los enlaces de geometría del personaje.";
        a.Destroy();
        return false;
    }
    glBindVertexArray(a.vao);
    glBindBuffer(GL_ARRAY_BUFFER,a.uv);
    glEnableVertexAttribArray(2);glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(m2::model::TexCoord),nullptr);
    for(unsigned attribute:{0u,1u,3u,4u})glEnableVertexAttribArray(attribute);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,a.indices);
    const auto uvBytes=data.texCoords.size()*sizeof(m2::model::TexCoord);
    const auto indexBytes=data.indices.size()*sizeof(std::uint32_t);
    if(!deferResources){
        glBufferData(GL_ARRAY_BUFFER,uvBytes,data.texCoords.data(),GL_STATIC_DRAW);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,indexBytes,data.indices.data(),GL_STATIC_DRAW);
        a.stats.geometryBytes=uvBytes+indexBytes;
    }
    const auto geometryError=glGetError();
    if(geometryError!=GL_NO_ERROR){
        error="No se pudo cargar la geometría del personaje.";
        a.Destroy();
        return false;
    }
    a.animations=std::move(animations);
    a.stats.vertices=data.vertexCount;
    a.stats.indices=static_cast<std::uint32_t>(data.indices.size());
    a.UpdateStats();
    if(deferResources)return true;
    if(!a.UploadPoseBuffer("idle",data,error)){a.Destroy();return false;}
    for(const auto& [name,clip]:clips){
        if(name!="idle"&&!a.UploadPoseBuffer(name,clip,error)){a.Destroy();return false;}
    }
    std::map<std::string,GLuint> cache;
    constexpr std::size_t TextureBudget=64u*1024u*1024u;
    std::size_t textureBytes=0;
    GLint textureLimit=0;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&textureLimit);
    TextureUnitZeroBinding textures;
    m2fxgl::TextureUnpackState unpack;
    for(const auto& material:data.materials){
        if(material.firstIndex>data.indices.size() || material.indexCount>data.indices.size()-material.firstIndex){error="Material del personaje fuera de límites.";a.Destroy();return false;}
        auto found=cache.find(material.texture);GLuint texture=0;
        if(found!=cache.end())texture=found->second;
        else {
            m2::assets::DecodedTexture image;
            if(material.texture.empty()){image.width=image.height=1;image.rgba={255,255,255,255};}
            else if(!read||!read(material.texture,image,error)){
                if(error.empty())error="No se pudo leer la textura del personaje.";
                a.Destroy();
                return false;
            }
            if(textureLimit<=0||!image.width||!image.height||image.width>static_cast<unsigned>(textureLimit)||
               image.height>static_cast<unsigned>(textureLimit)||image.rgba.size()>16u*1024u*1024u||
               std::uint64_t(image.width)*image.height*4!=image.rgba.size()||
               image.rgba.size()>TextureBudget-textureBytes){
                error="Las texturas del personaje exceden los límites gráficos.";a.Destroy();return false;
            }
            glGenTextures(1,&texture);
            if(!texture){
                error="No se pudo reservar una textura del personaje.";
                a.Destroy();
                return false;
            }
            a.textures.push_back(texture);
            glBindTexture(GL_TEXTURE_2D,texture);glBindSampler(0,0);
            SetCharacterTextureSampling();
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,image.width,image.height,0,GL_RGBA,GL_UNSIGNED_BYTE,image.rgba.data());
            if(glGetError()!=GL_NO_ERROR){
                error="Falló la subida de una textura del personaje a la GPU.";
                a.Destroy();
                return false;
            }
            textureBytes+=image.rgba.size();
            cache.emplace(material.texture,texture);
        }
        const bool cutout=alphaCutouts.empty()||alphaCutouts[a.materials.size()];
        a.materials.push_back({material.firstIndex,material.indexCount,texture,cutout});
    }
    if(glGetError()!=GL_NO_ERROR){error="Falló la carga gráfica del personaje.";a.Destroy();return false;}
    a.stats.materials=static_cast<std::uint32_t>(data.materials.size());a.stats.textureBytes=textureBytes;
    return true;
}
CharacterView::UploadProgress CharacterView::UploadBatch::Step(CharacterView& view,ClipModels& clips,
    std::size_t idleIndex,DecodedTextures& images,const std::vector<bool>& cutouts,
    std::size_t maxBytes,std::string& error,const m2fxgl::State* entry){
    const bool world=entry&&entry->WorldSurface();
    auto& idle=clips[idleIndex].second;
    constexpr std::size_t MaxBlocks=8;
    std::size_t blocks=0;
    const auto consume=[&](std::size_t bytes){
        if(bytes>remaining_)throw std::runtime_error("El bloque supera los bytes previstos del modelo.");
        maxBytes-=bytes;
        remaining_-=bytes;
    };
    if(!geometryReady_){
        const auto uvBytes=idle.texCoords.size()*sizeof(m2::model::TexCoord);
        const auto geometryBytes=uvBytes+idle.indices.size()*sizeof(std::uint32_t);
        for(;geometryOffset_<geometryBytes&&maxBytes&&blocks<MaxBlocks;++blocks){
            const bool indices=geometryOffset_>=uvBytes;
            const auto end=indices?geometryBytes:uvBytes;
            const auto bytes=std::min(maxBytes,end-geometryOffset_);
            const auto offset=indices?geometryOffset_-uvBytes:geometryOffset_;
            const auto kind=indices?GeometryBuffer::Indices:GeometryBuffer::TexCoords;
            if(!view.UploadGeometryChunk(kind,idle,offset,bytes,error,world))return UploadProgress::Failed;
            geometryOffset_+=bytes;
            consume(bytes);
        }
        if(geometryOffset_<geometryBytes)return UploadProgress::Pending;
        geometryReady_=true;
        std::vector<m2::model::TexCoord>{}.swap(idle.texCoords);
        std::vector<std::uint32_t>{}.swap(idle.indices);
    }
    for(;!images.empty()&&blocks<MaxBlocks;++blocks){
        const auto next=images.begin();
        const auto& image=next->second;
        const auto rowBytes=std::size_t(image.width)*4;
        if(!rowBytes){
            error="La textura no tiene filas válidas para la subida.";
            return UploadProgress::Failed;
        }
        const auto rows=static_cast<unsigned>(std::min(maxBytes/rowBytes,std::size_t(image.height-textureRow_)));
        if(!rows)return UploadProgress::Pending;
        if(!view.UploadTextureRows(image,textureRow_,rows,texture_,error,world))return UploadProgress::Failed;
        textureRow_+=rows;
        consume(rows*rowBytes);
        if(textureRow_==image.height){
            textures_.emplace(next->first,texture_);
            images.erase(next);
            texture_=0;
            textureRow_=0;
        }
    }
    if(!images.empty())return UploadProgress::Pending;
    if(!materialsReady_){
        if(!view.FinishPreparedMaterials(idle.materials,textures_,cutouts,error))return UploadProgress::Failed;
        materialsReady_=true;
    }
    for(;maxBytes&&clip_<clips.size()&&blocks<MaxBlocks;++blocks){
        auto& [name,data]=clips[clip_];
        const auto size=data.poses.size()*sizeof(m2::model::PoseVertex);
        const auto bytes=std::min(maxBytes,size-poseOffset_);
        if(!view.UploadPoseChunk(name,data,poseOffset_,bytes,error,world))return UploadProgress::Failed;
        poseOffset_+=bytes;
        consume(bytes);
        if(poseOffset_==size){
            std::vector<m2::model::PoseVertex>{}.swap(data.poses);
            poseOffset_=0;
            ++clip_;
        }
    }
    if(clip_<clips.size())return UploadProgress::Pending;
    if(remaining_||!view.Ready()){
        error="La subida parcial no cubrió todos los datos del modelo.";
        return UploadProgress::Failed;
    }
    return UploadProgress::Complete;
}
bool CharacterView::UploadGeometryChunk(GeometryBuffer kind,const m2::model::ModelData& data,std::size_t offset,
                                        std::size_t bytes,std::string& error,bool world){
    auto& a=*impl_;
    const bool indices=kind==GeometryBuffer::Indices;
    const auto total=indices?data.indices.size()*sizeof(std::uint32_t):data.texCoords.size()*sizeof(m2::model::TexCoord);
    if(!a.program||!a.program->MatchesContext()||!a.vao||!a.uv||!a.indices||!bytes||offset>total||bytes>total-offset){
        error="Bloque de geometría del actor inválido.";
        return false;
    }
    VertexBindings bindings(world);
    glBindVertexArray(a.vao);
    const GLenum target=indices?GL_ELEMENT_ARRAY_BUFFER:GL_ARRAY_BUFFER;
    glBindBuffer(target,indices?a.indices:a.uv);
    if(!offset)glBufferData(target,total,nullptr,GL_STATIC_DRAW);
    const auto* source=indices?reinterpret_cast<const unsigned char*>(data.indices.data()):
        reinterpret_cast<const unsigned char*>(data.texCoords.data());
    glBufferSubData(target,offset,bytes,source+offset);
    if(glGetError()!=GL_NO_ERROR){error="No se pudo subir un bloque de geometría del actor.";return false;}
    a.stats.geometryBytes+=bytes;
    return true;
}
bool CharacterView::UploadTextureRows(const m2::assets::DecodedTexture& image,unsigned firstRow,unsigned rows,
                                      unsigned& texture,std::string& error,bool world){
    auto& a=*impl_;
    const auto rowBytes=std::uint64_t(image.width)*4;
    const bool continuing=firstRow!=0;
    if(!a.program||!a.program->MatchesContext()||!rowBytes||!rows||continuing!=(texture!=0)||firstRow>=image.height||
       rows>image.height-firstRow||rowBytes*image.height!=image.rgba.size()){
        error="Bloque de textura del actor inválido.";
        return false;
    }
    TextureUnitZeroBinding textures(world);
    m2fxgl::TextureUnpackState unpack(world);
    if(!continuing){
        GLint limit=0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
        if(limit<=0||image.width>static_cast<unsigned>(limit)||image.height>static_cast<unsigned>(limit)){
            error="La textura del actor excede el tamaño gráfico permitido.";
            return false;
        }
        glGenTextures(1,&texture);
        if(!texture){error="No se pudo reservar la textura del actor.";return false;}
        a.textures.push_back(texture);
        glBindTexture(GL_TEXTURE_2D,texture);
        SetCharacterTextureSampling();
        glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,image.width,image.height);
        if(glGetError()!=GL_NO_ERROR){error="No se pudo reservar la textura del actor.";return false;}
    }else{
        glBindTexture(GL_TEXTURE_2D,texture);
    }
    glTexSubImage2D(GL_TEXTURE_2D,0,0,firstRow,image.width,rows,GL_RGBA,GL_UNSIGNED_BYTE,
                    image.rgba.data()+std::size_t(rowBytes)*firstRow);
    if(glGetError()!=GL_NO_ERROR){error="No se pudo subir el bloque de textura del actor.";return false;}
    if(firstRow+rows==image.height)a.stats.textureBytes+=image.rgba.size();
    return true;
}
bool CharacterView::FinishPreparedMaterials(const std::vector<m2::model::MaterialRange>& materials,
                                            const std::map<std::string,unsigned>& textures,const std::vector<bool>& cutouts,
                                            std::string& error){
    auto& a=*impl_;
    for(const auto& material:materials){
        const auto texture=textures.find(material.texture);
        if(texture==textures.end()||!texture->second){error="Falta una textura del material del actor.";return false;}
        const bool cutout=cutouts.empty()||cutouts[a.materials.size()];
        a.materials.push_back({material.firstIndex,material.indexCount,texture->second,cutout});
    }
    a.stats.materials=static_cast<std::uint32_t>(a.materials.size());
    return true;
}
bool CharacterView::UploadPoseChunk(const std::string& name,const m2::model::ModelData& data,std::size_t offset,
                                    std::size_t bytes,std::string& error,bool world){
    auto& a=*impl_;
    const auto total=data.poses.size()*sizeof(m2::model::PoseVertex);
    if(!a.program||!a.program->MatchesContext()||!bytes||offset>total||bytes>total-offset){
        error="Bloque de poses del actor inválido.";
        return false;
    }
    ArrayBufferBinding binding(world);
    auto entry=a.poseBuffers.find(name);
    if(offset==0){
        const auto [created,inserted]=a.poseBuffers.emplace(name,0);
        if(!inserted){error="El clip ya tiene un buffer de poses.";return false;}
        entry=created;
        glGenBuffers(1,&entry->second);
        if(entry->second){
            glBindBuffer(GL_ARRAY_BUFFER,entry->second);
            glBufferData(GL_ARRAY_BUFFER,data.poses.size()*sizeof(m2::model::GpuPose),nullptr,GL_STATIC_DRAW);
        }
    }else if(entry!=a.poseBuffers.end()){
        glBindBuffer(GL_ARRAY_BUFFER,entry->second);
    }
    if(entry==a.poseBuffers.end()||!entry->second||glGetError()!=GL_NO_ERROR){
        error="No se pudo reservar el buffer de poses del actor.";
        return false;
    }
    Impl::UploadPacked(data,offset,bytes);
    if(glGetError()!=GL_NO_ERROR){error="No se pudo subir el bloque de poses del actor.";return false;}
    return true;
}
bool CharacterView::AddAnimation(const std::string& name,const m2::model::ModelData& data,std::string& error){
    auto& a=*impl_;error.clear();
    if(!Ready() || eglGetCurrentContext()==EGL_NO_CONTEXT){error="No hay un personaje cargado para añadir animaciones.";return false;}
    // Validate with a candidate so failed validation or GPU allocation leaves
    // both the resident collection and current playback unchanged.
    auto next=a.animations;if(!next.Add(name,data,error))return false;
    ArrayBufferBinding binding;
    if(!a.UploadPoseBuffer(name,data,error))return false;
    a.animations=std::move(next);a.UpdateStats();return true;
}
bool CharacterView::PrepareBowSkeleton(const m2::model::SkinMesh& mesh,BowClips clips,
                                       const m2::model::AnimationSet& animations,PreparedBowSkeleton& output,
                                       std::string& error,const std::atomic_bool* cancelled){
    error.clear();
    if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
    if(!animations.MatchesTopology(mesh.vertices.size(),mesh.indices)||clips.size()!=m2::model::BowSkeletonClips.size()){
        error="Malla local de arco incompatible";
        return false;
    }
    PreparedBowSkeleton prepared;
    if(!prepared.skin_.Prepare(mesh,error))return false;
    for(const auto* name:m2::model::BowSkeletonClips){
        if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
        const auto local=clips.find(name);
        const auto* timing=animations.FindClip(name);
        if(local==clips.end()||!timing||local->second.skeleton.size()!=mesh.boneCount||
           timing->frames!=local->second.frames||timing->duration!=local->second.duration||timing->fps!=local->second.fps){error="Clip local de arco incompatible";return false;}
        m2::model::LocalFramePose pose;
        if(!m2::model::SampleLocalBlend(local->second,{0,0,0},&clips.begin()->second,{},.5f,pose,error)||
           !prepared.skin_.Deform(pose.composite,prepared.scratch_,error))return false;
    }
    prepared.clips_=std::move(clips);
    output=std::move(prepared);
    return true;
}
bool CharacterView::InstallBowSkeleton(PreparedBowSkeleton prepared,std::string& error){
    auto& a=*impl_;
    if(!Ready()||!a.program->MatchesContext()||prepared.clips_.empty()||prepared.scratch_.size()!=a.stats.vertices){
        error="Malla local de arco incompatible";
        return false;
    }
    ArrayBufferBinding binding;
    GLuint buffer=0;glGenBuffers(1,&buffer);
    if(buffer){
        glBindBuffer(GL_ARRAY_BUFFER,buffer);
        glBufferData(GL_ARRAY_BUFFER,prepared.scratch_.size()*sizeof(m2::model::PoseVertex),nullptr,GL_DYNAMIC_DRAW);
    }
    if(!buffer||glGetError()!=GL_NO_ERROR){if(buffer)glDeleteBuffers(1,&buffer);error="No se pudo reservar la pose local";return false;}
    if(a.localBuffer)glDeleteBuffers(1,&a.localBuffer);
    a.localCurrent=a.localPrevious=nullptr;
    a.localBuffer=buffer;a.skin=std::move(prepared.skin_);a.localClips=std::move(prepared.clips_);a.localWeight=-1;a.localFrame={};
    a.localVertices=std::move(prepared.scratch_);a.localVertices.clear();a.localDirty=false;return true;
}
bool CharacterView::Impl::PrepareLocalFrame(double seconds,const m2::model::FrameSample& sample){
    if(!localBuffer)return false;
    const auto current=localClips.find(animations.Current());
    if(current==localClips.end())return false;
    const auto* incoming=&current->second;
    m2::model::FrameSample before{};
    float weight=0;
    const m2::model::LocalPoseAnimation* outgoing=nullptr;
    if(animations.SampleTransition(seconds,before,weight,TransitionTime())){
        const auto previous=localClips.find(animations.Previous());if(previous==localClips.end())return false;
        outgoing=&previous->second;
    }
    const auto same=[](const auto& a,const auto& b){return a.first==b.first&&a.second==b.second&&a.alpha==b.alpha;};
    if(localWeight==weight&&localCurrent==incoming&&localPrevious==outgoing&&same(localSample,sample)&&same(localBefore,before)){
        ++stats.skeletonCacheHits;
        return true;
    }
    m2::model::LocalFramePose pose;std::string error;
    using Clock=std::chrono::steady_clock;
    const auto blendStarted=Clock::now();
    if(!m2::model::SampleLocalBlend(*incoming,sample,outgoing,before,weight,pose,error)){
        ++stats.skeletonPoseFailures;
        return false;
    }
    const auto deformStarted=Clock::now();
    localWeight=-1; // A failed deform clears the reusable vertices.
    if(!skin.Deform(pose.composite,localVertices,error)){
        ++stats.skeletonPoseFailures;
        return false;
    }
    const auto deformNs=static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-deformStarted).count());
    ++stats.skeletonPoses;
    stats.skeletonBlendTotalNs+=std::chrono::duration_cast<std::chrono::nanoseconds>(deformStarted-blendStarted).count();
    stats.skeletonDeformTotalNs+=deformNs;
    stats.skeletonDeformPeakNs=std::max(stats.skeletonDeformPeakNs,deformNs);
    localFrame=std::move(pose);localCurrent=incoming;localPrevious=outgoing;
    localSample=sample;localBefore=before;localWeight=weight;localDirty=true;return true;
}
void CharacterView::Impl::BindLocalFrame(bool normals){
    if(localDirty){
        const auto bytes=localVertices.size()*sizeof(localVertices[0]);
        glBindBuffer(GL_ARRAY_BUFFER,localBuffer);
        glBufferSubData(GL_ARRAY_BUFFER,0,bytes,localVertices.data());
        stats.skeletonUploadBytes+=bytes;
        localDirty=false;
    }
    BindPose(localBuffer,{0,0,0},0,3,normals);
}
bool CharacterView::SampleSkeletalAttachment(double seconds,const m2::model::FrameSample& sample,
                                             unsigned hand,m2::model::Matrix4& out)const{
    if(hand>1||!impl_->localBuffer||!Ready()||!impl_->PrepareLocalFrame(seconds,sample))return false;
    out=impl_->localFrame.hands[hand];
    return true;
}
bool CharacterView::SampleSkeletalClipAttachment(const std::string& name,const m2::model::FrameSample& sample,unsigned hand,m2::model::Matrix4& out)const{
    const auto clip=impl_->localClips.find(name);if(!Ready()||!impl_->localBuffer||hand>1||clip==impl_->localClips.end())return false;
    m2::model::LocalFramePose pose;std::string error;
    if(!m2::model::SampleLocalBlend(clip->second,sample,nullptr,{},0,pose,error))return false;
    out=pose.hands[hand];return true;
}
bool CharacterView::SetAnimation(const std::string& name,double seconds,double blendSeconds,bool loop,bool restart,double playbackRate){
    auto& a=*impl_;const auto now=Impl::RealTime();
    if(!Ready() || !a.animations.Select(name,seconds,blendSeconds,loop,restart,now,playbackRate))return false;
    if(a.transitionClock>=0)a.transitionClock=std::max(a.transitionClock,now);
    if(a.stats.motion!=name){
        a.previousFrame=std::numeric_limits<std::uint32_t>::max();a.stats.sampledFrame=0;a.stats.interpolation=0;
    }
    a.UpdateStats();return true;
}
bool CharacterView::SetPlaybackRate(double rate){return Ready()&&impl_->animations.SetPlaybackRate(rate);}
void CharacterView::SetTransitionClock(double seconds){
    if(std::isfinite(seconds)&&seconds>=0)impl_->transitionClock=seconds;
}
const std::string& CharacterView::CurrentAnimation()const{return impl_->animations.Current();}
bool CharacterView::SamplePose(double seconds,m2::model::FrameSample& out)const{return Ready()&&impl_->animations.Sample(seconds,out);}
const std::string& CharacterView::PreviousAnimation()const{return impl_->animations.Previous();}
bool CharacterView::SampleTransition(double seconds,m2::model::FrameSample& previous,float& weight)const{
    return Ready()&&impl_->animations.SampleTransition(seconds,previous,weight,impl_->TransitionTime());
}
CharacterView::Transition CharacterView::Impl::GetTransition(double seconds)const{
    Transition transition;
    if(animations.SampleTransition(seconds,transition.frame,transition.weight,TransitionTime()))
        transition.buffer=poseBuffers.at(animations.Previous());
    return transition;
}
CharacterView::Transition CharacterView::Impl::GetTransition(const m2::model::ActorPoseBlend* previous)const{
    Transition result;
    if(!previous||!std::isfinite(previous->seconds)||previous->seconds<0||!std::isfinite(previous->weight)||previous->weight<=0||previous->weight>1)return result;
    const auto buffer=poseBuffers.find(previous->clip);
    if(buffer==poseBuffers.end())return result;
    if(SampleExternalClip(previous->clip,previous->seconds,previous->loop,result.frame)){
        result.buffer=buffer->second;
        result.weight=previous->weight;
    }
    return result;
}
bool CharacterView::Impl::SampleExternalClip(const std::string& name,double seconds,bool loop,
                                             m2::model::FrameSample& sample)const{
    const auto* clip=animations.FindClip(name);
    return clip&&seconds>=0&&m2::model::SampleExternalFrames(clip->frames,clip->duration,seconds,loop,sample);
}
void CharacterView::Impl::BindPose(GLuint buffer,const m2::model::FrameSample& sample,unsigned first,unsigned second,bool normals)const{
    const bool packed=buffer!=localBuffer;
    const auto stride=packed?sizeof(m2::model::GpuPose):sizeof(m2::model::PoseVertex);
    const auto a=std::size_t(sample.first)*stats.vertices*stride,b=std::size_t(sample.second)*stats.vertices*stride;
    glBindBuffer(GL_ARRAY_BUFFER,buffer);
    glVertexAttribPointer(first,3,GL_FLOAT,GL_FALSE,stride,reinterpret_cast<void*>(a));
    glVertexAttribPointer(second,3,GL_FLOAT,GL_FALSE,stride,reinterpret_cast<void*>(b));
    if(normals){
        glVertexAttribPointer(first+1,3,packed?GL_BYTE:GL_FLOAT,packed?GL_TRUE:GL_FALSE,stride,reinterpret_cast<void*>(a+12));
        glVertexAttribPointer(second+1,3,packed?GL_BYTE:GL_FLOAT,packed?GL_TRUE:GL_FALSE,stride,reinterpret_cast<void*>(b+12));
    }
}
void CharacterView::Impl::BindTransition(const Transition& transition,GLint alpha,GLint weight,bool normals)const{
    glUniform1f(weight,transition.buffer?transition.weight:0.f);
    if(!transition.buffer)return;
    glUniform1f(alpha,transition.frame.alpha);
    glEnableVertexAttribArray(5);glEnableVertexAttribArray(7);
    if(normals){glEnableVertexAttribArray(6);glEnableVertexAttribArray(8);}
    BindPose(transition.buffer,transition.frame,5,7,normals);
}
void CharacterView::Impl::UnbindTransition(const Transition& transition,bool normals)const{
    if(!transition.buffer)return;
    glDisableVertexAttribArray(5);glDisableVertexAttribArray(7);
    if(normals){glDisableVertexAttribArray(6);glDisableVertexAttribArray(8);}
}
bool CharacterView::DrawAttached(const std::array<float,16>& camera,const std::array<float,3>& position,float heading,
                                 const std::array<float,16>& local,int width,int height,const std::array<float,3>& tint,const DrawPass* pass){
    if(!Ready()||!std::all_of(local.begin(),local.end(),[](float v){return std::isfinite(v);}))return false;
    return impl_->DrawSample("idle",camera,position,heading,{0,0,0},width,height,&local,tint,{},false,pass);
}
void CharacterView::Draw(const std::array<float,16>& worldToClip,const std::array<float,3>& position,
                         float headingDegrees,double seconds,int width,int height,const std::array<float,3>& tint,
                         const std::array<float,16>* local){
    if(const auto pose=PreparePose(seconds))
        DrawPrepared(*pose,worldToClip,position,headingDegrees,width,height,tint,local,nullptr);
}
std::optional<CharacterView::PreparedPose> CharacterView::PreparePose(double seconds){
    PreparedPose pose;
    if(!SamplePose(seconds,pose.sample_))return std::nullopt;
    auto& a=*impl_;
    pose.owner_=this;
    pose.clip_=a.animations.Current();
    if(a.PrepareLocalFrame(seconds,pose.sample_))pose.skeletalHands_=&a.localFrame.hands;
    else pose.transition_=a.GetTransition(seconds);
    return pose;
}
std::optional<CharacterView::PreparedPose> CharacterView::PrepareAnimation(
    const std::string& clip,double seconds,bool loop,const m2::model::ActorPoseBlend* previous)const{
    PreparedPose pose;
    if(!Ready()||!impl_->SampleExternalClip(clip,seconds,loop,pose.sample_))return std::nullopt;
    pose.owner_=this;
    pose.clip_=clip;
    pose.transition_=impl_->GetTransition(previous);
    return pose;
}
bool CharacterView::PreparedPose::SampleTransition(m2::model::FrameSample& frame,float& weight)const{
    if(!transition_.buffer)return false;
    frame=transition_.frame;
    weight=transition_.weight;
    return true;
}
bool CharacterView::PreparedPose::SampleHand(unsigned hand,m2::model::Matrix4& matrix)const{
    if(!skeletalHands_||hand>=skeletalHands_->size())return false;
    matrix=(*skeletalHands_)[hand];
    return true;
}
bool CharacterView::DrawPrepared(const PreparedPose& pose,const std::array<float,16>& worldToClip,
                                 const std::array<float,3>& position,float heading,int width,int height,
                                 const std::array<float,3>& tint,const std::array<float,16>* local,const DrawPass* pass){
    return pose.owner_==this&&Ready()&&
           impl_->DrawSample(pose.clip_,worldToClip,position,heading,pose.sample_,width,height,
                             local,tint,pose.transition_,pose.skeletalHands_!=nullptr,pass);
}
bool CharacterView::HasAnimation(const std::string& name)const{
    const auto found=impl_->poseBuffers.find(name);
    return Ready()&&found!=impl_->poseBuffers.end()&&found->second&&impl_->animations.FindClip(name);
}
bool CharacterView::DrawAnimation(const std::string& name,const std::array<float,16>& worldToClip,
                                  const std::array<float,3>& position,float headingDegrees,
                                  double seconds,int width,int height,bool loop,const std::array<float,3>& tint,
                                  const std::array<float,16>* local,const m2::model::ActorPoseBlend* previous,const DrawPass* pass){
    const auto pose=PrepareAnimation(name,seconds,loop,previous);
    return pose&&DrawPrepared(*pose,worldToClip,position,headingDegrees,width,height,tint,local,pass);
}
bool CharacterView::Impl::DrawSample(const std::string& name,const std::array<float,16>& worldToClip,
                                    const std::array<float,3>& position,float headingDegrees,
                                    const m2::model::FrameSample& sample,int width,int height,const std::array<float,16>* attachment,
                                    const std::array<float,3>& tint,const Transition& transition,bool skeletal,const DrawPass* pass){
    auto& a=*this;if(!a.program || !a.lightingReady || width<=0 || height<=0 || !std::isfinite(headingDegrees) ||
        !std::all_of(worldToClip.begin(),worldToClip.end(),[](float value){return std::isfinite(value);}) ||
        !std::all_of(position.begin(),position.end(),[](float value){return std::isfinite(value);}) ||
        !std::all_of(tint.begin(),tint.end(),[](float value){return std::isfinite(value)&&value>=0&&value<=1;}))return false;
    const auto clip=a.poseBuffers.find(name);if(clip==a.poseBuffers.end() || !clip->second)return false;
    std::optional<DrawPass> standalone;
    if(!pass)pass=&standalone.emplace(width,height);
    if(!pass->Matches(width,height))return false;
    const auto& shader=*a.program;
    const auto changes=pass->uniforms_.Update(shader.id,a.fog,a.light,worldToClip);
    if(changes.program){glUseProgram(shader.id);glUniform1i(shader.diffuse,0);}
    if(changes.fog)shader.fog.Bind(a.fog);
    if(changes.light)shader.lighting.Bind(a.light);
    if(changes.camera)glUniformMatrix4fv(shader.camera,1,GL_FALSE,worldToClip.data());
    auto model=ModelMatrix(position,headingDegrees);
    if(attachment)model=m2::model::ComposeAttachment(model,*attachment);
    glUniformMatrix4fv(shader.model,1,GL_FALSE,model.data());
    glUniform1f(shader.blend,skeletal?0.f:sample.alpha);
    glUniform3fv(shader.tint,1,tint.data());
    glBindVertexArray(a.vao);
    const Transition active=skeletal?Transition{}:transition;
    if(skeletal){a.BindLocalFrame(true);++a.stats.skeletonDraws;}else a.BindPose(clip->second,sample,0,3,true);
    a.BindTransition(active,shader.previousBlend,shader.previousWeight,true);
    for(const auto& material:a.materials){
        glUniform1i(shader.alphaCutout,material.cutout?1:0);
        glBindTexture(GL_TEXTURE_2D,material.texture);
        glDrawElements(GL_TRIANGLES,material.count,GL_UNSIGNED_INT,reinterpret_cast<void*>(std::size_t(material.first)*4));
    }
    a.UnbindTransition(active,true);
    ++a.stats.draws;++a.stats.lightingDraws;if(a.fog.mode!=m2::world::FogMode::Disabled)++a.stats.fogDraws;if(a.previousFrame!=sample.first){++a.stats.frameChanges;a.previousFrame=sample.first;}
    a.stats.sampledFrame=sample.first;a.stats.interpolation=sample.alpha;
    return true;
}
void CharacterView::SetFog(const m2::world::FogEnvironment& f){if(m2::world::ValidFog(f))impl_->fog=f;}
bool CharacterView::SetLighting(const m2::world::TerrainShadowLight& light){if(!m2::world::ValidTerrainShadow(light))return false;impl_->light=light;impl_->lightingReady=true;return true;}
void CharacterView::Destroy(){impl_->Destroy();impl_->fog={};}
bool CharacterView::Ready()const{
    const auto& a=*impl_;const auto clip=a.poseBuffers.find(a.animations.Current());
    return a.program && a.vao && a.uv && a.indices && !a.materials.empty() && clip!=a.poseBuffers.end() && clip->second;
}
const CharacterViewStats& CharacterView::Stats()const{return impl_->stats;}
bool CharacterView::Impl::ShadowSample(const std::string& name,const DynamicShadowPass& pass,const std::array<float,3>& position,float heading,const m2::model::FrameSample& sample,const std::array<float,16>* attachment,const Transition& transition,bool skeletal){
    auto& a=*this;const auto buffer=a.poseBuffers.find(name);
    if(!pass.Active()||buffer==a.poseBuffers.end()||!std::isfinite(heading)||
       !std::all_of(position.begin(),position.end(),[](float f){return std::isfinite(f);}))return false;
    auto matrix=ModelMatrix(position,heading);
    if(attachment)matrix=m2::model::ComposeAttachment(matrix,*attachment);
    glUniformMatrix4fv(pass.model,1,GL_FALSE,matrix.data());
    glUniform1f(pass.blend,skeletal?0.f:sample.alpha);
    glBindVertexArray(a.vao);const Transition active=skeletal?Transition{}:transition;
    if(skeletal){a.BindLocalFrame(false);++a.stats.skeletonShadowDraws;}else a.BindPose(buffer->second,sample,0,3,false);
    a.BindTransition(active,pass.previousBlend,pass.previousWeight,false);
    glDrawElements(GL_TRIANGLES,a.stats.indices,GL_UNSIGNED_INT,nullptr);
    a.UnbindTransition(active,false);
    if(glGetError()!=GL_NO_ERROR)return false;++a.stats.shadowDraws;a.stats.shadowFrame=sample.first;return true;
}
bool CharacterView::DrawShadow(const DynamicShadowPass& pass,const std::array<float,3>& position,float heading,const PreparedPose& pose,
                               const std::array<float,16>* local){
    return pose.owner_==this&&Ready()&&
           impl_->ShadowSample(pose.clip_,pass,position,heading,pose.sample_,local,pose.transition_,pose.skeletalHands_!=nullptr);
}
bool CharacterView::DrawShadowAttached(const DynamicShadowPass& pass,const std::array<float,3>& position,float heading,const std::array<float,16>& attachment){
    if(!Ready()||!std::all_of(attachment.begin(),attachment.end(),[](float f){return std::isfinite(f);}))return false;return impl_->ShadowSample("idle",pass,position,heading,{0,0,0},&attachment,{});
}
