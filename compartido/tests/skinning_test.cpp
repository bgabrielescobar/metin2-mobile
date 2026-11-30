#include <m2/model/Skinning.h>
#include <m2/model/AnimationSet.h>
#include <rapidjson/document.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <cmath>
#include <cstring>
#include <map>
#include <algorithm>
#include <stdexcept>
using namespace m2::model;using Path=std::filesystem::path;using Bytes=std::vector<unsigned char>;
void Check(bool v,const char* why){if(!v)throw std::runtime_error(why);}
void U32(Bytes& b,unsigned v){for(unsigned i=0;i<4;++i)b.push_back(static_cast<unsigned char>(v>>(8*i)));}
void F(Bytes& b,float f){unsigned n;std::memcpy(&n,&f,4);U32(b,n);}
std::array<float,16> Identity(){return {1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};}
Bytes MeshBytes(){Bytes b={'M','2','S','K','I','N',0,0};for(unsigned n:{1,3,3,1,2,0})U32(b,n);
    for(unsigned i=0;i<3;++i){for(float f:{float(i),0.f,0.f,0.f,0.f,1.f,0.f,0.f})F(b,f);b.insert(b.end(),{128,127,0,0,0,0,1,0,0,0,0,0});}
    for(unsigned n:{0,1,2,0,3,5})U32(b,n);const char* name="a.dds";b.insert(b.end(),name,name+5);return b;}
Bytes BoneBytes(){Bytes b={'M','2','B','O','N','E','S',0};for(unsigned n:{1,2,2})U32(b,n);F(b,1);F(b,1);U32(b,0);
    for(unsigned frame=0;frame<2;++frame)for(unsigned bone=0;bone<2;++bone){auto m=Identity();m[bone?13:12]=frame*(bone?10.f:2.f);for(float f:m)F(b,f);}return b;}
