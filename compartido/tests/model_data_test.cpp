#include <m2/model/ModelData.h>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {
using Bytes=std::vector<unsigned char>;
using namespace m2::model;
void Check(bool okay,const char* text){if(!okay)throw std::runtime_error(text);}
void U32(Bytes& out,std::uint32_t value){for(unsigned i=0;i<4;++i)out.push_back(static_cast<unsigned char>(value>>(8*i)));}
void Float(Bytes& out,float value){std::uint32_t bits;std::memcpy(&bits,&value,4);U32(out,bits);}
void Set(Bytes& out,std::size_t at,std::uint32_t value){for(unsigned i=0;i<4;++i)out.at(at+i)=static_cast<unsigned char>(value>>(8*i));}
Bytes Fixture(const std::string& name="ymir work/pc/warrior/warrior_novice_red.dds",bool unusedVertex=false){
    const unsigned vertices=unusedVertex?4:3;
    Bytes out{'M','2','M','O','D','E','L',0};
    for(auto number:{1u,vertices,3u,1u,3u})U32(out,number);
    Float(out,1.0f);Float(out,2.0f);for(unsigned i=0;i<3;++i)U32(out,0);
    for(auto value:{0.f,0.f,1.f,0.f,0.f,1.f})Float(out,value);
    if(unusedVertex){Float(out,0);Float(out,0);}
    for(auto index:{0u,1u,2u})U32(out,index);
    for(auto value:{0u,3u,static_cast<unsigned>(name.size())})U32(out,value);out.insert(out.end(),name.begin(),name.end());
    for(unsigned frame=0;frame<3;++frame)for(unsigned vertex=0;vertex<vertices;++vertex){
        Float(out,float(vertex));Float(out,float(frame));Float(out,float(vertex+frame));
        Float(out,0);Float(out,0);Float(out,unusedVertex && vertex==3?0.f:1.f);
    }
    return out;
}
void Invalid(Bytes bytes,const char* message){
    ModelData data;data.vertexCount=99;std::string error;
    Check(!DecodeModel(bytes.data(),bytes.size(),data,error),message);
    Check(!error.empty() && !data.vertexCount && data.poses.empty() && data.materials.empty(),"failed decode must empty output");
}
void Contracts(){
    const auto bytes=Fixture();ModelData data;std::string error;
    Check(DecodeModel(bytes.data(),bytes.size(),data,error),"complete little-endian model");
    Check(data.vertexCount==3 && data.frameCount==3 && data.poses.size()==9 && data.indices.size()==3,"counts preserved");
    Check(data.materials.size()==1 && data.materials[0].indexCount==3 && data.texCoords[1].u==1,"materials and UVs preserved");
    Check(data.poses[4].x==1 && data.poses[4].y==1 && data.poses[4].z==2,"frame-major pose preserved");
    Check(data.minX==0 && data.maxX==2 && data.minY==0 && data.maxY==2 && data.maxZ==4,"all-frame bounds");
    const auto unused=Fixture(data.materials[0].texture,true);ModelData withUnused;
    Check(DecodeModel(unused.data(),unused.size(),withUnused,error) && withUnused.vertexCount==4 && withUnused.poses[3].nz==0,
          "unused source vertex with zero normal is preserved");
    FrameSample sample;Check(SampleFrames(data,.5,sample) && sample.first==0 && sample.second==1 && std::abs(sample.alpha-.5f)<1e-6f,"real frame interpolation");
    Check(SampleFrames(data,1.5,sample) && sample.first==1 && sample.second==2 && std::abs(sample.alpha-.5f)<1e-6f,"final frame interpolation");
    Check(SampleFrames(data,2,sample) && sample.first==0 && sample.alpha==0,"source duration loop");
    Check(SampleFrames(data,-.5,sample) && sample.first==1 && std::abs(sample.alpha-.5f)<1e-6f,"negative time wraps");
    Check(!SampleFrames(data,std::numeric_limits<double>::infinity(),sample),"nonfinite sample time rejected");
    for(std::size_t cut:{std::size_t(0),std::size_t(47),std::size_t(48),bytes.size()-1})Invalid(Bytes(bytes.begin(),bytes.begin()+cut),"truncation rejected");
    auto changed=bytes;changed[0]='X';Invalid(changed,"magic rejected");
    changed=bytes;Set(changed,8,2);Invalid(changed,"version rejected");
    changed=bytes;Set(changed,12,0xffffffff);Invalid(changed,"vertex overflow rejected");
    changed=bytes;Set(changed,16,4);Invalid(changed,"nontriangle index count rejected");
    changed=bytes;Set(changed,20,129);Invalid(changed,"material bound rejected");
    changed=bytes;Set(changed,24,0xffffffff);Invalid(changed,"frame overflow rejected before allocation");
    changed=bytes;Set(changed,28,0x7fc00000);Invalid(changed,"NaN fps rejected");
    changed=bytes;Set(changed,32,0);Invalid(changed,"zero duration rejected");
    changed=bytes;Set(changed,36,1);Invalid(changed,"reserved field rejected");
    changed=bytes;Set(changed,48,0x7f800000);Invalid(changed,"nonfinite UV rejected");
    changed=bytes;Set(changed,72,3);Invalid(changed,"out of range index rejected");
    changed=bytes;Set(changed,84,3);Invalid(changed,"material gap rejected");
    changed=bytes;Set(changed,88,6);Invalid(changed,"material overrun rejected");
    changed=bytes;Set(changed,92,513);Invalid(changed,"texture path byte bound rejected");
    for(const auto* name:{"../other.dds","textures/../other.dds","/root.dds","d:/ymir work/a.dds","a\\b.dds","a//b.dds","./a.dds"})Invalid(Fixture(name),"unsafe texture path rejected");
    Invalid(Fixture(std::string("a\0b.dds",7)),"texture NUL rejected");
    changed=bytes;changed.push_back(0);Invalid(changed,"trailing bytes rejected");
    changed=bytes;Set(changed,96+data.materials[0].texture.size(),0x7fc00000);Invalid(changed,"nonfinite position rejected");
    changed=bytes;const auto normal=96+data.materials[0].texture.size()+12;Set(changed,normal,0);Set(changed,normal+4,0);Set(changed,normal+8,0);Invalid(changed,"zero normal rejected");
    Check(!DecodeModel(nullptr,bytes.size(),data,error),"null source rejected");
}
void Original(const char* path){
    std::ifstream input(path,std::ios::binary);Check(bool(input),"cannot open exported original model");
    Bytes bytes((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());ModelData data;std::string error;
    if(!DecodeModel(bytes.data(),bytes.size(),data,error))throw std::runtime_error(error);
    Check(data.vertexCount>100 && data.indices.size()>300 && data.frameCount>2 && data.duration>0,"original geometry/animation present");
    const std::filesystem::path clip(path);
    const auto model=clip.parent_path().filename();
    const bool stationaryIdle=clip.filename()=="idle.m2model"&&(
        model=="metinstone_05"||model=="metinstone_06"||model=="metinstone_07"||
        model=="diamond"||model=="fossil_tree"||model=="copper"||model=="silver"||
        model=="gold"||model=="jade"||model=="ebony");
    bool animated=false;
    for(std::size_t i=data.vertexCount;i<data.poses.size();++i){
        const auto& first=data.poses[i%data.vertexCount];
        const auto& sample=data.poses[i];
        if(std::abs(sample.x-first.x)+std::abs(sample.y-first.y)+std::abs(sample.z-first.z)>.00001f){
            animated=true;break;
        }
    }
    Check(animated!=stationaryIdle,"original clip has the expected sampled motion");
    std::cout<<"PASS original model: vertices="<<data.vertexCount<<" triangles="<<data.indices.size()/3<<" frames="<<data.frameCount<<" materials="<<data.materials.size()<<" duration="<<data.duration<<'\n';
}
}
int main(int argc,char** argv){
    try{Contracts();for(int i=1;i<argc;++i)Original(argv[i]);std::cout<<"PASS model data: strict bounds, little-endian geometry, materials, real-frame interpolation and malformed inputs\n";return 0;}
    catch(const std::exception& error){std::cerr<<"FAIL model data: "<<error.what()<<'\n';return 1;}
}
