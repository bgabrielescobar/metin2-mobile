#include <SpeedTreeRT.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <tuple>
#include <vector>
namespace {
void Need(bool value,const char* error){if(!value)throw std::runtime_error(error);}
std::size_t Triangles(const CSpeedTreeRT::SGeometry::SIndexed& geometry){
    std::size_t result=0;
    for(unsigned strip=0;strip<geometry.m_usNumStrips;++strip){
        const auto length=geometry.m_pStripLengths[strip];
        if(length>=3)result+=length-2;
    }
    return result;
}
void JsonTriangles(const CSpeedTreeRT::SGeometry::SIndexed& geometry){
    std::cout<<"{\"vertices\":"<<geometry.m_usVertexCount<<",\"triangles\":"<<Triangles(geometry)<<'}';
}
}
int main(int argc,char** argv){try{
    Need(argc==2,"Usage: tree_lod_probe source.spt");
    std::ifstream file(argv[1],std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)),{});
    CSpeedTreeRT::SetNumWindMatrices(4);CSpeedTreeRT::SetTime(0);CSpeedTreeRT tree;
    tree.SetTextureFlip(true);tree.SetWindStrength(1);tree.SetLocalMatrices(0,4);
    Need(tree.LoadTree(bytes.data(),unsigned(bytes.size())),CSpeedTreeRT::GetCurrentError());
    tree.SetBranchLightingMethod(CSpeedTreeRT::LIGHT_STATIC);tree.SetFrondLightingMethod(CSpeedTreeRT::LIGHT_STATIC);tree.SetLeafLightingMethod(CSpeedTreeRT::LIGHT_STATIC);
    tree.SetBranchWindMethod(CSpeedTreeRT::WIND_NONE);tree.SetFrondWindMethod(CSpeedTreeRT::WIND_NONE);tree.SetLeafWindMethod(CSpeedTreeRT::WIND_NONE);tree.SetNumLeafRockingGroups(1);
    Need(tree.Compute(nullptr,1,false),CSpeedTreeRT::GetCurrentError());tree.SetLeafRockingState(true);
    float box[6]{};tree.GetBoundingBox(box);const float height=box[5]-box[2];tree.SetLodLimits(height*2,height*9);
    float near=0,far=0;tree.GetLodLimits(near,far);
    const auto branches=tree.GetNumBranchLodLevels(),fronds=tree.GetNumFrondLodLevels(),leaves=tree.GetNumLeafLodLevels();
    std::cout<<"{\"height\":"<<height<<",\"near\":"<<near<<",\"far\":"<<far<<",\"branch_lods\":"<<branches<<",\"frond_lods\":"<<fronds<<",\"leaf_lods\":"<<leaves<<",\"levels\":[";
    const float eye[3]={0,-2000,0},direction[3]={0,1,0};CSpeedTreeRT::SetCamera(eye,direction);CSpeedTreeRT::SGeometry geometry;
    std::vector<float> branchVertices,frondVertices;bool sharedBranches=true,sharedFronds=true,sharedTables=true;std::vector<float> table0;
    for(unsigned level=0;level<std::max({branches,fronds,leaves});++level){
        const int branch=std::min<unsigned>(level,branches-1),frond=std::min<unsigned>(level,fronds-1),leaf=std::min<unsigned>(level,leaves-1);
        tree.GetGeometry(geometry,SpeedTree_AllGeometry,branch,frond,leaf);
        if(level==0){
            branchVertices.assign(geometry.m_sBranches.m_pCoords,geometry.m_sBranches.m_pCoords+geometry.m_sBranches.m_usVertexCount*3);
            frondVertices.assign(geometry.m_sFronds.m_pCoords,geometry.m_sFronds.m_pCoords+geometry.m_sFronds.m_usVertexCount*3);
            unsigned count=0;const float* table=tree.GetLeafBillboardTable(count);table0.assign(table,table+count);
        }else{
            sharedBranches&=branchVertices.size()==geometry.m_sBranches.m_usVertexCount*3&&std::equal(branchVertices.begin(),branchVertices.end(),geometry.m_sBranches.m_pCoords);
            sharedFronds&=frondVertices.size()==geometry.m_sFronds.m_usVertexCount*3&&std::equal(frondVertices.begin(),frondVertices.end(),geometry.m_sFronds.m_pCoords);
            unsigned count=0;const float* table=tree.GetLeafBillboardTable(count);sharedTables&=table0.size()==count&&std::equal(table0.begin(),table0.end(),table);
        }
        if(level)std::cout<<',';
        std::cout<<"{\"branch\":";JsonTriangles(geometry.m_sBranches);std::cout<<",\"frond\":";JsonTriangles(geometry.m_sFronds);
        std::cout<<",\"leaves\":"<<geometry.m_sLeaves0.m_usLeafCount<<",\"leaf_scalar\":"<<tree.GetLeafLodSizeAdjustments()[leaf]<<'}';
    }
    std::cout<<"],\"shared_branch_vertices\":"<<(sharedBranches?"true":"false")<<",\"shared_frond_vertices\":"<<(sharedFronds?"true":"false")<<",\"shared_leaf_tables\":"<<(sharedTables?"true":"false")<<",\"transitions\":[";
    std::tuple<int,int,int> previous{-2,-2,-2};bool first=true;
    for(float distance=0;distance<=far+100;distance+=10){
        const float sampleEye[3]={0,-distance,0};CSpeedTreeRT::SetCamera(sampleEye,direction);tree.ComputeLodLevel();tree.GetGeometry(geometry,SpeedTree_AllGeometry);
        const std::tuple<int,int,int> current{geometry.m_sBranches.m_nDiscreteLodLevel,geometry.m_sFronds.m_nDiscreteLodLevel,geometry.m_sLeaves0.m_nDiscreteLodLevel};
        if(current!=previous){if(!first)std::cout<<',';first=false;std::cout<<"{\"distance\":"<<distance<<",\"lod\":"<<tree.GetLodLevel()<<",\"branch\":"<<std::get<0>(current)<<",\"frond\":"<<std::get<1>(current)<<",\"leaf\":"<<std::get<2>(current)<<'}';previous=current;}
    }
    std::cout<<"]}\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
