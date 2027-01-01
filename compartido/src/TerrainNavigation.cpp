#include <m2/world/TerrainNavigation.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
namespace m2::world {
namespace {
constexpr unsigned Side=MapTerrain::Attributes,HeightSide=MapTerrain::Quads+1;
constexpr float Step=MapTerrain::CellSize/float(Side),Extent=MapTerrain::CellSize,HeightStep=MapTerrain::CellScale;
constexpr std::size_t MaxPathPoints=2048;
bool Position(float x,float y){return std::isfinite(x)&&std::isfinite(y)&&x>=0&&y>=0&&x<Extent&&y<Extent;}
struct V{double x,y,z;};
V Sub(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
V Cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
double Dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
bool Inverse(const std::array<float,16>& m,double out[4][4]){
    double a[4][8]{};
    for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c){if(!std::isfinite(m[c*4+r]))return false;a[r][c]=m[c*4+r];a[r][c+4]=r==c?1:0;}
    for(unsigned c=0;c<4;++c){unsigned pivot=c;for(unsigned r=c+1;r<4;++r)if(std::abs(a[r][c])>std::abs(a[pivot][c]))pivot=r;
        if(std::abs(a[pivot][c])<1e-12)return false;for(unsigned k=0;k<8;++k)std::swap(a[c][k],a[pivot][k]);
        const double divisor=a[c][c];for(double& value:a[c])value/=divisor;
        for(unsigned r=0;r<4;++r)if(r!=c){const double f=a[r][c];for(unsigned k=0;k<8;++k)a[r][k]-=f*a[c][k];}}
    for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c){out[r][c]=a[r][c+4];if(!std::isfinite(out[r][c]))return false;}return true;
}
}
bool TerrainHeight(const TerrainData& data,float x,float y,float& height){
    if(!Position(x,y)||data.vertices.size()!=HeightSide*HeightSide)return false;
    const auto sx=unsigned(x/HeightStep),sy=unsigned(y/HeightStep);const float fx=std::fmod(x,HeightStep)/HeightStep,fy=std::fmod(y,HeightStep)/HeightStep;
    const auto sample=[&](unsigned xx,unsigned yy){return data.vertices[yy*HeightSide+xx].z;};
    const float a=sample(sx,sy),d=sample(sx+1,sy+1);
    float result;
    if(fx<=fy){const float c=sample(sx,sy+1);result=a+(d-c)*fx+(c-a)*fy;}
    else{const float b=sample(sx+1,sy);result=a+(b-a)*fx+(d-b)*fy;}
    if(!std::isfinite(result))return false;height=result;return true;
}
bool TerrainWalkable(const TerrainData& data,float x,float y){
    if(!Position(x,y)||data.attributes.size()!=Side*Side)return false;
    return (data.attributes[unsigned(y/Step)*Side+unsigned(x/Step)]&1u)==0;
}
bool TerrainPath(const TerrainData& data,TerrainPoint start,TerrainPoint goal,std::vector<TerrainPoint>& out,std::string& error){
    out.clear();error.clear();if(!Position(start.x,start.y)||!TerrainWalkable(data,goal.x,goal.y)){error="Destino bloqueado o fuera del terreno cargado";return false;}
    const unsigned first=unsigned(start.y/Step)*Side+unsigned(start.x/Step),last=unsigned(goal.y/Step)*Side+unsigned(goal.x/Step);
    if(first==last){out.push_back(goal);return true;}
    struct Node {float f;unsigned index;bool operator<(const Node& b)const{return f>b.f;}};
    std::priority_queue<Node> queue;std::vector<float> score(Side*Side,std::numeric_limits<float>::infinity());
    std::vector<int> parent(Side*Side,-1);std::vector<bool> closed(Side*Side,false);
    const auto heuristic=[&](unsigned id){return std::hypot(float(int(id%Side)-int(last%Side)),float(int(id/Side)-int(last/Side)));};
    score[first]=0;queue.push({heuristic(first),first});bool found=false;
    while(!queue.empty()){
        const auto id=queue.top().index;queue.pop();if(closed[id])continue;closed[id]=true;if(id==last){found=true;break;}
        const int x=int(id%Side),y=int(id/Side);
        for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){if(!dx&&!dy)continue;
            const int nx=x+dx,ny=y+dy;if(nx<0||ny<0||nx>=int(Side)||ny>=int(Side))continue;
            const unsigned next=unsigned(ny)*Side+unsigned(nx);
            if(closed[next]||(data.attributes[next]&1u))continue;
            if(dx&&dy&&((data.attributes[unsigned(y)*Side+unsigned(nx)]&1u)||(data.attributes[unsigned(ny)*Side+unsigned(x)]&1u)))continue;
            const float candidate=score[id]+(dx&&dy?1.41421356f:1.f);
            if(candidate<score[next]){score[next]=candidate;parent[next]=int(id);queue.push({candidate+heuristic(next),next});}
        }
    }
    if(!found){error="No hay una ruta libre dentro de esta celda";return false;}
    std::vector<TerrainPoint> reverse;for(unsigned id=last;id!=first;id=unsigned(parent[id])){
        if(parent[id]<0||reverse.size()>=MaxPathPoints){error="Ruta demasiado larga";return false;}
        reverse.push_back({(id%Side+.5f)*Step,(id/Side+.5f)*Step});
    }
    out.assign(reverse.rbegin(),reverse.rend());out.back()=goal;return true;
}
bool ProjectTerrain(const std::array<float,16>& m,float x,float y,float z,float& screenX,float& screenY){
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||!std::all_of(m.begin(),m.end(),[](float value){return std::isfinite(value);}))return false;
    const double a=double(m[0])*x+double(m[4])*y+double(m[8])*z+m[12],b=double(m[1])*x+double(m[5])*y+double(m[9])*z+m[13];
    const double c=double(m[2])*x+double(m[6])*y+double(m[10])*z+m[14],w=double(m[3])*x+double(m[7])*y+double(m[11])*z+m[15];
    if(w<=0 || a< -w || a>w || b< -w || b>w || c< -w || c>w)return false;
    const float sx=static_cast<float>((a/w+1)*.5),sy=static_cast<float>((1-b/w)*.5);
    if(!std::isfinite(sx)||!std::isfinite(sy))return false;screenX=sx;screenY=sy;return true;
}
bool PickTerrain(const TerrainData& data,const std::array<float,16>& matrix,float screenX,float screenY,TerrainPoint& out){
    if(!std::isfinite(screenX)||!std::isfinite(screenY)||screenX<0||screenX>1||screenY<0||screenY>1||data.Indices().size()%3)return false;
    double inverse[4][4];if(!Inverse(matrix,inverse))return false;
    const auto point=[&](double depth,V& output){const double v[4]={screenX*2-1,1-screenY*2,depth,1};double r[4]{};
        for(unsigned i=0;i<4;++i)for(unsigned k=0;k<4;++k)r[i]+=inverse[i][k]*v[k];
        if(!std::isfinite(r[3])||std::abs(r[3])<1e-12)return false;output={r[0]/r[3],r[1]/r[3],r[2]/r[3]};return std::isfinite(output.x)&&std::isfinite(output.y)&&std::isfinite(output.z);};
    V near{},far{};if(!point(-1,near)||!point(1,far))return false;const auto direction=Sub(far,near);double best=2;
    for(std::size_t i=0;i<data.Indices().size();i+=3){
        const auto ia=data.Indices()[i],ib=data.Indices()[i+1],ic=data.Indices()[i+2];if(ia>=data.vertices.size()||ib>=data.vertices.size()||ic>=data.vertices.size())return false;
        const auto& aa=data.vertices[ia];const auto& bb=data.vertices[ib];const auto& cc=data.vertices[ic];
        for(const auto* vertex:{&aa,&bb,&cc})if(!std::isfinite(vertex->x)||!std::isfinite(vertex->y)||!std::isfinite(vertex->z))return false;
        const V a{aa.x,aa.y,aa.z},b{bb.x,bb.y,bb.z},c{cc.x,cc.y,cc.z};const auto e1=Sub(b,a),e2=Sub(c,a),h=Cross(direction,e2);const auto det=Dot(e1,h);
        if(std::abs(det)<1e-10)continue;const auto s=Sub(near,a);const double u=Dot(s,h)/det;if(u<0||u>1)continue;
        const auto q=Cross(s,e1);const double v=Dot(direction,q)/det;if(v<0||u+v>1)continue;
        const double t=Dot(e2,q)/det;if(t>=0&&t<=1&&t<best)best=t;
    }
    if(best>1)return false;const TerrainPoint result{float(near.x+best*direction.x),float(-(near.y+best*direction.y))};
    if(!Position(result.x,result.y))return false;out=result;return true;
}
}
