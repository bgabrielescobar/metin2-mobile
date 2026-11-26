#include <m2/model/ActorPoseBlend.h>
#include <m2/model/LoopSoundCursor.h>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>
void CheckAt(bool ok,int line){if(!ok)throw std::runtime_error("Bow presentation contract failed at "+std::to_string(line));}
#define Check(ok) CheckAt((ok),__LINE__)
void Blend(){
    using namespace m2::model;ActorPoseTransition first,second;
    Check(first.Sample("run_bow",.4,true,10,1,"armor").clip.empty());
    auto f=first.Sample("idle_bow",0,true,10.1,1,"armor",.5);
    Check(f.clip=="run_bow"&&f.seconds==.4&&f.weight==1);
    auto duplicate=first.Sample("idle_bow",0,true,10.1,1,"armor",.1);
    Check(duplicate.clip==f.clip&&duplicate.seconds==f.seconds&&duplicate.weight==f.weight);
    f=first.Sample("idle_bow",.25,true,10.35,1,"armor");Check(std::abs(f.weight-.5)<.0001&&f.seconds==.4);
    Check(second.Sample("run_bow",9,true,10.35,2,"armor").clip.empty()); // Shared mesh, separate clock.
    Check(first.Sample("idle_bow",.5,true,10.6,1,"armor").clip.empty());
    f=first.Sample("attack_bow",0,false,10.7,1,"armor");Check(f.clip=="idle_bow"&&f.loop&&f.weight==1);
    Check(first.Sample("attack_bow",.11,false,10.81,1,"armor").clip.empty());
    f=first.Sample("idle_bow",0,true,11.8,1,"armor");Check(f.clip=="attack_bow"&&!f.loop);
    Check(first.Sample("idle_bow",.2,true,12,1,"armor").clip.empty());
    f=first.Sample("idle_bow",0,true,13.2,1,"armor",.5);Check(f.clip=="idle_bow"&&f.weight==1); // Same WAIT reselected.
    Check(first.Sample("run_bow",0,true,13.3,2,"armor").clip.empty());
    Check(first.Sample("idle_bow",0,true,13.4,2,"other_armor").clip.empty());
    Check(first.Sample("run_bow",0,true,1,2,"other_armor").clip.empty());
    Check(first.Sample("idle_bow",0,true,std::numeric_limits<double>::quiet_NaN(),2,"other_armor").clip.empty());
    Check(first.Sample("idle_bow",0,true,2,2,"other_armor").clip.empty());
}
void Sounds(){
    using namespace m2::model;using Cues=std::vector<std::pair<double,unsigned>>;
    for(unsigned race:{1u,5u})for(double speed:{.5,1.,2.}){
        const double duration=race==1?double(.6000000238418579f):double(.5333333611488342f);
        const Cues cues=race==1?Cues{{1./60,11},{19./60,11}}:Cues{{3./60,11},{21./60,11}};
        LoopSoundCursor cursor;unsigned count=0;double end=0;
        for(unsigned frame=0;frame<=320;++frame){
            end=frame*speed/26.;count+=cursor.Consume(cues,end,duration,[](unsigned){return true;});
            Check(cursor.Consume(cues,end,duration,[](unsigned){return true;})==0);
        }
        unsigned expected=0;
        for(unsigned cycle=0;cycle*duration<=end;++cycle)for(auto cue:cues)expected+=cycle*duration+cue.first<=end;
        Check(count==expected);
        Check(cursor.Consume(cues,end+1000,duration,[](unsigned){return true;})<=1); // No backlog.
        cursor.Reset();Check(cursor.Consume(cues,0,duration,[](unsigned){return true;})==0);
    }
    LoopSoundCursor cursor;Cues edge{{.58,7}};unsigned count=0;
    count+=cursor.Consume(edge,.57,.6,[](unsigned){return true;});
    count+=cursor.Consume(edge,.61,.6,[](unsigned){return true;});Check(count==1); // Previous loop's late event.
    Check(cursor.Consume(edge,.61,.6,[](unsigned){return true;})==0);
    Check(cursor.Consume(edge,std::numeric_limits<double>::infinity(),.6,[](unsigned){return true;})==0);
    Check(cursor.Consume(edge,1e300,.6,[](unsigned){return true;})<=3); // Work remains bounded.
    cursor.Reset();Check(cursor.Consume(Cues{{0,7}},0,.6,[](unsigned){return true;})==1);
    Check(cursor.Consume(Cues{{0,7}},0,.6,[](unsigned){return true;})==0);
}
int main(){try{Blend();Sounds();std::cout<<"PASS actor-owned pose blends, synchronized duplicate samples, original bow footstep frames at 26 FPS / speeds 50-200, loop boundaries and suspension\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
