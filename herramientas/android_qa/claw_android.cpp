// Standalone NDK test. Uses production methods extracted by prepare_claw.py.
// A flat terrain and scripted MOVE samples isolate flight and contact from network jitter.
#include "claw_cases.h"
#include "EffectView.h"
#include "FlightLifetime.h"
#include <m2/net/GameClient.h>
#include <m2/effects/ShamanProjectileFlight.h>
#include <m2/world/WorldCollision.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <cassert>
#include <fstream>
#include <cstdio>
#include <iterator>

namespace m2::net {
#include "sample.inc"
}
struct Fixture {
    struct Game {
        unsigned vid=1;
        bool dead=false;
        std::map<unsigned,m2::net::GameActor> actors;
        const auto& Actors(){return actors;}
        const auto& World(){return *this;}
        const auto& Combat(){return *this;}
    } game;
    struct {float minZ=0,maxZ=160;} characterModel;
    struct Terrain {
        int baseX=X,baseY=Y;
        const auto& Center(){return *this;}
        m2::model::Matrix4 WorldToClip(){
            return {1.f/480,0,0,0, 0,1.f/180,0,0, 0,0,.001f,.00001f, -350.f/480,0,0,1};
        }
    } terrainScene,terrainView;
    struct Bounds {float minimum[3],maximum[3];};
    struct Visual {Bounds* asset=nullptr;};
    Visual FindActorVisual(const m2::net::GameActor&){return {};}
    int GlobalX(){return X;}
    int GlobalY(){return Y;}
    float localHeight=0;
    bool WorldHeight(float,float,float& z){z=0;return true;}
    static constexpr int width=640,height=240;
    uint32_t frameActorTime=0;
    bool AssetBytes(const std::string& name,std::vector<uint8_t>& bytes,std::string&,size_t){
        std::ifstream stream("tracks/"+name.substr(name.rfind('/')+1),std::ios::binary);
        if(!stream)return false;
        bytes.assign(std::istreambuf_iterator<char>(stream),{});
        return true;
    }
#include "android_source.inc"
    uint32_t ImpactDuration(const ClassSkillFlight& shot){
        return m2::flight::DurationMs(lightningClawTracks[shot.grade][2]);
    }
    void draw(ClassSkillFlight& shot,const std::string& scene,int step){
        glClearColor(0,0,0,1);
        glClear(GL_COLOR_BUFFER_BIT);
        for(auto& view:lightningClawViews)view.ResetStats();
        DrawLightningClawFlight(shot,X,Y);
        const auto fly=lightningClawViews[1].Stats().draws;
        const auto bomb=lightningClawViews[2].Stats().draws;
        assert(!bomb||shot.motion.Impacted());
        if(step==8||(step==16&&scene=="left"))assert(fly&&!bomb);
        if(step==16&&scene=="return")assert(bomb&&!fly);
        std::vector<unsigned char> pixels(width*height*4);
        glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        assert(glGetError()==GL_NO_ERROR);
        unsigned lit=0;
        for(size_t i=0;i<pixels.size();i+=4)lit+=pixels[i]||pixels[i+1]||pixels[i+2];
        assert(lit);
        auto path=scene+"-"+std::to_string(shot.grade)+"-"+std::to_string(step)+".rgba";
        std::ofstream(path,std::ios::binary).write(reinterpret_cast<const char*>(pixels.data()),pixels.size());
        std::fprintf(stderr,"%s flight=%u impact=%u pixels=%u\n",path.c_str(),fly,bomb,lit);
    }
    void run(Scenario scenario,unsigned grade){
        const std::string name=scenario.name;
        ClassSkillFlight shot;
        shot.target=42;shot.generation=7;shot.skill=108;shot.grade=grade;shot.skillBit=8;
        auto& actor=game.actors[shot.target];
        actor={};actor.generation=7;
        actor.startX=actor.targetX=X+scenario.distance;
        actor.startY=Y;actor.targetY=Y+scenario.lateral;actor.durationMs=101;
        FollowClassSkillTarget(shot,0);
        shot.motion.Start({X,-Y,Z},shot.goal,m2::effects::LightningClawProfile);
        shot.emitterFrames={shot.SampleEmitter()};
        for(int step=1;step<=201;++step){
            frameActorTime=timeMs(step);
            if(step==7){
                if(name=="return"){
                    actor.startY=actor.targetY;actor.targetY=Y;actor.movementStartedMs=101;actor.durationMs=80;
                }else if(name=="reuse"){
                    actor.generation=8;actor.startY=actor.targetY=Y;
                }else if(name=="lost")game.actors.erase(42);
            }
            AdvanceClassSkillFlight(shot,frameActorTime);
            const auto& p=shot.motion.Location();
            if(!grade)std::printf("%s,%d,%.3f,%.3f,%.3f,%.3f,%d,%d\n",scenario.name,step,
                p[0]-X,p[1]+Y,shot.goal[0]-X,shot.goal[1]+Y,shot.motion.Impacted(),shot.motion.Flying());
            if(step==8&&(name=="left"||name=="return"))draw(shot,name,step);
            if(step==16&&name=="left")draw(shot,name,step);
            if(!shot.motion.Flying())break;
        }
        assert(!shot.motion.Flying()&&shot.motion.Impacted()==scenario.hit);
        assert(shot.emitterFrames.empty());
        assert(m2::flight::Expired(6000,0,false,scenario.hit,shot.impactedAt,shot.impactDuration));
        if(name=="return"){
            frameActorTime=timeMs(16);
            draw(shot,name,16);
        }
    }
};

int main(){
    auto display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    assert(eglInitialize(display,nullptr,nullptr));
    EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,0x40,
        EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_NONE};
    EGLConfig config{};
    EGLint count=0;
    assert(eglChooseConfig(display,attrs,&config,1,&count)&&count);
    EGLint size[]={EGL_WIDTH,Fixture::width,EGL_HEIGHT,Fixture::height,EGL_NONE};
    EGLint version[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    auto surface=eglCreatePbufferSurface(display,config,size);
    auto ctx=eglCreateContext(display,config,EGL_NO_CONTEXT,version);
    assert(ctx&&surface&&eglMakeCurrent(display,surface,surface,ctx));
    std::fprintf(stderr,"%s\n",glGetString(GL_RENDERER));
    glViewport(0,0,Fixture::width,Fixture::height);
    {
        Fixture test;
        std::string error;
        assert(test.LoadLightningClaw(error));
        std::puts("scene,step,x,y,goalX,goalY,hit,flying");
        for(unsigned grade=0;grade<4;++grade)
            for(auto scenario:cases)test.run(scenario,grade);
    }
    eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(display,ctx);
    eglDestroySurface(display,surface);
    eglTerminate(display);
}
