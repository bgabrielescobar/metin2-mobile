#pragma once
#include <cmath>
#include <cstdint>
#include <string>
namespace m2::model {
struct ActorPoseBlend {std::string clip;double seconds=0;bool loop=true;float weight=0;};
// Actor-owned playback state; shared meshes never retain another actor's clock.
class ActorPoseTransition {
public:
    void Reset(){valid_=false;previous_={};}
    ActorPoseBlend Sample(const std::string& clip,double seconds,bool loop,double now,
                         std::uint32_t generation,const std::string& model,double duration=.1){
        if(clip.empty()||!std::isfinite(seconds)||seconds<0||!std::isfinite(now)||now<0||
           !std::isfinite(duration)||duration<0){Reset();return {};}
        if(!valid_||generation!=generation_||model!=model_||now<lastTime_)Reset();
        if(valid_&&(clip!=current_.clip||seconds+1e-7<current_.seconds)){
            previous_=current_;started_=now;duration_=duration;
        }
        current_={clip,seconds,loop,0};valid_=true;generation_=generation;model_=model;lastTime_=now;
        auto result=previous_;
        const auto age=now-started_;
        if(result.clip.empty()||duration_<=0||age<0||age>=duration_)return {};
        const auto t=float(age/duration_);result.weight=1.f-t*t*(3.f-2.f*t);
        return result;
    }
private:
    bool valid_=false;std::uint32_t generation_=0;std::string model_;
    ActorPoseBlend current_,previous_;double lastTime_=0,started_=0,duration_=0;
};
}
