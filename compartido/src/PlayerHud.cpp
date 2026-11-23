#include <m2/ui/PlayerHud.h>
#include <algorithm>
#include <cmath>
namespace m2::ui {
bool PlayerHud::ReceivePoints(const std::array<std::int32_t,255>& points){
    const std::array<std::int32_t,9> next{points[1],points[3],points[4],points[5],points[6],points[7],points[8],points[9],points[10]};
    if(state_.ready&&next==source_)return false;
    source_=next;state_.ready=true;++state_.revision;
    state_.level=std::uint32_t(std::max(0,points[1]));
    // PC uitaskbar.RefreshStatus applies unsigned32 to EXP/NEXT_EXP.
    state_.experience=std::uint32_t(points[3]);state_.nextExperience=std::uint32_t(points[4]);
    const auto gauge=[](std::int32_t current,std::int32_t maximum){
        return HudGauge{current,maximum,maximum>0?std::clamp(double(current)/maximum,0.,1.):0.,maximum>0};
    };
    state_.hp=gauge(points[5],points[6]);state_.sp=gauge(points[7],points[8]);state_.stamina=gauge(points[9],points[10]);
    const auto current=std::min(state_.experience,state_.nextExperience);
    state_.experienceFill=state_.nextExperience?double(current)/state_.nextExperience:0.;
    // Match the original four-orb integer-quarter calculation, including rounding.
    const auto quarter=state_.nextExperience/4;state_.experienceOrbs={};
    if(quarter){
        const auto full=std::min(4u,current/quarter);
        for(unsigned i=0;i<full;++i)state_.experienceOrbs[i]=1.;
        if(full<4)state_.experienceOrbs[full]=double(current%quarter)/quarter;
    }
    return true;
}
void PlayerHud::Reset(){source_={};state_={};}
PlayerHudLayout MakePlayerHudLayout(float left,float top,float right,float bottom,float uiScale){
    PlayerHudLayout out;
    if(!std::isfinite(left)||!std::isfinite(top)||!std::isfinite(right)||!std::isfinite(bottom)||!std::isfinite(uiScale)||right<=left||bottom<=top||uiScale<=0)return out;
    const auto width=right-left,height=bottom-top;
    const float pad=std::min({18.f*uiScale,width*.045f,height*.045f});
    const float unit=std::min({1.65f*uiScale,(width-2*pad)*.46f/263.f,(height-2*pad)/47.f});
    if(unit<=0)return out;
    out.unit=unit;
    const float x=left+pad,y=top+pad;
    // Keep the relative offsets and aspect ratios from PC uiscript/taskbar.py.
    out.bounds={x,y,263*unit,47*unit};out.heading={x+8*unit,y+4*unit,40*unit,40*unit};
    out.gauges={x,y,158*unit,47*unit};out.experience={x+158*unit,y+10*unit,105*unit,37*unit};
    out.experienceText={out.experience.x+3*unit,out.experience.y+27*unit,99*unit,10*unit};
    out.hp={x+59*unit,y+14*unit,95*unit,11*unit};out.sp={x+59*unit,y+24*unit,95*unit,11*unit};out.stamina={x+59*unit,y+38*unit,95*unit,6*unit};
    for(unsigned i=0;i<4;++i)out.orbs[i]={out.experience.x+(5+25*i)*unit,out.experience.y+9*unit,19*unit,19*unit};
    return out;
}
HudBox MakeCompassLayout(HudBox playerHud,float rightColumnLeft,float safeTop,float center,float uiScale){
    if(uiScale<=0||playerHud.w<=0)return {};
    const float left=playerHud.x+playerHud.w+12*uiScale;
    const float right=rightColumnLeft-12*uiScale;
    const float width=208*uiScale;
    if(right-left<width)return {};
    return {std::clamp(center-width/2,left,right-width),safeTop+18*uiScale,width,49*uiScale};
}
}
