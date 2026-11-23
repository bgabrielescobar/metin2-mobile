#include <m2/input/TouchControls.h>
#include <algorithm>
#include <cmath>
namespace m2::input {
namespace {
bool Disk(const TouchDisk& d,const TouchPoint& p){return std::hypot(p.x-d.x,p.y-d.y)<=d.r;}
bool Valid(const TouchControlsLayout& l,const std::vector<TouchPoint>& points){
    for(float v:{l.stick.x,l.stick.y,l.stick.r,l.attack.x,l.attack.y,l.attack.w,l.attack.h,l.target.x,l.target.y,l.target.w,l.target.h,
                 l.stickZone.x,l.stickZone.y,l.stickZone.w,l.stickZone.h})
        if(!std::isfinite(v)||std::abs(v)>131072)return false;
    if(l.stick.r<=0||l.attack.w<=0||l.attack.h<=0||l.target.w<=0||l.target.h<=0||points.size()>5)return false;
    for(unsigned i=0;i<MaxSkillShortcuts;++i)if(l.skillEnabled[i]){const auto& b=l.skills[i];for(float v:{b.x,b.y,b.w,b.h})if(!std::isfinite(v)||std::abs(v)>131072)return false;if(b.w<=0||b.h<=0)return false;}
    for(std::size_t i=0;i<points.size();++i){const auto& p=points[i];
        if(p.id<0||p.id>31||!std::isfinite(p.x)||!std::isfinite(p.y)||std::abs(p.x)>131072||std::abs(p.y)>131072)return false;
        for(std::size_t j=0;j<i;++j)if(points[j].id==p.id)return false;}
    return true;
}
}
bool TouchBox::ContainsDisc(float px,float py)const {
    if(w<=0||h<=0)return false;
    const float dx=2*(px-x)/w-1,dy=2*(py-y)/h-1;
    return dx*dx+dy*dy<=1.f;
}
TouchControlsLayout MakeTouchControlsLayout(float left,float top,float right,float bottom,float scale,
                                           std::array<bool,MaxSkillShortcuts> enabled,bool leftHanded,TouchStickTuning tuning){
    if(!std::isfinite(left)||!std::isfinite(top)||!std::isfinite(right)||!std::isfinite(bottom)||!std::isfinite(scale)||
       right<=left||bottom<=top||scale<=0)return {};
    const float unit=std::min({scale,(right-left)/660.f,(bottom-top)/420.f});
    const auto disc=[unit](float x,float y,float r){return TouchBox{x-r*unit,y-r*unit,2*r*unit,2*r*unit};};
    const float attackX=right-126*unit,attackY=bottom-152*unit;
    TouchControlsLayout layout;
    const float stickSize=std::isfinite(tuning.size)?std::clamp(tuning.size,.5f,2.f):1.f;
    const float offsetX=std::isfinite(tuning.offsetX)?std::clamp(tuning.offsetX,0.f,400.f):0.f;
    const float offsetY=std::isfinite(tuning.offsetY)?std::clamp(tuning.offsetY,0.f,300.f):0.f;
    const float stickR=76*unit*stickSize;
    layout.stick={std::max(left+stickR+8*unit,left+(124+offsetX)*unit+(stickSize-1)*40*unit),
                  std::min(bottom-stickR-8*unit,bottom-(150+offsetY)*unit-(stickSize-1)*30*unit),stickR};
    layout.stick.y=std::max(top+stickR,layout.stick.y);
    layout.attack=disc(attackX,attackY,59);
    layout.target=disc(attackX+58*unit,attackY-112*unit,29);
    const auto count=std::count(enabled.begin(),enabled.end(),true);
    constexpr std::array<std::array<float,2>,4> offsets{{{-117,40},{-125,-40},{-65,-111},{1,-149}}};
    constexpr std::array<std::array<float,2>,5> fiveSkills{{
        {-130,53},{-147,-18},{-121,-88},{-66,-134},{1,-152}
    }};
    constexpr std::array<std::array<float,2>,6> sixSkills{{
        {-105,56},{-154,22},{-151,-46},{-110,-111},{-43,-152},{19,-160}
    }};
    unsigned position=0;
    layout.skillEnabled=enabled;
    for(unsigned slot=0;slot<enabled.size();++slot){
        if(!enabled[slot])continue;
        const auto& offset=count==6?sixSkills[position]:count==5?fiveSkills[position]:
            offsets[count==1?1:count==2?2*position:position];
        layout.skills[slot]=disc(attackX+offset[0]*unit,attackY+offset[1]*unit,count==6?28:count==5?33:36);
        ++position;
    }
    if(tuning.wideZone){
        // From the screen edge to well past the stick, lower part of the screen.
        const float zoneRight=std::min(layout.stick.x+stickR*2.3f,left+(right-left)*.42f);
        const float zoneTop=std::max(top+(bottom-top)*.38f,layout.stick.y-stickR*2.6f);
        layout.stickZone={left,zoneTop,zoneRight-left,bottom-zoneTop};
    }
    if(leftHanded){
        layout.stick.x=right-(layout.stick.x-left);
        if(layout.stickZone.w>0)layout.stickZone.x=right-(layout.stickZone.x-left)-layout.stickZone.w;
        // Leave clearance above the fixed bottom bar on narrower screens.
        const auto moveAction=[=](TouchBox& box){
            box.x=right-(box.x-left)-box.w;
            box.y-=12*unit;
        };
        moveAction(layout.attack);
        moveAction(layout.target);
        for(unsigned slot=0;slot<enabled.size();++slot)if(enabled[slot])moveAction(layout.skills[slot]);
    }
    return layout;
}
bool TouchControls::Held(Role role)const {for(const auto& p:pointers_)if(p.second.role==role)return true;return false;}
bool TouchControls::StickHeld()const{return Held(Role::Stick);}
bool TouchControls::AttackHeld()const{
    return std::any_of(pointers_.begin(),pointers_.end(),[](const auto& entry){
        return entry.second.role==Role::Attack&&entry.second.buttonInside;
    });
}
bool TouchControls::TargetHeld()const{return Held(Role::Target);}
bool TouchControls::SkillHeld(unsigned i)const{return i<MaxSkillShortcuts&&Held(static_cast<Role>(unsigned(Role::Skill0)+i));}
void TouchControls::Cancel(){pointers_.clear();axis_={};blocked_=true;}
void TouchControls::Reset(){Cancel();blocked_=false;stickGestures_=attackClicks_=targetClicks_=invalid_=0;}
void TouchControls::Sample(const TouchControlsLayout& l){
    axis_={};for(auto& entry:pointers_){auto& p=entry.second;
        if(p.role==Role::Stick){const float dx=(p.point.x-stickOrigin_[0])/(l.stick.r*.62f),dy=(p.point.y-stickOrigin_[1])/(l.stick.r*.62f);
            const float length=std::hypot(dx,dy);if(length>.18f){const float strength=(std::min(1.f,length)-.18f)/.82f;axis_={dx/length*strength,dy/length*strength};}}
        if(p.role==Role::Attack&&!l.attack.ContainsDisc(p.point.x,p.point.y))p.buttonInside=false;
        if(p.role==Role::Target&&!l.target.ContainsDisc(p.point.x,p.point.y))p.buttonInside=false;
        for(unsigned i=0;i<MaxSkillShortcuts;++i)if(p.role==(static_cast<Role>(unsigned(Role::Skill0)+i))&&(!l.skillEnabled[i]||!l.skills[i].ContainsDisc(p.point.x,p.point.y)))p.buttonInside=false;
    }
}
TouchControlsResult TouchControls::Touch(TouchAction action,int changed,const std::vector<TouchPoint>& points,const TouchControlsLayout& layout){
    TouchControlsResult r;
    const auto cancel=[&](){r.stickReleased=StickHeld();r.cameraEvent=true;r.cameraAction=TouchAction::Cancel;Cancel();return r;};
    if(action==TouchAction::Cancel)return cancel();
    if(!Valid(layout,points)){++invalid_;return cancel();}
    if(action==TouchAction::Down){pointers_.clear();axis_={};blocked_=false;}
    if(blocked_)return r;
    const bool down=action==TouchAction::Down||action==TouchAction::PointerDown;
    const bool up=action==TouchAction::Up||action==TouchAction::PointerUp;
    const auto eventPoint=std::find_if(points.begin(),points.end(),[&](const auto& p){return p.id==changed;});
    if((down||up)&&eventPoint==points.end()){++invalid_;return cancel();}
    unsigned worldBefore=0;for(const auto& p:pointers_)if(p.second.role==Role::World)++worldBefore;
    if((action==TouchAction::Down&&points.size()!=1)||(action==TouchAction::Up&&points.size()!=1)||
       (action==TouchAction::PointerUp&&points.size()<2)||(down&&pointers_.count(changed))||
       (!down&&points.size()!=pointers_.size())||(down&&points.size()!=pointers_.size()+1)){
        ++invalid_;return cancel();}
    for(const auto& p:points){auto old=pointers_.find(p.id);
        if(old==pointers_.end()){if(!down||p.id!=changed){++invalid_;return cancel();}}
        else old->second.point=p;}
    if(down){Role role=Role::World;
        if(Disk(layout.stick,*eventPoint))role=Held(Role::Stick)?Role::Suppressed:Role::Stick;
        else if(layout.attack.ContainsDisc(eventPoint->x,eventPoint->y))role=Held(Role::Attack)?Role::Suppressed:Role::Attack;
        else if(layout.target.ContainsDisc(eventPoint->x,eventPoint->y))role=Held(Role::Target)?Role::Suppressed:Role::Target;
        else for(unsigned i=0;i<MaxSkillShortcuts;++i)if(layout.skillEnabled[i]&&layout.skills[i].ContainsDisc(eventPoint->x,eventPoint->y)){const auto wanted=static_cast<Role>(unsigned(Role::Skill0)+i);role=Held(wanted)?Role::Suppressed:wanted;break;}
        if(role==Role::World&&layout.stickZone.w>0&&layout.stickZone.h>0&&!Held(Role::Stick)&&
           eventPoint->x>=layout.stickZone.x&&eventPoint->x<=layout.stickZone.x+layout.stickZone.w&&
           eventPoint->y>=layout.stickZone.y&&eventPoint->y<=layout.stickZone.y+layout.stickZone.h)role=Role::Stick;
        pointers_.emplace(changed,Pointer{role,*eventPoint,true});
        if(role==Role::Stick){stickOrigin_={eventPoint->x,eventPoint->y};++stickGestures_;r.stickStarted=true;}
        if(role==Role::Attack){++attackClicks_;r.attackStarted=true;}
    }
    Sample(layout);
    for(const auto& p:points)if(pointers_.at(p.id).role==Role::World)r.cameraPoints.push_back(p);
    const auto changedPointer=pointers_.find(changed);
    const bool worldChanged=changedPointer!=pointers_.end()&&changedPointer->second.role==Role::World;
    if(down&&worldChanged){r.cameraEvent=true;r.cameraAction=worldBefore?TouchAction::PointerDown:TouchAction::Down;r.cameraChanged=changed;}
    else if(action==TouchAction::Down){r.cameraEvent=true;r.cameraAction=TouchAction::Cancel;}
    else if(up&&worldChanged){r.cameraEvent=true;r.cameraAction=worldBefore==1?TouchAction::Up:TouchAction::PointerUp;r.cameraChanged=changed;}
    else if(worldBefore){r.cameraEvent=true;r.cameraAction=TouchAction::Move;r.cameraChanged=r.cameraPoints.front().id;}
    if(up){auto p=pointers_.find(changed);
        if(p==pointers_.end()){++invalid_;return cancel();}
        r.target=p->second.role==Role::Target&&p->second.buttonInside;
        if(p->second.buttonInside&&p->second.role>=Role::Skill0&&p->second.role<Role::Suppressed)
            r.skill=int(p->second.role)-int(Role::Skill0);
        r.stickReleased=p->second.role==Role::Stick;if(r.target)++targetClicks_;
        pointers_.erase(p);Sample(layout);
    }
    return r;
}
}
