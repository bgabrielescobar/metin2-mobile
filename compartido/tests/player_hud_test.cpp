#include <m2/ui/PlayerHud.h>
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace m2::ui;
void Need(bool value,const char* why){if(!value)throw std::runtime_error(why);}
int main(){try{
    ArenaHud arena;
    Need(arena.Update(0,0,0,false)&&arena.title=="Guerra de campo"&&arena.score=="0 - 0","Opening field score");
    Need(!arena.Update(0,0,0,false),"No rebuild for repeated field score");
    Need(arena.Update(1,0,0,true)&&arena.goal==100&&!arena.carrying&&arena.score=="0 - 0","Battle opening");
    Need(!arena.Update(1,0,0,false),"Stable arena frame reuses both strings");
    arena.Update(1,99,75,false);
    Need(arena.title=="Una baja más"&&arena.score=="99 - 75  (+24)","One point to win");
    Need(arena.ourProgress==.99f&&arena.rivalProgress==.75f,"Both teams progress toward 100");
    arena.Update(1,98,99,false);
    Need(arena.title=="Rival a un punto"&&arena.score=="98 - 99  (-1)","One point behind");
    arena.Update(1,99,99,false);
    Need(arena.title=="Punto decisivo"&&arena.score=="99 - 99","Sudden death");
    arena.Update(1,100,99,false);
    Need(arena.title=="Batalla · Meta 100","No inferred victory");
    arena.Update(2,7,9,false);
    Need(arena.goal==10&&arena.title=="Defiende tu base","Flag defense");
    arena.Update(2,7,9,true);
    Need(arena.title=="Vuelve a tu base"&&arena.score=="7 - 9  (-2)","Carrier first");
    arena.Update(2,9,7,false);
    Need(!arena.carrying&&arena.title=="Una captura más","Release flag");
    arena.Update(1,INT32_MAX,INT32_MIN,false);
    Need(arena.score=="2147483647 - -2147483648","Signed values without overflow");
    arena.Update(0,0,0,false);
    Need(!arena.goal&&arena.title=="Guerra de campo"&&!arena.ourProgress&&!arena.rivalProgress,"Clear the tracks outside arena");
    arena.Update(0,40,80,true);
    Need(!arena.carrying&&arena.score=="40 - 80  (-40)"&&!arena.goal,"Field scores have no fixed limit");
    arena.Update(2,7,9,false);
    Need(arena.ourProgress==.7f&&arena.rivalProgress==.9f,"Flag tracks");
    arena.Update(2,INT32_MIN,INT32_MAX,false);
    Need(arena.ourProgress==0&&arena.rivalProgress==1,"Clamp track width without modifying points");
    PlayerHud hud;std::array<std::int32_t,255> p{};
    Need(!hud.State().ready&&!hud.State().revision,"No invented initial values");
    p[1]=40;p[3]=275;p[4]=1000;p[5]=800;p[6]=1000;p[7]=20;p[8]=100;p[9]=30;p[10]=60;
    Need(hud.ReceivePoints(p)&&hud.State().level==40&&hud.State().hp.fill==.8&&hud.State().sp.fill==.2,"Real point indices and ratios");
    Need(hud.State().experienceOrbs[0]==1&&std::abs(hud.State().experienceOrbs[1]-.1)<1e-9&&hud.State().experienceOrbs[2]==0,"Original four quarter orbs");
    const auto revision=hud.State().revision;p[17]=130;
    Need(!hud.ReceivePoints(p)&&hud.State().revision==revision,"Unrelated stats and duplicate packets do not rebuild the HUD");
    p[5]=251;hud.ReceivePoints(p);Need(!hud.State().LowHealth(),"The warning clears above one quarter");
    p[5]=250;hud.ReceivePoints(p);Need(hud.State().LowHealth(),"The warning includes the exact quarter");
    p[5]=1;hud.ReceivePoints(p);Need(hud.State().LowHealth(),"Positive health below the cutoff remains low");
    p[5]=0;hud.ReceivePoints(p);Need(hud.State().hp.fill==0&&hud.State().hp.current==0&&!hud.State().LowHealth(),"Death has zero HP and clears the low-health warning");
    p[5]=1500;hud.ReceivePoints(p);Need(hud.State().hp.fill==1&&hud.State().hp.current==1500,"Only geometry clamps; received values remain exact");
    p[6]=0;p[8]=-1;hud.ReceivePoints(p);Need(!hud.State().hp.known&&!hud.State().sp.known&&hud.State().hp.fill==0,"Unknown maxima never divide by zero");
    p[3]=static_cast<std::int32_t>(3000000000u);p[4]=static_cast<std::int32_t>(4000000000u);hud.ReceivePoints(p);
    Need(hud.State().experience==3000000000u&&hud.State().experienceFill==.75&&hud.State().experienceOrbs[2]==1&&hud.State().experienceOrbs[3]==0,"PC unsigned32 EXP preserved");
    p[3]=7;p[4]=11;hud.ReceivePoints(p);Need(hud.State().experienceOrbs[2]==1&&hud.State().experienceOrbs[3]==.5,"PC integer quarter rounding preserved");
    p[3]=99;p[4]=0;hud.ReceivePoints(p);Need(hud.State().experienceFill==0&&hud.State().experienceOrbs==std::array<double,4>{},"Level cap or missing EXP maximum remains empty");
    hud.Reset();Need(!hud.State().ready&&!hud.State().revision&&hud.State().hp.current==0,"Session reset erases HUD state");
    Need(hud.ReceivePoints(p)&&hud.State().revision==1,"Identical next character points still initialize");
    for(const auto& screen:std::array<std::array<float,5>,6>{{{0,0,800,600,1},{0,0,1920,1080,1.4f},{72,97,2268,1080,1.4f},{0,0,3440,1440,1.8f},{0,80,1080,2260,1.4f},{40,40,2520,1560,2}}}){
        const auto l=MakePlayerHudLayout(screen[0],screen[1],screen[2],screen[3],screen[4]);
        const auto inside=[&](HudBox b){return b.x>=screen[0]&&b.y>=screen[1]&&b.x+b.w<=screen[2]+.01f&&b.y+b.h<=screen[3]+.01f&&b.w>0&&b.h>0;};
        Need(l.unit>0&&inside(l.bounds)&&inside(l.hp)&&inside(l.sp)&&inside(l.stamina),"Safe-area layout across aspect ratios");
        const float pad=std::min({18.f*screen[4],(screen[2]-screen[0])*.045f,(screen[3]-screen[1])*.045f});
        Need(std::abs(l.bounds.y-screen[1]-pad)<.01f&&std::abs(l.bounds.x-screen[0]-pad)<.01f,
             "HUD remains anchored to the physical top-left safe area");
        Need(inside(l.experienceText)&&std::abs(l.experience.x-l.gauges.x-l.gauges.w)<.01f&&
             std::abs(l.experience.y-l.gauges.y-10*l.unit)<.01f,"PC EXP frame sits next to the gauges at its original offset");
        for(auto orb:l.orbs)Need(inside(orb),"EXP orb inside safe area");
    }
    const auto compass=MakeCompassLayout({34,22,440,84},1550,12,900,1.4f);
    Need(compass.x>474&&compass.x+compass.w<1550&&std::abs(compass.x+compass.w/2-900)<.01f,
         "compass stays centered when the HUD and right column leave room");
    const auto shifted=MakeCompassLayout({18,18,420,56},800,0,440,1);
    Need(shifted.x==450&&shifted.x+shifted.w<800,"wide HUD shifts compass clear of its bounds");
    Need(MakeCompassLayout({18,18,500,56},640,0,400,1).w==0,
         "compass yields space when the toolbar is too narrow");
    Need(MakePlayerHudLayout(0,0,0,100,1).unit==0&&MakePlayerHudLayout(0,0,800,600,NAN).unit==0,"Invalid layout rejected");
    std::cout<<"PASS player HUD: server points, event revisions, unsigned EXP, native quarters, death/reset and safe-area layouts\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
