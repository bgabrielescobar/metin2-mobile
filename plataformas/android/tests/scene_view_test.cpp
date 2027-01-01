#include "SceneViewKey.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <map>
#include <cmath>

int main(){
    using View=m2mapgl::SceneViewKey;
    using Cells=std::map<std::pair<unsigned,unsigned>,int>;
    View::Matrix camera{};
    camera[0]=camera[5]=camera[10]=camera[15]=1;
    Cells cells{{{1,1},7},{{1,2},8}};
    const auto original=View::Make(camera,cells,1280,720);
    assert(!View{}.Matches(original));
    cells[{1,1}]=9;
    assert(original.Matches(View::Make(camera,cells,1280,720)));
    assert(!original.Matches(View::Make(camera,cells,1280,720,{0,0,1})));
    assert(!original.Matches(View::Make(camera,cells,1280,721)));
    assert(!original.Matches(View::Make(camera,cells,1920,720)));
    camera[0]=std::nextafter(1.f,2.f);
    auto moving=View::Make(camera,cells,1280,720);
    assert(original.SameWindow(moving)&&!original.Matches(moving));
    camera[0]=1;
    cells.erase({1,1});cells[{2,2}]=8;
    assert(!original.SameWindow(View::Make(camera,cells,1280,720)));
    cells.clear();
    assert(!original.Matches(View::Make(camera,cells,1280,720)));
    for(unsigned i=0;i<9;++i)cells[{i/3,i%3}]=0;
    auto full=View::Make(camera,cells,1280,720);
    assert(full.Matches(full));
    cells[{3,0}]=0;
    auto overflow=View::Make(camera,cells,1280,720);
    assert(!overflow.Matches(overflow));
}
