#include <m2/model/RemoteBowAttack.h>
#include <iostream>
#include <stdexcept>
using namespace m2;
void CheckAt(bool ok,int line){if(!ok)throw std::runtime_error("remote bow event failed at line "+std::to_string(line));}
#define Check(ok) CheckAt((ok),__LINE__)
net::GameActor Archer(unsigned race=1,unsigned speed=100){
    net::GameActor actor;actor.vid=6001;actor.generation=1;actor.race=race;actor.type=6;actor.attackSpeed=speed;actor.nameReceived=true;
    actor.parts[1]=2000;actor.basicSwing={1,1000,90,1,2000};actor.flyTarget={5002,2,471000,964200,true};return actor;
}
int main(){try{
    for(unsigned race:{1u,5u})for(unsigned speed:{50u,100u,200u}){
        auto actor=Archer(race,speed);model::RemoteBowAttack cursor;unsigned arrows=0;
        for(unsigned frame=0;frame<100;++frame){
            const auto now=1000+frame*1000/26;
            if(cursor.Update(actor,now,true))++arrows;
        }
        Check(arrows==1);actor.flyTarget={0,0,470500,964300,true};Check(!cursor.Update(actor,2000,true));
    }
    auto actor=Archer();model::RemoteBowAttack cursor;
    Check(!cursor.Update(actor,1849,true)&&cursor.Update(actor,1850,true)&&!cursor.Update(actor,1851,true));
    actor=Archer(5);cursor={};Check(!cursor.Update(actor,1559,true)&&cursor.Update(actor,1560,true));
    actor=Archer();actor.basicSwing.startedMs=5000;cursor={};
    Check(!cursor.Update(actor,4900,true)&&!cursor.Update(actor,5849,true)&&cursor.Update(actor,5850,true));
    actor=Archer();actor.basicSwing.startedMs=0xffffff00u;cursor={};
    Check(cursor.Update(actor,std::uint32_t(actor.basicSwing.startedMs+850),true));
    for(unsigned interrupt=0;interrupt<6;++interrupt){
        actor=Archer();cursor={};Check(!cursor.Update(actor,1100,true));
        if(interrupt==0)actor.dead=true;
        if(interrupt==1)actor.stunned=true;
        if(interrupt==2)actor.basicSwing={};
        if(interrupt==3)actor.parts[1]=2001;
        if(interrupt==4)actor.mountVnum=20101;
        if(interrupt==5)actor.race=2;
        Check(!cursor.Update(actor,1850,true));
    }
    actor=Archer();actor.flyTarget={};cursor={};Check(!cursor.Update(actor,1850,true));
    actor.flyTarget={5002,2,471000,964200,true};Check(!cursor.Update(actor,1851,true)); // No late target burst.
    cursor={};Check(!cursor.Update(actor,3000,true)); // No late animation burst.
    actor=Archer();actor.basicSwing={};cursor={};Check(!cursor.Update(actor,1850,true)); // Aim alone.
    actor=Archer();cursor={};Check(!cursor.Update(actor,1100,true));actor.parts[1]=2001;
    Check(!cursor.Update(actor,1200,true));actor.parts[1]=2000;Check(!cursor.Update(actor,1850,true));
    actor=Archer();cursor={};Check(cursor.Update(actor,1850,true));++actor.generation;
    actor.basicSwing={};Check(!cursor.Update(actor,1851,true));
    actor.basicSwing={1,2000,90,1,2000};Check(cursor.Update(actor,2850,true)); // New spawn, new motion.
    actor=Archer();actor.flyTarget={0,0,471000,964200,true};cursor={};Check(cursor.Update(actor,1850,true));
    std::cout<<"PASS remote bow: six race/speed cases at 26 FPS, one release, coordinate aim, approach, wrap, cancel and spawn identity\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
