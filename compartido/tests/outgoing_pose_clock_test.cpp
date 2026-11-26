#include <m2/model/AnimationSet.h>
#include <rapidjson/document.h>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace m2::model;using Path=std::filesystem::path;
void CheckAt(bool ok,int line){if(!ok)throw std::runtime_error("Outgoing pose clock failed at "+std::to_string(line));}
#define Check(ok) CheckAt((ok),__LINE__)
ModelData Fixture(float duration){
    ModelData m;m.vertexCount=4;m.frameCount=std::uint32_t(std::ceil(duration*15-.00001f))+1;m.duration=duration;m.fps=15;
    m.texCoords={{0,0},{1,0},{1,1},{0,1}};m.indices={0,1,2,0,2,3};m.materials={{0,6,"body.dds"}};
    for(unsigned f=0;f<m.frameCount;++f)for(unsigned v=0;v<4;++v)m.poses.push_back({float(v),float(f),0,0,0,1});
    return m;
}
double Phase(const FrameSample& f,const ModelData& m){return (f.first+double(f.alpha))*m.duration/(m.frameCount-1);}
void SamePhase(double actual,double expected,double duration){
    const auto delta=std::abs(std::remainder(actual-expected,duration));Check(delta<.000002);
}
AnimationSet Ready(const ModelData& old,const ModelData& next){AnimationSet set;std::string error;Check(set.Reset(old,error)&&set.Add("next",next,error));return set;}
void Contracts(){
    auto m=Fixture(2);auto set=Ready(m,m);
    Check(set.Select("idle",0,0,true,true,0,1));Check(set.Select("next",.5,.15,true,false,.5,0));
    FrameSample old,again;float weight=0,duplicate=0;
    Check(set.SampleTransition(.5,old,weight,.55));SamePhase(Phase(old,m),.55,2);
    Check(set.SetPlaybackRate(3));Check(set.SampleTransition(.5,again,duplicate,.55));
    Check(old.first==again.first&&old.second==again.second&&old.alpha==again.alpha&&weight==duplicate); // Only current control changed.
    Check(set.SampleTransition(.5,old,weight,.6));SamePhase(Phase(old,m),.6,2);
    const auto changes=set.Changes();Check(!set.Select("idle",.5,.15,true,false,.6,4)&&set.Changes()==changes);
    Check(!set.SetPlaybackRate(-1)&&!set.SetPlaybackRate(std::numeric_limits<double>::quiet_NaN()));
    auto frozen=Ready(m,m);Check(frozen.Select("next",.5,.15,true,false,.5,1));
    Check(frozen.SampleTransition(.55,old,weight,.55)&&frozen.SampleTransition(.6,again,duplicate,.6));
    Check(old.first==again.first&&old.alpha==again.alpha); // Unknown outgoing rate retains the prior fallback.
    auto once=Ready(m,m);Check(once.Select("idle",0,0,false,true,0,1)&&once.Select("next",.5,.15,true,false,.5,1));
    Check(once.SampleTransition(.55,old,weight,.55)&&once.SampleTransition(.6,again,duplicate,.6));
    Check(old.first==again.first&&old.alpha==again.alpha); // One-shot completion semantics are migrated separately.
}
int main(int argc,char** argv){try{
    Contracts();Check(argc==2);const Path root=argv[1];unsigned checked=0,active=0;
    for(unsigned race:{1u,5u})for(const char* clip:{"wait","wait_1","walk","run"}){
        std::ifstream f(root/("race"+std::to_string(race)+"-"+clip+".json"));Check(bool(f));
        const std::string text((std::istreambuf_iterator<char>(f)),{});rapidjson::Document report;report.Parse(text.c_str());Check(!report.HasParseError());
        const auto old=Fixture(report["old_duration"].GetFloat()),next=Fixture(report["next_duration"].GetFloat());
        for(const auto& row:report["samples"].GetArray()){
            const auto oldRate=row[0].GetDouble(),newRate=row[1].GetDouble(),age=row[2].GetDouble(),start=report["start"].GetDouble();
            const auto modelStart=start*oldRate;auto set=Ready(old,next);
            Check(set.Select("idle",0,0,true,true,0,oldRate));
            Check(set.Select("next",modelStart,report["blend"].GetDouble(),true,false,start,newRate));
            FrameSample sample,copy;float weight=0,other=0;
            const bool blended=set.SampleTransition(modelStart+age*newRate,sample,weight,start+age);
            Check(blended==set.SampleTransition(modelStart+age*newRate,copy,other,start+age));
            if(blended){
                Check(sample.first==copy.first&&sample.second==copy.second&&sample.alpha==copy.alpha&&weight==other);
                SamePhase(Phase(sample,old),row[3].GetDouble(),old.duration);
                Check(std::abs(weight-row[5].GetDouble())<.00001);++active;
            }else Check(row[5].GetDouble()==0);
            FrameSample current;Check(set.Sample(modelStart+age*newRate,current));
            SamePhase(Phase(current,next),row[4].GetDouble(),next.duration);++checked;
        }
    }
    Check(checked==672&&active>400);
    std::cout<<"PASS 672 original SDK outgoing/incoming clocks, loop wrap, retained old speed, stopped new clip and synchronized repeated samples\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
