#include <m2/world/ActorPicking.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace m2::world;
void Check(bool okay,const char* message){if(!okay)throw std::runtime_error(message);}
bool Close(float a,float b){return std::abs(a-b)<.0001f;}
std::array<float,16> Identity(){return {1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};}
ActorPickCandidate Box(std::uint32_t id=1){return {id,{0,0,0},{-.1f,-.2f,-.1f},{.1f,.2f,.1f},0,true};}
std::array<float,16> Perspective(){
    const float near=.1f,far=100.f;
    return {1,0,0,0,0,1,0,0,0,0,-(far+near)/(far-near),-1,0,0,-2*far*near/(far-near),0};
}
void Geometry(){
    auto box=Box();ActorScreenBounds bounds;
    Check(ProjectActorBounds(Identity(),box,bounds),"identity box projected");
    Check(Close(bounds.left,.45f)&&Close(bounds.right,.55f)&&Close(bounds.top,.4f)&&Close(bounds.bottom,.6f)&&Close(bounds.depth,-.1f),"original bounds orientation");
    box.heading=90;
    Check(ProjectActorBounds(Identity(),box,bounds)&&Close(bounds.left,.4f)&&Close(bounds.top,.45f)&&Close(bounds.right,.6f)&&Close(bounds.bottom,.55f),"model heading matches renderer Z rotation");
    box.position={.9f,0,0};box.heading=0;
    Check(ProjectActorBounds(Identity(),box,bounds)&&Close(bounds.right,1),"partly visible bounds clipped");
    box.position[0]=1.5f;auto old=bounds;
    auto edge=Box();edge.position[0]=1.05f;
    Check(ActorIntersectsFrustum(Identity(),edge),"body remains visible when its center exits the screen");
    Check(!ActorIntersectsFrustum(Identity(),box),"fully outside body culled");
    Check(!ProjectActorBounds(Identity(),box,bounds)&&bounds.left==old.left&&bounds.right==old.right,"outside frustum rejected with unchanged output");
    box.position={0,0,2};Check(!ProjectActorBounds(Identity(),box,bounds),"far plane rejected");
    box.position={0,0,-2};Check(!ProjectActorBounds(Identity(),box,bounds),"near plane rejected");
}
void DepthAndTouch(){
    auto far=Box(1),near=Box(2);far.position[2]=-10;near.position[2]=-5;
    Check(PickActor(Perspective(),{far,near},.5f,.5f,1000,500,0)==2,"overlap selects nearest perspective depth");
    Check(PickActor(Perspective(),{near,far},.5f,.5f,1000,500,0)==2,"selection independent of iteration order");
    ActorScreenBounds farther,nearer;Check(ProjectActorBounds(Perspective(),far,farther)&&ProjectActorBounds(Perspective(),near,nearer),"perspective boxes projected");
    Check(nearer.right-nearer.left>farther.right-farther.left,"perspective scales original bounds");
    auto box=Box();Check(PickActor(Identity(),{box},.56f,.5f,1000,500,0)==0,"outside exact bound misses");
    Check(PickActor(Identity(),{box},.56f,.5f,1000,500,12)==1,"touch padding accepts nearby point in pixels");
    Check(PickActor(Identity(),{box},.56f,.5f,2000,1000,12)==0,"padding remains actual pixels when resolution changes");
    auto centered=Box(10),offset=Box(5);offset.position[0]=.1f;
    Check(PickActor(Identity(),{offset,centered},.5f,.5f,1000,500,0)==10,"equal depth prefers nearest screen center");
    auto tie=Box(2);Check(PickActor(Identity(),{centered,tie},.5f,.5f,1000,500,0)==2,"equal bounds prefer stable lowest ID");
    near.enabled=false;Check(PickActor(Perspective(),{near,far},.5f,.5f,1000,500,0)==1,"disabled removed actor cannot intercept selection");
}
void Invalid(){
    const float nan=std::numeric_limits<float>::quiet_NaN();auto box=Box();ActorScreenBounds bounds{1,2,3,4,5};
    box.position[0]=nan;Check(!ProjectActorBounds(Identity(),box,bounds)&&bounds.depth==5,"nonfinite position rejected");
    box=Box();box.minimum[0]=1;Check(!ProjectActorBounds(Identity(),box,bounds),"reversed original bounds rejected");
    box=Box();box.heading=nan;Check(!ProjectActorBounds(Identity(),box,bounds),"nonfinite heading rejected");
    auto matrix=Identity();matrix[0]=nan;Check(!ProjectActorBounds(matrix,Box(),bounds),"nonfinite matrix rejected");
    box=Box();box.id=0;Check(!ProjectActorBounds(Identity(),box,bounds),"zero actor ID rejected");
    box=Box();box.minimum=box.maximum;Check(!ProjectActorBounds(Identity(),box,bounds),"empty point proxy rejected");
    box=Box();box.position[2]=1;Check(!ProjectActorBounds(Perspective(),box,bounds),"behind-camera actor rejected");
    box.position[2]=0;Check(!ProjectActorBounds(Perspective(),box,bounds),"box crossing camera plane rejected");
    box=Box();box.minimum[2]=-.02f;box.maximum[2]=.02f;box.position[2]=-.1f;
    Check(ActorIntersectsFrustum(Perspective(),box),"near-clipped body still renders while its touch proxy is rejected");
    Check(!ProjectActorBounds(Perspective(),box,bounds),"near-clipped body does not become a giant touch proxy");
    Check(PickActor(Identity(),{Box()},nan,.5f,1000,500)==0,"nonfinite touch rejected");
    Check(PickActor(Identity(),{Box()},-.1f,.5f,1000,500)==0,"touch outside surface rejected");
    Check(PickActor(Identity(),{Box()},.5f,.5f,0,500)==0,"empty viewport rejected");
    Check(PickActor(Identity(),{Box()},.5f,.5f,1000,500,-1)==0&&PickActor(Identity(),{Box()},.5f,.5f,1000,500,129)==0,"invalid padding rejected");
    Check(PickActor(Identity(),std::vector<ActorPickCandidate>(4097,Box()),.5f,.5f,1000,500)==0,"unbounded candidate list rejected");
}
}
int main(){try{Geometry();DepthAndTouch();Invalid();std::cout<<"PASS actor picking: original bounds, heading, perspective, touch padding, frustum and invalid inputs\n";return 0;}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
