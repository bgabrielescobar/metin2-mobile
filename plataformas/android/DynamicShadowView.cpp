#include "DynamicShadowView.h"
#include "EffectGlState.h"
#include <EGL/egl.h>
#include <chrono>
#include <vector>
namespace {
struct State {
    m2fxgl::State common;GLint draw=0,read=0,renderbuffer=0,pack=0,packBuffer=0;GLfloat clear[4]{},depth=1;GLboolean dither=0;
    explicit State(const m2fxgl::State* entry=nullptr):common(entry){
        if(common.WorldSurface()){
            clear[3]=1.f;pack=4;dither=GL_TRUE;
            return;
        }
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
        glGetIntegerv(GL_RENDERBUFFER_BINDING,&renderbuffer);
        glGetFloatv(GL_COLOR_CLEAR_VALUE,clear);
        glGetFloatv(GL_DEPTH_CLEAR_VALUE,&depth);
        glGetIntegerv(GL_PACK_ALIGNMENT,&pack);
        glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING,&packBuffer);
        dither=glIsEnabled(GL_DITHER);
    }
    ~State(){glBindFramebuffer(GL_DRAW_FRAMEBUFFER,draw);glBindFramebuffer(GL_READ_FRAMEBUFFER,read);glBindRenderbuffer(GL_RENDERBUFFER,renderbuffer);glClearColor(clear[0],clear[1],clear[2],clear[3]);glClearDepthf(depth);glPixelStorei(GL_PACK_ALIGNMENT,pack);glBindBuffer(GL_PIXEL_PACK_BUFFER,packBuffer);m2fxgl::Enabled(GL_DITHER,dither);}
};
GLuint Shader(GLenum type,const char* source){const auto id=glCreateShader(type);glShaderSource(id,1,&source,nullptr);glCompileShader(id);GLint ok=0;glGetShaderiv(id,GL_COMPILE_STATUS,&ok);if(!ok){glDeleteShader(id);return 0;}return id;}
}
struct DynamicShadowView::Impl {
    GLuint framebuffer=0,texture=0,depth=0,program=0;
    GLint camera=-1,color=-1;
    DynamicShadowPass pass;DynamicShadowStats stats;std::unique_ptr<State> state;
    GLuint inspectionBuffer=0;
    GLsync inspectionReady=nullptr;
    std::chrono::steady_clock::time_point lastRead{};
};
DynamicShadowView::DynamicShadowView():impl_(new Impl){}DynamicShadowView::~DynamicShadowView(){Destroy();}
bool DynamicShadowView::Ready()const{return impl_->framebuffer&&impl_->program;}
GLuint DynamicShadowView::Texture()const{return impl_->texture;}
const DynamicShadowPass& DynamicShadowView::Pass()const{return impl_->pass;}
const DynamicShadowStats& DynamicShadowView::Stats()const{return impl_->stats;}
void DynamicShadowView::Destroy(){auto& a=*impl_;a.state.reset();if(eglGetCurrentContext()!=EGL_NO_CONTEXT){if(a.inspectionReady)glDeleteSync(a.inspectionReady);glDeleteBuffers(1,&a.inspectionBuffer);glDeleteFramebuffers(1,&a.framebuffer);glDeleteTextures(1,&a.texture);glDeleteRenderbuffers(1,&a.depth);if(a.program)glDeleteProgram(a.program);}a=Impl{};}
bool DynamicShadowView::Load(const m2::world::DynamicShadowConfig& config,std::string& error){
    Destroy();error.clear();if(eglGetCurrentContext()==EGL_NO_CONTEXT||!m2::world::ValidDynamicShadow(config)){error="Sombra dinámica incompatible";return false;}State state;auto& a=*impl_;
    const auto vs=Shader(GL_VERTEX_SHADER,R"(#version 300 es
precision highp float;layout(location=0) in vec3 positionA;layout(location=3) in vec3 positionB;
layout(location=5) in vec3 previousA;layout(location=7) in vec3 previousB;
uniform mat4 camera,model;uniform float frameBlend,previousBlend,previousWeight;
void main(){
    vec3 p=mix(positionA,positionB,frameBlend);
    if(previousWeight>0.0)p=mix(p,mix(previousA,previousB,previousBlend),previousWeight);
    gl_Position=camera*model*vec4(p,1.0);
}
)");
    const auto fs=Shader(GL_FRAGMENT_SHADER,R"(#version 300 es
precision highp float;uniform vec3 shadowColor;out vec4 color;
void main(){color=vec4(shadowColor,1.0);}
)");
    if(!vs||!fs){if(vs)glDeleteShader(vs);if(fs)glDeleteShader(fs);error="No se compiló la silueta dinámica";return false;}
    a.program=glCreateProgram();glAttachShader(a.program,vs);glAttachShader(a.program,fs);glLinkProgram(a.program);glDeleteShader(vs);glDeleteShader(fs);GLint ok=0;glGetProgramiv(a.program,GL_LINK_STATUS,&ok);
    if(!ok){error="No se enlazó la silueta dinámica";Destroy();return false;}
    a.camera=glGetUniformLocation(a.program,"camera");
    a.color=glGetUniformLocation(a.program,"shadowColor");
    a.pass.model=glGetUniformLocation(a.program,"model");
    a.pass.blend=glGetUniformLocation(a.program,"frameBlend");
    a.pass.previousBlend=glGetUniformLocation(a.program,"previousBlend");
    a.pass.previousWeight=glGetUniformLocation(a.program,"previousWeight");
    a.pass.config=config;
    glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);glGenTextures(1,&a.texture);glBindTexture(GL_TEXTURE_2D,a.texture);glTexStorage2D(GL_TEXTURE_2D,1,GL_RGB565,config.size,config.size);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glGenRenderbuffers(1,&a.depth);glBindRenderbuffer(GL_RENDERBUFFER,a.depth);glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT16,config.size,config.size);glGenFramebuffers(1,&a.framebuffer);glBindFramebuffer(GL_FRAMEBUFFER,a.framebuffer);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,a.texture,0);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,a.depth);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE||glGetError()!=GL_NO_ERROR){error="No se pudo crear la textura de sombras";Destroy();return false;}
    a.stats.gpuBytes=std::uint64_t(config.size)*config.size*4;return true;
}
bool DynamicShadowView::Begin(std::array<float,3> focus,const m2fxgl::State* entry){
    auto& a=*impl_;
    if(!Ready()||a.state||eglGetCurrentContext()==EGL_NO_CONTEXT||
       !m2::world::BuildDynamicShadow(a.pass.config,focus,a.pass.projection))return false;
    a.state=std::make_unique<State>(entry);
    const auto& c=a.pass.config;glBindFramebuffer(GL_FRAMEBUFFER,a.framebuffer);glViewport(0,0,c.size,c.size);glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_RASTERIZER_DISCARD);glDisable(GL_POLYGON_OFFSET_FILL);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glEnable(GL_DITHER);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);glDepthRangef(0,1);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glClearColor(1,1,1,1);glClearDepthf(1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glViewport(c.border,c.border,c.size-2*c.border,c.size-2*c.border);
    glUseProgram(a.program);
    glUniformMatrix4fv(a.camera,1,GL_FALSE,a.pass.projection.clip.data());
    glUniform3fv(a.color,1,c.color.data());
    if(glGetError()!=GL_NO_ERROR){
        ++a.stats.errors;
        a.state.reset();
        return false;
    }
    a.pass.active_=true;
    a.stats.casters=a.stats.bodyCasters=a.stats.weaponCasters=a.stats.enemyCasters=a.stats.npcCasters=a.stats.budgetCulls=0;++a.stats.frames;return true;
}
void DynamicShadowView::Count(unsigned kind,unsigned frame){auto& s=impl_->stats;++s.casters;++s.draws;if(kind==0){++s.bodyCasters;++s.bodyDraws;s.bodyFrame=frame;}else if(kind==1){++s.weaponCasters;++s.weaponDraws;s.weaponFrame=frame;}else if(kind==2){++s.enemyCasters;++s.enemyDraws;}else{++s.npcCasters;++s.npcDraws;}}
void DynamicShadowView::BudgetCull(){++impl_->stats.budgetCulls;}
bool DynamicShadowView::End(bool inspect){
    auto& a=*impl_;if(!a.state)return false;const auto now=std::chrono::steady_clock::now();
    const GLenum depth=GL_DEPTH_ATTACHMENT;
    glInvalidateFramebuffer(GL_FRAMEBUFFER,1,&depth);
    const auto size=a.pass.config.size;
    const GLsizeiptr bytes=GLsizeiptr(size)*size*4;
    // Poll only in QA. Never wait for the driver or overwrite a pending sample.
    if(a.inspectionReady){
        const GLenum result=glClientWaitSync(a.inspectionReady,0,0);
        if(result==GL_ALREADY_SIGNALED||result==GL_CONDITION_SATISFIED){
            glBindBuffer(GL_PIXEL_PACK_BUFFER,a.inspectionBuffer);
            if(auto data=glMapBufferRange(GL_PIXEL_PACK_BUFFER,0,bytes,GL_MAP_READ_BIT)){
                m2::world::ShadowPixels measured;
                const bool valid=m2::world::MeasureShadowPixels(data,bytes,a.pass.config,measured);
                if(glUnmapBuffer(GL_PIXEL_PACK_BUFFER)&&valid){
                    if(a.stats.readbacks&&measured.hash!=a.stats.pixels.hash)++a.stats.maskChanges;
                    a.stats.pixels=measured;
                    ++a.stats.readbacks;
                }
            }
        }
        if(result!=GL_TIMEOUT_EXPIRED){
            glDeleteSync(a.inspectionReady);
            a.inspectionReady=nullptr;
        }
    }
    if(inspect&&!a.inspectionReady&&now-a.lastRead>=std::chrono::seconds(1)){
        if(!a.inspectionBuffer){
            glGenBuffers(1,&a.inspectionBuffer);
            glBindBuffer(GL_PIXEL_PACK_BUFFER,a.inspectionBuffer);
            glBufferData(GL_PIXEL_PACK_BUFFER,bytes,nullptr,GL_STREAM_READ);
        }else glBindBuffer(GL_PIXEL_PACK_BUFFER,a.inspectionBuffer);
        glPixelStorei(GL_PACK_ALIGNMENT,1);
        if(a.inspectionBuffer){
            glReadPixels(0,0,size,size,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
            a.inspectionReady=glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0);
        }
        a.lastRead=now;
    }
    const bool ok=glGetError()==GL_NO_ERROR;
    if(!ok)++a.stats.errors;
    a.pass.active_=false;
    a.state.reset();
    return ok;
}
