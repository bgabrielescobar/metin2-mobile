#include "SkyView.h"
#include "EffectGlState.h"
#include <EGL/egl.h>
#include <cmath>
#include <cstddef>
namespace {
GLuint Shader(GLenum kind,const char* text){GLuint s=glCreateShader(kind);glShaderSource(s,1,&text,nullptr);glCompileShader(s);GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){glDeleteShader(s);return 0;}return s;}
}
struct SkyView::Impl {
    GLuint program=0,vao=0,buffer=0,texture=0;
    GLint camera=-1,cloud=-1,offset=-1,uvScale=-1,diffuse=-1;
    unsigned count=0;m2::world::SkyEnvironment environment;SkyViewStats stats;
};
SkyView::SkyView():impl_(new Impl){}SkyView::~SkyView(){Destroy();}
void SkyView::Destroy(){auto& a=*impl_;if(eglGetCurrentContext()!=EGL_NO_CONTEXT){if(a.program)glDeleteProgram(a.program);if(a.vao)glDeleteVertexArrays(1,&a.vao);if(a.buffer)glDeleteBuffers(1,&a.buffer);if(a.texture)glDeleteTextures(1,&a.texture);}a=Impl{};}
bool SkyView::Ready()const{return impl_->program&&impl_->texture&&impl_->count;}
const SkyViewStats& SkyView::Stats()const{return impl_->stats;}
bool SkyView::Load(const m2::world::SkyEnvironment& e,const m2::assets::DecodedTexture& t,std::string& error){
    Destroy();error.clear();if(eglGetCurrentContext()==EGL_NO_CONTEXT||!t.width||!t.height||t.width>1024||t.height>1024||t.rgba.size()!=std::size_t(t.width)*t.height*4){error="Textura de nubes incompatible";return false;}
    std::vector<m2::world::SkyVertex> vertices,clouds;try{vertices=m2::world::BuildSkyMesh(e);clouds=m2::world::BuildCloudMesh(e);}catch(const std::exception&){error="Geometría de cielo incompatible";return false;}
    m2fxgl::State state;auto& a=*impl_;a.environment=e;a.count=vertices.size();vertices.insert(vertices.end(),clouds.begin(),clouds.end());
    GLuint vs=Shader(GL_VERTEX_SHADER,R"(#version 300 es
layout(location=0) in vec3 position;
layout(location=1) in vec3 tint;
layout(location=2) in vec2 uv;
uniform mat4 camera;
uniform vec2 cloudOffset,cloudScale;
out vec3 color;out vec2 textureUV;
void main(){
    // w=0 removes camera/player translation, retaining the actual orbit,
    // collision-adjusted pitch, projection, zoom framing and screen aspect.
    vec4 clip=camera*vec4(position,0.0);
    gl_Position=clip.xyww;
    color=tint;textureUV=uv*cloudScale+cloudOffset;
}
)");
    GLuint fs=Shader(GL_FRAGMENT_SHADER,R"(#version 300 es
precision highp float;
uniform sampler2D diffuse;uniform int cloud;
in vec3 color;in vec2 textureUV;out vec4 result;
void main(){
    if(cloud==0){result=vec4(color,1.0);return;}
    vec4 texel=texture(diffuse,textureUV);
    // D3DTOP_MODULATEINVALPHA_ADDCOLOR: arg1.rgb + (1-arg1.a)*arg2.rgb.
    result=vec4(clamp(texel.rgb+(1.0-texel.a)*color,0.0,1.0),1.0);
}
)");
    if(!vs||!fs){if(vs)glDeleteShader(vs);if(fs)glDeleteShader(fs);Destroy();error="No se pudo compilar el cielo";return false;}
    a.program=glCreateProgram();glAttachShader(a.program,vs);glAttachShader(a.program,fs);glLinkProgram(a.program);glDeleteShader(vs);glDeleteShader(fs);
    GLint ok=0;glGetProgramiv(a.program,GL_LINK_STATUS,&ok);if(!ok){Destroy();error="No se pudo enlazar el cielo";return false;}
    a.camera=glGetUniformLocation(a.program,"camera");a.cloud=glGetUniformLocation(a.program,"cloud");a.offset=glGetUniformLocation(a.program,"cloudOffset");a.uvScale=glGetUniformLocation(a.program,"cloudScale");a.diffuse=glGetUniformLocation(a.program,"diffuse");
    glGenVertexArrays(1,&a.vao);glBindVertexArray(a.vao);glGenBuffers(1,&a.buffer);glBindBuffer(GL_ARRAY_BUFFER,a.buffer);
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(vertices[0]),vertices.data(),GL_STATIC_DRAW);
    using V=m2::world::SkyVertex;for(unsigned i=0;i<3;++i)glEnableVertexAttribArray(i);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(V),nullptr);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(V),reinterpret_cast<void*>(offsetof(V,r)));
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(V),reinterpret_cast<void*>(offsetof(V,u)));
    glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glGenTextures(1,&a.texture);glBindTexture(GL_TEXTURE_2D,a.texture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,t.width,t.height,0,GL_RGBA,GL_UNSIGNED_BYTE,t.rgba.data());glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    std::uint64_t textureBytes=0;for(auto w=t.width,h=t.height;;w=w>1?w/2:1,h=h>1?h/2:1){textureBytes+=std::uint64_t(w)*h*4;if(w==1&&h==1)break;}
    a.stats.bytes=textureBytes+vertices.size()*sizeof(V);a.stats.vertices=vertices.size();return true;
}
bool SkyView::Draw(const std::array<float,16>& camera,int width,int height,double seconds){
    if(!Ready()||width<1||height<1||!std::isfinite(seconds)||seconds<0)return false;for(float f:camera)if(!std::isfinite(f))return false;
    m2fxgl::State state;auto& a=*impl_;glViewport(0,0,width,height);
    glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_RASTERIZER_DISCARD);glDisable(GL_POLYGON_OFFSET_FILL);glDisable(GL_CULL_FACE);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_FALSE);glDepthRangef(0,1);
    glDisable(GL_BLEND);glUseProgram(a.program);glBindVertexArray(a.vao);glBindBuffer(GL_ARRAY_BUFFER,a.buffer);
    glUniformMatrix4fv(a.camera,1,GL_FALSE,camera.data());glUniform1i(a.cloud,0);glUniform1i(a.diffuse,0);
    glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);glBindTexture(GL_TEXTURE_2D,a.texture);
    a.stats.cloudOffset=m2::world::CloudOffset(a.environment,seconds);glUniform2fv(a.offset,1,a.stats.cloudOffset.data());glUniform2fv(a.uvScale,1,a.environment.cloudUV.data());
    glDrawArrays(GL_TRIANGLES,0,a.count);++a.stats.draws;
    glEnable(GL_BLEND);glBlendEquationSeparate(GL_FUNC_ADD,GL_FUNC_ADD);glBlendFuncSeparate(GL_ONE,GL_ONE_MINUS_SRC_COLOR,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    glUniform1i(a.cloud,1);glDrawArrays(GL_TRIANGLES,a.count,6);++a.stats.cloudDraws;return true;
}
