#include <granny.h>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
void Check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
struct File{
    granny_file* value;
    explicit File(const char* path):value(GrannyReadEntireFile(path)){Check(value,"Cannot read original GR2");}
    ~File(){GrannyFreeFile(value);}
    granny_file_info* Info(){auto* i=GrannyGetFileInfo(value);Check(i,"Missing GR2 info");return i;}
};
int main(int argc,char** argv){try{
    Check(argc==5,"Usage: m2_pose_clock_export output.json body.gr2 old.gr2 next.gr2");
    File body(argv[2]),old(argv[3]),next(argv[4]);std::ofstream out(argv[1]);Check(bool(out),"Cannot write pose-clock references");
    constexpr float start=.5f,blend=.15f;
    out<<std::setprecision(9)<<"{\"old_duration\":"<<old.Info()->Animations[0]->Duration<<",\"next_duration\":"<<next.Info()->Animations[0]->Duration<<",\"start\":"<<start<<",\"blend\":"<<blend<<",\"samples\":[";
    bool first=true;
    for(float oldRate:{.5f,1.f,2.f})for(float nextRate:{0.f,.5f,1.f,2.f}){
        auto* instance=GrannyInstantiateModel(body.Info()->Models[0]);Check(instance,"Cannot instantiate PC model");
        auto* a=GrannyPlayControlledAnimation(0,old.Info()->Animations[0],instance);Check(a,"Cannot play old clip");
        GrannySetControlLoopCount(a,0);GrannySetControlSpeed(a,oldRate);GrannySetControlEaseIn(a,false);GrannySetControlEaseOut(a,false);
        GrannySetModelClock(instance,start);GrannySetControlEaseOutCurve(a,start,start+blend,1,1,0,0);
        GrannySetControlEaseIn(a,false);GrannySetControlEaseOut(a,true);GrannyCompleteControlAt(a,start+blend);
        auto* b=GrannyPlayControlledAnimation(start,next.Info()->Animations[0],instance);Check(b,"Cannot play next clip");
        GrannySetControlLoopCount(b,0);GrannySetControlSpeed(b,nextRate);GrannySetControlEaseIn(b,true);GrannySetControlEaseOut(b,false);
        GrannySetControlEaseInCurve(b,start,start+blend,0,0,1,1);
        for(float age:{0.f,.02f,.05f,.1f,.149f,.15f,.2f}){
            GrannySetModelClock(instance,start+age);
            if(!first)out<<',';first=false;
            out<<'['<<oldRate<<','<<nextRate<<','<<age<<','<<GrannyGetControlRawLocalClock(a)<<','<<GrannyGetControlRawLocalClock(b)<<','<<GrannyGetControlEffectiveWeight(a)<<']';
        }
        GrannyFreeControl(a);GrannyFreeControl(b);GrannyFreeModelInstance(instance);
    }
    out<<"]}\n";Check(bool(out),"Incomplete pose-clock references");return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