void Contracts(){auto mb=MeshBytes(),bb=BoneBytes();SkinMesh mesh;BoneAnimation bones;ModelData data;std::string error;
    Check(DecodeSkinMesh(mb.data(),mb.size(),mesh,error)&&DecodeBoneAnimation(bb.data(),bb.size(),bones,error),"exact little-endian weighted mesh and shared clip");
    Check(BakeSkinAnimation(mesh,bones,data,error)&&data.vertexCount==3&&data.frameCount==2&&data.materials[0].texture=="a.dds","rebuild GPU-ready legacy geometry");
    Check(std::abs(data.poses[4].x-(1+2*128/255.f))<1e-6&&std::abs(data.poses[4].y-10*127/255.f)<1e-6&&data.poses[4].nz==1,"original byte-weight normalization and column-major transforms");
    PreparedSkinMesh prepared;
    Check(prepared.Prepare(mesh,error),"prepare static mesh once");
    std::vector<PoseVertex> streamed;
    for(unsigned frame=0;frame<2;++frame){
        const auto begin=bones.matrices.begin()+frame*bones.bones;
        const std::vector<std::array<float,16>> matrices(begin,begin+bones.bones);
        Check(prepared.Deform(matrices,streamed,error)&&streamed.size()==data.vertexCount,
              "deform a frame using the prepared mesh");
        for(std::size_t i=0;i<streamed.size();++i){
            const auto& actual=streamed[i];
            const auto& expected=data.poses[frame*data.vertexCount+i];
            Check(actual.x==expected.x&&actual.y==expected.y&&actual.z==expected.z&&
                  actual.nx==expected.nx&&actual.ny==expected.ny&&actual.nz==expected.nz,
                  "streaming and baked frames match");
        }
    }
    const auto capacity=streamed.capacity();
    auto sparse=mesh;
    auto& sparseVertex=sparse.vertices[1];
    sparseVertex.weights={0,128,0,127};
    sparseVertex.bones={0,0,0,1};
    PreparedSkinMesh sparsePrepared;
    Check(sparsePrepared.Prepare(sparse,error),"prepare a mesh with gaps between active weights");
    const std::vector<std::array<float,16>> second(bones.matrices.begin()+bones.bones,bones.matrices.end());
    std::vector<PoseVertex> direct;
    Check(DeformSkinPose(sparse,second,direct,error)&&sparsePrepared.Deform(second,streamed,error),
          "both paths deform sparse weights");
    Check(streamed[1].x==direct[1].x&&streamed[1].y==direct[1].y&&streamed[1].nz==direct[1].nz,
          "compaction preserves weight and bone association");
    auto broken=mesh;
    broken.indices[0]=static_cast<unsigned>(broken.vertices.size());
    Check(!prepared.Prepare(broken,error),"invalid replacement is rejected");
    const std::vector<std::array<float,16>> first(bones.matrices.begin(),bones.matrices.begin()+bones.bones);
    Check(prepared.Deform(first,streamed,error)&&streamed.size()==mesh.vertices.size()&&streamed.capacity()==capacity,
          "valid mesh and output storage are retained");
    auto singular=first;
    for(auto& matrix:singular)matrix[10]=0;
    Check(!prepared.Deform(singular,streamed,error)&&streamed.empty()&&streamed.capacity()==capacity,
          "invalid streamed pose clears output while retaining capacity");
    FrameSample sample;Check(SampleFrames(data,.5,sample)&&sample.first==0&&sample.second==1&&sample.alpha==.5f,"existing body sample/weapon clock retained");
    for(unsigned kind=0;kind<8;++kind){auto b=mb;if(kind==0)b[0]='X';if(kind==1)b.resize(31);if(kind==2)b.pop_back();if(kind==3)b.push_back(0);if(kind==4)b[28]=1;if(kind==5)b[64]=0;if(kind==6)b[68]=2;if(kind==7)b[12]=0xff;
        mesh.boneCount=99;Check(!DecodeSkinMesh(b.data(),b.size(),mesh,error)&&mesh.boneCount==0&&mesh.vertices.empty(),"invalid mesh atomically empties output");}
    for(unsigned kind=0;kind<8;++kind){auto b=bb;if(kind==0)b[0]='X';if(kind==1)b.resize(31);if(kind==2)b.pop_back();if(kind==3)b.push_back(0);if(kind==4)b[28]=1;if(kind==5)b[12]=0xff;if(kind==6){b[32]=0;b[33]=0;b[34]=0xc0;b[35]=0x7f;}if(kind==7)b[47]=0x3f;
        bones.frames=99;Check(!DecodeBoneAnimation(b.data(),b.size(),bones,error)&&bones.frames==0&&bones.matrices.empty(),"invalid bone clip atomically empties output");}
    Check(DecodeSkinMesh(mb.data(),mb.size(),mesh,error)&&DecodeBoneAnimation(bb.data(),bb.size(),bones,error),"reload valid fixture");
    auto changed=mesh;changed.vertices[0].weights={0,0,0,0};Check(!BakeSkinAnimation(changed,bones,data,error)&&data.poses.empty(),"direct callers cannot bypass weights");
    auto bad=bones;bad.bones=1;Check(!BakeSkinAnimation(mesh,bad,data,error)&&!data.vertexCount,"incompatible skeleton refused");
    bad=bones;for(auto& m:bad.matrices)m[10]=0;Check(!BakeSkinAnimation(mesh,bad,data,error),"singular transforms cannot create invalid drawn normals");
    changed=mesh;changed.vertices.resize(100000,mesh.vertices[0]);bad=bones;bad.frames=1000;bad.matrices.resize(2000,Identity());Check(!BakeSkinAnimation(changed,bad,data,error)&&data.poses.empty(),"expanded allocation budget checked before reconstruction");
    Check(!DecodeSkinMesh(nullptr,mb.size(),mesh,error)&&!DecodeBoneAnimation(nullptr,bb.size(),bones,error),"null input rejected");
}
Bytes Read(const Path& p){std::ifstream in(p,std::ios::binary);Check(bool(in),"missing shared/reference resource");return Bytes(std::istreambuf_iterator<char>(in),{});}
void Originals(const Path& root,const Path& reference){auto bytes=Read(root/"manifest.json");rapidjson::Document m;m.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());Check(!m.HasParseError()&&m.IsObject(),"shared fixture manifest invalid");
    std::string error;unsigned meshes=0,clips=0;double positionError=0,normalError=0;std::uint64_t poses=0;std::map<std::string,BoneAnimation> tracks;
    for(auto it=m["models"].MemberBegin();it!=m["models"].MemberEnd();++it){const auto& r=it->value;bytes=Read(root/r["file"].GetString());SkinMesh mesh;Check(DecodeSkinMesh(bytes.data(),bytes.size(),mesh,error),"original weighted mesh invalid");AnimationSet set;
        for(const char* clip:{"idle","walk","run"}){const std::string name=r["clips"][clip].GetString();
            if(!tracks.count(name)){bytes=Read(root/name);BoneAnimation b;Check(DecodeBoneAnimation(bytes.data(),bytes.size(),b,error),"original shared bone clip invalid");tracks.emplace(name,std::move(b));}
            ModelData d;Check(BakeSkinAnimation(mesh,tracks.at(name),d,error),"original reconstruction failed");Check(std::string(clip)=="idle"?set.Reset(d,error):set.Add(clip,d,error),"reconstructed clips incompatible with existing renderer");
            if(!reference.empty()){bytes=Read(reference/"models"/it->name.GetString()/(std::string(clip)+".m2model"));ModelData old;Check(DecodeModel(bytes.data(),bytes.size(),old,error),"old reference invalid");
                Check(d.vertexCount==old.vertexCount&&d.frameCount==old.frameCount&&d.fps==old.fps&&d.duration==old.duration&&d.indices==old.indices&&d.materials.size()==old.materials.size(),"original topology/timing changed");
                for(unsigned i=0;i<d.vertexCount;++i)Check(d.texCoords[i].u==old.texCoords[i].u&&d.texCoords[i].v==old.texCoords[i].v,"original UV changed");
                for(unsigned i=0;i<d.materials.size();++i)Check(d.materials[i].firstIndex==old.materials[i].firstIndex&&d.materials[i].indexCount==old.materials[i].indexCount&&d.materials[i].texture==old.materials[i].texture,"original material changed");
                for(std::size_t i=0;i<d.poses.size();++i){const auto& a=d.poses[i];const auto& b=old.poses[i];positionError=std::max({positionError,double(std::abs(a.x-b.x)),double(std::abs(a.y-b.y)),double(std::abs(a.z-b.z))});normalError=std::max({normalError,double(std::abs(a.nx-b.nx)),double(std::abs(a.ny-b.ny)),double(std::abs(a.nz-b.nz))});}
            }
            poses+=d.poses.size();++clips;
        }++meshes;
    }
    Check(meshes==60&&clips==180&&tracks.size()==24,"catalogue lost mesh/clip coverage");
    Check(positionError<=.002&&normalError<=.00002,"reconstruction differs from original poses");
    std::cout<<std::setprecision(10)<<"{\"success\":true,\"meshes\":"<<meshes<<",\"reconstructed_clips\":"<<clips<<",\"shared_clips\":"<<tracks.size()<<",\"pose_vertices\":"<<poses<<",\"reference_compared\":"<<(reference.empty()?"false":"true")<<",\"max_position_error\":"<<positionError<<",\"max_normal_error\":"<<normalError<<"}\n";
}
int main(int argc,char** argv){try{Contracts();if(argc>1)Originals(argv[1],argc>2?Path(argv[2]):Path{});else std::cout<<"PASS bounded skin decoders, reconstruction and frame interpolation\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
