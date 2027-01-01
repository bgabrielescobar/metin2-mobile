// Android EGL pbuffer test for the PC sky orientations and original region textures.
// Inputs: map.m2sky, map.cloud and map.face[0..4].dds from the same APK.
#include "SkyView.h"
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <zlib.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <utility>
using Bytes=std::vector<std::uint8_t>;
static void require(bool ok,const std::string& message){
    if(!ok)throw std::runtime_error(message);
}
static Bytes readFile(const std::string& name){
    std::ifstream f(name,std::ios::binary);
    require(f.good(),name);
    return {std::istreambuf_iterator<char>(f),{}};
}
static void word(Bytes& out,unsigned n){
    for(int k=24;k>=0;k-=8)out.push_back(n>>k);
}
static void png(const std::string& name,const Bytes& pixels){
    Bytes data{137,80,78,71,13,10,26,10},header,rows;
    auto chunk=[&](const char* type,const Bytes& bytes){
        word(data,bytes.size());
        auto pos=data.size();
        data.insert(data.end(),type,type+4);
        data.insert(data.end(),bytes.begin(),bytes.end());
        word(data,crc32(0,data.data()+pos,bytes.size()+4));
    };
    word(header,512);word(header,512);header.insert(header.end(),{8,6,0,0,0});
    chunk("IHDR",header);
    for(int y=511;y>=0;--y){
        rows.push_back(0);
        rows.insert(rows.end(),pixels.begin()+y*2048,pixels.begin()+(y+1)*2048);
    }
    uLongf size=compressBound(rows.size());Bytes compressed(size);
    require(compress2(compressed.data(),&size,rows.data(),rows.size(),1)==Z_OK,"PNG");
    compressed.resize(size);chunk("IDAT",compressed);chunk("IEND",{});
    std::ofstream out(name,std::ios::binary);
    require(bool(out.write(reinterpret_cast<const char*>(data.data()),data.size())),"write PNG");
}
static void checkMap(const std::string& map){
    std::string error;
    auto bytes=readFile(map+".m2sky");
    m2::world::SkyEnvironment env;
    require(m2::world::DecodeSkyEnvironment(bytes.data(),bytes.size(),env,error),error);
    SkyView::Geometry g;
    require(SkyView::PrepareGeometry(env,g,error),error);
    auto texture=[&](const std::string& path){
        auto raw=readFile(path);m2::assets::DecodedTexture tex;
        require(m2::assets::DecodeTexture(raw.data(),raw.size(),tex,error,4194304),error);
        return tex;
    };
    const auto clouds=texture(map+".cloud");
    SkyView sky;
    auto upload=[&](const m2::assets::DecodedTexture& layer){
        for(int step=0;step<10&&!sky.Ready();++step)
            require(sky.StepLoad(g,layer,error)!=SkyView::LoadProgress::Failed,error);
        require(sky.Ready()&&glGetError()==GL_NO_ERROR,"incomplete upload");
    };
    // Row axes in the original PC front, back, left, right and top face order.
    constexpr int axes[5][3]={{-1,3,-2},{1,3,2},{-2,3,1},{2,3,-1},{-1,2,3}};
    auto draw=[&](unsigned face){
        std::array<float,16> m{};
        for(int i=0;i<3;i++){
            int axis=axes[face][i];
            m[4*(std::abs(axis)-1)+(i==2?3:i)]=axis>0?1.f:-1.f;
        }
        glClearColor(1,0,1,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        require(sky.Draw(m,512,512,2.75),"draw");
        Bytes pixels(512*512*4);
        glReadPixels(0,0,512,512,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        require(glGetError()==GL_NO_ERROR,"readback");
        return pixels;
    };
    int worst=0;
    if(env.textured){
        m2::assets::DecodedTexture empty{1,1,{0,0,0,0}};
        require(sky.StepLoad(g,empty,error)==SkyView::LoadProgress::Failed,"accepted missing faces");
        for(int i=0;i<5;i++)
            require(g.SetFace(i,texture(map+".face"+std::to_string(i)+".dds"),error),error);
        upload(empty);
        for(int i=0;i<5;i++){
            auto pixels=draw(i);
            for(int y=0;y<512;++y)for(int j=0;j<2048;++j)
                worst=std::max(worst,std::abs(int(pixels[y*2048+j])-g.faces[i][(511-y)*2048+j]));
        }
        std::cout<<map<<" max_error="<<worst<<std::endl;
        require(worst<=1&&sky.Stats().faces==5&&sky.Stats().cloudDraws==0,"sky pixel mismatch");
        sky.Destroy();
    }
    upload(clouds);
    for(unsigned i=0;i<(env.textured?5u:1u);++i){
        auto pixels=draw(i);
        png(map+"-"+std::to_string(i)+".png",pixels);
    }
    const bool clear=clouds.width==1&&clouds.height==1&&!clouds.rgba[3];
    require((sky.Stats().cloudDraws==0)==clear,"wrong cloud mode");
    std::cout<<map<<" faces="<<sky.Stats().faces<<" clouds="<<sky.Stats().cloudDraws
             <<" bytes="<<sky.Stats().bytes<<std::endl;
}
int main(int argc,char** argv){
    try{
        EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY);
        require(eglInitialize(d,nullptr,nullptr),"EGL init");
        const EGLint cfg[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,
            EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_DEPTH_SIZE,16,EGL_NONE};
        EGLConfig c;EGLint n;
        require(eglChooseConfig(d,cfg,&c,1,&n)&&n==1,"EGL config");
        const EGLint attrs[]={EGL_WIDTH,512,EGL_HEIGHT,512,EGL_NONE};
        EGLSurface surface=eglCreatePbufferSurface(d,c,attrs);
        const EGLint options[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
        EGLContext context=eglCreateContext(d,c,EGL_NO_CONTEXT,options);
        require(eglMakeCurrent(d,surface,surface,context),"EGL context");
        std::cout<<glGetString(GL_RENDERER)<<std::endl;
        require(argc>1,"missing maps");
        for(int i=1;i<argc;++i)checkMap(argv[i]);
        eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
        eglDestroySurface(d,surface);eglDestroyContext(d,context);eglTerminate(d);
        return 0;
    }catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}
}
