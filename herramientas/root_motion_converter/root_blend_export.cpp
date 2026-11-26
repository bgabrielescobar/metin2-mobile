#include <granny.h>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
void Check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
struct File{
    granny_file* file;
    explicit File(const char* path):file(GrannyReadEntireFile(path)){Check(file,"Cannot read GR2");}
    ~File(){GrannyFreeFile(file);}
    granny_file_info* Info(){auto* p=GrannyGetFileInfo(file);Check(p,"Missing GR2 info");return p;}
};
int main(int argc,char** argv){try{
    Check(argc==5||argc==6||argc==7,"Usage: m2_root_blend_export output.json body.gr2 old.gr2 next.gr2 [interrupt.gr2 | --speed-change wait.gr2]");
    const bool speedChange=argc==7;Check(!speedChange||std::string(argv[5])=="--speed-change","Unknown speed-change option");
    granny_file* waitFile=speedChange?GrannyReadEntireFile(argv[6]):nullptr;Check(!speedChange||waitFile,"Cannot read WAIT GR2");
    File body(argv[2]),old(argv[3]),next(argv[4]);auto* instance=GrannyInstantiateModel(body.Info()->Models[0]);Check(instance,"Cannot instantiate model");
    auto* a=GrannyPlayControlledAnimation(0,old.Info()->Animations[0],instance);Check(a,"Cannot bind old clip");
    GrannySetControlLoopCount(a,0);GrannySetControlEaseIn(a,false);GrannySetControlEaseOut(a,false);
    constexpr float start=.5f,blend=.15f;
    GrannySetModelClock(instance,start);GrannySetControlEaseOutCurve(a,start,start+blend,1,1,0,0);
    GrannySetControlEaseIn(a,false);GrannySetControlEaseOut(a,true);GrannyCompleteControlAt(a,start+blend);
    auto* b=GrannyPlayControlledAnimation(start,speedChange?GrannyGetFileInfo(waitFile)->Animations[0]:next.Info()->Animations[0],instance);Check(b,"Cannot bind next clip");
    GrannySetControlLoopCount(b,0);GrannySetControlEaseIn(b,true);GrannySetControlEaseOut(b,false);
    GrannySetControlEaseInCurve(b,start,start+blend,0,0,1,1);
    granny_control* c=nullptr;granny_file* thirdFile=nullptr;float lastStart=start;
    if(argc==6||speedChange){
        if(!speedChange){thirdFile=GrannyReadEntireFile(argv[5]);Check(thirdFile,"Cannot read interrupt GR2");}
        lastStart=speedChange?start:start+.04f;GrannySetModelClock(instance,lastStart);
        GrannySetControlEaseOutCurve(b,lastStart,lastStart+blend,1,1,0,0);
        GrannySetControlEaseIn(b,false);GrannySetControlEaseOut(b,true);GrannyCompleteControlAt(b,lastStart+blend);
        c=GrannyPlayControlledAnimation(lastStart,speedChange?next.Info()->Animations[0]:GrannyGetFileInfo(thirdFile)->Animations[0],instance);Check(c,"Cannot bind interrupt clip");
        GrannySetControlLoopCount(c,0);GrannySetControlEaseIn(c,true);GrannySetControlEaseOut(c,false);
        GrannySetControlEaseInCurve(c,lastStart,lastStart+blend,0,0,1,1);
    }
    std::ofstream out(argv[1]);Check(bool(out),"Cannot write SDK references");out<<std::setprecision(9)<<"{\"start\":"<<start<<",\"last_start\":"<<lastStart<<",\"blend\":"<<blend<<",\"track_weight_epsilon\":"<<GrannyTrackWeightEpsilon<<",\"samples\":[";bool first=true;
    for(float speed:{.5f,1.f,2.f})for(float age:{0.f,.0001f,.001f,.005f,.01f,.025f,.05f,.075f,.09f,.1f,.15f})for(float dt:{1.f/60,1.f/26,.1f}){
        const auto nextSpeed=speedChange?(speed==.5f?2.f:.5f):speed;
        GrannySetControlSpeed(a,speed);GrannySetControlSpeed(b,speedChange?1.f:nextSpeed);if(c)GrannySetControlSpeed(c,nextSpeed);GrannySetModelClock(instance,lastStart+age);
        float translation[3],rotation[3];GrannyGetRootMotionVectors(instance,dt,translation,rotation,false);
        if(!first)out<<',';first=false;
        out<<'['<<speed<<','<<age<<','<<dt<<','<<translation[1]<<','<<GrannyGetControlEffectiveWeight(a)<<','<<GrannyGetControlEffectiveWeight(b)<<','<<(c?GrannyGetControlEffectiveWeight(c):0)<<','<<nextSpeed<<']';
    }
    out<<"]}\n";GrannyFreeControl(a);GrannyFreeControl(b);if(c)GrannyFreeControl(c);GrannyFreeModelInstance(instance);if(thirdFile)GrannyFreeFile(thirdFile);if(waitFile)GrannyFreeFile(waitFile);return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
