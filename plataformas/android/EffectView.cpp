#include "EffectView.h"
#include "EffectPass.h"
#include <EGL/egl.h>
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {
constexpr std::array<GLenum,4> ParticleSources{GL_SRC_ALPHA,GL_ZERO,GL_ONE,GL_SRC_COLOR};
constexpr auto MaxEffectVertices=std::max(m2::effects::MaxEffectParticles*12,m2::effects::MaxEffectMeshIndices);
struct Vertex {float x,y,z,u,v,r,g,b,a;};
struct Vec {float x,y,z;};
Vec operator+(Vec a,Vec b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
Vec operator-(Vec a,Vec b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
Vec operator*(Vec a,float scale){return {a.x*scale,a.y*scale,a.z*scale};}
Vec Cross(Vec a,Vec b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
float Length(Vec a){return std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z);}
Vec Normalize(Vec a){
    const float n=Length(a);
    return n>1e-6f?a*(1.f/n):Vec{};
}
Vec Direction(const m2::model::Matrix4& m,Vec v){
    return {m[0]*v.x+m[4]*v.y+m[8]*v.z,m[1]*v.x+m[5]*v.y+m[9]*v.z,m[2]*v.x+m[6]*v.y+m[10]*v.z};
}
GLuint Shader(GLenum type,const char* code){
    const GLuint shader=glCreateShader(type);glShaderSource(shader,1,&code,nullptr);glCompileShader(shader);
    GLint okay=0;glGetShaderiv(shader,GL_COMPILE_STATUS,&okay);if(!okay){glDeleteShader(shader);return 0;}return shader;
}
}
struct EffectView::Impl {
    GLuint program=0,vao=0,buffer=0;GLint camera=-1,diffuse=-1;
    std::vector<GLuint> textures;EffectViewStats stats;
    void Prepare(const m2::model::Matrix4& view,int width,int height,GLenum blendMode,GLenum destination=GL_ONE,
                 bool depth=true,bool opaque=false)const;
    void Upload(const Vertex* data,unsigned count)const;
    void Submit(unsigned texture,unsigned first,unsigned count)const;
    void DrawVertices(unsigned texture,const std::vector<Vertex>&)const;
};
EffectView::EffectView():impl_(new Impl){}
EffectView::~EffectView(){Destroy();}
void EffectView::Destroy(){
    auto& a=*impl_;if(eglGetCurrentContext()!=EGL_NO_CONTEXT){
        if(a.program)glDeleteProgram(a.program);if(a.vao)glDeleteVertexArrays(1,&a.vao);if(a.buffer)glDeleteBuffers(1,&a.buffer);
        if(!a.textures.empty())glDeleteTextures(GLsizei(a.textures.size()),a.textures.data());
    }
    a=Impl{};
}
bool EffectView::Ready()const{return impl_->program&&!impl_->textures.empty();}
const EffectViewStats& EffectView::Stats()const{return impl_->stats;}
void EffectView::ResetStats(){auto bytes=impl_->stats.textureBytes;impl_->stats={};impl_->stats.textureBytes=bytes;}
bool EffectView::Load(const std::vector<m2::assets::DecodedTexture>& images,std::string& error){
    Destroy();error.clear();if(images.empty()||images.size()>m2::effects::MaxEffectTextures||eglGetCurrentContext()==EGL_NO_CONTEXT){error="Faltan texturas originales de partículas";return false;}
    std::size_t total=0;for(const auto& t:images){
        if(!t.width||!t.height||t.width>1024||t.height>1024||t.rgba.size()!=std::uint64_t(t.width)*t.height*4){error="Textura de efecto incompatible";return false;}
        total+=t.rgba.size();
    }
    if(total>2*1024*1024){error="Efectos fuera del presupuesto de texturas";return false;}
    m2fxgl::State state;auto& a=*impl_;
    const auto vs=Shader(GL_VERTEX_SHADER,R"(#version 300 es
layout(location=0) in vec3 position;
layout(location=1) in vec2 uv;
layout(location=2) in vec4 tint;
uniform mat4 camera;
out vec2 textureUV;out vec4 color;
void main(){gl_Position=camera*vec4(position,1.0);textureUV=uv;color=tint;}
)");
    const auto fs=Shader(GL_FRAGMENT_SHADER,R"(#version 300 es
precision mediump float;
uniform sampler2D diffuse;
in vec2 textureUV;in vec4 color;out vec4 result;
void main(){result=clamp(texture(diffuse,textureUV)*color,0.0,1.0);}
)");
    if(!vs||!fs){if(vs)glDeleteShader(vs);if(fs)glDeleteShader(fs);error="No se pudo compilar el efecto";return false;}
    a.program=glCreateProgram();glAttachShader(a.program,vs);glAttachShader(a.program,fs);glLinkProgram(a.program);glDeleteShader(vs);glDeleteShader(fs);
    GLint okay=0;glGetProgramiv(a.program,GL_LINK_STATUS,&okay);if(!okay){Destroy();error="No se pudo enlazar el efecto";return false;}
    a.camera=glGetUniformLocation(a.program,"camera");a.diffuse=glGetUniformLocation(a.program,"diffuse");
    glGenVertexArrays(1,&a.vao);glBindVertexArray(a.vao);glGenBuffers(1,&a.buffer);glBindBuffer(GL_ARRAY_BUFFER,a.buffer);
    glBufferData(GL_ARRAY_BUFFER,MaxEffectVertices*sizeof(Vertex),nullptr,GL_DYNAMIC_DRAW);
    for(unsigned i=0;i<3;++i)glEnableVertexAttribArray(i);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);
    glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,u)));
    glVertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,r)));
    glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    for(const auto& t:images){GLuint id=0;glGenTextures(1,&id);a.textures.push_back(id);glBindTexture(GL_TEXTURE_2D,id);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,t.width,t.height,0,GL_RGBA,GL_UNSIGNED_BYTE,t.rgba.data());
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    }
    a.stats.textureBytes=total;return true;
}
bool EffectView::Draw(const std::vector<m2::effects::FlatParticle>& particles,const m2::model::Matrix4& camera,
                      const std::array<float,3>& position,float heading,const m2::model::Matrix4& bone,int width,int height,
                      bool alphaBlend,ParticleSourceBlend source,float colorMultiplier,bool destinationAlpha,bool destinationSourceAlpha){
    auto& a=*impl_;a.stats.live=0;
    if(!Ready()||eglGetCurrentContext()==EGL_NO_CONTEXT||width<=0||height<=0||particles.empty()||particles.size()>m2::effects::MaxEffectParticles||!std::isfinite(heading))return false;
    for(auto v:camera)if(!std::isfinite(v))return false;for(auto v:bone)if(!std::isfinite(v))return false;for(auto v:position)if(!std::isfinite(v))return false;
    const float radians=heading*3.141592654f/180.f,c=std::cos(radians),s=std::sin(radians);
    const auto model=m2::model::ComposeAttachment({c,s,0,0,-s,c,0,0,0,0,1,0,position[0],position[1],position[2],1},bone);
    const float lieRotation=-std::atan2(model[1],model[5]);
    const auto right=Normalize({camera[0],camera[4],camera[8]});
    const auto cameraUp=Normalize({camera[1],camera[5],camera[9]});
    const auto forward=Normalize({camera[3],camera[7],camera[11]});
    // Stable texture order as before. Count the vertices first, then emit
    // directly into a single packed array shared by views on this GL thread.
    static thread_local std::array<Vertex,m2::effects::MaxEffectParticles*18> packed;
    std::array<unsigned,m2::effects::MaxEffectTextures> ends{};
    std::array<bool,m2::effects::MaxEffectParticles> valid{};
    for(std::size_t index=0;index<particles.size();++index){
        const auto& q=particles[index];
        if(q.texture>=a.textures.size()||!std::isfinite(q.halfX)||!std::isfinite(q.halfY)||!std::isfinite(q.rotation)||
           q.halfX<0||q.halfY<0||q.halfX>16384||q.halfY>16384)continue;
        using Face=m2::effects::ParticleFacing;
        valid[index]=true;
        ends[q.texture]+=q.facing==Face::ThreeFaces||q.facing==Face::ThreeFaceStretch?18u:
                         q.facing==Face::TwoFaces||q.facing==Face::TwoFaceStretch?12u:6u;
    }
    unsigned total=0;
    for(auto& count:ends){const auto n=count;count=total;total+=n;}
    if(!total)return false;
    for(std::size_t index=0;index<particles.size();++index){
        if(!valid[index])continue;
        const auto& q=particles[index];
        const auto center=Direction(model,{q.x,q.y,q.z})+Vec{model[12],model[13],model[14]};
        Vec along{},across{};
        switch(q.facing){
        case m2::effects::ParticleFacing::Ground:{
            const auto angle=q.rotation*3.141592654f/180.f+lieRotation;
            const float co=std::cos(angle),si=std::sin(angle);
            along={co*q.halfY,-si*q.halfY,0};
            across={si*q.halfX,co*q.halfX,0};
            break;}
        case m2::effects::ParticleFacing::Camera:{
            const float angle=q.rotation*3.141592654f/180.f;
            const float co=std::cos(angle),si=std::sin(angle);
            along=(right*co+Cross(forward,right)*si)*q.halfY;
            across=(cameraUp*co+Cross(forward,cameraUp)*si)*(-q.halfX);
            break;}
        case m2::effects::ParticleFacing::ThreeFaces:
        case m2::effects::ParticleFacing::TwoFaces:
        case m2::effects::ParticleFacing::Vertical:{
            constexpr Vec up{0,0,1};
            const auto cross=Normalize(Cross(up,forward));
            if(q.rotation==0.f){
                along=up*q.halfY;
                across=cross*(-q.halfX);
            }else{
                const auto angle=q.rotation*3.141592654f/180.f;
                const float c=-std::sin(angle),s=std::cos(angle);
                along=(up*c-cross*s)*q.halfY;
                across=(cross*c+up*s)*(-q.halfX);
            }
            break;}
        case m2::effects::ParticleFacing::ThreeFaceStretch:
        case m2::effects::ParticleFacing::TwoFaceStretch:
        case m2::effects::ParticleFacing::Stretch:{
            const auto& delta=q.displacement;
            const auto axis=Direction(model,{delta[0],delta[1],delta[2]});
            const auto distance=Length(axis);
            const auto up=distance>1e-6f?axis*((1.f+std::log1p(distance))/distance):Vec{0,0,1};
            along=up*q.halfY;
            across=Normalize(Cross(up,forward))*(-q.halfX);
            break;}
        }
        const float colorScale=colorMultiplier*(q.modulate2x?2.f:1.f);
        const auto vertex=[&](Vec p,float u,float v){
            return Vertex{p.x,p.y,p.z,u,v,q.color[0]*colorScale,q.color[1]*colorScale,q.color[2]*colorScale,q.color[3]};
        };
        auto& cursor=ends[q.texture];
        const auto emit=[&](Vec up,Vec cross){
            const Vertex points[]={vertex(center-up+cross,0,1),vertex(center-up-cross,0,0),
                                   vertex(center+up+cross,1,1),vertex(center+up-cross,1,0)};
            for(unsigned corner:{0u,1u,2u,2u,1u,3u})packed[cursor++]=points[corner];
            ++a.stats.quads;
        };
        const auto turnedPlane=[&](float c,float s){
            const auto turn=[&](Vec v){return Vec{v.x*c-v.y*s,v.y*c+v.x*s,v.z};};
            emit(turn(along),turn(across));
        };
        if(q.facing==m2::effects::ParticleFacing::TwoFaces||q.facing==m2::effects::ParticleFacing::TwoFaceStretch){
            turnedPlane(.866025404f,-.5f);turnedPlane(.866025404f,.5f);
        }else{
            emit(along,across);
            if(q.facing==m2::effects::ParticleFacing::ThreeFaces||q.facing==m2::effects::ParticleFacing::ThreeFaceStretch){
                turnedPlane(.5f,-.866025404f);turnedPlane(.5f,.866025404f);
            }
        }
        ++a.stats.live;
        a.stats.textureMask|=1u<<q.texture;
    }
    m2fxgl::EffectPass::DrawGuard state;
    const auto destination=destinationSourceAlpha?GL_SRC_ALPHA:destinationAlpha?GL_DST_ALPHA:alphaBlend?GL_ONE_MINUS_SRC_ALPHA:GL_ONE;
    a.Prepare(camera,width,height,ParticleSources[static_cast<unsigned>(source)],destination);
    // Three-face particles can exceed the existing 2048-vertex VBO. Split
    // only at triangle boundaries, including within a single texture run.
    constexpr unsigned capacity=MaxEffectVertices/3*3;
    for(unsigned base=0;base<total;base+=capacity){
        const auto limit=std::min(total,base+capacity);
        a.Upload(packed.data()+base,limit-base);
        unsigned start=0;
        for(unsigned i=0;i<a.textures.size();++i){
            const auto first=std::max(start,base),last=std::min(ends[i],limit);
            if(first<last)a.Submit(i,first-base,last-first);
            start=ends[i];
        }
    }
    if(a.stats.live)++a.stats.draws;
    return a.stats.live!=0;
}
void EffectView::Impl::Prepare(const m2::model::Matrix4& view,int width,int height,GLenum blendMode,GLenum destination,
                               bool depth,bool opaque)const{
    using Pass=m2fxgl::EffectPass;
    auto* cache=Pass::ActiveBindings();
    const bool first=!cache||!cache->program;
    if(first){
        glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_RASTERIZER_DISCARD);glDisable(GL_POLYGON_OFFSET_FILL);
        glDepthFunc(GL_LEQUAL);glDepthRangef(0,1);glBlendEquationSeparate(GL_FUNC_ADD,GL_FUNC_ADD);
        glDisable(GL_CULL_FACE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);
    }
    if(first||cache->width!=width||cache->height!=height)glViewport(0,0,width,height);
    if(first||cache->depth!=depth)m2fxgl::Enabled(GL_DEPTH_TEST,depth);
    if(first||cache->opaque!=opaque){
        glDepthMask(opaque?GL_TRUE:GL_FALSE);
        m2fxgl::Enabled(GL_BLEND,!opaque);
    }
    if(first||cache->source!=blendMode||cache->destination!=destination)
        glBlendFuncSeparate(blendMode,destination,GL_SRC_ALPHA,destination);
    const bool changed=first||cache->program!=program;
    if(changed){
        glUseProgram(program);glUniform1i(diffuse,0);
        glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,buffer);
    }
    if(changed||cache->camera!=view)glUniformMatrix4fv(camera,1,GL_FALSE,view.data());
    if(cache)*cache={program,cache->texture,width,height,blendMode,destination,view,depth,opaque};
}
void EffectView::Impl::Upload(const Vertex* data,unsigned count)const{
    glBufferSubData(GL_ARRAY_BUFFER,0,GLsizeiptr(count*sizeof(Vertex)),data);
    m2fxgl::EffectPass::RecordUpload();
}
void EffectView::Impl::Submit(unsigned texture,unsigned first,unsigned count)const{
    auto* cache=m2fxgl::EffectPass::ActiveBindings();
    if(!cache||cache->texture!=textures[texture]){
        glBindTexture(GL_TEXTURE_2D,textures[texture]);
        if(cache)cache->texture=textures[texture];
    }
    glDrawArrays(GL_TRIANGLES,GLint(first),GLsizei(count));
    m2fxgl::EffectPass::RecordDraw();
}
void EffectView::Impl::DrawVertices(unsigned texture,const std::vector<Vertex>& vertices)const{
    Upload(vertices.data(),unsigned(vertices.size()));
    Submit(texture,0,unsigned(vertices.size()));
}
void EffectView::DrawOverlay(const std::vector<EffectOverlayVertex>& triangles,unsigned whiteTexture,
                             const m2::model::Matrix4& camera,int width,int height,bool depth,bool additive){
    auto& a=*impl_;
    if(!Ready()||triangles.empty()||triangles.size()%3||whiteTexture>=a.textures.size()||width<=0||height<=0)return;
    m2fxgl::EffectPass::DrawGuard state;
    a.Prepare(camera,width,height,GL_SRC_ALPHA,additive?GL_ONE:GL_ONE_MINUS_SRC_ALPHA,depth);
    constexpr std::size_t batch=MaxEffectVertices/3*3;
    std::vector<Vertex> vertices;
    vertices.reserve(std::min(batch,triangles.size()));
    for(std::size_t first=0;first<triangles.size();first+=batch){
        vertices.clear();
        const auto last=std::min(triangles.size(),first+batch);
        for(auto i=first;i<last;++i){
            const auto& [x,y,z]=triangles[i].position;
            const auto& [r,g,b,alpha]=triangles[i].color;
            vertices.push_back({x,y,z,.5f,.5f,r,g,b,alpha});
        }
        a.DrawVertices(whiteTexture,vertices);
    }
}
bool EffectView::DrawTrail(const std::vector<std::array<float,3>>& points,unsigned texture,
                           const m2::model::Matrix4& camera,int width,int height){
    auto& a=*impl_;
    if(!Ready()||eglGetCurrentContext()==EGL_NO_CONTEXT||width<=0||height<=0||
       points.size()<2||points.size()>10||texture>=a.textures.size())return false;
    const auto forward=Normalize({camera[3],camera[7],camera[11]});
    std::vector<Vertex> vertices;
    vertices.reserve((points.size()-1)*6);
    const auto point=[&](std::size_t i){return Vec{points[i][0],points[i][1],points[i][2]};};
    for(std::size_t i=1;i<points.size();++i){
        const auto start=point(i-1),end=point(i);
        const auto normal=Normalize(Cross(end-start,forward));
        const auto radius=[&](std::size_t index){return 7.f*float(10-points.size()+index)/9.f;};
        const auto at=[](Vec v){return Vertex{v.x,v.y,v.z,.5f,.5f,77.f/255.f,158.f/255.f,1.f,.8f};};
        const auto left=normal*radius(i-1),right=normal*radius(i);
        const auto l0=at(start-left),r0=at(start+left),l1=at(end-right),r1=at(end+right);
        vertices.insert(vertices.end(),{l0,r0,l1,l1,r0,r1});
    }
    m2fxgl::EffectPass::DrawGuard state;
    a.Prepare(camera,width,height,GL_SRC_ALPHA);
    a.DrawVertices(texture,vertices);
    return true;
}
bool EffectView::DrawMeshes(const std::vector<m2::effects::EffectMeshInstance>& meshes,unsigned texture,
                            const m2::model::Matrix4& camera,const m2::model::Matrix4& world,int width,int height,
                            bool alphaBlend,ParticleSourceBlend source,bool inverseDestinationAlpha,bool opaque){
    auto& a=*impl_;
    a.stats.liveMeshes=0;
    if(!Ready()||eglGetCurrentContext()==EGL_NO_CONTEXT||meshes.empty()||meshes.size()>24||
       texture>=a.textures.size()||width<=0||height<=0)return false;
    for(auto value:camera)if(!std::isfinite(value))return false;
    for(auto value:world)if(!std::isfinite(value))return false;
    m2fxgl::EffectPass::DrawGuard state;
    a.Prepare(camera,width,height,ParticleSources[static_cast<unsigned>(source)],inverseDestinationAlpha?GL_ONE_MINUS_DST_ALPHA:alphaBlend?GL_ONE_MINUS_SRC_ALPHA:GL_ONE,true,opaque);
    std::vector<Vertex> vertices;
    for(const auto& mesh:meshes){
        if(!mesh.vertices||mesh.vertices->empty()||mesh.vertices->size()>m2::effects::MaxEffectMeshIndices||mesh.vertices->size()%3)continue;
        vertices.clear();
        vertices.reserve(mesh.vertices->size());
        for(const auto& v:*mesh.vertices){
            const auto p=Direction(world,{v.x+mesh.offset[0],v.y+mesh.offset[1],v.z+mesh.offset[2]});
            vertices.push_back({p.x+world[12],p.y+world[13],p.z+world[14],v.u,v.v,mesh.tint[0],mesh.tint[1],mesh.tint[2],mesh.tint[3]});
        }
        a.DrawVertices(texture,vertices);
        ++a.stats.liveMeshes;
        a.stats.meshTriangles+=unsigned(vertices.size()/3);
    }
    if(a.stats.liveMeshes)++a.stats.meshDraws;
    return a.stats.liveMeshes!=0;
}
