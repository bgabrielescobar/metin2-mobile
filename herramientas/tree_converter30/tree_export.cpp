#include <SpeedTreeRT.h>
#include <m2/world/TreeGeometry.h>
#include <m2/world/TreeWind.h>
#include <rapidjson/writer.h>
#include <rapidjson/stringbuffer.h>
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
using namespace m2::world;
namespace {
using V=std::array<float,3>;
constexpr float WindStrength=.2f; // MapUtil.cpp original default environment.
void Need(bool v,const char* e){if(!v)throw std::runtime_error(e);}
std::string Texture(const char* n){if(!n||!*n)return {};auto s=std::filesystem::path(n).filename().replace_extension(".dds").string();for(auto& c:s)c=char(std::tolower(static_cast<unsigned char>(c)));return "ymir work/tree/"+s;}
void Atomic(const std::filesystem::path& p,const void* data,std::size_t n){auto temp=p;temp+=".tmp";{std::ofstream f(temp,std::ios::binary);Need(bool(f.write(static_cast<const char*>(data),std::streamsize(n))),"Cannot write tree export");}Need(MoveFileExW(temp.c_str(),p.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0,"Cannot commit tree export");}
struct Bytes {
    std::vector<unsigned char> b;
    void U(std::uint32_t u){for(unsigned j=0;j<4;++j)b.push_back((u>>(8*j))&255);}
    void F(float f){Need(std::isfinite(f),"Nonfinite SDK value");std::uint32_t u;std::memcpy(&u,&f,4);U(u);}
    void Text(const std::string& s){U(unsigned(s.size()));b.insert(b.end(),s.begin(),s.end());}
};
void Indexed(TreeGeometry& d,const CSpeedTreeRT::SGeometry::SIndexed& g,unsigned texture,unsigned alpha,bool shadow,bool addVertices){
    if(!g.m_usVertexCount||!g.m_usNumStrips)return;
    const auto base=addVertices?unsigned(d.vertices.size()):0,first=unsigned(d.indices.size());
    Need(g.m_pCoords&&g.m_pTexCoords0&&g.m_pColors&&g.m_pWindMatrixIndices&&g.m_pWindWeights,"SDK indexed geometry is incomplete");
    if(addVertices)for(unsigned i=0;i<g.m_usVertexCount;++i){TreeVertex v;std::copy_n(g.m_pCoords+i*3,3,v.position.begin());std::copy_n(g.m_pTexCoords0+i*2,2,v.uv.begin());if(g.m_pTexCoords1)std::copy_n(g.m_pTexCoords1+i*2,2,v.shadowUv.begin());v.color=std::uint32_t(g.m_pColors[i]);v.windMatrix=g.m_pWindMatrixIndices[i];v.windWeight=g.m_pWindWeights[i];d.vertices.push_back(v);}
    for(unsigned strip=0;strip<g.m_usNumStrips;++strip){const auto length=g.m_pStripLengths[strip];const auto* indices=g.m_pStrips[strip];
        for(unsigned i=2;i<length;++i){auto a=unsigned(indices[i-2]),b=unsigned(indices[i-1]),c=unsigned(indices[i]);Need(a<g.m_usVertexCount&&b<g.m_usVertexCount&&c<g.m_usVertexCount,"SDK strip index out of range");if(a==b||a==c||b==c)continue;if(i%2)std::swap(a,b);d.indices.insert(d.indices.end(),{base+a,base+b,base+c});}
    }
    const auto count=unsigned(d.indices.size())-first;if(count)d.parts.push_back({first,count,texture,unsigned(shadow&&g.m_pTexCoords1),alpha});
}
unsigned DiscreteLevel(CSpeedTreeRT& tree,CSpeedTreeRT::SGeometry& g,float distance){
    const float eye[3]={0,-distance,0},direction[3]={0,1,0};CSpeedTreeRT::SetCamera(eye,direction);tree.ComputeLodLevel();tree.GetGeometry(g,SpeedTree_AllGeometry);
    return unsigned(std::max({g.m_sBranches.m_nDiscreteLodLevel,g.m_sFronds.m_nDiscreteLodLevel,g.m_sLeaves0.m_nDiscreteLodLevel}));
}
void JsonArray(rapidjson::Writer<rapidjson::StringBuffer>& w,const std::vector<unsigned>& values){w.StartArray();for(auto v:values)w.Uint(v);w.EndArray();}
}
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("Usage: tree_export output.m2tree source.spt");
    const std::filesystem::path output=argv[1];std::ifstream f(argv[2],std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)),{});
    CSpeedTreeRT::SetNumWindMatrices(4);CSpeedTreeRT::SetTime(0);CSpeedTreeRT tree;tree.SetTextureFlip(true);tree.SetWindStrength(1);tree.SetLocalMatrices(0,4);
    Need(tree.LoadTree(bytes.data(),unsigned(bytes.size())),CSpeedTreeRT::GetCurrentError());
    tree.SetBranchLightingMethod(CSpeedTreeRT::LIGHT_STATIC);tree.SetFrondLightingMethod(CSpeedTreeRT::LIGHT_STATIC);tree.SetLeafLightingMethod(CSpeedTreeRT::LIGHT_STATIC);
    // GPU mode exposes authored indices/weights without CPU-deforming coordinates.
    tree.SetBranchWindMethod(CSpeedTreeRT::WIND_GPU);tree.SetFrondWindMethod(CSpeedTreeRT::WIND_GPU);tree.SetLeafWindMethod(CSpeedTreeRT::WIND_GPU);tree.SetNumLeafRockingGroups(1);
    Need(tree.Compute(nullptr,1,false),CSpeedTreeRT::GetCurrentError());tree.SetLeafRockingState(true);tree.SetLodLevel(1);
    float bounds[6]{};tree.GetBoundingBox(bounds);const float height=bounds[5]-bounds[2];tree.SetLodLimits(height*2,height*9);float lodNear=0,lodFar=0;tree.GetLodLimits(lodNear,lodFar);
    CSpeedTreeRT::STextures textures;tree.GetTextures(textures);TreeGeometry d;
    d.textures={Texture(textures.m_pBranchTextureFilename),Texture(textures.m_pCompositeFilename),Texture(textures.m_pSelfShadowFilename)};
    const unsigned branches=tree.GetNumBranchLodLevels(),fronds=tree.GetNumFrondLodLevels(),leaves=tree.GetNumLeafLodLevels(),levelCount=std::max({branches,fronds,leaves});
    Need(levelCount>=1&&levelCount<=8&&branches&&fronds&&leaves,"SDK tree has no portable LOD levels");
    CSpeedTreeRT::SGeometry g;const float eye[3]={0,-2000,0},direction[3]={0,1,0};CSpeedTreeRT::SetCamera(eye,direction);
    std::vector<float> sharedBranches,sharedFronds,sharedTable;std::vector<float> vertexRadius;std::vector<unsigned> lodVertices,lodIndices,lodLeaves;
    for(unsigned level=0;level<levelCount;++level){
        const int branch=std::min(level,branches-1),frond=std::min(level,fronds-1),leaf=std::min(level,leaves-1);
        tree.GetGeometry(g,SpeedTree_AllGeometry,branch,frond,leaf);
        if(level==0){sharedBranches.assign(g.m_sBranches.m_pCoords,g.m_sBranches.m_pCoords+g.m_sBranches.m_usVertexCount*3);sharedFronds.assign(g.m_sFronds.m_pCoords,g.m_sFronds.m_pCoords+g.m_sFronds.m_usVertexCount*3);unsigned count=0;const auto* table=tree.GetLeafBillboardTable(count);sharedTable.assign(table,table+count);}
        else{
            Need(sharedBranches.size()==g.m_sBranches.m_usVertexCount*3&&std::equal(sharedBranches.begin(),sharedBranches.end(),g.m_sBranches.m_pCoords),"SDK branch vertices changed between LODs");
            Need(sharedFronds.size()==g.m_sFronds.m_usVertexCount*3&&std::equal(sharedFronds.begin(),sharedFronds.end(),g.m_sFronds.m_pCoords),"SDK frond vertices changed between LODs");
            unsigned count=0;const auto* table=tree.GetLeafBillboardTable(count);Need(sharedTable.size()==count&&std::equal(sharedTable.begin(),sharedTable.end(),table),"SDK leaf table changed between LODs");
        }
        const auto vertexBegin=unsigned(d.vertices.size()),indexBegin=unsigned(d.indices.size()),firstPart=unsigned(d.parts.size());
        Indexed(d,g.m_sBranches,0,unsigned(g.m_fBranchAlphaTestValue),!d.textures[2].empty(),level==0);
        Indexed(d,g.m_sFronds,1,unsigned(g.m_fFrondAlphaTestValue),!d.textures[2].empty(),level==0);
        const auto& leafGeometry=g.m_sLeaves0;const auto first=unsigned(d.indices.size());Need(leafGeometry.m_pWindMatrixIndices&&leafGeometry.m_pWindWeights,"SDK leaf wind is incomplete");
        for(unsigned i=0;i<leafGeometry.m_usLeafCount;++i){const auto base=unsigned(d.vertices.size());
            for(unsigned corner=0;corner<4;++corner){TreeVertex v;std::copy_n(leafGeometry.m_pCenterCoords+i*3,3,v.position.begin());std::copy_n(leafGeometry.m_pLeafMapTexCoords[i]+corner*2,2,v.uv.begin());v.color=std::uint32_t(leafGeometry.m_pColors[i]);v.leaf=leafGeometry.m_pLeafClusterIndices[i]*4+corner;v.windMatrix=leafGeometry.m_pWindMatrixIndices[i];v.windWeight=leafGeometry.m_pWindWeights[i];d.vertices.push_back(v);}
            d.indices.insert(d.indices.end(),{base,base+1,base+2,base,base+2,base+3});
        }
        if(d.indices.size()>first)d.parts.push_back({first,unsigned(d.indices.size())-first,1,0,unsigned(leafGeometry.m_fAlphaTestValue)});
        const float scalar=tree.GetLeafLodSizeAdjustments()[leaf];d.levels.push_back({firstPart,unsigned(d.parts.size())-firstPart,0,scalar});
        vertexRadius.resize(d.vertices.size(),0);float radius=0;for(unsigned i=0;i<sharedTable.size();i+=4)radius=std::max(radius,std::sqrt(sharedTable[i]*sharedTable[i]+sharedTable[i+1]*sharedTable[i+1]+sharedTable[i+2]*sharedTable[i+2])*scalar);
        for(unsigned i=vertexBegin;i<d.vertices.size();++i)if(d.vertices[i].leaf>=0)vertexRadius[i]=radius;
        lodVertices.push_back(unsigned(d.vertices.size())-vertexBegin);lodIndices.push_back(unsigned(d.indices.size())-indexBegin);lodLeaves.push_back(leafGeometry.m_usLeafCount);
    }
    d.leafScalar=d.levels.front().leafScalar;
    Need(DiscreteLevel(tree,g,0)==0&&DiscreteLevel(tree,g,lodFar+height)==levelCount-1,"SDK LOD range is incomplete");
    for(unsigned level=1;level<levelCount;++level){float low=0,high=lodFar+height;for(unsigned i=0;i<40;++i){const float middle=(low+high)*.5f;if(DiscreteLevel(tree,g,middle)>=level)high=middle;else low=middle;}d.levels[level-1].maxDistance=high;Need(level==1||high>d.levels[level-2].maxDistance,"SDK LOD distances are not monotonic");}
    d.levels.back().maxDistance=100000;
    d.pitchSamples=181;d.pitchStep=.5f;d.tableFloats=unsigned(sharedTable.size());tree.SetLodLevel(1);
    for(unsigned p=0;p<d.pitchSamples;++p){const double angle=p*.5*3.141592653589793/180;const V dir{0,float(std::cos(angle)),float(-std::sin(angle))};CSpeedTreeRT::SetCamera(eye,dir.data());tree.GetGeometry(g,SpeedTree_LeafGeometry,0,0,0);
        unsigned count=0;const auto* table=tree.GetLeafBillboardTable(count);Need(count==d.tableFloats&&count<=256&&count%16==0,"SDK leaf table exceeds portable budget");if(count)d.leafTables.insert(d.leafTables.end(),table,table+count);
    }
    d.minimum.fill(100000);d.maximum.fill(-100000);
    for(std::size_t i=0;i<d.vertices.size();++i){const auto& v=d.vertices[i];for(unsigned j=0;j<3;++j){const float r=vertexRadius[i];d.minimum[j]=std::min(d.minimum[j],v.position[j]-r);d.maximum[j]=std::max(d.maximum[j],v.position[j]+r);}}
    float windMargin=0;Need(ExpandTreeWindBounds(d,WindStrength,&windMargin),"Cannot expand tree wind bounds");
    unsigned weighted=0;float maximumWeight=0;for(const auto& v:d.vertices){weighted+=v.windWeight>0;maximumWeight=std::max(maximumWeight,v.windWeight);}Need(weighted>0&&maximumWeight>0,"SDK tree has no wind-weighted vertices");
    float maximumError=0;unsigned referenceValues=0;
    for(float pitch:{5.13f,17.81f,36.27f,58.11f,74.91f,89.71f})for(float yaw:{-157.f,-29.f,0.f,57.f,117.f}){const unsigned level=0;
        const double p=pitch*3.141592653589793/180,y=yaw*3.141592653589793/180;const V dir{float(-std::sin(y)*std::cos(p)),float(std::cos(y)*std::cos(p)),float(-std::sin(p))};
        tree.SetLodLevel(1);CSpeedTreeRT::SetCamera(eye,dir.data());tree.GetGeometry(g,SpeedTree_LeafGeometry,0,0,0);unsigned count=0;const auto* table=tree.GetLeafBillboardTable(count);std::vector<std::array<float,4>> sampled;Need(TreeLeafOffsets(d,dir,sampled,0)&&count==d.tableFloats,"Portable leaf pose is invalid");
        for(unsigned i=0;i<count;++i){maximumError=std::max(maximumError,std::abs(sampled[i/4][i%4]-table[i]*d.leafScalar));++referenceValues;}
    }std::cout<<"SDK comparison maximum error="<<maximumError<<"\n";Need(maximumError<.1f,"Portable leaves differ from SDK by more than 0.1 world units");
    Bytes b;b.b.insert(b.b.end(),{'M','2','T','R','E','E','0','3'});b.U(unsigned(d.vertices.size()));b.U(unsigned(d.indices.size()));b.U(unsigned(d.parts.size()));b.U(unsigned(d.levels.size()));b.U(d.tableFloats);b.U(d.pitchSamples);b.F(d.pitchStep);b.F(d.leafScalar);
    for(float v:d.minimum)b.F(v);for(float v:d.maximum)b.F(v);for(const auto& t:d.textures)b.Text(t);
    for(const auto& lod:d.levels){b.U(lod.firstPart);b.U(lod.partCount);b.F(lod.maxDistance);b.F(lod.leafScalar);}
    for(const auto& part:d.parts){b.U(part.first);b.U(part.count);b.U(part.texture);b.U(part.shadow);b.U(part.alpha);}
    for(const auto& v:d.vertices){for(float a:v.position)b.F(a);for(float a:v.uv)b.F(a);for(float a:v.shadowUv)b.F(a);b.U(v.color);b.U(std::uint32_t(v.leaf));b.U(v.windMatrix);b.F(v.windWeight);}
    for(auto i:d.indices)b.U(i);for(float v:d.leafTables)b.F(v);
    TreeGeometry decoded;std::string error;Need(DecodeTree(b.b.data(),b.b.size(),decoded,error),error.c_str());Atomic(output,b.b.data(),b.b.size());
    rapidjson::StringBuffer json;rapidjson::Writer<rapidjson::StringBuffer> w(json);w.StartObject();
    w.Key("vertices");w.Uint(unsigned(d.vertices.size()));w.Key("indices");w.Uint(unsigned(d.indices.size()));w.Key("leaves");w.Uint(lodLeaves[0]);w.Key("table_floats");w.Uint(d.tableFloats);
    w.Key("lod_levels");w.Uint(levelCount);w.Key("lod_vertices");JsonArray(w,lodVertices);w.Key("lod_indices");JsonArray(w,lodIndices);w.Key("lod_leaves");JsonArray(w,lodLeaves);
    w.Key("lod0_vertices");w.Uint(lodVertices[0]);w.Key("lod0_indices");w.Uint(lodIndices[0]);w.Key("lod0_parts");w.Uint(d.levels[0].partCount);w.Key("lod0_leaf_scalar");w.Double(d.leafScalar);
    w.Key("lod_distances");w.StartArray();for(const auto& lod:d.levels)w.Double(lod.maxDistance);w.EndArray();w.Key("lod_leaf_scalars");w.StartArray();for(const auto& lod:d.levels)w.Double(lod.leafScalar);w.EndArray();
    w.Key("lod_near");w.Double(lodNear);w.Key("lod_far");w.Double(lodFar);w.Key("shared_indexed_vertices");w.Bool(true);w.Key("leaf_pose");w.String("Original GPU wind on center, then LOD0 billboard table with original per-level scalar");
    w.Key("wind_strength");w.Double(WindStrength);w.Key("wind_weighted_vertices");w.Uint(weighted);w.Key("wind_max_weight");w.Double(maximumWeight);w.Key("wind_culling_margin");w.Double(windMargin);
    w.Key("sdk_reference_values");w.Uint(referenceValues);w.Key("sdk_maximum_leaf_error");w.Double(maximumError);w.Key("textures");w.StartArray();for(const auto& s:d.textures)w.String(s.c_str());w.EndArray();
    w.Key("bounds");w.StartArray();for(float v:d.minimum)w.Double(v);for(float v:d.maximum)w.Double(v);w.EndArray();
    w.Key("collisions");w.StartArray();for(unsigned i=0;i<tree.GetCollisionObjectCount();++i){CSpeedTreeRT::ECollisionObjectType type;float position[3]{},dimensions[3]{};tree.GetCollisionObject(i,type,position,dimensions);w.StartObject();w.Key("type");w.Uint(unsigned(type));w.Key("position");w.StartArray();for(float v:position)w.Double(v);w.EndArray();w.Key("dimensions");w.StartArray();for(float v:dimensions)w.Double(v);w.EndArray();w.EndObject();}w.EndArray();w.EndObject();
    auto meta=output;meta+=".json";Atomic(meta,json.GetString(),json.GetSize());std::cout<<"PASS SDK tree levels="<<levelCount<<" vertices="<<d.vertices.size()<<" indices="<<d.indices.size()<<" reference_values="<<referenceValues<<" maximum_error="<<maximumError<<"\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
