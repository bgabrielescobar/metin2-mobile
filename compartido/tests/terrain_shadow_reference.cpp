#define NOMINMAX
#include <m2/world/TerrainShadow.h>
#include <algorithm>
#include <d3dx9math.h>
#include <cmath>
#include <iostream>
int main(){using namespace m2::world;
    for(float a:{0.f,.3f,1.1f,2.8f}){
        D3DXVECTOR3 eye(52000+a*1000,-72000,21000),target(53000,-71000,20000),up(0,0,1),point(54000,-73000,20000),camera,uv;D3DXMATRIX view,inverse,cell,scale,transform;
        D3DXMatrixLookAtRH(&view,&eye,&target,&up);D3DXMatrixInverse(&inverse,nullptr,&view);D3DXMatrixTranslation(&cell,-51200,51200,0);D3DXMatrixScaling(&scale,1.f/3200*(16.f/128),-1.f/3200*(16.f/128),0);transform=inverse*cell*scale;
        D3DXVec3TransformCoord(&camera,&point,&view);D3DXVec3TransformCoord(&uv,&camera,&transform);const auto shared=TerrainShadowUv(point.x-51200,point.y+51200);
        if(std::abs(uv.x-shared[0])>.00001f||std::abs(uv.y-shared[1])>.00001f)return 1;
    }
    TerrainShadowLight light;light.enabled=true;light.direction={.350156f,.562609f,-.748907f};light.diffuse={1,.972549f,.972549f};light.materialDiffuse={1,1,1};light.materialAmbient={.882353f,.854902f,.784314f};light.emissive={.321569f,.321569f,.411765f};
    D3DXVECTOR3 direction(light.direction.data());D3DXVec3Normalize(&direction,&direction);
    for(int x=-8;x<=8;++x)for(int y=-8;y<=8;++y){D3DXVECTOR3 normal(float(x)/8,float(y)/8,1);D3DXVec3Normalize(&normal,&normal);const auto sampled=TerrainShadowLighting(light,{normal.x,normal.y,normal.z});
        const float dot=std::max(0.f,-D3DXVec3Dot(&normal,&direction));for(unsigned i=0;i<3;++i){const float native=std::min(1.f,light.emissive[i]+light.materialAmbient[i]*light.ambient[i]+light.materialDiffuse[i]*light.diffuse[i]*dot);if(std::abs(native-sampled[i])>.000001f)return 2;}
    }
    std::cout<<"PASS native D3DX cell shadow transforms and background/material lighting reference\n";return 0;
}
