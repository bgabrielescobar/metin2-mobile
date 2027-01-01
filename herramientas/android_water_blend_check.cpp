#include <m2/world/WaterGeometry.h>
#include <cassert>
#include <cmath>
int main(){
    m2::world::WaterAnimation animation;
    for(unsigned t=0;t<4201;++t){
        const auto pose=animation.Update(t);
        assert(pose.frame==(t/70)%30 && pose.blend>=0 && pose.blend<1);
        assert(std::abs(pose.blend*70-(t%70))<0.00001f);
        assert(pose.height>=-15 && pose.height<=0);
    }
    const auto restart=animation.Update(35);
    assert(restart.frame==0 && restart.blend==.5f && restart.height==0);
    assert(animation.Update(2099).frame==29);
    const auto wrap=animation.Update(2100);
    assert(wrap.frame==0 && wrap.blend==0);
}
