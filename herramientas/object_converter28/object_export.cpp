// Reuse the already audited offline SDK helpers without modifying its converter
// or invalidating the character/actor/weapon source receipts.
#define main m2_animation_export_main
#include "../model_converter7/model_export.cpp"
#undef main
#include <windows.h>
int main(int argc,char** argv){try{
    Check(argc==3,"Usage: m2_object_export output.m2model building.gr2");
    const fs::path output=fs::absolute(argv[1]);Check(output.extension()==".m2model","Output extension");
    File input(argv[2]);auto* info=input.Info();Check(info->ModelCount>0&&info->ModelCount<=128,"Model count");
    std::vector<granny_pnt332_vertex> vertices;std::vector<std::uint32_t> indices;std::vector<Material> materials;std::vector<bool> blend;
    for(int modelIndex=0;modelIndex<info->ModelCount;++modelIndex){
        auto* model=info->Models[modelIndex];Check(model&&model->Skeleton,"Model skeleton");auto* skeleton=model->Skeleton;
        Check(skeleton->BoneCount>0&&skeleton->BoneCount<=512&&model->MeshBindingCount>=0&&model->MeshBindingCount<=128,"Model limits");
        auto* instance=GrannyInstantiateModel(model);auto* local=GrannyNewLocalPose(skeleton->BoneCount);auto* world=GrannyNewWorldPose(skeleton->BoneCount);
        Check(instance&&local&&world,"Pose allocation");GrannySetModelClock(instance,0);GrannySampleModelAnimationsAccelerated(instance,skeleton->BoneCount,nullptr,local,world);
        const auto* matrices=GrannyGetWorldPoseComposite4x4Array(world);Check(matrices,"Reference matrices");
        for(int m=0;m<model->MeshBindingCount;++m){
            Mesh mesh;mesh.source=model->MeshBindings[m].Mesh;Check(mesh.source,"Mesh binding");
            const int count=GrannyGetMeshVertexCount(mesh.source),indexCount=GrannyGetMeshIndexCount(mesh.source);
            Check(count>0&&count<=100000&&indexCount>0&&indexCount<=600000&&indexCount%3==0,"Mesh limits");
            Check(vertices.size()+count<=100000&&indices.size()+indexCount<=600000,"Combined limits");
            mesh.original.resize(count);mesh.sampled.resize(count);GrannyCopyMeshVertices(mesh.source,GrannyPNT332VertexType,mesh.original.data());
            mesh.binding=GrannyNewMeshBinding(mesh.source,skeleton,skeleton);Check(mesh.binding,"Mesh skeleton binding");const auto* bones=GrannyGetMeshBindingToBoneIndices(mesh.binding);
            Check(GrannyGetMeshBindingBoneCount(mesh.binding)>0&&bones,"Bound bones");for(int b=0;b<GrannyGetMeshBindingBoneCount(mesh.binding);++b)Check(bones[b]>=0&&bones[b]<skeleton->BoneCount,"Bone range");
            if(!GrannyMeshIsRigid(mesh.source)){
                mesh.deformer=GrannyNewMeshDeformer(GrannyGetMeshVertexType(mesh.source),GrannyPNT332VertexType,GrannyDeformPositionNormal,GrannyAllowUncopiedTail);Check(mesh.deformer,"Reference deformer");
                GrannyDeformVertices(mesh.deformer,bones,reinterpret_cast<const float*>(matrices),count,GrannyGetMeshVertices(mesh.source),mesh.sampled.data());
            }else{mesh.sampled=mesh.original;for(auto& v:mesh.sampled)Transform(v,reinterpret_cast<const float*>(&matrices[bones[0]]));}
            const auto first=std::uint32_t(indices.size()),base=std::uint32_t(vertices.size());std::vector<std::uint32_t> localIndices(indexCount);GrannyCopyMeshIndices(mesh.source,4,localIndices.data());
            for(auto i:localIndices){Check(i<std::uint32_t(count),"Index range");indices.push_back(base+i);}
            auto* groups=GrannyGetMeshTriangleGroups(mesh.source);const auto groupCount=GrannyGetMeshTriangleGroupCount(mesh.source);Check(groups&&groupCount>0&&groupCount<=128,"Material groups");unsigned covered=0;
            for(int g=0;g<groupCount;++g){
                Check(groups[g].TriFirst>=0&&groups[g].TriCount>0,"Material range");const auto start=unsigned(groups[g].TriFirst)*3,amount=unsigned(groups[g].TriCount)*3;
                Check(start==covered&&start+amount<=unsigned(indexCount),"Material coverage");covered+=amount;
                Material material;material.first=first+start;material.count=amount;material.model=fs::absolute(argv[2]).generic_string();
                const int materialIndex=groups[g].MaterialIndex;Check(materialIndex>=0&&materialIndex<mesh.source->MaterialBindingCount,"Material binding range");
                auto* sourceMaterial=mesh.source->MaterialBindings[materialIndex].Material;Check(sourceMaterial,"Original material");
                granny_texture* diffuse=nullptr;granny_texture* opacity=nullptr;
                if(sourceMaterial->MapCount>1&&sourceMaterial->Name&&!_strnicmp(sourceMaterial->Name,"Blend",5)){
                    diffuse=GrannyGetMaterialTextureByType(sourceMaterial->Maps[0].Material,GrannyDiffuseColorTexture);opacity=GrannyGetMaterialTextureByType(sourceMaterial->Maps[1].Material,GrannyDiffuseColorTexture);
                }else{diffuse=GrannyGetMaterialTextureByType(sourceMaterial,GrannyDiffuseColorTexture);opacity=GrannyGetMaterialTextureByType(sourceMaterial,GrannyOpacityTexture);}
                Check(diffuse&&diffuse->FromFileName,"Original diffuse texture");material.original=diffuse->FromFileName;material.portable=CanonicalTexture(material.original,material.model);materials.push_back(std::move(material));blend.push_back(opacity!=nullptr);
            }
            Check(covered==unsigned(indexCount),"Complete coverage");vertices.insert(vertices.end(),mesh.sampled.begin(),mesh.sampled.end());
        }
        GrannyFreeLocalPose(local);GrannyFreeWorldPose(world);GrannyFreeModelInstance(instance);
    }
    Check(vertices.size()>=3&&materials.size()>0&&materials.size()<=128,"Combined object dimensions");
    fs::create_directories(output.parent_path());const auto temporary=output.string()+".tmp";std::ofstream file(temporary,std::ios::binary|std::ios::trunc);Check(bool(file),"Output file");
    const char magic[8]={'M','2','M','O','D','E','L',0};file.write(magic,8);U32(file,1);U32(file,vertices.size());U32(file,indices.size());U32(file,materials.size());U32(file,2);F32(file,1);F32(file,1);for(int i=0;i<3;++i)U32(file,0);
    for(const auto& v:vertices){F32(file,v.UV[0]);F32(file,v.UV[1]);}for(auto i:indices)U32(file,i);
    for(const auto& m:materials){U32(file,m.first);U32(file,m.count);U32(file,m.portable.size());file.write(m.portable.data(),m.portable.size());}
    // Identical reference samples preserve the existing bounded model format.
    // The static renderer uploads a single sample and never plays an animation.
    for(int sample=0;sample<2;++sample)for(const auto& v:vertices){for(float f:v.Position)F32(file,f);for(float f:v.Normal)F32(file,f);}
    file.close();Check(bool(file),"Complete object write");Check(MoveFileExW(fs::path(temporary).c_str(),output.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH),"Atomic object replacement");
    std::ofstream metadata(output.string()+".json");metadata<<"{\"source_models\":"<<info->ModelCount<<",\"source_animations\":"<<info->AnimationCount<<",\"vertices\":"<<vertices.size()<<",\"indices\":"<<indices.size()<<",\"materials\":[";
    for(unsigned i=0;i<materials.size();++i){if(i)metadata<<',';metadata<<"{\"texture\":"<<Json(materials[i].portable)<<",\"source_texture\":"<<Json(materials[i].original)<<",\"blend\":"<<(blend[i]?"true":"false")<<'}';}metadata<<"]}\n";
    std::cout<<"PASS original object: "<<vertices.size()<<" vertices, "<<indices.size()/3<<" triangles, "<<materials.size()<<" materials\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
