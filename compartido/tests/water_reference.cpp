#include <m2/world/WaterGeometry.h>
#include <d3dx9math.h>
#include <algorithm>
#include <cmath>
#include <iostream>
int main(){using namespace m2::world;
    for(int level:{0,100,400,65535})for(int terrain=0;terrain<65536;terrain+=17){float depth=float(level-terrain);if(depth>=320)depth=320;if(depth<=0)depth=0;const auto native=static_cast<int>(depth*(1.f/400)*255.f);if(WaterAlpha(level,std::uint16_t(terrain))!=native){std::cerr<<"Native shoreline alpha changed\n";return 1;}}
    for(float angle:{0.f,.3f,1.1f,2.8f}){
        D3DXVECTOR3 eye(27000+angle*4000,-34000,21000),target(25000,-31000,20000),up(0,0,1),point(29000,-29000,20000),viewPoint,texPoint;
        D3DXMATRIX view,inverse,scale,transform;D3DXMatrixLookAtRH(&view,&eye,&target,&up);D3DXMatrixInverse(&inverse,nullptr,&view);D3DXMatrixScaling(&scale,1.f/800,-1.f/800,0);transform=inverse*scale;
        D3DXVec3TransformCoord(&viewPoint,&point,&view);D3DXVec3TransformCoord(&texPoint,&viewPoint,&transform);const auto uv=WaterUv(point.x,point.y);
        if(std::abs(uv[0]-texPoint.x)>.0001f||std::abs(uv[1]-texPoint.y)>.0001f){std::cerr<<"Native camera-space water texture matrix changed\n";return 1;}
    }
    std::cout<<"PASS native depth-alpha and D3DX camera-space water texture reference\n";return 0;
}
