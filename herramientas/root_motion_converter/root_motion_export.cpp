#include <granny.h>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
void Check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
struct File {
    granny_file* file;
    explicit File(const char* path):file(GrannyReadEntireFile(path)){Check(file,"Cannot read original GR2");}
    ~File(){GrannyFreeFile(file);}
    granny_file_info* Info(){auto* info=GrannyGetFileInfo(file);Check(info,"Missing GR2 info");return info;}
};
void U32(std::ostream& out,std::uint32_t value){for(unsigned i=0;i<4;++i)out.put(char(value>>(i*8)));}
void F32(std::ostream& out,float value){std::uint32_t bits;std::memcpy(&bits,&value,4);U32(out,bits);}
int main(int argc,char** argv){try{
    Check(argc==4,"Usage: m2_root_motion_export output.m2root body.gr2 motion.gr2");File body(argv[2]),motion(argv[3]);
    auto* b=body.Info();auto* a=motion.Info();Check(b->ModelCount==1&&a->AnimationCount==1,"Expected one model and animation");
    auto* animation=a->Animations[0];auto* instance=GrannyInstantiateModel(b->Models[0]);Check(instance,"Cannot instantiate original model");
    auto* control=GrannyPlayControlledAnimation(0,animation,instance);Check(control,"Cannot bind original motion");
    GrannySetControlLoopCount(control,0);GrannySetControlEaseIn(control,false);GrannySetControlEaseOut(control,false);
    std::array<float,3> velocity{},rotation{};GrannySetModelClock(instance,.25f);
    GrannyGetRootMotionVectors(instance,1.f,velocity.data(),rotation.data(),false);
    unsigned checks=0;
    for(float speed:{.5f,1.f,2.f,3.f})for(float phase:{0.f,.13f,.51f,.99f,1.5f})for(float dt:{1.f/240,1.f/60,1.f/26,.1f}){
        GrannySetControlSpeed(control,speed);GrannySetModelClock(instance,animation->Duration*phase);
        std::array<float,3> translation{},turn{};GrannyGetRootMotionVectors(instance,dt,translation.data(),turn.data(),false);
        std::array<float,16> identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},matrix{};
        GrannyUpdateModelMatrix(instance,dt,identity.data(),matrix.data(),false);
        for(unsigned i=0;i<3;++i){
            Check(std::isfinite(velocity[i])&&std::isfinite(translation[i]),"Non-finite root motion");
            Check(std::abs(translation[i]-velocity[i]*speed*dt)<.002f,"Motion has non-constant extraction; export a curve instead");
            Check(std::abs(rotation[i])<.00001f&&std::abs(turn[i])<.00001f,"Motion has root rotation; export rotations instead");
            Check(std::abs(matrix[12+i]-translation[i])<.0001f,"SDK matrix and motion vectors differ");
        }
        ++checks;
    }
    Check(animation->Duration>0&&animation->Duration<=60&&std::abs(velocity[0])<.00001f&&std::abs(velocity[2])<.00001f&&velocity[1]<-50&&velocity[1]>=-1200,"Only forward planar locomotion is supported");
    std::ofstream binary(argv[1],std::ios::binary|std::ios::trunc);Check(bool(binary),"Cannot write root motion");
    binary.write("M2ROOT\0\0",8);U32(binary,1);F32(binary,animation->Duration);for(auto v:velocity)F32(binary,v);
    Check(bool(binary),"Cannot write root motion");
    std::ofstream out(std::string(argv[1])+".json",std::ios::trunc);Check(bool(out),"Cannot write motion profile");
    out<<std::setprecision(9)<<"{\"format\":\"m2constant-root-v1\",\"duration\":"<<animation->Duration<<",\"velocity\":["<<velocity[0]<<','<<velocity[1]<<','<<velocity[2]<<"],\"sdk_checks\":"<<checks<<",\"probes\":[";
    bool first=true;
    for(float heading:{0.f,90.f,170.f,270.f})for(float speed:{.5f,1.f,2.f})for(float dt:{1.f/60,1.f/26,.1f}){
        GrannySetControlSpeed(control,speed);GrannySetModelClock(instance,animation->Duration*.37f);
        const auto angle=heading*3.14159265358979323846f/180.f,c=std::cos(angle),s=std::sin(angle);
        std::array<float,16> rotationMatrix{c,s,0,0,-s,c,0,0,0,0,1,0,0,0,0,1},result{};
        GrannyUpdateModelMatrix(instance,dt,rotationMatrix.data(),result.data(),false);
        if(!first)out<<',';first=false;
        out<<'['<<heading<<','<<speed<<','<<dt<<','<<result[12]<<','<<-result[13]<<']';
    }
    out<<"]}\n";
    Check(bool(out),"Cannot write motion profile");
    GrannyFreeControl(control);GrannyFreeModelInstance(instance);
    std::cout<<"PASS original root motion: "<<velocity[0]<<','<<velocity[1]<<','<<velocity[2]<<"; "<<checks<<" SDK checks\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
