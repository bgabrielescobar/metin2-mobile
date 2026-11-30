#include <m2/model/Skinning.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace m2::model;
using Matrix = std::array<float,16>;
using Palette = std::vector<Matrix>;
using Clock = std::chrono::steady_clock;
constexpr unsigned BoneCount=64, VertexCount=12000, Frames=240, Rounds=7;

SkinMesh Mesh(const std::array<std::uint8_t,4>& weights){
    SkinMesh mesh;
    mesh.boneCount=BoneCount;
    mesh.vertices.reserve(VertexCount);
    mesh.indices.reserve(VertexCount);
    for(unsigned i=0;i<VertexCount;++i){
        SkinVertex vertex;
        vertex.weights=weights;
        vertex.bind.x=float(i%71)*.125f;
        vertex.bind.y=float(i%59)*.25f;
        vertex.bind.z=float(i%7)*.5f;
        for(unsigned k=0;k<4;++k)vertex.bones[k]=(i+11*k)%BoneCount;
        mesh.vertices.push_back(vertex);
        mesh.indices.push_back(i);
    }
    mesh.materials.push_back({0,VertexCount,{}});
    return mesh;
}

std::vector<Palette> Poses(){
    std::vector<Palette> poses(Frames,Palette(BoneCount));
    for(unsigned frame=0;frame<Frames;++frame){
        for(unsigned bone=0;bone<BoneCount;++bone){
            const float drift=float((bone+frame)%37)*.0625f;
            poses[frame][bone]={1,0,0,0,0,1,0,0,0,0,1,0,drift,-drift,.5f*drift,1};
        }
    }
    return poses;
}

template<typename Deform>
double Measure(const std::vector<Palette>& poses,Deform deform,double& checksum){
    std::vector<PoseVertex> out;
    std::string error;
    out.reserve(VertexCount);
    checksum=0;
    const auto start=Clock::now();
    for(std::size_t i=0;i<poses.size();++i){
        if(!deform(poses[i],out,error)||out.size()!=VertexCount)
            throw std::runtime_error("Skinning measurement failed: "+error);
        const auto& sampled=out[(i*37)%out.size()];
        checksum+=sampled.x+sampled.y+sampled.z+sampled.nz;
    }
    return std::chrono::duration<double,std::micro>(Clock::now()-start).count()/poses.size();
}

double Median(std::array<double,Rounds> runs){
    std::sort(runs.begin(),runs.end());
    return runs[Rounds/2];
}

void RunCase(const std::array<std::uint8_t,4>& weights,const std::vector<Palette>& poses){
    const auto mesh=Mesh(weights);
    PreparedSkinMesh prepared;
    std::string error;
    if(!prepared.Prepare(mesh,error))throw std::runtime_error(error);
    const auto direct=[&](const Palette& matrices,auto& vertices,auto& message){
        return DeformSkinPose(mesh,matrices,vertices,message);
    };
    const auto cached=[&](const Palette& matrices,auto& vertices,auto& message){
        return prepared.Deform(matrices,vertices,message);
    };
    std::array<double,Rounds> directRuns{},cachedRuns{};
    double directChecksum=0,cachedChecksum=0;
    Measure(poses,direct,directChecksum);
    Measure(poses,cached,cachedChecksum);
    for(unsigned i=0;i<Rounds;++i){
        if(i%2==0){
            directRuns[i]=Measure(poses,direct,directChecksum);
            cachedRuns[i]=Measure(poses,cached,cachedChecksum);
        }else{
            cachedRuns[i]=Measure(poses,cached,cachedChecksum);
            directRuns[i]=Measure(poses,direct,directChecksum);
        }
        if(directChecksum!=cachedChecksum)throw std::runtime_error("Skinning paths produced different checksums");
    }
    const auto influences=std::count_if(weights.begin(),weights.end(),[](auto weight){return weight!=0;});
    const auto directUs=Median(directRuns);
    const auto preparedUs=Median(cachedRuns);
    std::cout<<influences<<" influences: direct "<<directUs<<" us/frame, prepared "
             <<preparedUs<<" us/frame, reduction "<<100*(1-preparedUs/directUs)
             <<"%, checksum "<<cachedChecksum<<'\n';
}
}

int main(){
    try{
        const auto poses=Poses();
        std::cout<<std::fixed<<std::setprecision(2)
                 <<"Synthetic CPU skinning: "<<VertexCount<<" vertices, "<<Frames
                 <<" frames, median of "<<Rounds<<" runs per path\n";
        RunCase({255,0,0,0},poses);
        RunCase({0,128,0,127},poses);
        RunCase({64,64,64,63},poses);
        return 0;
    }catch(const std::exception& error){
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
