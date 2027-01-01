// Standalone NDK test. Link EffectView.cpp, AttachmentPose.cpp, GLESv3 and EGL.
#include "EffectView.h"
#include "EffectPass.h"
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

int main(int argc,char** argv){
    // Use an explicit 8-bit surface for exact comparisons. On ANGLE a
    // default pbuffer can be RGB565, whose dither changes with render passes.
    const bool native=argc==2&&std::string(argv[1])=="--native";
    const bool noDither=argc==2&&std::string(argv[1])=="--native-no-dither";
    CHECK(argc==1||native||noDither);
    auto display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    CHECK(eglInitialize(display,nullptr,nullptr));
    EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,0x40,EGL_NONE};
    EGLint rgba[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,0x40,
        EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
    EGLConfig config{};
    EGLint count=0;
    CHECK(eglChooseConfig(display,(native||noDither)?attrs:rgba,&config,1,&count)&&count);
    EGLint size[]={EGL_WIDTH,128,EGL_HEIGHT,128,EGL_NONE};
    EGLint version[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    auto surface=eglCreatePbufferSurface(display,config,size);
    auto ctx=eglCreateContext(display,config,EGL_NO_CONTEXT,version);
    CHECK(ctx&&surface&&eglMakeCurrent(display,surface,surface,ctx));
    {
        GLint bits[4]{};
        for(int i=0;i<4;++i)glGetIntegerv(GL_RED_BITS+i,bits+i);
        std::printf("RGBA %d/%d/%d/%d\n",bits[0],bits[1],bits[2],bits[3]);
        if(noDither)glDisable(GL_DITHER);
        EffectView views[2];
        std::string error;
        CHECK(views[0].Load({{1,1,{255,100,20,255}}},error));
        CHECK(views[1].Load({{1,1,{80,60,255,255}}},error));
        const m2::model::Matrix4 identity={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const std::array<float,4> tint{1,1,1,.19f};
        std::vector<EffectOverlayVertex> triangle={{{-.8f,-.8f,0},tint},{{.8f,-.8f,0},tint},{{0,.8f,0},tint}};
        std::vector<unsigned char> pixels(128*128*4),reference;
        std::vector<double> elapsed[2];
        using Clock=std::chrono::steady_clock;
        const auto draw=[&]{
            for(unsigned i=0;i<16;++i)
                views[i%2].DrawOverlay(triangle,0,identity,128,128,false,i%3==1);
        };
        for(unsigned i=0;i<14;++i){
            glDisable(GL_SCISSOR_TEST);
            glClearColor(0,0,0,1);
            glClear(GL_COLOR_BUFFER_BIT);
            glViewport(3,5,70,80);
            glEnable(GL_CULL_FACE);
            glDisable(GL_BLEND);
            glActiveTexture(GL_TEXTURE3);
            glFinish();
            const bool grouped=i%4==1||i%4==2;
            const auto before=Clock::now();
            if(grouped){
                m2fxgl::EffectPass pass;
                CHECK(pass.DrawCount()==0);
                draw();
                CHECK(pass.DrawCount()==16);
            }
            else draw();
            glFinish();
            if(i>=2)elapsed[grouped].push_back(std::chrono::duration<double,std::milli>(Clock::now()-before).count());
            GLint viewport[4]{},unit=0;
            glGetIntegerv(GL_VIEWPORT,viewport);
            glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);
            CHECK(viewport[0]==3&&viewport[1]==5&&viewport[2]==70&&viewport[3]==80);
            CHECK(unit==GL_TEXTURE3&&glIsEnabled(GL_CULL_FACE)&&!glIsEnabled(GL_BLEND));
            glReadPixels(0,0,128,128,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            CHECK(glGetError()==GL_NO_ERROR&&pixels[(64*128+64)*4]>0);
            if(i==0)reference=pixels;
            CHECK(pixels==reference);
        }
        {
            m2fxgl::State entry(128,128);
            {m2fxgl::EffectPass pass(&entry);draw();CHECK(pass.DrawCount()==16);}
            CHECK(!glIsEnabled(GL_BLEND)&&!glIsEnabled(GL_CULL_FACE));
            GLint program=-1;
            glGetIntegerv(GL_CURRENT_PROGRAM,&program);
            CHECK(!program&&glGetError()==GL_NO_ERROR);
        }
        // Restoring a program binding cannot restore the camera uniform
        // changed by the inner pass. Reusing the outer camera must upload it.
        // The world entry above enables dithering again.
        if(noDither)glDisable(GL_DITHER);
        auto shifted=identity;
        shifted[12]=.67f;
        auto outer=[&]{views[0].DrawOverlay(triangle,0,identity,128,128,false);};
        auto inner=[&]{views[0].DrawOverlay(triangle,0,shifted,93,107,false,true);};
        for(int nested=0;nested<2;++nested){
            glClear(GL_COLOR_BUFFER_BIT);
            if(nested){
                m2fxgl::EffectPass pass;
                outer();
                {
                    m2fxgl::EffectPass child;
                    inner();
                    CHECK(child.UploadCount()==1&&child.DrawCount()==1);
                }
                outer();
                CHECK(pass.UploadCount()==2&&pass.DrawCount()==2);
            }else{
                outer();inner();outer();
            }
            glReadPixels(0,0,128,128,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            CHECK(glGetError()==GL_NO_ERROR&&pixels[(64*128+64)*4]>0);
            if(!nested)reference=pixels;
            else if(pixels!=reference){
                unsigned channels=0;
                int largest=0;
                for(std::size_t i=0;i<pixels.size();++i)if(pixels[i]!=reference[i]){
                    ++channels;
                    largest=std::max(largest,std::abs(int(pixels[i])-reference[i]));
                }
                std::fprintf(stderr,"nested mismatch channels=%u largest=%d\n",channels,largest);
                CHECK(pixels==reference);
            }
        }
        for(unsigned i=0;i<2;++i){
            auto& values=elapsed[i];
            std::sort(values.begin(),values.end());
            std::printf("grouped=%u layers=16 median_ms=%.3f\n",i,(values[2]+values[3])/2.);
        }
        std::puts("PASS identical pixels, external bindings, nested camera and world state");
    }
    eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(display,ctx);
    eglDestroySurface(display,surface);
    eglTerminate(display);
}
