#include <m2/model/AnimationSet.h>
#include <rapidjson/document.h>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace m2::model;
void CheckAt(bool ok,int line){if(!ok)throw std::runtime_error("Animation clock contract failed at "+std::to_string(line));}
#define Check(ok) CheckAt((ok),__LINE__)
ModelData Fixture(){
    ModelData m;m.vertexCount=4;m.frameCount=5;m.duration=2;m.fps=2;
    m.texCoords={{0,0},{1,0},{1,1},{0,1}};m.indices={0,1,2,0,2,3};m.materials={{0,6,"body.dds"}};
    for(unsigned f=0;f<5;++f)for(unsigned v=0;v<4;++v)m.poses.push_back({float(v),float(f),0,0,0,1});
    return m;
}
AnimationSet Ready(){AnimationSet set;std::string error;auto m=Fixture();Check(set.Reset(m,error)&&set.Add("run",m,error));return set;}
void Clocks(){
    for(double blend:{.05,.1,.15,.5})for(double speed:{0.,.5,1.,2.,3.}){
        auto set=Ready();Check(set.Select("run",10,blend,true,false,100));
        for(unsigned i=0;i<8;++i){
            const double age=blend*i/7,model=10+age*speed;FrameSample pose,old,duplicate;float weight=0,again=0;
            Check(set.Sample(model,pose));
            const bool active=set.SampleTransition(model,old,weight,100+age);
            Check(active==set.SampleTransition(model,duplicate,again,100+age));
            if(active){Check(old.first==duplicate.first&&old.second==duplicate.second&&old.alpha==duplicate.alpha&&weight==again);
                const auto t=age/blend;Check(std::abs(weight-(1-t*t*(3-2*t)))<.00001);}
            else Check(age>=blend-.0000001);
        }
        FrameSample sample;float weight=0;
        Check(!set.SampleTransition(10,sample,weight,100+blend+.001)); // Playback may be paused while the blend finishes.
        Check(!set.SampleTransition(10,sample,weight)); // Explicit clock cannot fall back to a scaled clock.
        Check(!set.SampleTransition(std::numeric_limits<double>::quiet_NaN(),sample,weight,100));
        const auto changes=set.Changes();
        Check(!set.Select("idle",11,.15,true,false,std::numeric_limits<double>::infinity())&&set.Changes()==changes);
        Check(set.Select("run",11,.15,true,true,101)&&set.Changes()==changes+1); // Speed change restarts the current clip.
        Check(set.Sample(11,sample)&&sample.first==0&&set.SampleTransition(11,sample,weight,101)&&weight==1);
    }
    auto legacy=Ready();Check(legacy.Select("run",10,.15));FrameSample prior;float weight=0;
    Check(legacy.SampleTransition(10.075,prior,weight)&&std::abs(weight-.5)<.00001);
}
void Sdk(const std::filesystem::path& root){
    unsigned checked=0;
    for(unsigned race:{1u,5u})for(unsigned sequence=0;sequence<4;++sequence){
        std::ifstream f(root/("race"+std::to_string(race)+"-"+std::to_string(sequence)+".json"));Check(bool(f));
        std::string text((std::istreambuf_iterator<char>(f)),{});rapidjson::Document d;d.Parse(text.c_str());Check(!d.HasParseError());
        for(const auto& row:d["samples"].GetArray()){
            auto set=Ready();const double clock=d["start"].GetDouble(),age=row[1].GetDouble(),speed=row[0].GetDouble();
            Check(set.Select("run",20,d["blend"].GetDouble(),true,false,clock));FrameSample previous;float weight=0;
            if(!set.SampleTransition(20+age*speed,previous,weight,clock+age))weight=0;
            Check(std::abs(weight-row[4].GetDouble())<.00001);++checked;
        }
    }
    Check(checked==792);std::cout<<"PASS 792 SDK ease-out weights on a real clock independent of clip speed\n";
}
int main(int argc,char** argv){try{Clocks();if(argc==2)Sdk(argv[1]);std::cout<<"PASS real-time blends, scaled/paused playback, repeated body/hand/shadow samples, restart and legacy clock behavior\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
