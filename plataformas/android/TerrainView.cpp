#include "TerrainView.h"
#include <m2/world/TerrainBands.h>
#include "EffectGlState.h"
#include "MapGpuUpload.h"
#include "FogShader.h"
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <string_view>
#include <utility>
#include <vector>

namespace {
struct Vec3{float x,y,z;};
Vec3 Sub(Vec3 a,Vec3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
Vec3 Cross(Vec3 a,Vec3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
float Dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
Vec3 Normal(Vec3 v){const float d=std::sqrt(Dot(v,v));return {v.x/d,v.y/d,v.z/d};}
using Matrix=std::array<float,16>;
Matrix Multiply(const Matrix& a,const Matrix& b){Matrix output{};for(unsigned c=0;c<4;++c)for(unsigned r=0;r<4;++r)for(unsigned k=0;k<4;++k)output[c*4+r]+=a[k*4+r]*b[c*4+k];return output;}
Matrix View(Vec3 eye,Vec3 target){
    const auto forward=Normal(Sub(target,eye)),right=Normal(Cross(forward,{0,0,1})),up=Cross(right,forward);
    return {right.x,up.x,-forward.x,0,right.y,up.y,-forward.y,0,right.z,up.z,-forward.z,0,-Dot(right,eye),-Dot(up,eye),Dot(forward,eye),1};
}
Matrix Perspective(float aspect){const float f=1/std::tan(42.f*3.141592654f/360.f),near=10,far=300000;return {f/aspect,0,0,0,0,f,0,0,0,0,(far+near)/(near-far),-1,0,0,2*far*near/(near-far),0};}
// The common guard owns unit zero. Terrain also uses texture arrays and units 1-4.
struct State {
    m2fxgl::State common;
    GLint texture[5]{},arrayTexture[5]{},sampler[5]{};
    GLfloat clearDepth=1;
    explicit State(const m2fxgl::State* entry=nullptr):common(entry){
        if(common.WorldSurface())return;
        glGetFloatv(GL_DEPTH_CLEAR_VALUE,&clearDepth);
        for(unsigned i=0;i<5;++i){
            glActiveTexture(GL_TEXTURE0+i);
            if(i){glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture[i]);glGetIntegerv(GL_SAMPLER_BINDING,&sampler[i]);}
            glGetIntegerv(GL_TEXTURE_BINDING_2D_ARRAY,&arrayTexture[i]);
        }
        glActiveTexture(GL_TEXTURE0);
    }
    ~State(){
        glClearDepthf(clearDepth);
        for(unsigned i=0;i<5;++i){
            glActiveTexture(GL_TEXTURE0+i);
            if(i){glBindTexture(GL_TEXTURE_2D,texture[i]);glBindSampler(i,sampler[i]);}
            glBindTexture(GL_TEXTURE_2D_ARRAY,arrayTexture[i]);
        }
    }
};
GLuint Shader(GLenum type,const char* source,std::string& error){
    GLuint shader=glCreateShader(type);if(!shader){error="No se pudo reservar un shader del terreno.";return 0;}
    glShaderSource(shader,1,&source,nullptr);glCompileShader(shader);GLint okay=0;glGetShaderiv(shader,GL_COMPILE_STATUS,&okay);
    if(!okay){std::array<char,1024> log{};glGetShaderInfoLog(shader,log.size(),nullptr,log.data());error="Shader del terreno: "+std::string(log.data());glDeleteShader(shader);return 0;}return shader;
}
}


#include <map>
#include <stdexcept>
#include <limits>
#include <optional>
struct TerrainView::Impl {
    using Key=std::pair<unsigned,unsigned>;
    struct Cell {m2::world::TerrainVisibility visibility;GLuint vao=0,vertices=0,indices=0,texture=0,tiles=0,shadow=0;GLsizei count=0;std::size_t geometry=0,image=0;};
    struct CellUpload {
        std::vector<m2::world::TerrainVertex> vertices;
        std::size_t vertexBytes=0,indexBytes=0;
        unsigned minimapRow=0;
    };
    struct NeighborUpload {
        Key key;
        Cell cell;
        CellUpload upload;
    };
    std::optional<NeighborUpload> partialNeighbor;
    static constexpr std::size_t Budget=64*1024*1024;
    EGLContext context=EGL_NO_CONTEXT;
    EGLDisplay display=EGL_NO_DISPLAY;
    GLuint program=0;GLint matrixLocation=-1,samplerLocation=-1;
    GLuint materialTexture=0;GLint tileLocation=-1,materialLocation=-1,materialCountLocation=-1,uvLocation=-1;
    std::size_t materialBytes=0;unsigned materialCount=0;std::vector<float> materialUvs;float anisotropy=1;
    struct MaterialUpload {
        GLuint texture=0;
        unsigned uploaded=0;
        std::size_t bytes=0;
        const std::vector<TerrainMaterial>* source=nullptr;
        std::vector<float> uvs;
    } materialUpload;
    std::map<Key,Cell> cells;std::string mapName;std::int32_t baseX=0,baseY=0;
    std::map<Key,Cell> neighbors;
    Vec3 spawn{},focus{},eyeOffset{176,-1650,1760};Matrix transform{};bool drawn=false,mapLocal=false;
    TerrainViewStats stats;
    GLuint dynamicTexture=0;Matrix dynamicMatrix{};GLint dynamicSampler=-1,dynamicTransform=-1,dynamicEnabled=-1;
    ShadowReader shadowReader;m2::world::TerrainShadowLight shadowLight;
    GLint shadowLocation=-1,shadowEnabled=-1,lightEnabled=-1,lightDirection=-1,lightAmbient=-1,lightDiffuse=-1,materialDiffuse=-1,materialAmbient=-1,materialEmissive=-1;
    m2::world::FogEnvironment fog; m2foggl::Uniforms fogUniforms;
    static void Delete(Cell& cell){
        if(eglGetCurrentContext()!=EGL_NO_CONTEXT){
            if(cell.texture)glDeleteTextures(1,&cell.texture);if(cell.indices)glDeleteBuffers(1,&cell.indices);
            if(cell.tiles)glDeleteTextures(1,&cell.tiles);
            if(cell.shadow)glDeleteTextures(1,&cell.shadow);
            if(cell.vertices)glDeleteBuffers(1,&cell.vertices);if(cell.vao)glDeleteVertexArrays(1,&cell.vao);
        }cell={};
    }
    bool OwnsContext()const{
        return context!=EGL_NO_CONTEXT&&context==eglGetCurrentContext()&&display==eglGetCurrentDisplay();
    }
    void CancelMaterialUpload(){
        if(materialUpload.texture&&OwnsContext())glDeleteTextures(1,&materialUpload.texture);
        materialUpload={};
    }
    void Destroy(){
        if(OwnsContext()){
            for(auto& item:cells)Delete(item.second);
            if(program)glDeleteProgram(program);if(materialTexture)glDeleteTextures(1,&materialTexture);
        }
        CancelMaterialUpload();CancelNeighbors();
        cells.clear();context=EGL_NO_CONTEXT;display=EGL_NO_DISPLAY;
        program=materialTexture=0;materialBytes=materialCount=0;materialUvs.clear();anisotropy=1;drawn=false;stats={};dynamicTexture=0;dynamicMatrix={};shadowReader={};shadowLight={};}
    ~Impl(){Destroy();}
    bool Initialize(std::string& error){
        context=eglGetCurrentContext();display=eglGetCurrentDisplay();
        const std::string vertex=std::string("#version 300 es\n")+m2foggl::Vertex+R"(
layout(location=0) in vec3 position;
layout(location=1) in vec2 uv;
layout(location=2) in vec3 normal;
uniform mat4 transform;
out vec2 mapUV;
out vec2 patternUV;
out float light;
out vec3 nativeLight;
out vec2 dynamicUV;uniform mat4 dynamicMatrix;
uniform bool directionalEnabled;
uniform vec3 lightDirection,lightAmbient,lightDiffuse,materialDiffuse,materialAmbient,materialEmissive;
void main(){dynamicUV=(dynamicMatrix*vec4(position,1.0)).xy;mapUV=uv;patternUV=vec2(position.x,-position.y)/3200.0;light=0.78+0.22*max(dot(normalize(normal),normalize(vec3(-0.4,0.3,1.0))),0.0);nativeLight=clamp(materialEmissive+(directionalEnabled?materialAmbient*lightAmbient+materialDiffuse*lightDiffuse*max(dot(normal,-normalize(lightDirection)),0.0):vec3(0.0)),0.0,1.0);gl_Position=transform*vec4(position,1.0);fogVisibility=FogVisibility(gl_Position.w);}
)";
        const std::string fragment=std::string("#version 300 es\nprecision highp float;\n")+m2foggl::Fragment+R"(
uniform sampler2D originalMinimap;
uniform sampler2D originalShadow;
uniform bool shadowsEnabled;
uniform sampler2D dynamicShadow;uniform bool dynamicEnabled;in vec2 dynamicUV;
uniform highp usampler2D tileIds;
uniform highp sampler2DArray originalMaterials;
uniform int materialCount;
uniform vec4 materialUV[32];
in vec2 mapUV;
in vec2 patternUV;
in float light;
in vec3 nativeLight;
out vec4 color;
vec3 LitGround(vec3 base){
    if(!shadowsEnabled)return ApplyFog(base*light);
    // Outside the shadow projector the PC uses a white border. Clamping
    // the outermost texel can stretch character shadows across the ground.
    vec3 projected=vec3(1.0);
    if(dynamicEnabled){
        vec3 tap=texture(dynamicShadow,dynamicUV).rgb;
        if(all(greaterThanEqual(dynamicUV,vec2(0.0)))&&all(lessThanEqual(dynamicUV,vec2(1.0))))projected=tap;
    }
    vec3 shade=texture(originalShadow,mapUV).rgb*nativeLight*projected;
    return ApplyFog(base)*mix(vec3(1.0),shade,clamp(fogVisibility,0.0,1.0));
}
vec3 sampleMaterial(int id,vec2 dx,vec2 dy){
    if(id<1||id>materialCount)return texture(originalMinimap,mapUV).rgb;
    vec4 rule=materialUV[id-1];return textureGrad(originalMaterials,vec3(patternUV*rule.xy+vec2(rule.z,-rule.w),float(id-1)),dx*rule.xy,dy*rule.xy).rgb;
}
void main(){
    if(materialCount==0){color=vec4(LitGround(texture(originalMinimap,mapUV).rgb),1.0);return;}
    vec2 grid=mapUV*256.0+0.5;ivec2 at=ivec2(floor(grid));vec2 f=smoothstep(vec2(0.0),vec2(1.0),fract(grid));
    vec2 dx=dFdx(patternUV),dy=dFdy(patternUV);
    int a=int(texelFetch(tileIds,at,0).r),b=int(texelFetch(tileIds,at+ivec2(1,0),0).r);
    int c=int(texelFetch(tileIds,at+ivec2(0,1),0).r),d=int(texelFetch(tileIds,at+ivec2(1,1),0).r);
    // Identical tile IDs use identical UVs and gradients. Keep the original
    // bilinear blend on boundaries, including the minimap fallback.
    vec3 base=sampleMaterial(a,dx,dy);
    if(a!=b||a!=c||a!=d){
        vec3 top=mix(base,sampleMaterial(b,dx,dy),f.x);
        vec3 bottom=mix(sampleMaterial(c,dx,dy),sampleMaterial(d,dx,dy),f.x);
        base=mix(top,bottom,f.y);
    }
    // PC renders unlit splats, then a lit shadow pass with white fog and
    // ZERO/SRCCOLOR blending. Preserve that order rather than fogging once.
    color=vec4(LitGround(base),1.0);
}
)";
        const auto vs=Shader(GL_VERTEX_SHADER,vertex.c_str(),error);if(!vs)return false;
        const auto fs=Shader(GL_FRAGMENT_SHADER,fragment.c_str(),error);if(!fs){glDeleteShader(vs);return false;}
        program=glCreateProgram();glAttachShader(program,vs);glAttachShader(program,fs);glLinkProgram(program);glDeleteShader(vs);glDeleteShader(fs);
        GLint okay=0;glGetProgramiv(program,GL_LINK_STATUS,&okay);if(!okay){error="No se pudo enlazar el shader del terreno.";return false;}
        matrixLocation=glGetUniformLocation(program,"transform");samplerLocation=glGetUniformLocation(program,"originalMinimap");
        tileLocation=glGetUniformLocation(program,"tileIds");materialLocation=glGetUniformLocation(program,"originalMaterials");fogUniforms.Find(program);materialCountLocation=glGetUniformLocation(program,"materialCount");uvLocation=glGetUniformLocation(program,"materialUV[0]");
        shadowLocation=glGetUniformLocation(program,"originalShadow");shadowEnabled=glGetUniformLocation(program,"shadowsEnabled");lightEnabled=glGetUniformLocation(program,"directionalEnabled");lightDirection=glGetUniformLocation(program,"lightDirection");lightAmbient=glGetUniformLocation(program,"lightAmbient");lightDiffuse=glGetUniformLocation(program,"lightDiffuse");materialDiffuse=glGetUniformLocation(program,"materialDiffuse");materialAmbient=glGetUniformLocation(program,"materialAmbient");materialEmissive=glGetUniformLocation(program,"materialEmissive");dynamicSampler=glGetUniformLocation(program,"dynamicShadow");dynamicTransform=glGetUniformLocation(program,"dynamicMatrix");dynamicEnabled=glGetUniformLocation(program,"dynamicEnabled");return true;
    }
    static bool Valid(const m2::world::TerrainData& data,std::string& error){
        if(data.vertices.size()!=129*129||data.Indices().size()!=128*128*6||data.tiles.size()!=258*258||data.minimap.width==0||data.minimap.height==0||
           data.minimap.width>1024||data.minimap.height>1024||data.minimap.rgba.size()!=std::size_t(data.minimap.width)*data.minimap.height*4||
           !std::all_of(data.Indices().begin(),data.Indices().end(),[&](std::uint16_t i){return i<data.vertices.size();})||
           !std::all_of(data.vertices.begin(),data.vertices.end(),[](const auto& v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z)&&std::isfinite(v.u)&&std::isfinite(v.v)&&std::isfinite(v.nx)&&std::isfinite(v.ny)&&std::isfinite(v.nz);})){error="Datos de terreno incompletos.";return false;}
        GLint maximum=0;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maximum);
        if(data.minimap.width>unsigned(maximum)||data.minimap.height>unsigned(maximum)){error="Textura fuera del límite del dispositivo.";return false;}return true;
    }
    const m2::world::TerrainVertex* CellVertices(const m2::world::TerrainData& data,
                                                std::vector<m2::world::TerrainVertex>& vertices)const{
        const auto* source=data.vertices.data();
        // The spider entrance uses a smooth collision ramp under individual
        // steps. Lower only the GPU backing by one riser, leaving physics intact.
        const float underlay=data.mapName=="metin2_map_spiderdungeon"?32.f:0.f;
        if(mapLocal||underlay){
            vertices=data.vertices;
            for(auto& v:vertices){
                if(mapLocal){v.x+=float(data.cellX*25600);v.y-=float(data.cellY*25600);}
                v.z-=underlay;
            }
            source=vertices.data();
        }
        return source;
    }
    static void CellGeometry(const m2::world::TerrainData& data,Cell& cell,
                             const m2::world::TerrainVertex* source,bool uploadIndices){
        glGenVertexArrays(1,&cell.vao);glBindVertexArray(cell.vao);glGenBuffers(1,&cell.vertices);glBindBuffer(GL_ARRAY_BUFFER,cell.vertices);
        glBufferData(GL_ARRAY_BUFFER,data.vertices.size()*sizeof(m2::world::TerrainVertex),source,GL_STATIC_DRAW);
        glGenBuffers(1,&cell.indices);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,cell.indices);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,data.Indices().size()*sizeof(std::uint16_t),uploadIndices?data.Indices().data():nullptr,GL_STATIC_DRAW);
        using Vertex=m2::world::TerrainVertex;
        glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,x)));
        glEnableVertexAttribArray(1);glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,u)));
        glEnableVertexAttribArray(2);glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,nx)));
    }
    static void CellMinimap(const m2::world::TerrainData& data,Cell& cell,const void* pixels){
        glActiveTexture(GL_TEXTURE0);
        glGenTextures(1,&cell.texture);glBindTexture(GL_TEXTURE_2D,cell.texture);glBindSampler(0,0);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,data.minimap.width,data.minimap.height,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    }
    static void CellTiles(const m2::world::TerrainData& data,Cell& cell){
        glActiveTexture(GL_TEXTURE0);
        glGenTextures(1,&cell.tiles);glBindTexture(GL_TEXTURE_2D,cell.tiles);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);glTexImage2D(GL_TEXTURE_2D,0,GL_R8UI,258,258,0,GL_RED_INTEGER,GL_UNSIGNED_BYTE,data.tiles.data());
    }
    static std::size_t CellBytes(const m2::world::TerrainData& data,bool shaded){
        return data.vertices.size()*sizeof(m2::world::TerrainVertex)+data.Indices().size()*sizeof(std::uint16_t)+
            data.minimap.rgba.size()+data.tiles.size()+(shaded?256*256*4:0);
    }
    static void CountCell(const m2::world::TerrainData& data,Cell& cell){
        cell.count=GLsizei(data.Indices().size());
        cell.geometry=data.vertices.size()*sizeof(m2::world::TerrainVertex)+data.Indices().size()*sizeof(std::uint16_t);
        cell.image=data.minimap.rgba.size()+data.tiles.size()+(cell.shadow?256*256*4:0);
    }
    bool UploadValidated(const m2::world::TerrainData& data,Cell& cell,std::string& error,
                         const m2::assets::DecodedTexture* shadow=nullptr){
        m2fxgl::TextureUnpackState unpack;
        std::vector<m2::world::TerrainVertex> vertices;
        const auto* source=CellVertices(data,vertices);
        cell.visibility.Build(source,data.Indices().data());
        CellGeometry(data,cell,source,true);
        CellMinimap(data,cell,data.minimap.rgba.data());
        CellTiles(data,cell);
        if(!cell.vao||!cell.vertices||!cell.indices||!cell.texture||!cell.tiles||glGetError()!=GL_NO_ERROR){error="Falló la carga gráfica del terreno.";Delete(cell);return false;}
        if(shadow){
            if(!ShadowTexture(*shadow,cell.shadow,error)){Delete(cell);return false;}
        }else if(shadowReader&&!ShadowTexture(data,shadowReader,cell.shadow,error)){Delete(cell);return false;}
        CountCell(data,cell);
        return true;
    }
    bool StepCell(const m2::world::TerrainData& data,const m2::assets::DecodedTexture& shadow,Cell& output,
                  CellUpload& pending,std::size_t occupied,m2mapgl::TransferBudget& budget,std::string& error,bool world=false){
        m2fxgl::TextureUnpackState unpack(world);
        if(!output.vao){
            if(!Valid(data,error))throw std::runtime_error(error);
            if(occupied>Budget||CellBytes(data,true)>Budget-occupied)
                throw std::runtime_error("El terreno excede el presupuesto GPU de 64 MiB.");
            const auto* source=CellVertices(data,pending.vertices);
            output.visibility.Build(source,data.Indices().data());
            CellGeometry(data,output,nullptr,false);
            CellMinimap(data,output,nullptr);
            if(!output.vao||!output.vertices||!output.indices||!output.texture||glGetError()!=GL_NO_ERROR)
                throw std::runtime_error("No se pudo reservar la celda de terreno.");
        }
        const auto vertexBytes=data.vertices.size()*sizeof(m2::world::TerrainVertex);
        const auto indexBytes=data.Indices().size()*sizeof(std::uint16_t);
        const auto* vertices=pending.vertices.empty()?data.vertices.data():pending.vertices.data();
        m2mapgl::StepBuffer(output.vertices,vertices,vertexBytes,pending.vertexBytes,budget);
        m2mapgl::StepBuffer(output.indices,data.Indices().data(),indexBytes,pending.indexBytes,budget);
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("Falló la subida de geometría del terreno.");
        if(pending.vertexBytes!=vertexBytes||pending.indexBytes!=indexBytes)return false;

        if(pending.minimapRow<data.minimap.height&&budget.operations){
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D,output.texture);
            m2mapgl::StepRgbaRows(data.minimap,pending.minimapRow,budget);
            if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("Falló la subida del minimapa.");
        }
        if(pending.minimapRow<data.minimap.height)return false;

        if(!output.tiles){
            if(!budget.operations||budget.bytes<data.tiles.size())return false;
            CellTiles(data,output);
            budget.Consume(data.tiles.size());
            if(!output.tiles||glGetError()!=GL_NO_ERROR)throw std::runtime_error("Falló la subida de teselas del terreno.");
        }
        const auto shadowBytes=shadow.rgba.size();
        if(!budget.operations||budget.bytes<shadowBytes)return false;
        if(!ShadowTexture(shadow,output.shadow,error))throw std::runtime_error(error);
        budget.Consume(shadowBytes);
        CountCell(data,output);
        return true;
    }
    bool AddCell(const Key& key,const m2::world::TerrainData& data,std::map<Key,Cell>& target,
                 std::size_t& usedBytes,std::string& error,const m2::assets::DecodedTexture* shadow=nullptr){
        if(!Valid(data,error))return false;
        const auto bytes=CellBytes(data,shadow||shadowReader);
        if(usedBytes>Budget||bytes>Budget-usedBytes){
            error="El terreno excede el presupuesto GPU de 64 MiB.";
            return false;
        }
        auto inserted=target.try_emplace(key);
        if(!inserted.second){error="La celda del terreno ya está cargada.";return false;}
        if(!UploadValidated(data,inserted.first->second,error,shadow))return false;
        usedBytes+=bytes;
        return true;
    }
    void SetScene(const m2::world::TerrainScene& scene){
        mapLocal=true;
        const auto& center=scene.Center();
        mapName=center.mapName;baseX=center.baseX;baseY=center.baseY;
        const auto size=m2::world::MapTerrain::CellSize;
        spawn=focus={center.cellX*size+center.spawnX,-(center.cellY*size+center.spawnY),center.spawnHeight};
    }
    static bool ShadowTexture(const m2::world::TerrainData& data,const ShadowReader& reader,GLuint& texture,std::string& error){
        m2::assets::DecodedTexture image;
        return reader&&reader(data,image,error)&&ShadowTexture(image,texture,error);
    }
    static bool ShadowTexture(const m2::assets::DecodedTexture& image,GLuint& texture,std::string& error){
        if(image.width!=256||image.height!=256||image.rgba.size()!=256*256*4){error="Mapa de sombra incompatible";return false;}
        glActiveTexture(GL_TEXTURE3);glBindSampler(3,0);glGenTextures(1,&texture);glBindTexture(GL_TEXTURE_2D,texture);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,256,256,0,GL_RGBA,GL_UNSIGNED_BYTE,image.rgba.data());glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        if(!texture||glGetError()!=GL_NO_ERROR){if(texture)glDeleteTextures(1,&texture);texture=0;error="Falló la textura de sombra";return false;}return true;
    }
    void Counts(){stats.cells=std::uint32_t(cells.size());stats.vertices=stats.cells*16641;stats.indices=stats.cells*98304;stats.geometryBytes=0;stats.textureBytes=materialBytes;stats.materialLayers=materialCount;stats.anisotropy=anisotropy;
        stats.shadowCells=0;stats.shadowBytes=0;for(const auto& item:cells){stats.geometryBytes+=item.second.geometry;stats.textureBytes+=item.second.image;if(item.second.shadow){++stats.shadowCells;stats.shadowBytes+=256*256*4;}}}
    std::size_t NeighborBytes()const{
        std::size_t bytes=0;
        for(const auto& entry:neighbors)bytes+=entry.second.geometry+entry.second.image;
        return bytes;
    }
    void CancelPartialNeighbor(){
        if(!partialNeighbor)return;
        if(OwnsContext())Delete(partialNeighbor->cell);
        partialNeighbor.reset();
    }
    void CancelNeighbors(){
        CancelPartialNeighbor();
        if(neighbors.empty())return;
        if(OwnsContext())for(auto& entry:neighbors)Delete(entry.second);
        neighbors.clear();
    }
    bool PrepareWindow(const m2::world::TerrainScene::CellRefs& window,std::string& error,
                       const ShadowImages* prepared,std::size_t& reusedBytes){
        error.clear();
        if(!OwnsContext()||window.empty()||window.size()>m2::world::TerrainScene::MaxCells){
            error="Ventana de terreno inválida.";
            return false;
        }
        try{
            std::size_t usedBytes=stats.geometryBytes+stats.textureBytes+NeighborBytes();
            std::optional<State> state;
            if(partialNeighbor){
                state.emplace();
                auto& pending=*partialNeighbor;
                const auto cell=window.find(pending.key);
                if(prepared&&cell!=window.end()){
                    const auto& data=*cell->second;
                    if(data.mapName!=mapName||data.baseX!=baseX||data.baseY!=baseY||cells.count(pending.key))
                        throw std::runtime_error("La precarga no coincide con la celda de terreno.");
                    const auto bytes=CellBytes(data,true);
                    if(usedBytes>Budget||bytes>Budget-usedBytes)
                        throw std::runtime_error("El terreno excede el presupuesto GPU de 64 MiB.");
                    const auto& uploaded=pending.upload;
                    const auto retained=uploaded.vertexBytes+uploaded.indexBytes+
                        std::size_t(uploaded.minimapRow)*data.minimap.width*4+(pending.cell.tiles?data.tiles.size():0);
                    // At the boundary, finish only the portion still missing from the reserved cell.
                    m2mapgl::TransferBudget remaining{bytes,8};
                    if(!StepCell(data,prepared->at(pending.key),pending.cell,pending.upload,usedBytes,remaining,error))
                        throw std::runtime_error("No se completó la precarga de terreno.");
                    neighbors.emplace(pending.key,std::move(pending.cell));
                    partialNeighbor.reset();
                    reusedBytes+=retained;
                    usedBytes+=bytes;
                }else CancelPartialNeighbor();
            }
            for(const auto& [key,cell]:window){
                if(cell->mapName!=mapName||cell->baseX!=baseX||cell->baseY!=baseY)
                    throw std::runtime_error("Celda de otro mapa.");
                if(cells.count(key)||neighbors.count(key))continue;
                const m2::assets::DecodedTexture* shadow=nullptr;
                if(prepared){
                    const auto image=prepared->find(key);
                    if(image!=prepared->end())shadow=&image->second;
                }
                if(!state)state.emplace();
                if(!AddCell(key,*cell,neighbors,usedBytes,error,shadow))return false;
            }
            return true;
        }catch(const std::exception& cause){error=cause.what();return false;}
    }
    void PublishWindow(const m2::world::TerrainScene& scene){
        for(const auto& item:scene.Cells()){
            if(auto node=neighbors.extract(item.first);!node.empty()){
                cells.insert(std::move(node));
                ++stats.uploads;
            }
        }
        CancelNeighbors();
        for(auto it=cells.begin();it!=cells.end();){
            if(scene.Cells().count(it->first)){++it;continue;}
            Delete(it->second);it=cells.erase(it);++stats.evictions;
        }
        stats.revision=scene.Revision();Counts();
    }
};
struct TerrainView::StagedLoad {
    const m2::world::TerrainScene* source=nullptr;
    std::uint64_t revision=0;
    std::size_t total=0,completed=0;
    Impl::CellUpload upload;
    std::unique_ptr<Impl> view;
};
TerrainView::TerrainView():impl_(new Impl){}
TerrainView::~TerrainView()=default;
bool TerrainView::Load(const m2::world::TerrainData& data,std::string& error){
    CancelLoad();
    error.clear();if(eglGetCurrentContext()==EGL_NO_CONTEXT){error="No hay contexto gráfico para el terreno.";return false;}State state;
    auto next=std::make_unique<Impl>();if(!next->Initialize(error))return false;
    auto inserted=next->cells.emplace(Impl::Key{data.cellX,data.cellY},Impl::Cell{});
    if(!Impl::Valid(data,error)||!next->UploadValidated(data,inserted.first->second,error))return false;
    next->spawn=next->focus={data.spawnX,-data.spawnY,data.spawnHeight};next->stats.uploads=1;next->Counts();impl_.swap(next);return true;
}
bool TerrainView::Load(const m2::world::TerrainScene& scene,std::string& error){
    CancelLoad();
    error.clear();if(eglGetCurrentContext()==EGL_NO_CONTEXT){error="No hay contexto gráfico para el terreno.";return false;}State state;
    if(!scene.Ready()){error="No hay terreno cargado.";return false;}
    auto next=std::make_unique<Impl>();next->SetScene(scene);
    m2::world::TerrainScene::CellRefs window;
    for(const auto& [key,cell]:scene.Cells())window.emplace(key,&cell);
    std::size_t reusedBytes=0;
    if(!next->Initialize(error)||!next->PrepareWindow(window,error,nullptr,reusedBytes))return false;
    next->PublishWindow(scene);
    impl_.swap(next);return true;
}
TerrainView::LoadProgress TerrainView::StepLoad(const m2::world::TerrainScene& scene,ShadowImages& shadows,
                                                m2mapgl::TransferBudget& budget,std::string& error){
    error.clear();
    try{
        if(eglGetCurrentContext()==EGL_NO_CONTEXT||!scene.Ready()||scene.Cells().size()>m2::world::TerrainScene::MaxCells)
            throw std::runtime_error("No hay una escena gráfica válida para cargar el terreno.");
        State state;
        if(!staged_){
            if(shadows.size()!=scene.Cells().size())throw std::runtime_error("Faltan sombras para la ventana inicial.");
            auto pending=std::make_unique<StagedLoad>();
            pending->source=&scene;
            pending->revision=scene.Revision();
            pending->total=scene.Cells().size();
            pending->view=std::make_unique<Impl>();
            pending->view->SetScene(scene);
            if(!pending->view->Initialize(error))return LoadProgress::Failed;
            staged_=std::move(pending);
            return LoadProgress::Pending;
        }
        auto& next=*staged_->view;
        if(staged_->source!=&scene||staged_->revision!=scene.Revision()||!next.OwnsContext())
            throw std::runtime_error("Cambió la escena durante la subida de terreno.");
        auto& pending=*staged_;
        if(pending.completed==pending.total)return LoadProgress::Complete;
        const auto cell=std::next(scene.Cells().begin(),pending.completed);
        const auto& data=cell->second;
        const auto shadow=shadows.find(cell->first);
        if(shadow==shadows.end())throw std::runtime_error("Falta la sombra de una celda de terreno.");
        std::size_t occupied=next.stats.geometryBytes+next.stats.textureBytes;
        if(impl_->OwnsContext())occupied+=impl_->stats.geometryBytes+impl_->stats.textureBytes+impl_->NeighborBytes();
        if(!next.StepCell(data,shadow->second,next.cells[cell->first],pending.upload,occupied,budget,error))
            return LoadProgress::Pending;
        shadows.erase(shadow);
        ++next.stats.uploads;
        next.Counts();
        ++pending.completed;
        pending.upload.vertexBytes=pending.upload.indexBytes=0;
        pending.upload.minimapRow=0;
        pending.upload.vertices.clear();
        return pending.completed==pending.total?LoadProgress::Complete:LoadProgress::Pending;
    }catch(const std::exception& cause){
        CancelLoad();
        error=cause.what();
        return LoadProgress::Failed;
    }
}
bool TerrainView::CommitLoad(std::uint64_t revision,const m2::world::TerrainShadowLight& light,ShadowReader reader,
                             std::string& error){
    if(!staged_||StagedCells()!=staged_->total||staged_->view->stats.shadowCells!=staged_->total||
       !staged_->view->OwnsContext()||!m2::world::ValidTerrainShadow(light)||!reader){
        error="Faltan celdas para publicar el terreno.";
        return false;
    }
    staged_->view->stats.revision=revision;
    staged_->view->shadowLight=light;
    staged_->view->shadowReader=std::move(reader);
    impl_.swap(staged_->view);
    CancelLoad();
    return true;
}
std::size_t TerrainView::StagedCells()const{return staged_?staged_->completed:0;}
void TerrainView::CancelLoad(){staged_.reset();}
TerrainView::LoadProgress TerrainView::StepNeighbor(const m2::world::TerrainData& cell,
                                                    const m2::assets::DecodedTexture& shadow,
                                                    m2mapgl::TransferBudget& budget,std::string& error,const m2fxgl::State* entry){
    auto& a=*impl_;
    const Impl::Key key{cell.cellX,cell.cellY};
    if(!a.OwnsContext()||!Ready()||!a.mapLocal||!a.shadowReader||a.mapName!=cell.mapName||
       a.baseX!=cell.baseX||a.baseY!=cell.baseY||a.cells.count(key)){
        error="Celda gráfica vecina incompatible.";
        return LoadProgress::Failed;
    }
    if(a.neighbors.count(key))return LoadProgress::Complete;
    try{
        if(a.neighbors.size()>=m2::world::TerrainScene::MaxCells||(a.partialNeighbor&&a.partialNeighbor->key!=key))
            throw std::runtime_error("La precarga de terreno cambió de celda.");
        if(!a.partialNeighbor)a.partialNeighbor.emplace(Impl::NeighborUpload{key,{},{}});
        auto& pending=*a.partialNeighbor;
        State state(entry);
        const auto occupied=a.stats.geometryBytes+a.stats.textureBytes+a.NeighborBytes();
        if(!a.StepCell(cell,shadow,pending.cell,pending.upload,occupied,budget,error,state.common.WorldSurface()))return LoadProgress::Pending;
        a.neighbors.emplace(key,std::move(pending.cell));
        a.partialNeighbor.reset();
        return LoadProgress::Complete;
    }catch(const std::exception& cause){
        a.CancelPartialNeighbor();
        error=cause.what();
        return LoadProgress::Failed;
    }
}
void TerrainView::RetainNeighbors(const m2::world::TerrainScene::PreparedCells& retained){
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
        if(ownsContext)Impl::Delete(it->second);
        it=a.neighbors.erase(it);
    }
}
void TerrainView::CancelNeighbors(){impl_->CancelNeighbors();}
bool TerrainView::PrepareWindow(const m2::world::TerrainScene::CellRefs& window,std::string& error,
                                const ShadowImages* prepared,std::size_t& reusedBytes){
    if(!Ready()||!impl_->OwnsContext()||!impl_->mapLocal){
        error="No hay contexto gráfico para el terreno.";
        return false;
    }
    return impl_->PrepareWindow(window,error,prepared,reusedBytes);
}
void TerrainView::PublishWindow(const m2::world::TerrainScene& scene){impl_->PublishWindow(scene);}
TerrainView::LoadProgress TerrainView::StepMaterials(std::vector<TerrainMaterial>& data,unsigned layersPerTurn,
                                                     std::string& error){
    auto& a=*impl_;
    auto& pending=a.materialUpload;
    error.clear();
    try{
        if(!Ready()||!a.OwnsContext()||data.empty()||data.size()>32||!layersPerTurn)
            throw std::runtime_error("Materiales de terreno incompatibles");
        constexpr unsigned Size=256;
        if(!pending.texture){
            pending.uvs.reserve(data.size()*4);
            for(const auto& material:data){
                if(material.image.width!=Size||material.image.height!=Size||material.image.rgba.size()!=MaterialLayerBytes||
                   !std::all_of(material.uv.begin(),material.uv.end(),[](float f){return std::isfinite(f)&&std::abs(f)<=10000;})||
                   material.uv[0]<=0||material.uv[0]>64||material.uv[1]<=0||material.uv[1]>64)
                    throw std::runtime_error("Textura o escala del terreno inválida");
                pending.uvs.insert(pending.uvs.end(),material.uv.begin(),material.uv.end());
            }
            constexpr auto BytesWithMips=(MaterialLayerBytes-1u)*4u/3u;
            pending.bytes=data.size()*BytesWithMips;
            const auto occupied=a.stats.geometryBytes+a.stats.textureBytes+a.NeighborBytes();
            if(occupied+pending.bytes>Impl::Budget)throw std::runtime_error("Materiales fuera del presupuesto GPU");
            State state;
            GLint layers=0;glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS,&layers);
            if(layers<int(data.size()))throw std::runtime_error("El dispositivo no admite las capas de terreno");
            glGenTextures(1,&pending.texture);
            if(!pending.texture)throw std::runtime_error("No se pudieron reservar los materiales originales");
            glBindTexture(GL_TEXTURE_2D_ARRAY,pending.texture);
            glTexStorage3D(GL_TEXTURE_2D_ARRAY,9,GL_RGBA8,Size,Size,GLsizei(data.size()));
            if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("No se pudieron reservar los materiales originales");
            pending.source=&data;
            return LoadProgress::Pending;
        }
        if(pending.source!=&data||pending.uvs.size()!=data.size()*4)
            throw std::runtime_error("Cambió el catálogo durante la subida de materiales");
        if(pending.uploaded<data.size()){
            State state;
            glBindTexture(GL_TEXTURE_2D_ARRAY,pending.texture);
            glPixelStorei(GL_UNPACK_ALIGNMENT,1);
            const auto end=pending.uploaded+std::min(layersPerTurn,static_cast<unsigned>(data.size())-pending.uploaded);
            for(;pending.uploaded<end;++pending.uploaded){
                auto& image=data[pending.uploaded].image;
                if(image.rgba.size()!=MaterialLayerBytes)throw std::runtime_error("Faltan píxeles de una capa de terreno");
                glTexSubImage3D(GL_TEXTURE_2D_ARRAY,0,0,0,pending.uploaded,Size,Size,1,GL_RGBA,GL_UNSIGNED_BYTE,image.rgba.data());
                if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("Falló la subida de una capa de terreno");
                image={};
            }
            return LoadProgress::Pending;
        }
        float anisotropy=1;
        {
            State state;
            glBindTexture(GL_TEXTURE_2D_ARRAY,pending.texture);
            glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
            glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_S,GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_T,GL_REPEAT);
            GLint count=0;glGetIntegerv(GL_NUM_EXTENSIONS,&count);
            for(int i=0;i<count;++i){
                const auto* name=reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS,i));
                if(!name||std::string_view(name)!="GL_EXT_texture_filter_anisotropic")continue;
                GLfloat maximum=1;glGetFloatv(0x84ff,&maximum);
                anisotropy=std::min(4.f,maximum);
                glTexParameterf(GL_TEXTURE_2D_ARRAY,0x84fe,anisotropy);
                break;
            }
            if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("No se pudieron finalizar los materiales originales");
        }
        if(a.materialTexture)glDeleteTextures(1,&a.materialTexture);
        a.materialTexture=std::exchange(pending.texture,0);
        a.materialBytes=pending.bytes;
        a.materialCount=pending.uploaded;
        a.anisotropy=anisotropy;
        a.materialUvs=std::move(pending.uvs);
        pending={};
        a.Counts();
        return LoadProgress::Complete;
    }catch(const std::exception& cause){
        a.CancelMaterialUpload();
        error=cause.what();
        return LoadProgress::Failed;
    }
}
unsigned TerrainView::StagedMaterialLayers()const{return impl_->materialUpload.uploaded;}
void TerrainView::Draw(int width,int height,const m2fxgl::State* entry,bool navigationOnly){
    auto& a=*impl_;if(!Ready()||width<=0||height<=0)return;State state(entry);
    glViewport(0,0,width,height);glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_RASTERIZER_DISCARD);glDisable(GL_POLYGON_OFFSET_FILL);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);glDepthRangef(0,1);glClearDepthf(1);glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    const Vec3 target{a.focus.x,a.focus.y,a.focus.z+80},eye{target.x+a.eyeOffset.x,target.y+a.eyeOffset.y,target.z+a.eyeOffset.z};
    a.transform=Multiply(Perspective(float(width)/height),View(eye,target));a.drawn=true;
    // Indoor rooms have their own textured floor. Retain the height field
    // for picking and pathfinding without drawing it through the room.
    if(navigationOnly){++a.stats.frames;return;}
    glUseProgram(a.program);a.fogUniforms.Bind(a.fog);glUniformMatrix4fv(a.matrixLocation,1,GL_FALSE,a.transform.data());glUniform1i(a.samplerLocation,0);glUniform1i(a.tileLocation,1);glUniform1i(a.materialLocation,2);glUniform1i(a.materialCountLocation,a.materialCount);
    if(a.materialCount)glUniform4fv(a.uvLocation,a.materialCount,a.materialUvs.data());glActiveTexture(GL_TEXTURE2);glBindSampler(2,0);glBindTexture(GL_TEXTURE_2D_ARRAY,a.materialTexture);
    glActiveTexture(GL_TEXTURE4);glBindSampler(4,0);glBindTexture(GL_TEXTURE_2D,a.dynamicTexture);glUniform1i(a.dynamicSampler,4);glUniform1i(a.dynamicEnabled,a.dynamicTexture!=0);glUniformMatrix4fv(a.dynamicTransform,1,GL_FALSE,a.dynamicMatrix.data());
    glUniform1i(a.shadowLocation,3);glUniform1i(a.lightEnabled,a.shadowLight.enabled);glUniform3fv(a.lightDirection,1,a.shadowLight.direction.data());glUniform3fv(a.lightAmbient,1,a.shadowLight.ambient.data());glUniform3fv(a.lightDiffuse,1,a.shadowLight.diffuse.data());glUniform3fv(a.materialDiffuse,1,a.shadowLight.materialDiffuse.data());glUniform3fv(a.materialAmbient,1,a.shadowLight.materialAmbient.data());glUniform3fv(a.materialEmissive,1,a.shadowLight.emissive.data());
    const m2::world::TerrainClip clip(a.transform);
    for(auto& item:a.cells){
        auto& cell=item.second;
        const auto range=cell.visibility.Resolve(clip);
        a.stats.indicesConsidered+=cell.count;
        if(!range.count){++a.stats.cellsCulled;continue;}
        glActiveTexture(GL_TEXTURE3);glBindSampler(3,0);glBindTexture(GL_TEXTURE_2D,cell.shadow);
        glUniform1i(a.shadowEnabled,cell.shadow!=0);
        glActiveTexture(GL_TEXTURE1);glBindSampler(1,0);glBindTexture(GL_TEXTURE_2D,cell.tiles);
        glActiveTexture(GL_TEXTURE0);glBindSampler(0,0);glBindTexture(GL_TEXTURE_2D,cell.texture);
        glBindVertexArray(cell.vao);
        glDrawElements(GL_TRIANGLES,range.count,GL_UNSIGNED_SHORT,
                       reinterpret_cast<const void*>(std::uintptr_t(range.first)*sizeof(std::uint16_t)));
        a.stats.indicesSubmitted+=range.count;
        ++a.stats.draws;
        if(cell.shadow)++a.stats.shadowDraws;
        if(cell.shadow&&a.dynamicTexture)++a.stats.dynamicShadowDraws;
        if(a.fog.mode!=m2::world::FogMode::Disabled)++a.stats.fogDraws;
    }
    ++a.stats.frames;
}
bool TerrainView::SetShadows(const m2::world::TerrainScene& scene,const m2::world::TerrainShadowLight& light,const ShadowReader& reader,std::string& error){
    auto& a=*impl_;error.clear();if(!Ready()||eglGetCurrentContext()==EGL_NO_CONTEXT||!m2::world::ValidTerrainShadow(light)||!reader||scene.Revision()!=a.stats.revision||scene.Cells().size()!=a.cells.size()||a.stats.shadowCells){error="Escena de sombras incompatible";return false;}State state;
    const auto bytes=a.cells.size()*256*256*4;if(a.stats.geometryBytes+a.stats.textureBytes+bytes>Impl::Budget){error="Sombras fuera del presupuesto GPU";return false;}
    std::map<Impl::Key,GLuint> pending;
    for(const auto& [key,cell]:scene.Cells())if(!a.cells.count(key)||!Impl::ShadowTexture(cell,reader,pending[key],error)){for(auto& p:pending)if(p.second)glDeleteTextures(1,&p.second);return false;}
    for(auto& [key,texture]:pending){a.cells.at(key).shadow=texture;a.cells.at(key).image+=256*256*4;}a.shadowLight=light;a.shadowReader=reader;a.Counts();return true;
}
void TerrainView::SetFog(const m2::world::FogEnvironment& f){if(m2::world::ValidFog(f))impl_->fog=f;}
void TerrainView::Destroy(){CancelLoad();impl_->Destroy();impl_->fog={};}
bool TerrainView::Ready()const{return impl_->program&&!impl_->cells.empty();}
const TerrainViewStats& TerrainView::Stats()const{return impl_->stats;}
const std::array<float,16>& TerrainView::WorldToClip()const{return impl_->transform;}
std::array<float,3> TerrainView::SpawnPosition()const{return {impl_->spawn.x,impl_->spawn.y,impl_->spawn.z};}
void TerrainView::SetFocusPosition(const std::array<float,3>& p){if(std::all_of(p.begin(),p.end(),[](float v){return std::isfinite(v);}))impl_->focus={p[0],p[1],p[2]};}
void TerrainView::SetEyeOffset(const std::array<float,3>& p){
    if(std::all_of(p.begin(),p.end(),[](float v){return std::isfinite(v)&&std::abs(v)<20000;})&&p[2]>0&&std::hypot(p[0],p[1])>1)impl_->eyeOffset={p[0],p[1],p[2]};
}
bool TerrainView::ProjectSpawn(float& x,float& y)const{return impl_->drawn&&m2::world::ProjectTerrain(impl_->transform,impl_->spawn.x,impl_->spawn.y,impl_->spawn.z,x,y);}

bool TerrainView::PrepareCamera(int width,int height){auto& a=*impl_;if(!Ready()||width<=0||height<=0)return false;const Vec3 target{a.focus.x,a.focus.y,a.focus.z+80},eye{target.x+a.eyeOffset.x,target.y+a.eyeOffset.y,target.z+a.eyeOffset.z};a.transform=Multiply(Perspective(float(width)/height),View(eye,target));return true;}
void TerrainView::SetDynamicShadow(std::uint32_t texture,const std::array<float,16>& matrix){if(std::all_of(matrix.begin(),matrix.end(),[](float f){return std::isfinite(f);})) {impl_->dynamicTexture=texture;impl_->dynamicMatrix=matrix;}}
