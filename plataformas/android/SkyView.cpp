#include "SkyView.h"
#include "EffectGlState.h"
#include <EGL/egl.h>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <utility>
namespace {
GLuint Shader(GLenum kind,const char* text){GLuint s=glCreateShader(kind);glShaderSource(s,1,&text,nullptr);glCompileShader(s);GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){glDeleteShader(s);return 0;}return s;}
}
struct SkyView::Impl {
    enum class Stage { Geometry, Faces, Clouds, Mipmaps, Complete };
    std::array<GLuint,5> faces{};
    bool drawClouds=true;
    Stage stage=Stage::Geometry;
    GLuint program=0,vao=0,buffer=0,texture=0;
    GLint camera=-1,cloud=-1,offset=-1,uvScale=-1,diffuse=-1;
    unsigned count=0;m2::world::SkyEnvironment environment;SkyViewStats stats;
};
SkyView::SkyView():impl_(new Impl){}SkyView::~SkyView(){Destroy();}
void SkyView::Destroy(){auto& a=*impl_;if(eglGetCurrentContext()!=EGL_NO_CONTEXT){if(a.program)glDeleteProgram(a.program);if(a.vao)glDeleteVertexArrays(1,&a.vao);if(a.buffer)glDeleteBuffers(1,&a.buffer);if(a.texture)glDeleteTextures(1,&a.texture);if(a.faces[0])glDeleteTextures(5,a.faces.data());}a=Impl{};}
bool SkyView::Ready()const{return impl_->stage==Impl::Stage::Complete;}
const SkyViewStats& SkyView::Stats()const{return impl_->stats;}
bool SkyView::Geometry::SetFace(unsigned index,const m2::assets::DecodedTexture& image,std::string& error){
    if(!environment.textured||index>=faces.size()||image.width!=1024||image.height!=1024||
       image.rgba.size()!=1024u*1024*4){
        error="Cara de cielo incompatible";
        return false;
    }
    // First mip on the loading worker. All five faces occupy 5 MiB on the GPU.
    auto& pixels=faces[index];
    pixels.resize(512u*512*4);
    for(unsigned y=0;y<512;++y)for(unsigned x=0;x<512;++x){
        const auto* p=image.rgba.data()+(2*y*1024+2*x)*4;
        auto* dst=pixels.data()+(y*512+x)*4;
        for(unsigned c=0;c<3;++c)dst[c]=(p[c]+p[c+4]+p[c+4096]+p[c+4100]+2)/4;
        dst[3]=255;
    }
    return true;
}
bool SkyView::PrepareGeometry(m2::world::SkyEnvironment environment,Geometry& result,std::string& error){
    try{
        auto vertices=m2::world::BuildSkyMesh(environment);
        const auto skyVertices=static_cast<unsigned>(vertices.size());
        const auto clouds=m2::world::BuildCloudMesh(environment);
        vertices.insert(vertices.end(),clouds.begin(),clouds.end());
        result={std::move(environment),std::move(vertices),skyVertices};
        return true;
    }catch(const std::exception&){
        error="Geometría de cielo incompatible";
        return false;
    }
}
bool SkyView::UploadGeometry(const Geometry& geometry,std::string& error){
    auto& a=*impl_;
    const auto& vertices=geometry.vertices;
    a.environment=geometry.environment;
    a.count=geometry.skyVertices;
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
    if(cloud==2){result=vec4(texel.rgb,1.0);return;}
    // D3DTOP_MODULATEINVALPHA_ADDCOLOR: arg1.rgb + (1-arg1.a)*arg2.rgb.
    result=vec4(clamp(texel.rgb+(1.0-texel.a)*color,0.0,1.0),1.0);
}
)");
    if(!vs||!fs){if(vs)glDeleteShader(vs);if(fs)glDeleteShader(fs);error="No se pudo compilar el cielo";return false;}
    a.program=glCreateProgram();glAttachShader(a.program,vs);glAttachShader(a.program,fs);glLinkProgram(a.program);glDeleteShader(vs);glDeleteShader(fs);
    GLint ok=0;glGetProgramiv(a.program,GL_LINK_STATUS,&ok);if(!ok){error="No se pudo enlazar el cielo";return false;}
    a.camera=glGetUniformLocation(a.program,"camera");a.cloud=glGetUniformLocation(a.program,"cloud");a.offset=glGetUniformLocation(a.program,"cloudOffset");a.uvScale=glGetUniformLocation(a.program,"cloudScale");a.diffuse=glGetUniformLocation(a.program,"diffuse");
    glGenVertexArrays(1,&a.vao);glBindVertexArray(a.vao);glGenBuffers(1,&a.buffer);glBindBuffer(GL_ARRAY_BUFFER,a.buffer);
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(vertices[0]),vertices.data(),GL_STATIC_DRAW);
    using V=m2::world::SkyVertex;for(unsigned i=0;i<3;++i)glEnableVertexAttribArray(i);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(V),nullptr);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(V),reinterpret_cast<void*>(offsetof(V,r)));
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(V),reinterpret_cast<void*>(offsetof(V,u)));
    a.stats.vertices=vertices.size();
    a.stats.bytes=vertices.size()*sizeof(V);
    return true;
}
SkyView::LoadProgress SkyView::StepLoad(const Geometry& geometry,const m2::assets::DecodedTexture& clouds,std::string& error){
    auto& a=*impl_;
    if(Ready())return LoadProgress::Complete;
    const auto fail=[&](const char* message){
        error=message;
        Destroy();
        return LoadProgress::Failed;
    };
    if(eglGetCurrentContext()==EGL_NO_CONTEXT)return fail("No hay contexto gráfico para el cielo");
    m2fxgl::State state;
    if(a.stage==Impl::Stage::Geometry){
        error.clear();
        if(!clouds.width||!clouds.height||clouds.width>1024||clouds.height>1024||
           clouds.rgba.size()!=std::size_t(clouds.width)*clouds.height*4)
            return fail("Textura de nubes incompatible");
        if(!geometry.skyVertices||geometry.vertices.size()!=std::size_t(geometry.skyVertices)+6)
            return fail("Geometría de cielo incompatible");
        if(!UploadGeometry(geometry,error)){
            Destroy();
            return LoadProgress::Failed;
        }
        if(glGetError()!=GL_NO_ERROR)return fail("No se pudo subir la geometría del cielo");
        a.drawClouds=!(clouds.width==1&&clouds.height==1&&clouds.rgba[3]==0);
        if(a.environment.textured){
            if(a.count!=30)return fail("Número de caras de cielo incompatible");
            for(const auto& face:geometry.faces)if(face.size()!=512u*512*4)return fail("Falta una cara de cielo");
            glGenTextures(5,a.faces.data());
            a.stage=Impl::Stage::Faces;
        }else a.stage=a.drawClouds?Impl::Stage::Clouds:Impl::Stage::Complete;
        return Ready()?LoadProgress::Complete:LoadProgress::Pending;
    }
    glActiveTexture(GL_TEXTURE0);
    glBindSampler(0,0);
    if(a.stage==Impl::Stage::Faces){
        const unsigned i=a.stats.faces;
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glBindTexture(GL_TEXTURE_2D,a.faces[i]);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,512,512,0,GL_RGBA,GL_UNSIGNED_BYTE,geometry.faces[i].data());
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        if(glGetError()!=GL_NO_ERROR)return fail("No se pudo subir una cara de cielo");
        a.stats.bytes+=geometry.faces[i].size();
        if(++a.stats.faces==5)a.stage=a.drawClouds?Impl::Stage::Clouds:Impl::Stage::Complete;
        return Ready()?LoadProgress::Complete:LoadProgress::Pending;
    }
    if(a.stage==Impl::Stage::Clouds){
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glGenTextures(1,&a.texture);
        glBindTexture(GL_TEXTURE_2D,a.texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,clouds.width,clouds.height,0,GL_RGBA,GL_UNSIGNED_BYTE,clouds.rgba.data());
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
        if(glGetError()!=GL_NO_ERROR)return fail("No se pudo subir la textura de nubes");
        a.stage=Impl::Stage::Mipmaps;
        return LoadProgress::Pending;
    }
    glBindTexture(GL_TEXTURE_2D,a.texture);
    glGenerateMipmap(GL_TEXTURE_2D);
    if(glGetError()!=GL_NO_ERROR)return fail("No se pudieron generar los mipmaps de las nubes");
    for(auto w=clouds.width,h=clouds.height;;w=w>1?w/2:1,h=h>1?h/2:1){
        a.stats.bytes+=std::uint64_t(w)*h*4;
        if(w==1&&h==1)break;
    }
    a.stage=Impl::Stage::Complete;
    return LoadProgress::Complete;
}
bool SkyView::Draw(const std::array<float,16>& camera,int width,int height,double seconds,const m2fxgl::State* entry){
    if(!Ready()||width<1||height<1||!std::isfinite(seconds)||seconds<0)return false;for(float f:camera)if(!std::isfinite(f))return false;
    m2fxgl::State state(entry);auto& a=*impl_;glViewport(0,0,width,height);
    glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_RASTERIZER_DISCARD);glDisable(GL_POLYGON_OFFSET_FILL);glDisable(GL_CULL_FACE);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_FALSE);glDepthRangef(0,1);
    glDisable(GL_BLEND);glUseProgram(a.program);glBindVertexArray(a.vao);glBindBuffer(GL_ARRAY_BUFFER,a.buffer);
    glUniformMatrix4fv(a.camera,1,GL_FALSE,camera.data());glUniform1i(a.cloud,0);glUniform1i(a.diffuse,0);
    glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);
    if(a.environment.textured){
        glUniform1i(a.cloud,2);glUniform2f(a.offset,0,0);glUniform2f(a.uvScale,1,1);
        for(unsigned i=0;i<5;++i){
            glBindTexture(GL_TEXTURE_2D,a.faces[i]);
            glDrawArrays(GL_TRIANGLES,i*6,6);++a.stats.draws;
        }
        if(!a.drawClouds)return true;
    }
    glBindTexture(GL_TEXTURE_2D,a.texture);
    a.stats.cloudOffset=m2::world::CloudOffset(a.environment,seconds);glUniform2fv(a.offset,1,a.stats.cloudOffset.data());glUniform2fv(a.uvScale,1,a.environment.cloudUV.data());
    if(!a.environment.textured){glDrawArrays(GL_TRIANGLES,0,a.count);++a.stats.draws;}
    if(!a.drawClouds)return true;
    glEnable(GL_BLEND);glBlendEquationSeparate(GL_FUNC_ADD,GL_FUNC_ADD);glBlendFuncSeparate(GL_ONE,GL_ONE_MINUS_SRC_COLOR,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    glUniform1i(a.cloud,1);glDrawArrays(GL_TRIANGLES,a.count,6);++a.stats.cloudDraws;return true;
}
