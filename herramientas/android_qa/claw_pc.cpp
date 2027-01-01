// Build with MSVC, the supplied D3DX9 headers and the generated PC source excerpts.
#define NOMINMAX
#include <d3dx9.h>
#include <algorithm>
#include <set>
#include <cstdio>
#include <cassert>
#include <string>
#include "claw_cases.h"
#include "pc_source.inc"

struct Victim:IFlyTargetableObject {
    D3DXVECTOR3 position;
    D3DXVECTOR3 OnGetFlyTargetPosition() override{return position;}
    void OnShootDamage() override{}
    void disappear(){ClearFlyTargeter();}
};

int main(){
    std::puts("scene,step,x,y,goalX,goalY,hit,flying");
    for(auto scenario:cases){
        std::string name=scenario.name;
        Victim victim;
        victim.position=D3DXVECTOR3(float(X+scenario.distance),-float(Y),float(Z));
        CFlyTarget m_FlyTarget(&victim);
        struct Data {float m_fBombRange=10.f;} data,*m_pData=&data;
        D3DXVECTOR3 m_v3Position(float(X),-float(Y),float(Z));
        const D3DXVECTOR3 movement(3000.f*(1.f/60.f),0,0);
        float remaining=10000.f;
        bool hit=false;
        for(int step=1;step<=201;++step){
            const int ms=timeMs(step);
            if(step==7&&(name=="lost"||name=="reuse"))victim.disappear();
            const double alpha=name=="return"&&step>6?
                std::max(0.,(181.-ms)/80.):std::min(1.,ms/101.);
            victim.position.y=-float(Y+scenario.lateral*alpha);
            if(name=="reuse"&&step>6)victim.position.y=-float(Y);
            const auto v3LastPosition=m_v3Position;
            m_v3Position+=movement;
            remaining-=D3DXVec3Length(&movement);
            if(remaining>=0){
#include "pc_contact.inc"
                {hit=true;}
            }
            const auto goal=m_FlyTarget.GetFlyTargetPosition();
            std::printf("%s,%d,%.3f,%.3f,%.3f,%.3f,%d,%d\n",scenario.name,step,
                m_v3Position.x-X,m_v3Position.y+Y,goal.x-X,goal.y+Y,hit,!hit&&remaining>=0);
            if(hit||remaining<0)break;
        }
        assert(hit==scenario.hit);
    }
}
