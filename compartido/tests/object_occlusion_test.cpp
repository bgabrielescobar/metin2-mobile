#include <m2/world/ObjectOcclusion.h>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>

using m2::world::ObjectOcclusion;
using Matrix=ObjectOcclusion::Matrix;
void Need(bool value,const char* message){if(!value){std::cerr<<message<<'\n';std::exit(1);}}
void Equal(const std::vector<unsigned>& actual,std::initializer_list<unsigned> expected,const char* message){
    Need(actual==std::vector<unsigned>(expected),message);
}
int main(){
    ObjectOcclusion cache;
    Need(!cache.Reset(ObjectOcclusion::MaxObjects+1),"object budget must be enforced");
    Need(cache.Reset(6)&&cache.Size()==6,"reset failed");
    const Matrix a{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    Matrix b=a;b[15]=2;
    const std::vector<bool> eligible={true,true,true,true,false,true};
    const std::vector<bool> occluder={true,false,false,false,false,false};
    Equal(cache.Requests(a,eligible,occluder,2),{1,2},"round-robin or filters are wrong");
    Need(cache.Submitted(1,a)&&cache.Submitted(2,a),"query submission failed");
    Need(cache.Pending()==2,"pending queries were not counted");
    Equal(cache.Requests(a,eligible,occluder,6),{3,5},"pending or occluder queries were duplicated");
    Need(cache.Submitted(3,a)&&cache.Submitted(5,a),"remaining query submission failed");
    Need(cache.Complete(3,true)&&cache.Complete(5,true),"remaining query completion failed");
    Need(cache.Complete(1,false)&&cache.Occluded(1,a),"zero samples must occlude on the same camera");
    Need(!cache.Occluded(1,b),"a stale camera result must not occlude");
    Need(cache.Complete(2,true)&&!cache.Occluded(2,a),"visible geometry was culled");
    Need(!cache.Waiting(2),"completed queries must stop polling");
    Need(!cache.Complete(2,false),"a result cannot complete twice");
    Equal(cache.Requests(a,eligible,occluder,6),{},"valid results must not be queried again");
    Equal(cache.Requests(b,eligible,occluder,4),{1,2,3,5},"camera changes must refresh results");
    Need(cache.Submitted(3,b),"new camera submission failed");
    Need(cache.Waiting(3)&&!cache.Waiting(2)&&!cache.Waiting(6),"poll only outstanding queries");
    Need(cache.Complete(3,false)&&cache.Occluded(3,b)&&!cache.Occluded(3,a),"result camera was not retained");
    cache.Cancel(3);Need(cache.Pending()==0,"cancel must release a pending slot");
    Equal(cache.Requests(b,eligible,occluder,1),{1},"scheduler did not resume after the last batch");
    Need(cache.Submitted(5,b)&&cache.Complete(5,false)&&cache.Occluded(5,b),"last object was not queryable");
    Equal(cache.Requests(a,eligible,occluder,8),{3,5},"returning to a camera must refresh only stale results");
    Need(!cache.Occluded(99,a)&&!cache.Submitted(99,a),"out-of-range access was accepted");
    Equal(cache.Requests(a,{true},{false},1),{},"mismatched flags were accepted");
    Equal(cache.Requests(a,eligible,occluder,0),{},"zero query budget was ignored");
    Matrix invalid=a;invalid[0]=std::numeric_limits<float>::quiet_NaN();
    Equal(cache.Requests(invalid,eligible,occluder,8),{},"invalid camera was accepted");
    Need(!cache.Submitted(0,invalid),"invalid query camera was accepted");
    Need(cache.Reset(0)&&cache.Size()==0&&cache.Pending()==0,"clear retained query state");
    std::cout<<"Object occlusion query contracts passed\n";
}
