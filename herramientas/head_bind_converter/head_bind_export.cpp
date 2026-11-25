#include <granny.h>
#include <array>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <memory>

int main(int argc,char** argv){
    if(argc!=2){std::cerr<<"Usage: m2_head_bind_export body.gr2\n";return 1;}
    std::unique_ptr<granny_file,decltype(&GrannyFreeFile)> file(GrannyReadEntireFile(argv[1]),GrannyFreeFile);
    const auto* info=file?GrannyGetFileInfo(file.get()):nullptr;
    const auto* model=info&&info->ModelCount==1&&info->Models?info->Models[0]:nullptr;
    const auto* skeleton=model?model->Skeleton:nullptr;
    if(!skeleton||!skeleton->Bones||skeleton->BoneCount<=0||skeleton->BoneCount>512){
        std::cerr<<"Cannot read the original skeleton\n";
        return 1;
    }
    for(int i=0;i<skeleton->BoneCount;++i){
        const auto& bone=skeleton->Bones[i];
        if(!bone.Name||std::strcmp(bone.Name,"Bip01 Head")!=0)continue;
        std::array<float,16> matrix{};
        if(!GrannyMatrixInvert4x3(matrix.data(),&bone.InverseWorld4x4[0][0])){
            std::cerr<<"Head inverse bind matrix is singular\n";
            return 1;
        }
        for(float value:matrix)if(!std::isfinite(value))return 1;
        std::cout<<std::setprecision(9)<<"{\"index\":"<<i<<",\"bones\":"<<skeleton->BoneCount+1<<",\"bind\":[";
        for(unsigned j=0;j<matrix.size();++j)std::cout<<(j?",":"")<<matrix[j];
        std::cout<<"]}\n";
        return 0;
    }
    std::cerr<<"Original head bone not found\n";
    return 1;
}
