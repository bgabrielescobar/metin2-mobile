#include <m2/world/WorldObjects.h>
#include <d3dx9math.h>
#include <cmath>
#include <iostream>
#include <stdexcept>
int main(){try{
    for(float yaw:{0.f,15.f,-72.f,180.f})for(float pitch:{0.f,30.f,-45.f})for(float roll:{0.f,90.f,217.f}){
        m2::world::WorldObject object;object.property=1;object.position={123,-456,789};object.rotation={yaw,pitch,roll};auto actual=m2::world::WorldObjectMatrix(object);
        D3DXMATRIX reference;D3DXMatrixRotationYawPitchRoll(&reference,D3DXToRadian(yaw),D3DXToRadian(pitch),D3DXToRadian(roll));reference._41+=123;reference._42-=456;reference._43+=789;
        for(unsigned i=0;i<16;++i)if(std::abs(actual[i]-reinterpret_cast<const float*>(&reference)[i])>.000002f)throw std::runtime_error("Placement differs from original D3DX rotation");
    }
    std::cout<<"PASS original D3DX: 36 mixed-axis placement rotations and translations\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
