#include <m2/model/RootMotion.h>
#include <rapidjson/document.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cmath>
#include <stdexcept>
#include <vector>
using namespace m2::model;using Path=std::filesystem::path;
void Check(bool ok){if(!ok)throw std::runtime_error("Bow root blend contract failed");}
std::vector<unsigned char> Read(const Path& p){std::ifstream f(p,std::ios::binary);Check(bool(f));return {std::istreambuf_iterator<char>(f),{}};}
rapidjson::Document Json(const Path& p){auto b=Read(p);rapidjson::Document d;d.Parse(reinterpret_cast<const char*>(b.data()),b.size());Check(!d.HasParseError());return d;}
RootGait Gait(const char* name){const std::string n=name;return n=="walk"?RootGait::Walk:n=="run"?RootGait::Run:RootGait::Idle;}
int main(int argc,char** argv){try{
    Check(argc==3);const Path profiles=argv[1],root=argv[2];auto catalog=Json(root/"manifest.json");unsigned checked=0;
    for(unsigned race:{1u,5u}){
        RootMotion walk,run;std::string error;auto b=Read(profiles/("race"+std::to_string(race))/"walk_bow.m2root");Check(DecodeRootMotion(b.data(),b.size(),walk,error));
        b=Read(profiles/("race"+std::to_string(race))/"run_bow.m2root");Check(DecodeRootMotion(b.data(),b.size(),run,error));
        for(unsigned i=0;i<catalog["sequences"].Size();++i){
            const auto& seq=catalog["sequences"][i];auto report=Json(root/("race"+std::to_string(race)+"-"+std::to_string(i)+".json"));
            for(const auto& sample:report["samples"].GetArray()){
                RootMotionMixer mix;Check(mix.Configure(walk,run));const double rate=sample[0].GetDouble(),age=sample[1].GetDouble(),dt=sample[2].GetDouble();
                Check(mix.Select(Gait(seq[0].GetString()),0,rate));
                const double nextRate=sample[7].GetDouble();
                Check(mix.Select(Gait(seq[1].GetString()),report["start"].GetDouble(),nextRate));
                if(seq.Size()==3)Check(mix.Select(Gait(seq[2].GetString()),report["last_start"].GetDouble(),nextRate));
                const auto gait=Gait(seq[seq.Size()-1].GetString());const double now=report["last_start"].GetDouble()+age;
                const double actual=mix.Distance(now,dt),expected=gait==RootGait::Idle?0:-sample[3].GetDouble();
                if(std::abs(actual-expected)>.003)throw std::runtime_error("SDK mismatch race "+std::to_string(race)+" sequence "+std::to_string(i)+" age "+std::to_string(age)+" actual "+std::to_string(actual)+" expected "+std::to_string(expected));
                Check(mix.Select(gait,now,nextRate)&&std::abs(mix.Distance(now,dt)-actual)<.000001); // Tick/renderer cannot restart a blend.
                ++checked;
            }
        }
        RootMotionMixer state;Check(state.Configure(walk,run)&&state.Select(RootGait::Idle,0));
        Check(state.Select(RootGait::Walk,.5)&&state.Distance(.5,.01)==0); // No invented ramp from WAIT.
        Check(state.Distance(.501,.01)==0); // SDK ignores weights below GrannyTrackWeightEpsilon.
        Check(std::abs(state.Distance(.505,.01)+walk.velocity[1]*.01)<.00001);
        Check(state.Select(RootGait::Run,.6)&&state.Select(RootGait::Run,.65,2));
        Check(state.Distance(.65,.01)>state.Distance(.64,.01)); // Only current control changes speed.
        Check(state.Select(RootGait::Idle,.66)&&state.Distance(.66,.01)==0); // No sliding after stop.
        Check(state.Select(RootGait::Run,.1)&&state.Controls()==1); // Clock reset discards old contributions.
        for(unsigned i=1;i<600;++i)Check(state.Select(i%2?RootGait::Walk:RootGait::Run,.1+i*.01));
        Check(state.Controls()<=18);
        state.Reset();Check(state.Distance(1,.1)==0&&!state.Select(RootGait::Run,1));
    }
    Check(checked==1980);std::cout<<"PASS 1980 SDK root-blend references, WAIT normalization/stop, interrupted controls, speed changes, repeated selection and bounded lifetime\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
