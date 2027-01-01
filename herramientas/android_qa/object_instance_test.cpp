// Run as a standalone NDK executable on an Android GLES 3 device.
// The seventeenth opaque quad starts behind the first sixteen, then a camera
// shear reveals it. The two translucent quads must blend in depth order.
#include "ObjectView.h"
#include <EGL/egl.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#define CHECK(condition) do { if(!(condition)){std::fprintf(stderr,"line %d: %s GL=%x\n",__LINE__,#condition,glGetError());std::exit(1);} } while(false)
int main(){
    auto d=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    CHECK(eglInitialize(d,nullptr,nullptr));
    EGLConfig cfg{}; EGLint n=0;
    EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,0x40,
        EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_DEPTH_SIZE,16,EGL_NONE};
    CHECK(eglChooseConfig(d,attrs,&cfg,1,&n)&&n);
    EGLint wh[]={EGL_WIDTH,128,EGL_HEIGHT,128,EGL_NONE},ver[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    auto surface=eglCreatePbufferSurface(d,cfg,wh);
    auto ctx=eglCreateContext(d,cfg,EGL_NO_CONTEXT,ver);
    CHECK(ctx&&surface&&eglMakeCurrent(d,surface,surface,ctx));
    ObjectView view;
    std::string err;
    CHECK(view.Begin(err));
    m2::world::TerrainShadowLight light;
    light.emissive={1,1,1};
    CHECK(view.SetLighting(light));
    CharacterView::DecodedTextures images;
    const std::uint8_t colors[][4]={{255,0,0,255},{0,255,0,255},{0,0,255,128},{0,255,0,128}};
    for(unsigned i=0;i<4;++i){
        auto& t=images[std::to_string(i)];
        t.width=t.height=1;
        t.rgba.assign(colors[i],colors[i]+4);
    }
    m2mapgl::TransferBudget budget{1024*1024,256};
    CHECK(view.StepTextures(images,budget,err)==m2mapgl::Progress::Complete);
    for(unsigned i=0;i<4;++i){
        ObjectView::PreparedMesh mesh;
        mesh.property=i+1;
        mesh.blend={i>=2};
        mesh.vertices={{-1,-1,0,0,0,1,0,0},{1,-1,0,0,0,1,1,0},
                       {1,1,0,0,0,1,1,1},{-1,1,0,0,0,1,0,1}};
        mesh.indices={0,1,2,2,3,0};
        mesh.materials.resize(1);
        auto& mat=mesh.materials[0];
        mat.indexCount=6;mat.firstIndex=0;mat.texture=std::to_string(i);
        CHECK(view.StepMesh(mesh,budget,err)==m2mapgl::Progress::Complete);
    }
    auto publish=[&](bool blockers){
        std::vector<ObjectView::Placement> items;
        auto add=[&](unsigned id,float x,float z,float size){
            ObjectView::Placement p{};
            p.object.property=id;p.object.position={x,0,z};
            p.minimum={x-size,-size,z-.01f};p.maximum={x+size,size,z+.01f};
            p.matrix={size,0,0,0,0,size,0,0,0,0,1,0,x,0,z,1};
            items.push_back(p);
        };
        if(blockers)for(unsigned i=0;i<16;++i)add(1,0,-.5f,.32f);
        add(2,0,.5f,.15f);
        add(3,-.72f,-.3f,.14f);
        add(4,-.72f,.3f,.14f);
        CHECK(view.PublishPlacements(std::move(items),err));
    };
    publish(true);
    m2::world::TerrainScene::CellMap cells;
    cells[{0,0}];
    m2::world::ObjectMatrix camera={2,0,0,0,0,2,0,0,0,0,2,.1f,0,0,0,2};
    auto render=[&](){
        glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        CHECK(view.Draw(camera,cells,128,128,{},false));
        CHECK(view.Draw(camera,cells,128,128,{},true));
        glFinish();
        CHECK(glGetError()==GL_NO_ERROR);
    };
    auto pixel=[](int x,int r,int g,int b){
        unsigned char c[4]={};
        glReadPixels(x,64,1,1,GL_RGBA,GL_UNSIGNED_BYTE,c);
        std::printf("pixel %d rgb %d %d %d\n",x,c[0],c[1],c[2]);
        CHECK(std::abs(c[0]-r)<4&&std::abs(c[1]-g)<4&&std::abs(c[2]-b)<4);
    };
    const auto& s=view.Stats();
    for(int i=0;i<10;++i)render();
    std::printf("queries %llu culled %u uploads %llu scans %llu\n",
        (unsigned long long)s.occlusionQueries,s.occlusionCulls,
        (unsigned long long)s.instanceUploads,(unsigned long long)s.queryScans);
    CHECK(s.occlusionQueries==1&&s.occlusionCulls==1&&s.visible==18);
    pixel(64,255,0,0);pixel(18,0,64,128);
    const auto uploads=s.instanceUploads,scans=s.queryScans;
    for(int i=0;i<60;++i)render();
    CHECK(s.instanceUploads==uploads&&s.queryScans==scans);
    camera[8]=1.2f;render();
    CHECK(s.occlusionCulls==0&&s.visible==19);
    pixel(83,0,255,0);
    camera[8]=0;
    for(int i=0;i<5;++i)render();
    pixel(64,255,0,0);
    publish(false);render();
    CHECK(s.visible==3&&s.occlusionCulls==0);
    pixel(64,0,255,0);pixel(18,0,64,128);
    cells.clear();render();pixel(64,0,0,0);
    cells[{0,0}];render();pixel(64,0,255,0);
    view.Destroy();
    eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroySurface(d,surface);eglDestroyContext(d,ctx);eglTerminate(d);
    std::puts("PASS object batches, depth, alpha, motion, map replacement, streaming");
}
