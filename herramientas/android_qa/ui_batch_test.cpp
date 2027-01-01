// Standalone GLES3 regression. Link d3d9lite.cpp, GLESv3 and EGL with the Android NDK.
#include "d3d9lite.h"
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <cstdio>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d\n", __LINE__); return 1; } } while (0)

int main() {
    using namespace d3dlite;
    const auto display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    CHECK(eglInitialize(display,nullptr,nullptr));
    EGLint attrs[] = {EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,0x40,
                       EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_NONE};
    EGLConfig config{};
    EGLint count=0;
    CHECK(eglChooseConfig(display,attrs,&config,1,&count) && count);
    EGLint size[] = {EGL_WIDTH,128,EGL_HEIGHT,128,EGL_NONE};
    EGLint version[] = {EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    auto surface=eglCreatePbufferSurface(display,config,size);
    auto ctx=eglCreateContext(display,config,EGL_NO_CONTEXT,version);
    CHECK(ctx && surface && eglMakeCurrent(display,surface,surface,ctx));
    Device dev;
    CHECK(dev.Init());
    dev.SetViewport(0,0,128,128);
    dev.SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    dev.SetRenderState(D3DRS_ZENABLE,0);
    dev.SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    dev.SetRenderState(D3DRS_ALPHABLENDENABLE,1);
    dev.SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);
    dev.SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
    const uint32_t red=0xafff0000, blue=0xbf0000ff;
    const auto a=dev.CreateTextureA8R8G8B8(1,1,&red);
    const auto b=dev.CreateTextureA8R8G8B8(1,1,&blue);
    struct Vertex {float x,y,z,w; uint32_t color; float u,v;};
    std::vector<unsigned char> image(128*128*4), reference;
    for(int batched=0;batched<2;++batched) {
        dev.Clear(D3DCLEAR_TARGET,0xff000000,1);
        if(batched) dev.BeginUiPass();
        for(int i=0;i<80;++i) {
            const float x=(i%10)*10.f,y=(i/10)*12.f;
            Vertex quad[]={{x,y,0,1,~0u,0,0},{x+20,y,0,1,~0u,1,0},
                           {x,y+24,0,1,~0u,0,1},{x+20,y+24,0,1,~0u,1,1}};
            if(i==40) dev.SetRenderState(D3DRS_DESTBLEND,D3DBLEND_ONE);
            if(i==60) dev.SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
            dev.SetTexture(0,(i/3)%2 ? b : a);
            dev.DrawPrimitiveUP(i%4 ? D3DPT_TRIANGLESTRIP : D3DPT_TRIANGLELIST,
                                i%4 ? 2 : 1,quad,sizeof(Vertex));
        }
        if(batched) {
            dev.EndUiPass();
            CHECK(dev.UiSubmissions()==80 && dev.UiBatches()==28);
            std::printf("mixed draws %u -> %u\n",dev.UiSubmissions(),dev.UiBatches());
        }
        glReadPixels(0,0,128,128,GL_RGBA,GL_UNSIGNED_BYTE,image.data());
        CHECK(glGetError()==GL_NO_ERROR);
        if(!batched) {
            unsigned mixed=0;
            for(size_t i=0;i<image.size();i+=4) if(image[i] && image[i+2]) ++mixed;
            CHECK(mixed>100);
            reference=image;
        } else CHECK(image==reference);
    }
    // Cross the 256 KiB boundary after expanding strips. Vary both
    // texture stages, flush render state and ensure longer strips stay separate.
    for(int batched=0;batched<2;++batched){
        dev.Clear(D3DCLEAR_TARGET,0xff000000,1);
        dev.SetTexture(1,0);
        if(batched)dev.BeginUiPass();
        for(int i=0;i<2000;++i){
            const float x=float(i%112),y=float((i/112)*6);
            Vertex q[]={{x,y,0,1,~0u,0,0},{x+6,y,0,1,~0u,1,0},
                        {x,y+8,0,1,0x9fffffff,0,1},{x+6,y+8,0,1,0x70ffffff,1,1},
                        {x,y+10,0,1,~0u,1,1}};
            dev.SetTexture(0,i<1700?a:b);
            dev.SetTexture(1,i<1800?0:a);
            dev.DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,i>=1998?3:2,q,sizeof(Vertex));
        }
        if(batched){
            dev.EndUiPass();
            CHECK(dev.UiSubmissions()==2000 && dev.UiBatches()==6);
            std::printf("rollover draws %u -> %u\n",dev.UiSubmissions(),dev.UiBatches());
        }
        glReadPixels(0,0,128,128,GL_RGBA,GL_UNSIGNED_BYTE,image.data());
        CHECK(glGetError()==GL_NO_ERROR);
        if(!batched)reference=image;
        else CHECK(image==reference);
    }
    dev.Shutdown();
    eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(display,ctx);
    eglDestroySurface(display,surface);
    eglTerminate(display);
    std::puts("PASS 2080 UI draws, 32768 identical RGBA pixels");
}
