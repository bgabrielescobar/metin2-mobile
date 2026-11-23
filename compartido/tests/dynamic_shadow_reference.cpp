#define NOMINMAX
#include <m2/world/DynamicShadow.h>
#include <d3dx9math.h>
#include <cmath>
#include <iostream>
int main(){using namespace m2::world;unsigned references=0;float maximum=0;
    for(auto focus:{std::array<float,3>{0,0,0},std::array<float,3>{67800,-57100,20080},std::array<float,3>{79500,-30100,20293}}){
        DynamicShadowProjection out;if(!BuildDynamicShadow({},focus,out))return 1;D3DXVECTOR3 target(focus.data()),eye(target.x-1.732f*1250,target.y-1250,target.z+2*1.732f*1250),up(0,0,1);D3DXMATRIX view,scale,proj,uv,clip;D3DXMatrixLookAtRH(&view,&eye,&target,&up);D3DXMatrixScaling(&scale,1.f/2550,-1.f/2550,1);scale._41=scale._42=.5f;uv=view*scale;D3DXMatrixOrthoRH(&proj,2550,2550,1,15000);clip=view*proj;
        for(int x=-2;x<=2;++x)for(int y=-2;y<=2;++y)for(int z:{-300,0,300}){D3DXVECTOR3 p(target.x+x*500,target.y+y*500,target.z+z),nuv,nclip;D3DXVec3TransformCoord(&nuv,&p,&uv);D3DXVec3TransformCoord(&nclip,&p,&clip);auto u=TransformShadow(out.texture,{p.x,p.y,p.z}),c=TransformShadow(out.clip,{p.x,p.y,p.z});
            for(float e:{std::abs(u[0]-nuv.x),std::abs(u[1]-nuv.y),std::abs(c[0]-nclip.x),std::abs(c[1]+nclip.y),std::abs(c[2]-(nclip.z*2-1))}){maximum=std::max(maximum,e);if(e>.00002f)return 2;++references;}
        }
    }std::cout<<"PASS native D3DX animated shadow view, projection and texture reference values="<<references<<" max_error="<<maximum<<"\n";return 0;
}
