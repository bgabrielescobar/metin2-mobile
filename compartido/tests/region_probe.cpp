// Exercise the same readers as Android against the converted files and original cities.
#include <m2/world/TerrainScene.h>
#include <m2/world/WaterGeometry.h>
#include <m2/world/WorldCollision.h>
#include <m2/world/TreeGeometry.h>
#include <m2/world/SkyEnvironment.h>
#include <m2/world/FogEnvironment.h>
#include <m2/world/TerrainShadow.h>
#include <m2/assets/PackReader.h>
#include <m2/model/ModelData.h>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <map>
#include <set>
using namespace m2::world;
using Bytes=std::vector<std::uint8_t>;
namespace fs=std::filesystem;

int main(int argc,char** argv){
    if(argc!=3)return 2;
    std::ifstream input(argv[1]);
    if(!input)return 2;
    std::map<std::string,fs::path> paths;
    std::map<std::string,m2::assets::PackReader> packs;
    std::string key,value,error;
    while(std::getline(input,key,'\t')&&std::getline(input,value))paths.emplace(key,fs::u8path(value));
    auto file=[&](const std::string& path,Bytes& data){
        auto it=paths.find(path);
        if(it==paths.end()){error="Missing "+path;return false;}
        std::ifstream f(it->second,std::ios::binary|std::ios::ate);
        if(!f||f.tellg()<=0||f.tellg()>16777216){error="Invalid "+path;return false;}
        data.resize(size_t(f.tellg()));f.seekg(0);
        return bool(f.read(reinterpret_cast<char*>(data.data()),data.size()));
    };
    auto reader=[&](const std::string& pack,const std::string& entry,Bytes& bytes,std::string& failure){
        if(pack=="root.pck"&&entry=="atlasinfo.txt")return file("regions/atlas.txt",bytes);
        if(pack=="regions")return file("regions/"+entry,bytes);
        if(!packs.count(pack)&&!packs[pack].OpenFile(fs::path(argv[2])/pack,&failure))return false;
        return packs.at(pack).Read(entry,bytes,&failure);
    };
    int failures=0;
    auto fail=[&](const std::string& where){std::cerr<<where<<" "<<error<<"\n";++failures;};
    std::string line,name;
    struct Entry {int index;float x,y,terrain;};
    std::map<std::string,std::vector<Entry>> arrivals;
    int id,x,y,w,h;
    while(std::getline(std::cin,line)){
        std::istringstream row(line);
        if(!(row>>id>>name>>x>>y>>w>>h))return 2;
        if(!MapTerrain::SupportsPosition(reader,x,y,id)||MapTerrain::SupportsPosition(reader,x,y,id+1)){
            fail(name+" index");continue;
        }
        if(!w){
            TerrainScene scene;
            if(!scene.Load(reader,x,y,error)||scene.Center().mapName!=name){fail(line);continue;}
            const auto walkable=[&](int dx,int dy){
                return scene.Walkable(float(x+dx-scene.Center().baseX),float(y+dy-scene.Center().baseY));
            };
            const bool clear=walkable(0,0);
            if(scene.Center().packName=="regions"){
                const auto& cell=scene.Center();
                arrivals["world-objects/"+name+".m2objects"].push_back(
                    {h,float(x-cell.baseX),float(y-cell.baseY),cell.spawnHeight});
            }
            std::cout<<"warp "<<h<<" "<<id<<" "<<clear<<"\n";
            if(!clear){
                // Server char.cpp uses DISTANCE_APPROX <= 300 (game/utils.h).
                int best=301,bx=0,by=0;
                for(int dx=-314;dx<=314;++dx)for(int dy=-314;dy<=314;++dy){
                    const int a=std::abs(dx),b=std::abs(dy);
                    const int distance=(246*std::max(a,b)+102*std::min(a,b))>>8;
                    if(distance<best && walkable(dx,dy)){best=distance;bx=dx;by=dy;}
                }
                std::cout<<"radius "<<h<<" "<<best<<" "<<x+bx<<" "<<y+by<<"\n";
            }
            continue;
        }
        int cells=0;
        auto map=MapTerrain::Resolve(reader,x,y,error);
        if(!map){fail(name);continue;}
        for(int a=0;a<w;++a)for(int b=0;b<h;++b){
            TerrainData t;
            if(!MapTerrain::LoadCell(reader,*map,x+25600*a+12800,y+25600*b+12800,t,error)||
               t.mapName!=name||t.cellX!=a||t.cellY!=b){fail(name+":"+std::to_string(a)+","+std::to_string(b));continue;}
            if(t.packName=="regions"){
                Bytes data;
                m2::assets::DecodedTexture texture;
                WaterMap water;
                if(!file("world-water/cells/"+t.cellPath+".wtr",data)||!DecodeWaterMap(data.data(),data.size(),water,error)||
                   !file("terrain-shadows/cells/"+t.cellPath+".dds",data)||
                   !m2::assets::DecodeTexture(data.data(),data.size(),texture,error,256*256*4)||
                   texture.width!=256||texture.height!=256){fail(t.cellPath);continue;}
            }
            ++cells;
        }
        std::cout<<"map "<<id<<" "<<cells<<"\n";
    }
    std::map<unsigned,m2::model::ModelData> models;
    std::map<std::uint32_t,AttributeData> buildings,trees;
    std::map<std::string,std::size_t> textureBytes;
    for(auto& [path,p]:paths){
        const auto ext=fs::path(path).extension().string();
        if(path.find("/cells/")!=std::string::npos||path.find("regions/")==0)continue;
        Bytes data;
        if(!file(path,data)){fail(path);continue;}
        auto d=data.data();auto n=data.size();
        bool ok=true;
        if(ext==".m2model"){
            auto& m=models[std::stoul(fs::path(path).stem().string())];
            ok=m2::model::DecodeModel(d,n,m,error)&&m.frameCount==2;
        }else if(ext==".m2tree"){TreeGeometry t;ok=DecodeTree(d,n,t,error);}
        else if(ext==".mdatr"){
            auto& catalog=path.find("world-trees/")==0?trees:buildings;
            ok=DecodeAttribute(d,n,catalog[std::stoul(fs::path(path).stem().string())],error);
        }
        else if(ext==".m2sky"){SkyEnvironment t;ok=DecodeSkyEnvironment(d,n,t,error);}
        else if(ext==".m2fog"){FogEnvironment t;ok=DecodeFogEnvironment(d,n,t,error);}
        else if(ext==".m2shadow"){TerrainShadowLight t;ok=DecodeTerrainShadow(d,n,t,error);}
        else if(ext==".m2objects"){std::vector<WorldObject> t;ok=DecodeWorldObjects(d,n,t,error);}
        else if(ext==".dds"||ext==".tga"||ext==".cloud"){
            m2::assets::DecodedTexture t;
            ok=m2::assets::DecodeTexture(d,n,t,error,16*1024*1024);
            if(path.find("world-objects/")==0){
                auto& total=textureBytes[path.substr(14)];
                for(unsigned w=t.width,h=t.height;w&&h;w/=2,h/=2)total+=w*h*4;
            }
        }
        if(!ok)fail(path);
    }
    for(auto& [path,p]:paths){
        if(fs::path(path).extension()!=".m2objects")continue;
        Bytes data;std::vector<WorldObject> objects;
        if(!file(path,data)||!DecodeWorldObjects(data.data(),data.size(),objects,error)){fail(path);continue;}
        WorldCollision collision;
        bool tree=path.find("world-trees/")==0;
        if(!objects.empty()&&!collision.Build(objects,tree?trees:buildings,error))fail(path);
        if(tree)continue;
        for(const auto& point:arrivals[path]){
            float floor=point.terrain;
            collision.Height(point.x,-point.y,floor);
            std::cout<<"floor "<<point.index<<" "<<std::setprecision(9)<<point.terrain<<" "<<floor<<"\n";
        }
        std::set<std::string> seen;
        std::set<unsigned> ids;
        std::size_t budget=525000;
        for(const auto& o:objects)if(ids.insert(o.property).second){
            if(!models.count(o.property)){fail(path+" model");continue;}
            const auto& m=models.at(o.property);
            budget+=m.vertexCount*32+m.indices.size()*4;
            for(auto& material:m.materials)if(!material.texture.empty()&&seen.insert(material.texture).second){
                if(!textureBytes.count(material.texture)){fail(path+" "+material.texture);continue;}
                budget+=textureBytes.at(material.texture);
            }
        }
        std::cout<<"gpu "<<path<<" "<<budget<<"\n";
    }
    std::cout<<"errors "<<failures<<"\n";
    return failures?1:0;
}
