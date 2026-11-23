#include "WaterView.h"
#include "EffectGlState.h"
#include "FogShader.h"
#include <m2/assets/TextureDecoder.h>
#include <m2/world/ActorPicking.h>
#include <EGL/egl.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <stdexcept>
namespace {
using Key=m2::world::TerrainScene::CellKey;
void Need(bool b,const char* e){if(!b)throw std::runtime_error(e);}
struct State {m2fxgl::State common;GLint array=0;State(){glGetIntegerv(GL_TEXTURE_BINDING_2D_ARRAY,&array);}~State(){glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D_ARRAY,array);}};
GLuint Shader(GLenum type,const std::string& source){auto id=glCreateShader(type);const auto* s=source.c_str();glShaderSource(id,1,&s,nullptr);glCompileShader(id);GLint ok=0;glGetShaderiv(id,GL_COMPILE_STATUS,&ok);if(!ok){glDeleteShader(id);return 0;}return id;}
float Anisotropy(){GLint count=0;glGetIntegerv(GL_NUM_EXTENSIONS,&count);for(GLint i=0;i<count;++i){const auto* s=reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS,i));if(s&&std::string(s)=="GL_EXT_texture_filter_anisotropic"){GLfloat maximum=1;glGetFloatv(0x84ff,&maximum);return std::clamp(maximum,1.f,4.f);}}return 1;}
}
struct WaterView::Impl {
    struct Mesh {GLuint vao=0,buffer=0;unsigned vertices=0;std::vector<m2::world::WaterPatch> patches;};
    GLuint program=0,texture=0;GLint camera=-1,surface=-1,frame=-1,height=-1,textured=-1;m2foggl::Uniforms fog;
    std::map<Key,Mesh> meshes;std::string map;WaterViewStats stats;
    void Release(Mesh& m){glDeleteVertexArrays(1,&m.vao);glDeleteBuffers(1,&m.buffer);m.vao=m.buffer=0;}
};
WaterView::WaterView():impl_(new Impl){}WaterView::~WaterView(){Destroy();}
bool WaterView::Ready()const{return impl_->program&&!impl_->meshes.empty();}
const WaterViewStats& WaterView::Stats()const{return impl_->stats;}
void WaterView::Destroy(){auto& a=*impl_;if(eglGetCurrentContext()!=EGL_NO_CONTEXT){for(auto& [key,m]:a.meshes)a.Release(m);glDeleteTextures(1,&a.texture);glDeleteProgram(a.program);}a=Impl{};}
bool WaterView::Begin(const CharacterView::TextureReader& read,std::string& error){
    Destroy();error.clear();if(eglGetCurrentContext()==EGL_NO_CONTEXT){error="No hay contexto para el agua";return false;}State state;auto& a=*impl_;
    const std::string vertex=std::string(R"(#version 300 es
precision highp float;layout(location=0) in vec3 position;layout(location=1) in vec4 diffuse;
uniform mat4 camera;uniform float waterHeight;out vec2 uv;out vec4 color;
)")+m2foggl::Vertex+R"(
void main(){vec3 p=position+vec3(0.0,0.0,waterHeight);gl_Position=camera*vec4(p,1.0);uv=p.xy*vec2(0.00125,-0.00125);color=diffuse;fogVisibility=FogVisibility(gl_Position.w);}
)";
    const std::string fragment=std::string(R"(#version 300 es
precision highp float;uniform highp sampler2DArray surface;uniform float frame;uniform bool textured;
in vec2 uv;in vec4 color;out vec4 outputColor;
)")+m2foggl::Fragment+R"(
void main(){vec3 rgb=textured?texture(surface,vec3(uv,frame)).rgb:color.rgb;outputColor=vec4(ApplyFog(rgb),color.a);}
)";
    const auto vs=Shader(GL_VERTEX_SHADER,vertex),fs=Shader(GL_FRAGMENT_SHADER,fragment);if(!vs||!fs){if(vs)glDeleteShader(vs);if(fs)glDeleteShader(fs);error="No se compiló el agua";return false;}
    a.program=glCreateProgram();glAttachShader(a.program,vs);glAttachShader(a.program,fs);glLinkProgram(a.program);glDeleteShader(vs);glDeleteShader(fs);GLint ok=0;glGetProgramiv(a.program,GL_LINK_STATUS,&ok);
    if(!ok){error="No se enlazó el agua";Destroy();return false;}
    a.camera=glGetUniformLocation(a.program,"camera");a.surface=glGetUniformLocation(a.program,"surface");a.frame=glGetUniformLocation(a.program,"frame");a.height=glGetUniformLocation(a.program,"waterHeight");a.textured=glGetUniformLocation(a.program,"textured");a.fog.Find(a.program);
    try{
        GLint layers=0;glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS,&layers);Need(layers>=30,"No hay capas de textura suficientes para el agua");
        glGenTextures(1,&a.texture);glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);glBindTexture(GL_TEXTURE_2D_ARRAY,a.texture);glPixelStorei(GL_UNPACK_ALIGNMENT,1);glTexStorage3D(GL_TEXTURE_2D_ARRAY,9,GL_RGBA8,256,256,30);
        for(unsigned i=0;i<30;++i){char name[32];std::snprintf(name,sizeof(name),"frames/%02u.dds",i+1);std::vector<std::uint8_t> bytes;m2::assets::DecodedTexture image;
            if(!read||!read(name,bytes,error)||!m2::assets::DecodeTexture(bytes.data(),bytes.size(),image,error,256*256*4))throw std::runtime_error(error);
            Need(image.width==256&&image.height==256,"Fotograma original de agua incompatible");glTexSubImage3D(GL_TEXTURE_2D_ARRAY,0,0,0,i,256,256,1,GL_RGBA,GL_UNSIGNED_BYTE,image.rgba.data());
        }
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_T,GL_REPEAT);
        a.stats.anisotropy=Anisotropy();if(a.stats.anisotropy>1)glTexParameterf(GL_TEXTURE_2D_ARRAY,0x84fe,a.stats.anisotropy);a.stats.textureBytes=10485720;
        Need(glGetError()==GL_NO_ERROR,"Falló la carga de texturas del agua");return true;
    }catch(const std::exception& e){error=e.what();Destroy();return false;}
}
bool WaterView::Sync(const m2::world::TerrainScene& scene,const CellReader& read,std::string& error){
    auto& a=*impl_;error.clear();if(!a.program||!scene.Ready()||(!a.map.empty()&&a.map!=scene.Center().mapName)){error="Escena de agua incompatible";return false;}
    if(a.stats.revision==scene.Revision()&&!a.meshes.empty())return true;State state;std::map<Key,Impl::Mesh> staged;
    try{
        std::size_t wanted=0,staging=0;for(const auto& [key,cell]:scene.Cells()){
            const auto existing=a.meshes.find(key);if(existing!=a.meshes.end()){wanted+=existing->second.vertices*sizeof(m2::world::WaterVertex);continue;}
            m2::world::WaterCell data;if(!read||!read(cell,data,error))throw std::runtime_error(error);
            const auto bytes=data.vertices.size()*sizeof(m2::world::WaterVertex);wanted+=bytes;staging+=bytes;
            Need(wanted+a.stats.textureBytes<=GpuBudget&&a.stats.geometryBytes+staging+a.stats.textureBytes<=StagingBudget,"Agua fuera del presupuesto GPU");
            auto& mesh=staged[key];mesh.vertices=unsigned(data.vertices.size());mesh.patches=std::move(data.patches);
            if(!mesh.vertices)continue;
            for(auto& v:data.vertices){const auto c=v.color;v.color=((c>>16)&255)|(c&0xff00)|((c&255)<<16)|(c&0xff000000);}
            glGenVertexArrays(1,&mesh.vao);glBindVertexArray(mesh.vao);glGenBuffers(1,&mesh.buffer);glBindBuffer(GL_ARRAY_BUFFER,mesh.buffer);glBufferData(GL_ARRAY_BUFFER,bytes,data.vertices.data(),GL_STATIC_DRAW);
            glEnableVertexAttribArray(0);glEnableVertexAttribArray(1);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(m2::world::WaterVertex),nullptr);glVertexAttribPointer(1,4,GL_UNSIGNED_BYTE,GL_TRUE,sizeof(m2::world::WaterVertex),reinterpret_cast<void*>(12));
            Need(glGetError()==GL_NO_ERROR,"Falló la geometría de agua");
        }
        Need(wanted+a.stats.textureBytes<=GpuBudget,"Ventana de agua fuera del presupuesto GPU");
        for(auto it=a.meshes.begin();it!=a.meshes.end();)if(!scene.Cells().count(it->first)){a.Release(it->second);it=a.meshes.erase(it);++a.stats.evictions;}else ++it;
        a.stats.uploads+=staged.size();a.meshes.merge(staged);a.stats.cells=unsigned(a.meshes.size());a.stats.geometryBytes=wanted;a.stats.vertices=a.stats.patches=0;
        for(const auto& [key,m]:a.meshes){a.stats.vertices+=m.vertices;a.stats.patches+=unsigned(m.patches.size());}
        a.stats.revision=scene.Revision();a.map=scene.Center().mapName;return true;
    }catch(const std::exception& e){for(auto& [key,m]:staged)a.Release(m);error=e.what();return false;}
}
bool WaterView::Draw(const std::array<float,16>& matrix,std::array<float,3> eye,int width,int height,const m2::world::FogEnvironment& fog,float split,m2::world::WaterPose pose){
    auto& a=*impl_;a.stats.visible=a.stats.culled=0;if(!Ready()||width<=0||height<=0||!m2::world::ValidFog(fog)||!std::isfinite(split)||split<=0||pose.frame>=30||!std::isfinite(pose.height)||pose.height< -15||pose.height>0)return false;
    for(float f:matrix)if(!std::isfinite(f))return false;for(float f:eye)if(!std::isfinite(f))return false;
    struct Draw {const Impl::Mesh* mesh;const m2::world::WaterPatch* patch;float distance;};std::vector<Draw> draws;
    for(const auto& [key,m]:a.meshes)for(const auto& p:m.patches){m2::world::ActorPickCandidate b;b.id=1;b.minimum=p.minimum;b.maximum=p.maximum;
        if(!m2::world::ActorIntersectsFrustum(matrix,b)){++a.stats.culled;continue;}
        // Native quadtree uses the full 16x16 patch center and Chebyshev distance.
        const float x=float(key.first*25600+p.x*3200+1600),y=-float(key.second*25600+p.y*3200+1600);draws.push_back({&m,&p,std::max(std::abs(x-eye[0]),std::abs(y-eye[1]))});++a.stats.visible;
    }
    std::stable_sort(draws.begin(),draws.end(),[](const auto& x,const auto& y){return x.distance<y.distance;});State state;
    glViewport(0,0,width,height);glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_RASTERIZER_DISCARD);glDisable(GL_POLYGON_OFFSET_FILL);glDisable(GL_CULL_FACE);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_FALSE);glDepthRangef(0,1);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glUseProgram(a.program);glUniformMatrix4fv(a.camera,1,GL_FALSE,matrix.data());a.fog.Bind(fog);glUniform1i(a.surface,0);glUniform1f(a.frame,float(pose.frame));glUniform1f(a.height,pose.height);glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);glBindTexture(GL_TEXTURE_2D_ARRAY,a.texture);
    glBlendEquationSeparate(GL_FUNC_ADD,GL_FUNC_ADD);glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    bool near=true;glEnable(GL_BLEND);glUniform1i(a.textured,1);
    for(const auto& d:draws){if(near&&d.distance>=split){near=false;glDisable(GL_BLEND);glUniform1i(a.textured,0);}glBindVertexArray(d.mesh->vao);glDrawArrays(GL_TRIANGLES,GLint(d.patch->first),GLsizei(d.patch->count));++a.stats.draws;++a.stats.fogDraws;if(near)++a.stats.nearDraws;else ++a.stats.farDraws;}
    if(!draws.empty()){if(a.stats.frameMask&&a.stats.frame!=pose.frame)++a.stats.frameChanges;a.stats.frameMask|=1u<<pose.frame;}
    a.stats.frame=pose.frame;++a.stats.frames;return glGetError()==GL_NO_ERROR;
}
