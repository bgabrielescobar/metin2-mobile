// Build twice with the same test and EGL device: previous EffectView.cpp
// with -DREFERENCE_RENDERER, then current EffectView.cpp (no define).
#include "EffectView.h"
#include "EffectPass.h"
#include <EGL/egl.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>

#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"failure at %d\n",__LINE__);return 1;}}while(false)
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
#ifdef REFERENCE_RENDERER
        auto file=std::fopen("reference.rgba","wb");
#else
        auto file=std::fopen("reference.rgba","rb");
#endif
        CHECK(file);
        using namespace m2::effects;
        using Clock=std::chrono::steady_clock;
        EffectView views[2];
        std::string error;
        std::vector<m2::assets::DecodedTexture> images;
        for(unsigned i=0;i<16;++i)images.push_back({1,1,{std::uint8_t(110+9*i),std::uint8_t(250-12*i),64,197}});
        CHECK(views[0].Load(images,error));
        std::reverse(images.begin(),images.end());
        CHECK(views[1].Load(images,error));
        const m2::model::Matrix4 identity={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const m2::model::Matrix4 camera={1,0,0,0,0,.72f,-.3f,.1f,0,.62f,.35f,.03f,0,0,0,1};
        std::vector<unsigned char> pixels(128*128*4),reference(pixels.size());
        for(unsigned scene=0;scene<4;++scene){
            std::vector<FlatParticle> sparks(scene==0?32:scene==3?112:160);
            for(unsigned i=0;i<sparks.size();++i){
                auto& q=sparks[i];
                q.texture=scene==3?0:(i*7)%16;
                q.x=(int(i%13)-6)*.12f;q.y=(int(i/13)-5)*.12f;
                q.halfX=.053f;q.halfY=.073f;q.rotation=13*i;
                q.facing=scene>=2?ParticleFacing::ThreeFaces:ParticleFacing(i%8);
                q.displacement={.07f,.09f,.025f};q.color={.9f,.6f,.5f,.53f};
            }
            if(scene==1){sparks[6].texture=16;sparks[21].halfX=-3;}
            std::vector<double> times;
            unsigned calls=0,uploads=0;
            for(unsigned frame=0;frame<12;++frame){
                glDisable(GL_SCISSOR_TEST);glDisable(GL_BLEND);glEnable(GL_CULL_FACE);
                glColorMask(1,1,1,1);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
                glActiveTexture(GL_TEXTURE3);
                glFinish();
                auto now=Clock::now();
                {
                    m2fxgl::EffectPass pass;
                    for(unsigned layer=0;layer<4;++layer){
                        auto clip=camera;clip[12]=.013f*layer;
                        auto& view=views[layer/2];
                        CHECK(view.Draw(sparks,clip,{},0,identity,128,128,layer%2));
                    }
                    calls=pass.DrawCount();
#ifdef REFERENCE_RENDERER
                    uploads=calls;
#else
                    uploads=pass.UploadCount();
                    CHECK(uploads==(scene==2?8:4));
#endif
                }
                glFinish();
                if(frame>=2)times.push_back(std::chrono::duration<double,std::milli>(Clock::now()-now).count());
                GLint active=0;
                glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
                CHECK(active==GL_TEXTURE3&&!glIsEnabled(GL_BLEND)&&glIsEnabled(GL_CULL_FACE));
                glReadPixels(0,0,128,128,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
                CHECK(glGetError()==GL_NO_ERROR);
                unsigned lit=0;
                for(unsigned i=0;i<pixels.size();i+=4)if(pixels[i]||pixels[i+1]||pixels[i+2])++lit;
                if(lit<=100)std::fprintf(stderr,"scene=%u frame=%u lit=%u calls=%u\n",scene,frame,lit,calls);
                CHECK(lit>100);
#ifdef REFERENCE_RENDERER
                CHECK(std::fwrite(pixels.data(),1,pixels.size(),file)==pixels.size());
#else
                CHECK(std::fread(reference.data(),1,reference.size(),file)==reference.size());
                CHECK(reference==pixels);
#endif
            }
            std::sort(times.begin(),times.end());
            std::printf("scene=%u uploads=%u calls=%u median_ms=%.3f\n",scene,uploads,calls,(times[4]+times[5])/2.);
        }
        std::fclose(file);
#ifndef REFERENCE_RENDERER
        // A single texture with 160 three-face particles overran the old
        // VBO. Compare the split upload against two explicit half-sized draws.
        std::vector<FlatParticle> full(160);
        for(unsigned i=0;i<full.size();++i){
            auto& p=full[i];p.halfX=.03f;p.halfY=.06f;p.color={1,1,1,.6f};
            p.x=float(int(i%12)-6)*.11f;p.y=float(int(i/12)-6)*.11f;
            p.facing=ParticleFacing::ThreeFaces;
        }
        for(int split=0;split<2;++split){
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            {
                m2fxgl::EffectPass pass;
                if(!split)CHECK(views[0].Draw(full,camera,{},0,identity,128,128));
                else for(int i=0;i<2;++i){
                    const auto it=full.begin()+80*i;
                    CHECK(views[0].Draw({it,it+80},camera,{},0,identity,128,128));
                }
                CHECK(pass.UploadCount()==2&&pass.DrawCount()==2);
            }
            glReadPixels(0,0,128,128,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            CHECK(glGetError()==GL_NO_ERROR);
            if(!split)reference=pixels;
            CHECK(reference==pixels);
        }
        std::puts("PASS 48 framebuffer comparisons, all particle orientations, 16 textures, invalid inputs, VBO overflow split");
#endif
    }
    eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(display,ctx);
    eglDestroySurface(display,surface);
    eglTerminate(display);
}
