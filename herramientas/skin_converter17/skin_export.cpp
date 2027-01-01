// Offline adapter over the same provided Granny SDK used by the PC client.
// The APK receives only portable sampled geometry and original texture bytes.
#include <granny.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
namespace fs=std::filesystem;
namespace {
void Check(bool valid,const char* message){if(!valid)throw std::runtime_error(message);}
std::string Json(const std::string& text){std::string out="\"";for(unsigned char c:text){if(c=='\\'||c=='\"')out+='\\';if(c>=32)out+=char(c);}return out+'\"';}
struct File{std::string path;granny_file* value=nullptr;explicit File(const fs::path& input):path(fs::absolute(input).generic_string()){const fs::path path=this->path;value=GrannyReadEntireFile(path.string().c_str());Check(value,"Granny could not read the original asset");}~File(){if(value)GrannyFreeFile(value);}granny_file_info* Info(){auto* info=GrannyGetFileInfo(value);Check(info,"Missing Granny file info");return info;}};
struct Mesh {
    granny_mesh* source=nullptr;granny_mesh_binding* binding=nullptr;granny_mesh_deformer* deformer=nullptr;
    std::uint32_t base=0;int attachment=-1;std::vector<granny_pnt332_vertex> original,sampled;
    ~Mesh(){if(deformer)GrannyFreeMeshDeformer(deformer);if(binding)GrannyFreeMeshBinding(binding);}
};
struct Material {std::uint32_t first=0,count=0;std::string portable,original,model;bool cutout=false;};
std::string CanonicalTexture(std::string name,const std::string& model){
    std::replace(name.begin(),name.end(),'\\','/');for(auto& c:name)c=char(std::tolower(static_cast<unsigned char>(c)));
    const auto root=name.find("ymir work/");
    if(root!=std::string::npos)name=name.substr(root);
    else {std::string base=model;std::replace(base.begin(),base.end(),'\\','/');for(auto& c:base)c=char(std::tolower(static_cast<unsigned char>(c)));const auto start=base.find("ymir work/");Check(start!=std::string::npos,"Model is outside original asset root");name=base.substr(start,base.find_last_of('/')-start+1)+name;}
    Check(name.size()<=512 && name.find(':')==std::string::npos && name.front()!='/' && name.find("..") ==std::string::npos,"Unsafe original texture path");return name;
}
void U32(std::ostream& out,std::uint32_t value){const unsigned char bytes[]={static_cast<unsigned char>(value),static_cast<unsigned char>(value>>8),static_cast<unsigned char>(value>>16),static_cast<unsigned char>(value>>24)};out.write(reinterpret_cast<const char*>(bytes),4);}
void U16(std::ostream& out,unsigned value){out.put(char(value));out.put(char(value>>8));}
void F32(std::ostream& out,float value){Check(std::isfinite(value),"Non-finite model component");std::uint32_t bits;std::memcpy(&bits,&value,4);U32(out,bits);}
std::string Texture(granny_mesh* mesh,int material){
    Check(material>=0 && material<mesh->MaterialBindingCount,"Material index outside mesh");
    auto* value=mesh->MaterialBindings[material].Material;Check(value,"Missing original material");
    auto* texture=GrannyGetMaterialTextureByType(value,GrannyDiffuseColorTexture);
    if(!texture)texture=GrannyGetMaterialTextureByChannelName(value,"Diffuse Color");
    Check(texture && texture->FromFileName && *texture->FromFileName,"Missing original diffuse texture");return texture->FromFileName;
}
void Transform(granny_pnt332_vertex& vertex,const float* matrix){
    const auto p=std::array<float,3>{vertex.Position[0],vertex.Position[1],vertex.Position[2]};
    const auto n=std::array<float,3>{vertex.Normal[0],vertex.Normal[1],vertex.Normal[2]};
    for(unsigned i=0;i<3;++i){vertex.Position[i]=p[0]*matrix[i]+p[1]*matrix[4+i]+p[2]*matrix[8+i]+matrix[12+i];vertex.Normal[i]=n[0]*matrix[i]+n[1]*matrix[4+i]+n[2]*matrix[8+i];}
}
}
int main(int argc,char** argv){
    try{
        Check(argc>=4,"Usage: m2_model_export output.m2model body.gr2 motion.gr2 [hair.gr2] [--skin from=to]");
        const fs::path output=fs::absolute(argv[1]);Check(output.extension()==".m2model","Output must use .m2model");
        File body(argv[2]),motion(argv[3]);auto* info=body.Info();auto* animationInfo=motion.Info();
        Check(info->ModelCount==1 && info->Models && info->Models[0],"Expected one original model");
        Check(animationInfo->AnimationCount==1 && animationInfo->Animations,"Expected one original animation");
        auto* model=info->Models[0];auto* skeleton=model->Skeleton;auto* animation=animationInfo->Animations[0];
        Check(skeleton && skeleton->BoneCount>0 && skeleton->BoneCount<=512,"Unsupported skeleton size");
        Check(std::isfinite(animation->Duration) && animation->Duration>0 && animation->Duration<=60,"Unsupported animation duration");
        int option=4;const bool hasHair=argc>4 && std::string(argv[4]).rfind("--",0)!=0;
        std::unique_ptr<File> hair,armor;if(hasHair){hair=std::make_unique<File>(argv[4]);option=5;}
        std::vector<std::pair<std::string,std::string>> skins;
        std::vector<std::pair<std::unique_ptr<File>,int>> attachments;
        while(option<argc){const std::string flag=argv[option++];
            if(flag=="--body"){Check(option<argc&&!armor,"Body needs one original armor mesh");armor=std::make_unique<File>(argv[option++]);continue;}
            if(flag=="--attach"){Check(option+1<argc,"Attachment needs model and original bone name");auto weapon=std::make_unique<File>(argv[option++]);const std::string name=argv[option++];int bone=-1;
                for(int b=0;b<skeleton->BoneCount;++b)if(skeleton->Bones[b].Name&&name==skeleton->Bones[b].Name)bone=b;
                Check(bone>=0,"Original attachment bone not found");attachments.emplace_back(std::move(weapon),bone);continue;}
            Check(flag=="--skin" && option<argc,"Invalid skin option");const std::string mapping=argv[option++];const auto separator=mapping.find('=');Check(separator!=std::string::npos,"Skin option requires from=to");skins.emplace_back(CanonicalTexture(mapping.substr(0,separator),argv[2]),CanonicalTexture(mapping.substr(separator+1),argv[2]));}
        std::vector<std::unique_ptr<Mesh>> meshes;std::vector<std::uint32_t> indices;std::vector<Material> materials;
        std::uint32_t vertexCount=0;
        const auto append=[&](granny_model* source,const std::string& sourcePath,int attachment=-1){
            Check(source && source->MeshBindingCount>0 && source->MeshBindingCount<=128,"Unsupported mesh count");
            for(int m=0;m<source->MeshBindingCount;++m){
                auto mesh=std::make_unique<Mesh>();mesh->source=source->MeshBindings[m].Mesh;Check(mesh->source,"Missing mesh binding");
                const int vertices=GrannyGetMeshVertexCount(mesh->source),count=GrannyGetMeshIndexCount(mesh->source);
                Check(vertices>0 && vertices<=100000 && count>0 && count<=600000 && count%3==0,"Mesh dimensions outside limits");
                Check(vertexCount+vertices<=100000 && indices.size()+count<=600000,"Combined model outside limits");
                mesh->base=vertexCount;mesh->original.resize(vertices);mesh->sampled.resize(vertices);
                GrannyCopyMeshVertices(mesh->source,GrannyPNT332VertexType,mesh->original.data());
                mesh->attachment=attachment;
                if(attachment<0){mesh->binding=GrannyNewMeshBinding(mesh->source,source->Skeleton,skeleton);Check(mesh->binding,"Cannot bind original skeleton");
                const auto* bindingBones=GrannyGetMeshBindingToBoneIndices(mesh->binding);
                for(int b=0;b<GrannyGetMeshBindingBoneCount(mesh->binding);++b)Check(bindingBones && bindingBones[b]>=0 && bindingBones[b]<skeleton->BoneCount,"Original mesh bone cannot bind to body skeleton");
                if(!GrannyMeshIsRigid(mesh->source)){
                    mesh->deformer=GrannyNewMeshDeformer(GrannyGetMeshVertexType(mesh->source),GrannyPNT332VertexType,GrannyDeformPositionNormal,GrannyAllowUncopiedTail);
                    Check(mesh->deformer,"Cannot create SDK skin deformer");
                }
                }
                const auto indexBase=static_cast<std::uint32_t>(indices.size());std::vector<std::uint32_t> local(count);GrannyCopyMeshIndices(mesh->source,4,local.data());
                for(auto index:local){Check(index<static_cast<std::uint32_t>(vertices),"Original mesh index invalid");indices.push_back(vertexCount+index);}
                auto* groups=GrannyGetMeshTriangleGroups(mesh->source);const int groupCount=GrannyGetMeshTriangleGroupCount(mesh->source);
                Check(groupCount>0 && groupCount<=128,"Unsupported material range count");
                std::uint32_t covered=0;
                for(int g=0;g<groupCount;++g){
                    Check(groups[g].TriFirst>=0 && groups[g].TriCount>0,"Invalid material range");
                    const auto first=std::uint32_t(groups[g].TriFirst)*3,amount=std::uint32_t(groups[g].TriCount)*3;
                    Check(first==covered && first+amount<=static_cast<std::uint32_t>(count),"Material ranges must cover topology in order");covered+=amount;
                    Material material;material.first=indexBase+first;material.count=amount;material.model=sourcePath;
                    material.original=Texture(mesh->source,groups[g].MaterialIndex);
                    const auto* originalMaterial=mesh->source->MaterialBindings[groups[g].MaterialIndex].Material;
                    // Match CGrannyMaterial::Create: diffuse alpha may contain
                    // specular data; only an opacity map marks a blend mesh.
                    material.cutout=GrannyGetMaterialTextureByType(originalMaterial,GrannyOpacityTexture)!=nullptr ||
                        (originalMaterial->MapCount>1 && originalMaterial->Name && !_strnicmp(originalMaterial->Name,"Blend",5));
                    material.portable=CanonicalTexture(material.original,sourcePath);
                    for(const auto& skin:skins)if(skin.first==material.portable){material.portable=skin.second;break;}
                    materials.push_back(std::move(material));
                }
                Check(covered==static_cast<std::uint32_t>(count),"Incomplete original material coverage");
                vertexCount+=vertices;meshes.push_back(std::move(mesh));
            }
        };
        if(attachments.empty()){
            if(armor){auto* ai=armor->Info();Check(ai->ModelCount==1,"Expected one original armor model");append(ai->Models[0],armor->path);}
            else append(model,fs::absolute(argv[2]).generic_string());
            if(hair){auto* hairInfo=hair->Info();Check(hairInfo->ModelCount==1,"Expected one original hair model");append(hairInfo->Models[0],fs::absolute(argv[4]).generic_string());}
        }else for(const auto& entry:attachments){auto* ai=entry.first->Info();Check(ai->ModelCount==1,"Expected one original attachment model");append(ai->Models[0],entry.first->path,entry.second);}
        Check(materials.size()<=128,"Too many material ranges");
        const float fps=15,duration=animation->Duration;const auto frameCount=std::uint32_t(std::ceil(duration*fps-0.00001f))+1;
        Check(frameCount>=2 && frameCount<=1000 && std::uint64_t(frameCount)*vertexCount*24<64*1024*1024,"Sampled model outside limits");
        auto* instance=GrannyInstantiateModel(model);Check(instance,"Cannot instantiate original model");
        auto* local=GrannyNewLocalPose(skeleton->BoneCount);auto* world=GrannyNewWorldPose(skeleton->BoneCount);Check(local && world,"Cannot allocate sample poses");
        auto* control=GrannyPlayControlledAnimation(0,animation,instance);Check(control,"Cannot bind original idle animation");
        GrannySetControlLoopCount(control,0);GrannySetControlEaseIn(control,false);GrannySetControlEaseOut(control,false);
        fs::create_directories(output.parent_path());const auto temporary=output.string()+".tmp";std::ofstream file(temporary,std::ios::binary|std::ios::trunc);Check(bool(file),"Cannot create output model");
        Check(attachments.empty(),"Skin export expects body meshes, not attachments");
        auto skinPath=output;skinPath.replace_extension(".m2skin");std::ofstream skin(skinPath,std::ios::binary|std::ios::trunc);
        Check(bool(skin),"Cannot create weighted skin");skin.write("M2SKIN\0\0",8);U32(skin,1);U32(skin,vertexCount);U32(skin,indices.size());U32(skin,materials.size());U32(skin,skeleton->BoneCount+1);U32(skin,0);
        for(const auto& mesh:meshes){
            for(auto* member=GrannyGetMeshVertexType(mesh->source);member&&member->Type!=GrannyEndMember;++member)
                if(member->Name&&std::string(member->Name)==GrannyVertexBoneWeightsName)Check(member->ArrayWidth<=4,"More than four weights cannot be represented without loss");
            std::vector<granny_pwnt3432_vertex> weighted(mesh->original.size());GrannyCopyMeshVertices(mesh->source,GrannyPWNT3432VertexType,weighted.data());
            const auto* bones=GrannyGetMeshBindingToBoneIndices(mesh->binding);const auto count=GrannyGetMeshBindingBoneCount(mesh->binding);
            for(std::size_t v=0;v<weighted.size();++v){auto& w=weighted[v];unsigned mapped[4]{};
                if(!mesh->deformer){w.BoneWeights[0]=255;w.BoneIndices[0]=0;for(int i=1;i<4;++i)w.BoneWeights[i]=0;}
                unsigned total=0;for(unsigned i=0;i<4;++i){total+=w.BoneWeights[i];if(w.BoneWeights[i]){
                    if(!mesh->deformer&&!mesh->source->BoneBindingCount)mapped[i]=skeleton->BoneCount;
                    else {Check(bones&&w.BoneIndices[i]<count,"Weighted bone outside original binding");mapped[i]=bones[w.BoneIndices[i]];Check(mapped[i]<unsigned(skeleton->BoneCount),"Weighted bone outside base skeleton");}}}
                Check(total==255,"Original vertex weights must sum to 255");
                for(float value:mesh->original[v].Position)F32(skin,value);for(float value:mesh->original[v].Normal)F32(skin,value);for(float value:mesh->original[v].UV)F32(skin,value);
                skin.write(reinterpret_cast<const char*>(w.BoneWeights),4);for(auto value:mapped)U16(skin,value);
            }
        }
        for(auto index:indices)U32(skin,index);
        for(const auto& material:materials){U32(skin,material.first);U32(skin,material.count);U32(skin,material.portable.size());skin.write(material.portable.data(),material.portable.size());}
        skin.close();Check(bool(skin),"Incomplete weighted mesh");
        auto bonesPath=output;bonesPath.replace_extension(".m2bones");std::ofstream boneTrack(bonesPath,std::ios::binary|std::ios::trunc);Check(bool(boneTrack),"Cannot create shared bone clip");
        boneTrack.write("M2BONES\0",8);U32(boneTrack,1);U32(boneTrack,frameCount);U32(boneTrack,skeleton->BoneCount+1);F32(boneTrack,fps);F32(boneTrack,duration);U32(boneTrack,0);
        const char magic[8]={'M','2','M','O','D','E','L',0};file.write(magic,8);U32(file,1);U32(file,vertexCount);U32(file,indices.size());U32(file,materials.size());U32(file,frameCount);F32(file,fps);F32(file,duration);for(int i=0;i<3;++i)U32(file,0);
        for(const auto& mesh:meshes)for(const auto& vertex:mesh->original){F32(file,vertex.UV[0]);F32(file,vertex.UV[1]);}
        for(auto index:indices)U32(file,index);
        for(const auto& material:materials){U32(file,material.first);U32(file,material.count);U32(file,material.portable.size());file.write(material.portable.data(),material.portable.size());}
        std::ofstream track;
        if(!attachments.empty()){
            auto staticPath=output;staticPath.replace_extension(".static.m2model");std::ofstream geometry(staticPath,std::ios::binary|std::ios::trunc);Check(bool(geometry),"Cannot create static attachment");
            geometry.write(magic,8);U32(geometry,1);U32(geometry,vertexCount);U32(geometry,indices.size());U32(geometry,materials.size());U32(geometry,2);F32(geometry,1);F32(geometry,1);for(int i=0;i<3;++i)U32(geometry,0);
            for(const auto& mesh:meshes)for(const auto& vertex:mesh->original){F32(geometry,vertex.UV[0]);F32(geometry,vertex.UV[1]);}
            for(auto index:indices)U32(geometry,index);
            for(const auto& material:materials){U32(geometry,material.first);U32(geometry,material.count);U32(geometry,material.portable.size());geometry.write(material.portable.data(),material.portable.size());}
            for(int frame=0;frame<2;++frame)for(const auto& mesh:meshes)for(const auto& vertex:mesh->original){for(float x:vertex.Position)F32(geometry,x);for(float x:vertex.Normal)F32(geometry,x);}
            geometry.close();Check(bool(geometry),"Incomplete static attachment");
            auto trackPath=output;trackPath.replace_extension(".m2attach");track.open(trackPath,std::ios::binary|std::ios::trunc);Check(bool(track),"Cannot create attachment track");
            track.write("M2ATTACH",8);U32(track,1);U32(track,frameCount);U32(track,attachments.size());F32(track,fps);F32(track,duration);U32(track,0);
        }
        std::array<float,3> minimum{1e30f,1e30f,1e30f},maximum{-1e30f,-1e30f,-1e30f};double motionDelta=0;
        std::vector<granny_pnt332_vertex> firstFrame;
        for(std::uint32_t frame=0;frame<frameCount;++frame){
            const float time=duration*float(frame)/float(frameCount-1);GrannySetModelClock(instance,time);
            GrannySampleModelAnimationsAccelerated(instance,skeleton->BoneCount,nullptr,local,world);
            if(track.is_open())for(const auto& entry:attachments){const auto* matrix=GrannyGetWorldPose4x4(world,entry.second);Check(matrix,"Missing attachment matrix");for(int i=0;i<16;++i)F32(track,matrix[i]);}
            auto* matrices=GrannyGetWorldPoseComposite4x4Array(world);Check(matrices,"Missing animated matrices");
            for(int bone=0;bone<skeleton->BoneCount;++bone)for(int i=0;i<16;++i)F32(boneTrack,reinterpret_cast<const float*>(&matrices[bone])[i]);
            for(int i=0;i<16;++i)F32(boneTrack,i%5==0?1.f:0.f);
            std::size_t firstOffset=0;
            for(auto& mesh:meshes){
                const auto* boneIndices=mesh->binding?GrannyGetMeshBindingToBoneIndices(mesh->binding):nullptr;
                if(mesh->attachment>=0){mesh->sampled=mesh->original;const auto* hand=GrannyGetWorldPose4x4(world,mesh->attachment);Check(hand,"Missing attachment transform");for(auto& vertex:mesh->sampled)Transform(vertex,hand);}
                else if(mesh->deformer)GrannyDeformVertices(mesh->deformer,boneIndices,reinterpret_cast<const float*>(matrices),mesh->original.size(),GrannyGetMeshVertices(mesh->source),mesh->sampled.data());
                else {mesh->sampled=mesh->original;if(mesh->source->BoneBindingCount>0){Check(boneIndices && boneIndices[0]>=0 && boneIndices[0]<skeleton->BoneCount,"Rigid bone outside skeleton");for(auto& vertex:mesh->sampled)Transform(vertex,reinterpret_cast<const float*>(&matrices[boneIndices[0]]));}}
                for(const auto& vertex:mesh->sampled){
                    for(unsigned axis=0;axis<3;++axis){F32(file,vertex.Position[axis]);minimum[axis]=std::min(minimum[axis],vertex.Position[axis]);maximum[axis]=std::max(maximum[axis],vertex.Position[axis]);}
                    for(float normal:vertex.Normal)F32(file,normal);
                    if(frame==0)firstFrame.push_back(vertex);else for(unsigned axis=0;axis<3;++axis)motionDelta=std::max(motionDelta,double(std::abs(vertex.Position[axis]-firstFrame[firstOffset].Position[axis])));
                    ++firstOffset;
                }
            }
        }
        file.close();Check(bool(file),"Incomplete model write");Check(motionDelta>0.0001,"Original animation produced no measurable deformation");
        boneTrack.close();Check(bool(boneTrack),"Incomplete shared bone clip");
        if(track.is_open()){track.close();Check(bool(track),"Incomplete attachment track");}
        fs::rename(temporary,output);
        std::ofstream manifest(output.string()+".json");manifest<<std::setprecision(9)<<"{\"format\":\"M2MODEL\",\"version\":1,\"source_model\":"<<Json(fs::absolute(argv[2]).generic_string())<<",\"source_animation\":"<<Json(fs::absolute(argv[3]).generic_string())<<",\"vertices\":"<<vertexCount<<",\"indices\":"<<indices.size()<<",\"frames\":"<<frameCount<<",\"fps\":"<<fps<<",\"duration\":"<<duration<<",\"bones\":"<<skeleton->BoneCount<<",\"animation_max_delta\":"<<motionDelta<<",\"bounds_min\":["<<minimum[0]<<','<<minimum[1]<<','<<minimum[2]<<"],\"bounds_max\":["<<maximum[0]<<','<<maximum[1]<<','<<maximum[2]<<"],\"materials\":[";
        for(std::size_t i=0;i<materials.size();++i){if(i)manifest<<',';const auto& material=materials[i];manifest<<"{\"texture\":"<<Json(material.portable)<<",\"cutout\":"<<(material.cutout?"true":"false")<<",\"source_texture\":"<<Json(material.original)<<",\"source_model\":"<<Json(material.model)<<",\"first_index\":"<<material.first<<",\"index_count\":"<<material.count<<'}';}manifest<<"]}\n";
        GrannyFreeControl(control);GrannyFreeLocalPose(local);GrannyFreeWorldPose(world);GrannyFreeModelInstance(instance);
        std::cout<<"{\"success\":true,\"vertices\":"<<vertexCount<<",\"indices\":"<<indices.size()<<",\"frames\":"<<frameCount<<",\"materials\":"<<materials.size()<<",\"duration\":"<<duration<<",\"animation_max_delta\":"<<motionDelta<<"}\n";return 0;
    }catch(const std::exception& error){std::cerr<<"Model export failed: "<<error.what()<<'\n';return 1;}
}
