// Standalone CharacterView test. Link with -Wl,--wrap=glUseProgram.
#include "CharacterView.h"
#include <GLES3/gl3.h>
static unsigned uses=0;
extern "C" void __real_glUseProgram(GLuint);
extern "C" void __wrap_glUseProgram(GLuint id){if(id)++uses;__real_glUseProgram(id);}
#include <EGL/egl.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>

static void check(bool ok,int line){
    if(!ok){std::fprintf(stderr,"failed at %d\n",line);std::exit(1);}
}
#define CHECK(x) check((x),__LINE__)

int main(){
    auto display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    CHECK(eglInitialize(display,nullptr,nullptr));
    EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,0x40,EGL_NONE};
    EGLConfig config{};
    EGLint count=0;
    CHECK(eglChooseConfig(display,attrs,&config,1,&count)&&count);
    EGLint size[]={EGL_WIDTH,128,EGL_HEIGHT,128,EGL_NONE};
    EGLint version[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    auto surface=eglCreatePbufferSurface(display,config,size);
    auto ctx=eglCreateContext(display,config,EGL_NO_CONTEXT,version);
    CHECK(ctx&&surface&&eglMakeCurrent(display,surface,surface,ctx));
    {
        CharacterView models[2];
        std::string error;
        m2::model::ModelData triangle;
        triangle.vertexCount=3;triangle.frameCount=2;triangle.fps=2;triangle.duration=1;
        triangle.indices={0,1,2};
        triangle.materials.push_back({0,3,{}});
        triangle.texCoords.resize(3);
        for(unsigned frame=0;frame<2;++frame){
            triangle.poses.push_back({-.103f,-.21f,0});
            triangle.poses.push_back({ .103f,-.21f,0});
            triangle.poses.push_back({0,.21f,0});
        }
        for(auto& model:models){
            if(!model.Load(triangle,{},error)){std::fprintf(stderr,"%s\n",error.c_str());return 1;}
        }
        const std::array<float,16> identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        std::vector<unsigned char> pixels(128*128*4),reference;
        std::vector<double> elapsed[2];
        for(unsigned i=0;i<20;++i){
            glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            glUseProgram(0);glActiveTexture(GL_TEXTURE3);glViewport(4,5,80,90);
            glEnable(GL_BLEND);glDisable(GL_DEPTH_TEST);
            const bool grouped=i%4==1||i%4==2;
            glFinish();uses=0;
            const auto before=std::chrono::steady_clock::now();
            {
                std::optional<CharacterView::DrawPass> pass;
                if(grouped)pass.emplace(128,128);
                for(unsigned draw=0;draw<32;++draw){
                    auto& model=models[draw/8%2];
                    m2::world::TerrainShadowLight light;
                    light.enabled=true;
                    light.ambient={.3f,.5f,.8f};
                    light.diffuse={.4f,.4f,.15f};
                    if(draw%8>=4)light.ambient[0]=.1f;
                    CHECK(model.SetLighting(light));
                    m2::world::FogEnvironment fog;
                    if(draw%8>=2){
                        fog.mode=m2::world::FogMode::Linear;
                        fog.nearDistance=.1f;fog.farDistance=2.f;fog.color={.7f,.2f,.25f};
                    }
                    model.SetFog(fog);
                    auto camera=identity;
                    if(draw%8>=6)camera[13]=.03f;
                    const std::array<float,3> pos{-.875f+.25f*(draw%8),-.75f+.5f*(draw/8),0};
                    CHECK(model.DrawAttached(camera,pos,0,identity,128,128,{.9f,1,.9f},pass?&*pass:nullptr));
                }
            }
            glFinish();
            if(i>=4)elapsed[grouped].push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-before).count());
#ifdef REFERENCE_RENDERER
            CHECK(uses==32);
#else
            CHECK(uses==(grouped?4:32));
#endif
            GLint old=0,viewport[4];glGetIntegerv(GL_ACTIVE_TEXTURE,&old);glGetIntegerv(GL_VIEWPORT,viewport);
            CHECK(old==GL_TEXTURE3&&viewport[0]==4&&viewport[2]==80&&glIsEnabled(GL_BLEND)&&!glIsEnabled(GL_DEPTH_TEST));
            glReadPixels(0,0,128,128,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            CHECK(glGetError()==GL_NO_ERROR);
            unsigned lit=0;
            for(unsigned j=0;j<pixels.size();j+=4)if(pixels[j]||pixels[j+1]||pixels[j+2])++lit;
            CHECK(lit>2000);
            if(i==0)reference=pixels;
            CHECK(pixels==reference);
        }
        for(int grouped=0;grouped<2;++grouped){
            auto& v=elapsed[grouped];std::sort(v.begin(),v.end());
            std::printf("grouped=%d median_ms=%.3f\n",grouped,(v[3]+v[4])/2);
        }
#ifdef REFERENCE_RENDERER
        std::puts("PASS 32 draws, 32 program uses, identical pixels and state");
#else
        std::puts("PASS 32 draws, 32 to 4 program uses, fog, light, camera, identical pixels and state");
#endif
    }
    eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(display,ctx);
    eglDestroySurface(display,surface);
    eglTerminate(display);
}
