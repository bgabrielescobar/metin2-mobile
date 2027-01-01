// Run in the extracted assets/effects/lightning-claw folder of the APK under test.
#include "EffectView.h"
#include "EffectPass.h"
#include <m2/effects/BakedEffect.h>
#include <m2/effects/SwordShotFlight.h>
#include <EGL/egl.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <vector>

#define CHECK(test) do { if(!(test)){std::fprintf(stderr,"failed at line %d\n",__LINE__);return 1;} } while(false)

static std::vector<char> readAsset(const std::string& path){
    std::ifstream file(path,std::ios::binary);
    return {std::istreambuf_iterator<char>(file),{}};
}

int main(){
    auto display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    CHECK(eglInitialize(display,nullptr,nullptr));
    EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,0x40,EGL_NONE};
    EGLConfig config{};
    EGLint count=0;
    CHECK(eglChooseConfig(display,attrs,&config,1,&count)&&count);
    EGLint size[]={EGL_WIDTH,256,EGL_HEIGHT,256,EGL_NONE};
    EGLint version[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    auto surface=eglCreatePbufferSurface(display,config,size);
    auto ctx=eglCreateContext(display,config,EGL_NO_CONTEXT,version);
    CHECK(ctx&&surface&&eglMakeCurrent(display,surface,surface,ctx));
    {
        m2fxgl::State entry(256,256);
        std::string error;
        EffectView view;
        std::vector<m2::assets::DecodedTexture> textures(10);
        for(unsigned i=0;i<textures.size();++i){
            auto bytes=readAsset("2-"+std::to_string(i)+".dds");
            CHECK(m2::assets::DecodeTexture(bytes.data(),bytes.size(),textures[i],error));
        }
        CHECK(view.Load(textures,error));
        const m2::model::Matrix4 identity={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const m2::model::Matrix4 camera={.003f,0,0,0,0,.002f,-.001f,0,0,.002f,.001f,0,0,0,0,1};
        for(unsigned grade=0;grade<4;++grade){
            m2::effects::SwordShotFlight shot;
            shot.Start({-650,0,0},{0,0,0},m2::effects::LightningClawProfile);
            shot.Advance(.3,{0,0,0});
            CHECK(shot.Impacted());
            m2::effects::BakedEffect tracks[2];
            for(unsigned i=0;i<2;++i){
                auto bytes=readAsset(std::to_string(grade)+"-2-"+std::to_string(i)+".m2effect");
                CHECK(m2::effects::DecodeBakedEffect(bytes.data(),bytes.size(),tracks[i],error));
            }
            unsigned visible=0;
            for(double t:{.05,.12,.22,.35,.5}){
                glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
                {
                    m2fxgl::EffectPass pass(&entry);
                    for(unsigned i=0;i<2;++i){
                        auto particles=m2::effects::SampleBakedEffect(tracks[i],t,i==0);
                        if(!particles.empty())view.Draw(particles,camera,shot.Location(),0,identity,256,256,false,
                            i?ParticleSourceBlend::Color:ParticleSourceBlend::Alpha);
                    }
                }
                std::vector<unsigned char> image(256*256*4);
                glReadPixels(0,0,256,256,GL_RGBA,GL_UNSIGNED_BYTE,image.data());
                CHECK(glGetError()==GL_NO_ERROR);
                unsigned lit=0;
                for(unsigned i=0;i<image.size();i+=4)if(image[i]||image[i+1]||image[i+2])++lit;
                if(lit)++visible;
            }
            CHECK(visible);
            std::printf("grade=%u visible=%u/5\n",grade,visible);
        }
        std::puts("PASS straight flight and impact pixels for all four grades");
    }
    eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(display,ctx);
    eglDestroySurface(display,surface);
    eglTerminate(display);
}
