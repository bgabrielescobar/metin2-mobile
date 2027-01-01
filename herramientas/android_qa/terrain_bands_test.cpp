// Standalone NDK test. Build with -Icompartido/include -lEGL -lGLESv3.
// The same terrain, buffer, projection and shader are drawn with and without clipping.
#include <m2/world/TerrainBands.h>
#include <m2/world/ShadowCadence.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <vector>
using namespace m2::world;
namespace {
struct V{float x,y,z;};
constexpr unsigned W=2280,H=1080;
using Matrix=std::array<float,16>;
Matrix Camera(unsigned frame){
    const float angle=float(frame)*.62831853f;
    const float pitch=frame%3==0?.12f:frame%3==1?.71f:1.48f;
    const float x=12800.f+12500.f*std::sin(angle),y=-12900.f+12500.f*std::cos(angle);
    const float z=1800.f+float(frame%5)*500.f;
    const float c=std::cos(angle),s=std::sin(angle),down=std::sin(pitch),flat=std::cos(pitch);
    Matrix view{c,-s*down,s*flat,0, s,c*down,-c*flat,0,0,flat,down,0,
                -c*x-s*y,(s*x-c*y)*down-z*flat,(c*y-s*x)*flat-z*down,1};
    const float f=1/std::tan(42.f*3.141592654f/360.f),n=10,b=300000;
    Matrix proj{f*H/W,0,0,0,0,f,0,0,0,0,(b+n)/(n-b),-1,0,0,2*b*n/(n-b),0},out{};
    for(int j=0;j<4;++j)for(int i=0;i<4;++i)for(int k=0;k<4;++k)
        out[4*j+i]+=proj[4*k+i]*view[4*j+k];
    return out;
}
GLuint shader(GLenum kind,const char* code){
    GLuint s=glCreateShader(kind);
    glShaderSource(s,1,&code,nullptr);glCompileShader(s);
    GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);assert(ok);return s;
}
void edgeCases(){
    TerrainClip clip({1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1});
    TerrainBands b;
    for(int axis=0;axis<3;++axis)for(float sign:{-1.f,1.f}){
        TerrainBands::Box outside{};
        outside.lo[axis]=outside.hi[axis]=sign*2;
        b.bounds.fill(outside);
        assert(!clip.DrawRange(b).count);
        auto edge=outside;
        (sign<0?edge.hi:edge.lo)[axis]=sign;
        b.bounds[2]=b.bounds[30]=edge;
        const auto r=clip.DrawRange(b);
        assert(r.first==2*b.IndicesPerBand&&r.count==29*b.IndicesPerBand);
    }
    ShadowCadence c;
    c.Step(0,true);c.Step(1000000,true);c.Step(1500000,true);c.Step(1100000,true);
    assert(c.frames==1&&c.over100==1&&c.stalls==2&&c.stallPeakUs==1500000&&!c.limited);
}
}
int main(){
    edgeCases();
    auto d=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    assert(eglInitialize(d,nullptr,nullptr));
    EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,0x40,
        EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_DEPTH_SIZE,24,EGL_NONE};
    EGLConfig config{};EGLint count=0;
    assert(eglChooseConfig(d,attrs,&config,1,&count)&&count);
    EGLint size[]={EGL_WIDTH,W,EGL_HEIGHT,H,EGL_NONE},version[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    auto surface=eglCreatePbufferSurface(d,config,size);auto ctx=eglCreateContext(d,config,EGL_NO_CONTEXT,version);
    assert(ctx&&surface&&eglMakeCurrent(d,surface,surface,ctx));
    auto program=glCreateProgram();
    glAttachShader(program,shader(GL_VERTEX_SHADER,R"(#version 300 es
layout(location=0) in vec3 position;
uniform mat4 camera;
out vec3 tint;
void main(){gl_Position=camera*vec4(position,1.0);tint=vec3(fract(position.xy/1700.),.55+position.z/4000.);})"));
    glAttachShader(program,shader(GL_FRAGMENT_SHADER,R"(#version 300 es
precision highp float;
in vec3 tint;
out vec4 color;
void main(){color=vec4(tint,1.0);})"));
    glLinkProgram(program);GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);assert(ok);
    glUseProgram(program);const auto camera=glGetUniformLocation(program,"camera");
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDisable(GL_DITHER);glViewport(0,0,W,H);
    std::vector<std::uint16_t> indices;
    for(unsigned y=0;y<128;++y)for(unsigned x=0;x<128;++x){
        const unsigned top=y*129+x,bottom=top+129;
        for(unsigned i:{top,bottom,bottom+1,top,bottom+1,top+1})indices.push_back(i);
    }
    std::array<TerrainBands,9> bands;
    std::array<TerrainVisibility,9> visibility;
    {
        // Rebuilding at the same camera must invalidate even a cached miss.
        TerrainVisibility cell;
        TerrainClip identity({1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1});
        std::vector<V> mesh(129*129,V{3,0,0});
        cell.Build(mesh.data(),indices.data());
        assert(!cell.Resolve(identity).count&&!cell.Resolve(identity).count);
        mesh[0].x=.5f;
        cell.Build(mesh.data(),indices.data());
        assert(cell.Resolve(identity).count==TerrainBands::IndicesPerBand);
        TerrainClip translated({1,0,0,0,0,1,0,0,0,0,1,0,1,0,0,1});
        assert(!cell.Resolve(translated).count&&cell.Resolve(identity).count);
    }
    std::array<GLuint,9> vao{};
    glGenVertexArrays(9,vao.data());
    for(int i=0;i<9;++i){
        std::vector<V> vertices;
        for(int row=0;row<=128;++row)for(int col=0;col<=128;++col){
            float x=float((i%3-1)*25600+col*200),y=-float((i/3-1)*25600+row*200);
            vertices.push_back({x,y,890.f*std::sin(x/1800.f)*std::cos(y/2800.f)+(col==55?450.f:0.f)});
        }
        bands[i].Build(vertices.data(),indices.data());
        visibility[i].Build(vertices.data(),indices.data());
        glBindVertexArray(vao[i]);
        GLuint vbo,ebo;glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(V),vertices.data(),GL_STATIC_DRAW);
        glVertexAttribPointer(0,3,GL_FLOAT,0,sizeof(V),nullptr);glEnableVertexAttribArray(0);
        glGenBuffers(1,&ebo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,indices.size()*2,indices.data(),GL_STATIC_DRAW);
    }
    using Clock=std::chrono::steady_clock;
    for(int n=0;n<1000;++n){
        const TerrainClip clip(Camera(n));
        for(unsigned i=0;i<9;++i){
            const auto full=clip.DrawRange(bands[i]);
            for(int k=0;k<2;++k){
                const auto cached=visibility[i].Resolve(clip);
                assert(cached.count==full.count&&(!full.count||cached.first==full.first));
            }
        }
    }
    // Alternate both paths to limit warm-up bias. No GL calls inside these loops.
    for(bool moving:{false,true}){
        std::vector<double> us[2];
        for(int trial=-2;trial<10;++trial){
            unsigned long long sums[2]{};
            for(int pass=0;pass<2;++pass){
                bool cached=(trial+pass)%2!=0;
                const auto start=Clock::now();
                for(int n=0;n<1000;++n){
                    const TerrainClip clip(Camera(moving?n:0));
                    for(int i=0;i<9;++i){
                        const auto range=cached?visibility[i].Resolve(clip):clip.DrawRange(bands[i]);
                        sums[cached]+=range.count;
                    }
                }
                const double elapsed=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
                if(trial>=0)us[cached].push_back(elapsed/1000.);
            }
            assert(sums[0]==sums[1]&&sums[0]>0);
        }
        for(auto& v:us)std::sort(v.begin(),v.end());
        std::printf("visibility moving=%d raw_us=%.4f cached_us=%.4f\n",int(moving),
                    (us[0][4]+us[0][5])/2,(us[1][4]+us[1][5])/2);
    }
    std::vector<unsigned> pixels(W*H),reference;
    std::vector<double> timings[2];unsigned long long submitted[2]{},calls[2]{};
    constexpr int frames=30;
    for(int frame=-2;frame<frames;++frame){
        const auto matrix=Camera(std::max(0,frame));glUniformMatrix4fv(camera,1,0,matrix.data());
        for(int pass=0;pass<2;++pass){
            bool clipped=(frame+pass)%2!=0;
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glFinish();
            auto start=Clock::now();
            TerrainClip clip(matrix);
            for(int i=0;i<9;++i){
                auto r=clipped?visibility[i].Resolve(clip):TerrainBands::Range{0,unsigned(indices.size())};
                assert(r.first%3==0&&r.count%3==0&&r.first+r.count<=indices.size());
                if(!r.count)continue;
                glBindVertexArray(vao[i]);
                glDrawElements(GL_TRIANGLES,r.count,GL_UNSIGNED_SHORT,reinterpret_cast<void*>(std::uintptr_t(r.first)*2));
                if(frame>=0){submitted[clipped]+=r.count;++calls[clipped];}
            }
            glFinish();double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
            if(frame>=0)timings[clipped].push_back(ms);
            glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            assert(glGetError()==GL_NO_ERROR);
            assert(std::any_of(pixels.begin(),pixels.end(),[](unsigned v){return (v&0xffffff)!=0;}));
            if(!pass)reference=pixels;
            else assert(reference==pixels);
        }
    }
    assert(submitted[1]<submitted[0]&&calls[1]<calls[0]);
    for(unsigned i=0;i<2;++i){
        auto& v=timings[i];std::sort(v.begin(),v.end());
        std::printf("clipped=%u calls=%llu indices=%llu median_ms=%.4f\n",i,calls[i],submitted[i],(v[14]+v[15])/2);
    }
    std::printf("PASS %d views %ux%u, %u identical pixels, all clip planes and stall counters\n",frames,W,H,frames*W*H);
    // Isolated glFinish calls above guarantee comparable pixel readbacks but
    // include a host/emulator round trip. Also measure a continuous camera sweep.
    for(auto& v:timings)v.clear();
    for(int trial=-2;trial<10;++trial){
        for(int pass=0;pass<2;++pass){
            const bool clipped=(trial+pass)%2!=0;
            glFinish();const auto start=Clock::now();
            for(int frame=0;frame<frames;++frame){
                const auto matrix=Camera(frame);
                glUniformMatrix4fv(camera,1,0,matrix.data());
                glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
                TerrainClip clip(matrix);
                for(int i=0;i<9;++i){
                    const auto r=clipped?visibility[i].Resolve(clip):TerrainBands::Range{0,unsigned(indices.size())};
                    if(!r.count)continue;
                    glBindVertexArray(vao[i]);
                    glDrawElements(GL_TRIANGLES,r.count,GL_UNSIGNED_SHORT,reinterpret_cast<void*>(std::uintptr_t(r.first)*2));
                }
                glFlush();
            }
            glFinish();
            const double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count()/frames;
            assert(glGetError()==GL_NO_ERROR);
            if(trial>=0)timings[clipped].push_back(ms);
        }
    }
    for(unsigned i=0;i<2;++i){
        auto& v=timings[i];std::sort(v.begin(),v.end());
        std::printf("sweep clipped=%u median_ms=%.4f min_ms=%.4f max_ms=%.4f\n",i,(v[4]+v[5])/2,v.front(),v.back());
    }
    eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(d,ctx);eglDestroySurface(d,surface);eglTerminate(d);
}
