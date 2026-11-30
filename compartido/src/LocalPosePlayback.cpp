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

double LocalPosePlayback::Control::Phase(double now)const{
    if(rate==0)return phaseAtAnchor;
    const double elapsed=now-clockAnchor;
    const double duration=clip->duration;
    const double advance=elapsed*rate;
    if(clip->oneShot)return std::min(duration,phaseAtAnchor+advance);

    // When scaling overflows, reduce wall time by one loop period first.
    const double wrappedAdvance=std::isfinite(advance)?std::fmod(advance,duration)
        :std::fmod(elapsed,duration/rate)*rate;
    return std::fmod(phaseAtAnchor+wrappedAdvance,duration);
}

bool LocalPosePlayback::Play(const LocalPoseAnimation& clip,double now,double fadeSeconds,double rate,
                             std::vector<float> boneWeights){
    if(!std::isfinite(now)||now<lastChange_||!std::isfinite(fadeSeconds)||fadeSeconds<0||
       !std::isfinite(rate)||rate<0||rate>3||clip.frames<2||clip.frames>1000||
       !std::isfinite(clip.duration)||clip.duration<=0)return false;
    if(!boneWeights.empty()&&!ValidBoneWeights(boneWeights,clip.skeleton.size()))return false;
    std::shared_ptr<const std::vector<float>> mask;
    if(!boneWeights.empty())mask=std::make_shared<const std::vector<float>>(std::move(boneWeights));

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
    controls_[retained]={&clip,now,0,rate,now,retained?fadeSeconds:0,0,1,std::move(mask)};
    for(std::size_t i=retained+1;i<count_;++i)controls_[i]={};
    count_=retained+1;
    lastChange_=now;
    return true;
}

bool LocalPosePlayback::SetRate(double now,double rate){
    if(count_==0||!std::isfinite(now)||now<lastChange_||!std::isfinite(rate)||rate<0||rate>3)
        return false;
    auto& current=controls_[count_-1];
    current.phaseAtAnchor=current.Phase(now);
    current.clockAnchor=now;
    current.rate=rate;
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
        const double seconds=control.Phase(now);
        FrameSample frame;
        if(clip.oneShot&&seconds>=clip.duration){
            frame={clip.frames-2,clip.frames-1,1};
        }else{
            ModelData timing;
            timing.frameCount=clip.frames;
            timing.duration=clip.duration;
            if(!SampleFrames(timing,seconds,frame))return false;
        }
        samples.push_back({&clip,frame,weight,control.boneWeights});
    }
    output=std::move(samples);
    return true;
}

bool LocalPosePlayback::Evaluate(const LocalPoseAnimation& reference,double now,
                                SkeletalPose& output,std::string& error)const{
    std::vector<WeightedLocalControl> samples;
    if(!Sample(now,samples)){
        output={};
        error="Reloj de animación incompatible";
        return false;
    }
    return SampleLocalControls(reference,samples,output,error);
}

void LocalPosePlayback::Reset(){
    for(std::size_t i=0;i<count_;++i)controls_[i]={};
    count_=0;
    lastChange_=0;
}
}
