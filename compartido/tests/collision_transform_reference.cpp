#include <m2/world/WorldCollision.h>
#include <d3dx9math.h>
#include <cmath>
#include <iostream>
int main(){
    using namespace m2::world;
    for(int i=0;i<36;++i){
        WorldObject object;object.property=1;object.position={100,-350,90};object.rotation={float(i*13),float(i*7),float(i*-11)};
        D3DXMATRIX model;D3DXMatrixRotationYawPitchRoll(&model,D3DXToRadian(object.rotation[0]),D3DXToRadian(object.rotation[1]),D3DXToRadian(object.rotation[2]));model._41=100;model._42=-350;model._43=90;
        D3DXQUATERNION q;D3DXQuaternionRotationYawPitchRoll(&q,i*.17f,i*.11f,i*.23f);
        AttributeShape a;a.type=0;a.position={12,25,-30};a.dimensions={700,400,0};a.rotation={q.x,q.y,q.z,q.w};
        const auto shape=TransformCollision(a,object);D3DXMATRIX rotation,translation;
        D3DXMatrixRotationQuaternion(&rotation,&q);D3DXMatrixTranslation(&translation,12,25,-30);auto full=rotation*translation*model;
        for(int x:{-1,1})for(int y:{-1,1}){
            D3DXVECTOR3 local(x*350.f,y*200.f,0),native;D3DXVec3TransformCoord(&native,&local,&full);
            for(unsigned r=0;r<3;++r){const float portable=shape.center[r]+shape.axes[0][r]*x*350+shape.axes[1][r]*y*200;
                if(std::abs(portable-native[r])>.002f){std::cerr<<"MDATR plane transform differs from native D3DX\n";return 1;}}
        }
    }
    std::cout<<"PASS 36 original D3DX plane rotations, translations and corners\n";return 0;
}
