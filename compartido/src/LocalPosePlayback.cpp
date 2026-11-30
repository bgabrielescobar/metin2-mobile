#include <m2/model/LocalPosePlayback.h>
#include <algorithm>
#include <cmath>
#include <utility>

namespace m2::model {
float LocalPosePlayback::Control::Weight(double now)const{
    if(fadeDuration==0)return to;
    const double t=std::clamp((now-fadeStarted)/fadeDuration,0.,1.);
    const double smooth=t*t*(3-2*t);
    return static_cast<float>(from+(to-from)*smooth);
}

bool LocalPosePlayback::Control::Finished(double now)const{
    return to==0&&now-fadeStarted>=fadeDuration;
}

bool LocalPosePlayback::Play(const LocalPoseAnimation& clip,double now,double fadeSeconds,double rate){
    if(!std::isfinite(now)||now<lastChange_||!std::isfinite(fadeSeconds)||fadeSeconds<0||
       !std::isfinite(rate)||rate<0||rate>3||clip.frames<2||clip.frames>1000||
       !std::isfinite(clip.duration)||clip.duration<=0)return false;

    std::size_t retained=0;
    if(fadeSeconds>0&&count_){
        for(std::size_t i=0;i<count_-1;++i)
            if(!controls_[i].Finished(now))++retained;
        const float currentWeight=controls_[count_-1].Weight(now);
        if(retained+static_cast<unsigned>(currentWeight>0)>=controls_.size())return false;

        retained=0;
        for(std::size_t i=0;i<count_-1;++i)
            if(!controls_[i].Finished(now))controls_[retained++]=controls_[i];
        if(currentWeight>0){
            auto outgoing=controls_[count_-1];
            outgoing.fadeStarted=now;
            outgoing.fadeDuration=fadeSeconds;
            outgoing.from=currentWeight;
            outgoing.to=0;
            controls_[retained++]=outgoing;
        }
    }
    controls_[retained]={&clip,now,rate,now,retained?fadeSeconds:0,0,1};
    count_=retained+1;
    lastChange_=now;
    return true;
}

bool LocalPosePlayback::Sample(double now,std::vector<WeightedLocalControl>& output)const{
    output.clear();
    if(!std::isfinite(now)||now<lastChange_)return false;
    std::vector<WeightedLocalControl> samples;
    samples.reserve(count_);
    for(std::size_t i=0;i<count_;++i){
        const auto& control=controls_[i];
        const float weight=control.Weight(now);
        if(weight<=0)continue;
        const auto& clip=*control.clip;
        double seconds=(now-control.started)*control.rate;
        FrameSample frame;
        if(clip.oneShot&&seconds>=clip.duration){
            frame={clip.frames-2,clip.frames-1,1};
        }else{
            ModelData timing;
            timing.frameCount=clip.frames;
            timing.duration=clip.duration;
            if(!SampleFrames(timing,seconds,frame))return false;
        }
        samples.push_back({&clip,frame,weight});
    }
    output=std::move(samples);
    return true;
}

void LocalPosePlayback::Reset(){
    count_=0;
    lastChange_=0;
}
}
