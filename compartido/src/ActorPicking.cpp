#include <m2/world/ActorPicking.h>
#include <algorithm>
#include <cmath>
#include <limits>

namespace m2::world {
namespace {
bool Finite(const std::array<float,3>& value){
    return std::all_of(value.begin(),value.end(),[](float x){return std::isfinite(x);});
}
}
bool ActorIntersectsFrustum(const std::array<float,16>& matrix,const ActorPickCandidate& actor){
    if(!actor.id||!actor.enabled||!Finite(actor.position)||!Finite(actor.minimum)||!Finite(actor.maximum)||!std::isfinite(actor.heading)||
       !std::all_of(matrix.begin(),matrix.end(),[](float f){return std::isfinite(f);}))return false;
    for(unsigned axis=0;axis<3;++axis)if(actor.minimum[axis]>actor.maximum[axis])return false;
    const double angle=std::remainder(double(actor.heading),360.)*3.14159265358979323846/180.;
    const double c=std::cos(angle),s=std::sin(angle);unsigned outside[6]{};
    for(unsigned i=0;i<8;++i){
        const double x=i&1?actor.maximum[0]:actor.minimum[0],y=i&2?actor.maximum[1]:actor.minimum[1];
        const double world[]={actor.position[0]+c*x-s*y,actor.position[1]+s*x+c*y,actor.position[2]+(i&4?actor.maximum[2]:actor.minimum[2]),1.};
        double p[4]{};for(unsigned r=0;r<4;++r)for(unsigned k=0;k<4;++k)p[r]+=matrix[k*4+r]*world[k];
        if(!std::all_of(p,p+4,[](double f){return std::isfinite(f);}))return false;
        outside[0]+=p[0]<-p[3];outside[1]+=p[0]>p[3];outside[2]+=p[1]<-p[3];outside[3]+=p[1]>p[3];outside[4]+=p[2]<-p[3];outside[5]+=p[2]>p[3];
    }
    return std::none_of(outside,outside+6,[](unsigned n){return n==8;});
}
bool ProjectActorBounds(const std::array<float,16>& matrix,const ActorPickCandidate& actor,ActorScreenBounds& output){
    if(!actor.id || !actor.enabled || !Finite(actor.position) || !Finite(actor.minimum) || !Finite(actor.maximum) ||
       !std::isfinite(actor.heading) || !std::all_of(matrix.begin(),matrix.end(),[](float x){return std::isfinite(x);}))return false;
    bool nonempty=false;
    for(unsigned axis=0;axis<3;++axis){
        if(actor.minimum[axis]>actor.maximum[axis])return false;
        nonempty=nonempty||actor.minimum[axis]<actor.maximum[axis];
    }
    if(!nonempty)return false;
    const double angle=std::remainder(double(actor.heading),360.0)*3.14159265358979323846/180.0;
    const double cosine=std::cos(angle),sine=std::sin(angle);
    double left=std::numeric_limits<double>::infinity(),top=left,depth=left;
    double right=-left,bottom=-left;
    unsigned outside[6]={};
    for(unsigned corner=0;corner<8;++corner){
        const double modelX=(corner&1)?actor.maximum[0]:actor.minimum[0];
        const double modelY=(corner&2)?actor.maximum[1]:actor.minimum[1];
        const double world[4]={actor.position[0]+cosine*modelX-sine*modelY,
                               actor.position[1]+sine*modelX+cosine*modelY,
                               actor.position[2]+((corner&4)?actor.maximum[2]:actor.minimum[2]),1};
        double clip[4]={};
        for(unsigned row=0;row<4;++row)for(unsigned column=0;column<4;++column)clip[row]+=double(matrix[column*4+row])*world[column];
        if(!std::all_of(clip,clip+4,[](double x){return std::isfinite(x);}) || clip[3]<=1e-8)return false;
        outside[0]+=clip[0]<-clip[3];outside[1]+=clip[0]>clip[3];
        outside[2]+=clip[1]<-clip[3];outside[3]+=clip[1]>clip[3];
        outside[4]+=clip[2]<-clip[3];outside[5]+=clip[2]>clip[3];
        const double x=(clip[0]/clip[3]+1)*.5,y=(1-clip[1]/clip[3])*.5;
        left=std::min(left,x);right=std::max(right,x);top=std::min(top,y);bottom=std::max(bottom,y);
        depth=std::min(depth,clip[2]/clip[3]);
    }
    // Conservatively omit a body crossing the near plane. Clamping the
    // projected corners of such a body to the surface could make it intercept
    // almost every ground tap when the camera passes through an actor.
    if(outside[4] || std::any_of(outside,outside+6,[](unsigned n){return n==8;}))return false;
    ActorScreenBounds projected;
    projected.left=float(std::clamp(left,0.0,1.0));projected.right=float(std::clamp(right,0.0,1.0));
    projected.top=float(std::clamp(top,0.0,1.0));projected.bottom=float(std::clamp(bottom,0.0,1.0));
    projected.depth=float(std::clamp(depth,-1.0,1.0));
    if(projected.left>=projected.right || projected.top>=projected.bottom)return false;
    output=projected;return true;
}
std::uint32_t PickActor(const std::array<float,16>& matrix,const std::vector<ActorPickCandidate>& candidates,
                        float screenX,float screenY,unsigned width,unsigned height,float padding){
    if(!width || !height || !std::isfinite(screenX) || !std::isfinite(screenY) || screenX<0 || screenX>1 || screenY<0 || screenY>1 ||
       !std::isfinite(padding) || padding<0 || padding>128 || candidates.size()>4096)return 0;
    const float padX=padding/width,padY=padding/height;
    std::uint32_t selected=0;float nearest=std::numeric_limits<float>::infinity();
    double closest=std::numeric_limits<double>::infinity();
    for(const auto& actor:candidates){
        ActorScreenBounds bounds;
        if(!ProjectActorBounds(matrix,actor,bounds) || screenX<bounds.left-padX || screenX>bounds.right+padX ||
           screenY<bounds.top-padY || screenY>bounds.bottom+padY)continue;
        const double dx=(screenX-(bounds.left+bounds.right)*.5)*width,dy=(screenY-(bounds.top+bounds.bottom)*.5)*height;
        const double distance=dx*dx+dy*dy;
        if(!selected || bounds.depth<nearest || (bounds.depth==nearest && (distance<closest || (distance==closest && actor.id<selected)))){
            selected=actor.id;nearest=bounds.depth;closest=distance;
        }
    }
    return selected;
}
}
