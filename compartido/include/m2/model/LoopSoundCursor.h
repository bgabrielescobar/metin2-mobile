#pragma once
#include <algorithm>
#include <cmath>
namespace m2::model {
// Consume recent events on an unwrapped animation clock, including a crossed loop end.
// Expired events are skipped after suspension; rendering a shadow never duplicates audio.
class LoopSoundCursor {
public:
    void Reset(){valid_=false;}
    template<typename Cues,typename Play>
    unsigned Consume(const Cues& cues,double seconds,double duration,Play play){
        if(!std::isfinite(seconds)||seconds<0||!std::isfinite(duration)||duration<.1){Reset();return 0;}
        const auto lower=valid_&&seconds>=last_?last_:std::max(-1e-8,seconds-.15-1e-8);
        const auto first=std::floor(std::max(0.,seconds-.15)/duration),last=std::floor(seconds/duration);
        unsigned count=0;
        for(unsigned offset=0;offset<3;++offset){
          const auto cycle=first+offset;if(cycle>last)break;
          for(const auto& cue:cues){
            if(cue.first<0||cue.first>=duration)continue;
            const auto at=cycle*duration+cue.first;
            if(at>lower&&at<=seconds&&seconds-at<=.15+1e-8&&play(cue.second))++count;
          }
        }
        valid_=true;last_=seconds;return count;
    }
private:
    bool valid_=false;double last_=0;
};
}
