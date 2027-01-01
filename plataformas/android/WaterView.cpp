#include "WaterView.h"
#include "EffectGlState.h"
#include "FogShader.h"
#include <m2/assets/TextureDecoder.h>
#include <m2/world/ActorPicking.h>
#include <EGL/egl.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <stdexcept>
namespace {
using Key=m2::world::TerrainScene::CellKey;
void Need(bool b,const char* e){if(!b)throw std::runtime_error(e);}
struct State {
    m2fxgl::State common;GLint array=0;
    explicit State(const m2fxgl::State* entry=nullptr):common(entry){
        if(!common.WorldSurface())glGetIntegerv(GL_TEXTURE_BINDING_2D_ARRAY,&array);
    }
    ~State(){glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D_ARRAY,array);}
};
GLuint Shader(GLenum type,const std::string& source){auto id=glCreateShader(type);const auto* s=source.c_str();glShaderSource(id,1,&s,nullptr);glCompileShader(id);GLint ok=0;glGetShaderiv(id,GL_COMPILE_STATUS,&ok);if(!ok){glDeleteShader(id);return 0;}return id;}
float Anisotropy(){GLint count=0;glGetIntegerv(GL_NUM_EXTENSIONS,&count);for(GLint i=0;i<count;++i){const auto* s=reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS,i));if(s&&std::string(s)=="GL_EXT_texture_filter_anisotropic"){GLfloat maximum=1;glGetFloatv(0x84ff,&maximum);return std::clamp(maximum,1.f,4.f);}}return 1;}
}
struct WaterView::Impl {
    struct Mesh {GLuint vao=0,buffer=0;unsigned vertices=0;std::vector<m2::world::WaterPatch> patches;};
    GLuint program=0,texture=0;GLint camera=-1,surface=-1,frame=-1,height=-1,textured=-1;m2foggl::Uniforms fog;
    std::map<Key,Mesh> meshes;std::string map;WaterViewStats stats;
    struct VisiblePatch {
        GLuint vao;
        GLint first;
        GLsizei count;
        float distance;
        std::size_t order;
    };
    std::vector<VisiblePatch> draws;
    std::map<Key,Mesh> neighbors;
    struct NeighborUpload {
        Key key;
        Mesh mesh;
        std::size_t offset=0;
    };
    std::optional<NeighborUpload> partialNeighbor;
    EGLContext context=EGL_NO_CONTEXT;
    EGLDisplay display=EGL_NO_DISPLAY;
    unsigned uploadedFrames=0;
    bool framesReady=false;
    std::optional<Key> initialCell;
    std::size_t initialCellOffset=0;
    bool OwnsContext()const{
        return context!=EGL_NO_CONTEXT&&context==eglGetCurrentContext()&&display==eglGetCurrentDisplay();
    }
    void UploadMesh(const std::vector<m2::world::WaterVertex>& vertices,Mesh& mesh,bool transfer=true){
        mesh.vertices=unsigned(vertices.size());
        if(!mesh.vertices)return;
        glGenVertexArrays(1,&mesh.vao);glBindVertexArray(mesh.vao);
        glGenBuffers(1,&mesh.buffer);glBindBuffer(GL_ARRAY_BUFFER,mesh.buffer);
        glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(m2::world::WaterVertex),transfer?vertices.data():nullptr,GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);glEnableVertexAttribArray(1);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(m2::world::WaterVertex),nullptr);
        glVertexAttribPointer(1,4,GL_UNSIGNED_BYTE,GL_TRUE,sizeof(m2::world::WaterVertex),reinterpret_cast<void*>(12));
        Need(glGetError()==GL_NO_ERROR&&mesh.vao&&mesh.buffer,"Falló la geometría de agua");
    }
    bool StepMesh(const std::vector<m2::world::WaterVertex>& vertices,Mesh& mesh,
                  std::size_t& offset,m2mapgl::TransferBudget& budget){
        if(!mesh.buffer)UploadMesh(vertices,mesh,false);
        const auto bytes=vertices.size()*sizeof(m2::world::WaterVertex);
        m2mapgl::StepBuffer(mesh.buffer,vertices.data(),bytes,offset,budget);
        Need(glGetError()==GL_NO_ERROR,"Falló la subida de geometría del agua");
        return offset==bytes;
    }
    void Publish(const m2::world::TerrainScene& scene){
        stats.cells=unsigned(meshes.size());
        stats.vertices=stats.patches=0;
        for(const auto& entry:meshes){
            stats.vertices+=entry.second.vertices;
            stats.patches+=unsigned(entry.second.patches.size());
        }
        stats.geometryBytes=std::size_t(stats.vertices)*sizeof(m2::world::WaterVertex);
        stats.revision=scene.Revision();
    }
    void Release(Mesh& m){glDeleteVertexArrays(1,&m.vao);glDeleteBuffers(1,&m.buffer);m.vao=m.buffer=0;}
    std::size_t NeighborBytes()const{
        std::size_t bytes=0;
        for(const auto& entry:neighbors)bytes+=entry.second.vertices*sizeof(m2::world::WaterVertex);
        return bytes;
    }
    void CancelPartialNeighbor(){
        if(!partialNeighbor)return;
        if(OwnsContext())Release(partialNeighbor->mesh);
        partialNeighbor.reset();
    }
    void CancelNeighbors(){
        CancelPartialNeighbor();
        if(neighbors.empty())return;
        if(OwnsContext())for(auto& entry:neighbors)Release(entry.second);
        neighbors.clear();
    }
    void AddMesh(m2::world::WaterCell&& data,Mesh& mesh){
        mesh.patches=std::move(data.patches);
        UploadMesh(data.vertices,mesh);
    }
};
WaterView::WaterView():impl_(new Impl){}WaterView::~WaterView(){Destroy();}
bool WaterView::Ready()const{return impl_->program&&!impl_->map.empty()&&!impl_->meshes.empty();}
const WaterViewStats& WaterView::Stats()const{return impl_->stats;}
void WaterView::Destroy(){auto& a=*impl_;a.CancelNeighbors();if(a.OwnsContext()){for(auto& [key,m]:a.meshes)a.Release(m);glDeleteTextures(1,&a.texture);if(a.program)glDeleteProgram(a.program);}a=Impl{};}
bool WaterView::Begin(std::string& error){
    Destroy();error.clear();if(eglGetCurrentContext()==EGL_NO_CONTEXT){error="No hay contexto para el agua";return false;}State state;auto& a=*impl_;
    a.context=eglGetCurrentContext();a.display=eglGetCurrentDisplay();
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
void main(){
    vec3 rgb=color.rgb;
    if(textured){
        // A texture array does not filter between layers. Wrap the last
        // pair explicitly, preserving the original 70 ms keyframes.
        float layer=floor(frame);
        float nextLayer=layer>=29.0?0.0:layer+1.0;
        rgb=mix(texture(surface,vec3(uv,layer)).rgb,
                texture(surface,vec3(uv,nextLayer)).rgb,fract(frame));
    }
    outputColor=vec4(ApplyFog(rgb),color.a);
}
)";
    const auto vs=Shader(GL_VERTEX_SHADER,vertex),fs=Shader(GL_FRAGMENT_SHADER,fragment);if(!vs||!fs){if(vs)glDeleteShader(vs);if(fs)glDeleteShader(fs);error="No se compiló el agua";return false;}
    a.program=glCreateProgram();glAttachShader(a.program,vs);glAttachShader(a.program,fs);glLinkProgram(a.program);glDeleteShader(vs);glDeleteShader(fs);GLint ok=0;glGetProgramiv(a.program,GL_LINK_STATUS,&ok);
    if(!ok){error="No se enlazó el agua";Destroy();return false;}
    a.camera=glGetUniformLocation(a.program,"camera");a.surface=glGetUniformLocation(a.program,"surface");a.frame=glGetUniformLocation(a.program,"frame");a.height=glGetUniformLocation(a.program,"waterHeight");a.textured=glGetUniformLocation(a.program,"textured");a.fog.Find(a.program);
    try{
        GLint layers=0;glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS,&layers);Need(layers>=int(FrameCount),"No hay capas de textura suficientes para el agua");
        glGenTextures(1,&a.texture);glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);
        glBindTexture(GL_TEXTURE_2D_ARRAY,a.texture);
        glTexStorage3D(GL_TEXTURE_2D_ARRAY,9,GL_RGBA8,FrameSize,FrameSize,FrameCount);
        Need(a.texture&&glGetError()==GL_NO_ERROR,"No se pudo reservar la textura del agua");
        a.stats.textureBytes=TextureBytes;
        return true;
    }catch(const std::exception& e){error=e.what();Destroy();return false;}
}
bool WaterView::UploadFrames(Frames& frames,unsigned count,std::string& error){
    auto& a=*impl_;
    error.clear();
    if(!a.OwnsContext()||!a.texture||!count||count>FrameCount-a.uploadedFrames){
        error="Lote de fotogramas de agua incompatible";
        return false;
    }
    State state;
    m2fxgl::TextureUnpackState unpack;
    glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);
    glBindTexture(GL_TEXTURE_2D_ARRAY,a.texture);
    const auto end=a.uploadedFrames+count;
    for(;a.uploadedFrames<end;++a.uploadedFrames){
        auto& image=frames[a.uploadedFrames];
        if(image.width!=FrameSize||image.height!=FrameSize||image.rgba.size()!=FrameBytes){
            error="Fotograma original de agua incompatible";
            return false;
        }
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY,0,0,0,a.uploadedFrames,FrameSize,FrameSize,1,GL_RGBA,GL_UNSIGNED_BYTE,image.rgba.data());
        if(glGetError()!=GL_NO_ERROR){error="Falló la subida de una capa del agua";return false;}
        image={};
    }
    return true;
}
bool WaterView::FinishFrames(std::string& error){
    auto& a=*impl_;
    error.clear();
    if(!a.OwnsContext()||!a.texture||a.uploadedFrames!=FrameCount||a.framesReady){
        error="Faltan fotogramas para publicar el agua";
        return false;
    }
    State state;
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D_ARRAY,a.texture);
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_T,GL_REPEAT);
    a.stats.anisotropy=Anisotropy();
    if(a.stats.anisotropy>1)glTexParameterf(GL_TEXTURE_2D_ARRAY,0x84fe,a.stats.anisotropy);
    if(glGetError()!=GL_NO_ERROR){error="Falló la configuración de las texturas del agua";return false;}
    a.framesReady=true;
    return true;
}
m2mapgl::Progress WaterView::StepInitialCell(Key key,m2::world::WaterCell& data,m2mapgl::TransferBudget& budget,
                                          std::string& error){
    using m2mapgl::Progress;
    auto& a=*impl_;
    error.clear();
    try{
        Need(a.OwnsContext()&&a.program&&a.framesReady&&a.map.empty()&&(!a.initialCell||*a.initialCell==key),
             "Celda de agua incompatible");
        const auto bytes=data.vertices.size()*sizeof(m2::world::WaterVertex);
        State state;
        if(!a.initialCell){
            Need(a.meshes.size()<m2::world::TerrainScene::MaxCells&&!a.meshes.count(key),"Celda de agua duplicada");
            Need(a.stats.geometryBytes+a.stats.textureBytes+bytes<=GpuBudget,"Agua fuera del presupuesto GPU");
            a.initialCell=key;
        }
        auto& mesh=a.meshes[key];
        if(!a.StepMesh(data.vertices,mesh,a.initialCellOffset,budget))return Progress::Pending;
        mesh.patches=std::move(data.patches);
        a.initialCell.reset();
        a.initialCellOffset=0;
        a.stats.geometryBytes+=bytes;
        ++a.stats.uploads;
        return Progress::Complete;
    }catch(const std::exception& cause){
        error=cause.what();
        Destroy();
        return Progress::Failed;
    }
}
bool WaterView::PublishInitial(const m2::world::TerrainScene& scene,std::string& error){
    auto& a=*impl_;
    if(!a.OwnsContext()||!a.framesReady||a.initialCell||!scene.Ready()||!a.map.empty()||a.meshes.size()!=scene.Cells().size()||
       !std::all_of(a.meshes.begin(),a.meshes.end(),[&](const auto& entry){return scene.Cells().count(entry.first)!=0;})){
        error="Ventana inicial de agua incompleta";
        return false;
    }
    a.map=scene.Center().mapName;
    a.Publish(scene);
    return true;
}
m2mapgl::Progress WaterView::StepNeighbor(const m2::world::TerrainData& cell,const m2::world::WaterCell& data,
                                          m2mapgl::TransferBudget& budget,std::string& error,const m2fxgl::State* entry){
    using m2mapgl::Progress;
    auto& a=*impl_;
    const Key key{cell.cellX,cell.cellY};
    try{
        Need(a.OwnsContext()&&Ready()&&a.map==cell.mapName&&!a.meshes.count(key),"Celda de agua vecina incompatible");
        if(a.neighbors.count(key))return Progress::Complete;
        if(!a.partialNeighbor){
            Need(a.neighbors.size()<m2::world::TerrainScene::MaxCells,"Demasiadas celdas de agua en precarga");
            const auto bytes=data.vertices.size()*sizeof(m2::world::WaterVertex);
            Need(a.stats.geometryBytes+a.stats.textureBytes+a.NeighborBytes()+bytes<=StagingBudget,
                 "Precarga de agua fuera del presupuesto GPU");
            a.partialNeighbor.emplace(Impl::NeighborUpload{key,{},0});
        }
        auto& pending=*a.partialNeighbor;
        Need(pending.key==key,"La precarga de agua cambió de celda");
        State state(entry);
        if(!a.StepMesh(data.vertices,pending.mesh,pending.offset,budget))return Progress::Pending;
        pending.mesh.patches=data.patches;
        a.neighbors.emplace(key,std::move(pending.mesh));
        a.partialNeighbor.reset();
        return Progress::Complete;
    }catch(const std::exception& cause){
        a.CancelPartialNeighbor();
        error=cause.what();
        return Progress::Failed;
    }
}
void WaterView::RetainNeighbors(const m2::world::TerrainScene::PreparedCells& retained){
    auto& a=*impl_;
    if(retained.empty()){
        a.CancelNeighbors();
        return;
    }
    if(a.partialNeighbor&&!retained.count(a.partialNeighbor->key))a.CancelPartialNeighbor();
    const bool ownsContext=a.OwnsContext();
    for(auto it=a.neighbors.begin();it!=a.neighbors.end();){
        if(retained.count(it->first)){
            ++it;
            continue;
        }
        if(ownsContext)a.Release(it->second);
        it=a.neighbors.erase(it);
    }
}
void WaterView::CancelNeighbors(){impl_->CancelNeighbors();}
bool WaterView::PrepareWindow(const m2::world::TerrainScene::CellRefs& window,const CellReader& read,
                               std::string& error,bool fromPrefetch,std::size_t& reusedBytes){
    auto& a=*impl_;
    error.clear();
    if(!a.OwnsContext()||!Ready()||window.empty()||window.size()>m2::world::TerrainScene::MaxCells){
        error="Escena de agua incompatible";
        return false;
    }
    std::optional<State> state;
    try{
        if(a.partialNeighbor){
            state.emplace();
            auto& pending=*a.partialNeighbor;
            const auto cell=window.find(pending.key);
            if(fromPrefetch&&cell!=window.end()){
                Need(cell->second->mapName==a.map&&!a.meshes.count(pending.key),"La precarga no coincide con la celda de agua");
                m2::world::WaterCell data;
                if(!read||!read(*cell->second,data,error))return false;
                Need(data.vertices.size()==pending.mesh.vertices,"Cambió la geometría de agua precargada");
                const auto retained=pending.offset;
                const auto bytes=data.vertices.size()*sizeof(m2::world::WaterVertex);
                Need(a.stats.geometryBytes+a.stats.textureBytes+a.NeighborBytes()+bytes<=StagingBudget,
                     "Precarga de agua fuera del presupuesto GPU");
                m2mapgl::TransferBudget remaining{bytes,1};
                Need(a.StepMesh(data.vertices,pending.mesh,pending.offset,remaining),"No se completó la precarga de agua");
                pending.mesh.patches=std::move(data.patches);
                a.neighbors.emplace(pending.key,std::move(pending.mesh));
                a.partialNeighbor.reset();
                reusedBytes+=retained;
            }else a.CancelPartialNeighbor();
        }
        std::size_t wanted=0,staging=a.NeighborBytes();
        for(const auto& [key,cell]:window){
            Need(cell->mapName==a.map,"Celda de agua de otro mapa");
            const auto existing=a.meshes.find(key);if(existing!=a.meshes.end()){wanted+=existing->second.vertices*sizeof(m2::world::WaterVertex);continue;}
            const auto neighbor=a.neighbors.find(key);
            if(neighbor!=a.neighbors.end()){wanted+=neighbor->second.vertices*sizeof(m2::world::WaterVertex);continue;}
            m2::world::WaterCell data;if(!read||!read(*cell,data,error))return false;
            const auto bytes=data.vertices.size()*sizeof(m2::world::WaterVertex);wanted+=bytes;staging+=bytes;
            Need(wanted+a.stats.textureBytes<=GpuBudget&&a.stats.geometryBytes+staging+a.stats.textureBytes<=StagingBudget,"Agua fuera del presupuesto GPU");
            if(!state)state.emplace();
            a.AddMesh(std::move(data),a.neighbors[key]);
        }
        Need(wanted+a.stats.textureBytes<=GpuBudget,"Ventana de agua fuera del presupuesto GPU");
        return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
void WaterView::PublishWindow(const m2::world::TerrainScene& scene){
    auto& a=*impl_;
    for(const auto& item:scene.Cells()){
        if(auto node=a.neighbors.extract(item.first);!node.empty()){
            a.meshes.insert(std::move(node));
            ++a.stats.uploads;
        }
    }
    a.CancelNeighbors();
    for(auto it=a.meshes.begin();it!=a.meshes.end();){
        if(scene.Cells().count(it->first)){++it;continue;}
        a.Release(it->second);it=a.meshes.erase(it);++a.stats.evictions;
    }
    a.Publish(scene);
}
bool WaterView::Draw(const std::array<float,16>& matrix,std::array<float,3> eye,int width,int height,const m2::world::FogEnvironment& fog,float split,m2::world::WaterPose pose,const m2fxgl::State* entry){
    auto& a=*impl_;a.stats.visible=a.stats.culled=0;if(!Ready()||width<=0||height<=0||!m2::world::ValidFog(fog)||!std::isfinite(split)||split<=0||pose.frame>=FrameCount||!std::isfinite(pose.height)||pose.height< -15||pose.height>0)return false;
    for(float f:matrix)if(!std::isfinite(f))return false;for(float f:eye)if(!std::isfinite(f))return false;
    auto& draws=a.draws;
    draws.clear();
    for(const auto& [key,m]:a.meshes)for(const auto& p:m.patches){m2::world::ActorPickCandidate b;b.id=1;b.minimum=p.minimum;b.maximum=p.maximum;
        if(!m2::world::ActorIntersectsFrustum(matrix,b)){++a.stats.culled;continue;}
        // Native quadtree uses the full 16x16 patch center and Chebyshev distance.
        const float x=float(key.first*25600+p.x*3200+1600),y=-float(key.second*25600+p.y*3200+1600);draws.push_back({m.vao,GLint(p.first),GLsizei(p.count),std::max(std::abs(x-eye[0]),std::abs(y-eye[1])),draws.size()});++a.stats.visible;
    }
    if(draws.empty()){
        a.stats.frame=pose.frame;
        ++a.stats.frames;
        return true;
    }
    std::sort(draws.begin(),draws.end(),[](const auto& x,const auto& y){
        if(x.distance==y.distance)return x.order<y.order;
        return x.distance<y.distance;
    });
    State state(entry);
    glViewport(0,0,width,height);glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_RASTERIZER_DISCARD);glDisable(GL_POLYGON_OFFSET_FILL);glDisable(GL_CULL_FACE);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_FALSE);glDepthRangef(0,1);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glUseProgram(a.program);glUniformMatrix4fv(a.camera,1,GL_FALSE,matrix.data());a.fog.Bind(fog);glUniform1i(a.surface,0);glUniform1f(a.frame,float(pose.frame)+pose.blend);glUniform1f(a.height,pose.height);glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);glBindTexture(GL_TEXTURE_2D_ARRAY,a.texture);
    glBlendEquationSeparate(GL_FUNC_ADD,GL_FUNC_ADD);glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    bool near=true;glEnable(GL_BLEND);glUniform1i(a.textured,1);
    GLuint boundVao=0;
    for(const auto& d:draws){if(near&&d.distance>=split){near=false;glDisable(GL_BLEND);glUniform1i(a.textured,0);}if(boundVao!=d.vao){glBindVertexArray(d.vao);boundVao=d.vao;}glDrawArrays(GL_TRIANGLES,d.first,d.count);++a.stats.draws;++a.stats.fogDraws;if(near)++a.stats.nearDraws;else ++a.stats.farDraws;}
    if(a.stats.frameMask&&a.stats.frame!=pose.frame)++a.stats.frameChanges;
    a.stats.frameMask|=1u<<pose.frame;
    a.stats.frame=pose.frame;++a.stats.frames;return glGetError()==GL_NO_ERROR;
}
