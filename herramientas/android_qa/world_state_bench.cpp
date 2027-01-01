// Standalone NDK test. Link DynamicShadowView.cpp, DynamicShadow.cpp, GLESv3 and EGL.
#include "DynamicShadowView.h"
#include "EffectGlState.h"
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
    EGLint size[]={EGL_WIDTH,800,EGL_HEIGHT,450,EGL_NONE};
    EGLint version[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    auto surface=eglCreatePbufferSurface(display,config,size);
    auto ctx=eglCreateContext(display,config,EGL_NO_CONTEXT,version);
    CHECK(ctx&&surface&&eglMakeCurrent(display,surface,surface,ctx));
    DynamicShadowView view;
    std::string error;
    CHECK(view.Load({},error));
    GLuint vao,vbo;
    glGenVertexArrays(1,&vao);
    glGenBuffers(1,&vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,vbo);
    const float vertices[]={-350,-350,0, 350,-350,0, 0,350,0};
    glBufferData(GL_ARRAY_BUFFER,sizeof(vertices),vertices,GL_STATIC_DRAW);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,0,nullptr);
    glEnableVertexAttribArray(0);
    const float identity[]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    using Clock=std::chrono::steady_clock;
    std::vector<double> setup[2],total[2];
    std::vector<unsigned char> pixels(512*512*4),reference;
    GLuint arrays[5], textures[5], samplers[5];
    glGenTextures(5,arrays);
    glGenTextures(5,textures);
    glGenSamplers(5,samplers);
    // Simulate an external upload with a PBO and non-default source layout.
    // A standalone upload must restore it. World entry owns a fresh layout.
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER,vbo);
    glPixelStorei(GL_UNPACK_ALIGNMENT,8);
    glPixelStorei(GL_UNPACK_ROW_LENGTH,12);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS,2);
    glPixelStorei(GL_UNPACK_SKIP_ROWS,1);
    const auto unpackIs=[](GLint buffer,GLint alignment,GLint length,GLint pixels,GLint rows){
        GLint values[5]{};
        glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&values[0]);
        glGetIntegerv(GL_UNPACK_ALIGNMENT,&values[1]);
        glGetIntegerv(GL_UNPACK_ROW_LENGTH,&values[2]);
        glGetIntegerv(GL_UNPACK_SKIP_PIXELS,&values[3]);
        glGetIntegerv(GL_UNPACK_SKIP_ROWS,&values[4]);
        return values[0]==buffer&&values[1]==alignment&&values[2]==length&&
               values[3]==pixels&&values[4]==rows;
    };
    {
        m2fxgl::TextureUnpackState standalone;
        CHECK(unpackIs(0,1,0,0,0));
    }
    CHECK(unpackIs(vbo,8,12,2,1));
    {
        m2fxgl::State entry(800,450);
        CHECK(unpackIs(0,4,0,0,0));
        {
            m2fxgl::TextureUnpackState world(entry.WorldSurface());
            CHECK(unpackIs(0,1,0,0,0));
        }
        CHECK(unpackIs(0,4,0,0,0));
    }
    std::puts("PASS standalone and world unpack state");
    for(int i=0;i<44;++i){
        const bool reset=(i%4==1||i%4==2);
        {m2fxgl::State baseline(800,450);}
        if(i<4){
            for(unsigned unit=0;unit<5;++unit){
                glActiveTexture(GL_TEXTURE0+unit);
                glBindTexture(GL_TEXTURE_2D_ARRAY,arrays[unit]);
                glBindTexture(GL_TEXTURE_2D,textures[unit]);
                glBindSampler(unit,samplers[unit]);
            }
            glClearDepthf(.5f);
            glPixelStorei(GL_PACK_ALIGNMENT,8);
            glDisable(GL_DITHER);
        }
        glFinish();
        const auto start=Clock::now();
        double init=0;
        {
            const auto entry=reset?m2fxgl::State(800,450):m2fxgl::State();
            init=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
            CHECK(view.Begin({0,0,0},&entry));
            glUniformMatrix4fv(view.Pass().model,1,GL_FALSE,identity);
            glBindVertexArray(vao);
            glDrawArrays(GL_TRIANGLES,0,3);
            if(i<4){
                glReadPixels(0,0,512,512,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
                m2::world::ShadowPixels mask;
                CHECK(m2::world::MeasureShadowPixels(pixels.data(),pixels.size(),{},mask));
                CHECK(mask.dark&&mask.whiteBorder);
                if(i==0)reference=pixels;
                CHECK(pixels==reference);
            }
            CHECK(view.End(false));
            if(i<4){
                CHECK(entry.WorldSurface()==reset);
                GLint value=0;
                glGetIntegerv(GL_PACK_ALIGNMENT,&value);
                CHECK(value==(reset?4:8));
                CHECK(bool(glIsEnabled(GL_DITHER))==reset);
                GLfloat depth=0;
                glGetFloatv(GL_DEPTH_CLEAR_VALUE,&depth);
                CHECK(depth==(reset?1.f:.5f));
                for(unsigned unit=0;unit<5;++unit){
                    glActiveTexture(GL_TEXTURE0+unit);
                    glGetIntegerv(GL_TEXTURE_BINDING_2D_ARRAY,&value);
                    CHECK(GLuint(value)==(reset?0:arrays[unit]));
                    glGetIntegerv(GL_TEXTURE_BINDING_2D,&value);
                    CHECK(GLuint(value)==(reset?0:textures[unit]));
                    glGetIntegerv(GL_SAMPLER_BINDING,&value);
                    CHECK(GLuint(value)==(reset?0:samplers[unit]));
                }
            }
        }
        glFinish();
        if(i>=4){
            total[reset].push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());
            setup[reset].push_back(init);
        }
        CHECK(glGetError()==GL_NO_ERROR);
    }
    auto median=[](std::vector<double>& v){
        std::sort(v.begin(),v.end());
        return (v[9]+v[10])/2;
    };
    for(int n=0;n<2;++n)
        std::printf("%s n=20 setup_ms=%.3f total_ms=%.3f\n",n?"reset":"snapshot",median(setup[n]),median(total[n]));
    view.Destroy();
    glDeleteSamplers(5,samplers);
    glDeleteTextures(5,textures);
    glDeleteTextures(5,arrays);
    glDeleteBuffers(1,&vbo);
    glDeleteVertexArrays(1,&vao);
    eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(display,ctx);
    eglDestroySurface(display,surface);
    eglTerminate(display);
    std::puts("PASS identical shadow pixels");
}
