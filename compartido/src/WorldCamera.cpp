#include <m2/input/WorldCamera.h>
#include <algorithm>
#include <cmath>
namespace m2::input {
namespace {
float YawForHeading(float heading){
    float yaw=std::fmod(heading,360.f)+180.f;
    if(yaw>=360.f)yaw-=360.f;
    if(yaw<0)yaw+=360.f;
    return yaw;
}
const TouchPoint* Find(const std::vector<TouchPoint>& points,int id){for(const auto& p:points)if(p.id==id)return &p;return nullptr;}
bool Valid(const std::vector<TouchPoint>& points){
    if(points.size()>2)return false;
    for(std::size_t i=0;i<points.size();++i){const auto& p=points[i];
        if(p.id<0||!std::isfinite(p.x)||!std::isfinite(p.y)||std::abs(p.x)>131072||std::abs(p.y)>131072)return false;
        for(std::size_t j=0;j<i;++j)if(points[j].id==p.id)return false;
    }return true;
}
}
void WorldCamera::CancelGesture(){mode_=Mode::Idle;first_=second_=-1;lastSpan_=0;}
void WorldCamera::SetInitialYaw(float yaw){
    if(std::isfinite(yaw)&&!Active()&&!revision_)pose_.yaw=view_.yaw=std::fmod(std::fmod(yaw,360.f)+360.f,360.f);
}
void WorldCamera::Reset(){CancelGesture();pose_=view_={};obstruction_=1;revision_=drags_=pinches_=0;}
void WorldCamera::RecenterBehind(float heading){
    if(!std::isfinite(heading))return;
    CancelGesture();
    CameraPose centered;
    centered.yaw=YawForHeading(heading);
    if(pose_.yaw!=centered.yaw||pose_.pitch!=centered.pitch||pose_.distance!=centered.distance){
        pose_=centered;
        ++revision_;
    }
}
void WorldCamera::LookAlong(float heading){
    if(!std::isfinite(heading))return;
    CancelGesture();
    const float yaw=YawForHeading(heading);
    if(pose_.yaw!=yaw){
        pose_.yaw=yaw;
        ++revision_;
    }
}
void WorldCamera::SetSensitivity(float multiplier){
    if(std::isfinite(multiplier))sensitivity_=std::clamp(multiplier,.5f,1.5f);
}
float WorldCamera::ViewBearing()const{
    // The camera looks back from EyeOffset. Map north is decreasing server Y.
    return std::fmod(360.f-view_.yaw,360.f);
}
CameraDirection WorldCamera::DirectionTo(float dx,float dy)const{
    const float angle=view_.yaw*.01745329252f;
    const float cosine=std::cos(angle),sine=std::sin(angle);
    const float right=dx*cosine-dy*sine,forward=-dx*sine-dy*cosine;
    if(std::abs(right)>std::abs(forward))return right>0?CameraDirection::Right:CameraDirection::Left;
    return forward<0?CameraDirection::Behind:CameraDirection::Ahead;
}
void WorldCamera::Update(float deltaSeconds){
    if(!(deltaSeconds>0)||!std::isfinite(deltaSeconds))return;
    const float turn=-std::expm1(-30.f*deltaSeconds),zoom=-std::expm1(-20.f*deltaSeconds);
    const float yawDelta=std::remainder(pose_.yaw-view_.yaw,360.f);
    view_.yaw=std::fmod(view_.yaw+yawDelta*turn+360.f,360.f);
    view_.pitch+=(pose_.pitch-view_.pitch)*turn;
    view_.distance*=std::exp(std::log(pose_.distance/view_.distance)*zoom);
    if(std::abs(yawDelta)<.005f)view_.yaw=pose_.yaw;
    if(std::abs(pose_.pitch-view_.pitch)<.005f)view_.pitch=pose_.pitch;
    if(std::abs(pose_.distance-view_.distance)<.2f)view_.distance=pose_.distance;
}
float WorldCamera::ResolveObstruction(float safeFraction,float deltaSeconds){
    if(!std::isfinite(safeFraction)||!std::isfinite(deltaSeconds))return obstruction_;
    const float limit=std::clamp(safeFraction,.0001f,1.f);
    if(limit<obstruction_)obstruction_=limit;
    else obstruction_+=(limit-obstruction_)*(-std::expm1(-9.f*std::max(0.f,deltaSeconds)));
    if(limit-obstruction_<.001f)obstruction_=limit;
    return obstruction_;
}
void WorldCamera::Orbit(float dx,float dy,float side){
    pose_.yaw=std::fmod(pose_.yaw+dx/side*225.f*sensitivity_,360.f);if(pose_.yaw<0)pose_.yaw+=360;
    pose_.pitch=std::clamp(pose_.pitch+dy/side*112.f*sensitivity_,5.f,75.f);
}
void WorldCamera::Pinch(const TouchPoint& a,const TouchPoint& b,float side,float threshold){
    const float x=(a.x+b.x)/2,y=(a.y+b.y)/2,span=std::hypot(a.x-b.x,a.y-b.y);
    if(span>=2&&lastSpan_>=2){
        const float dx=x-lastX_,dy=y-lastY_;
        const float travel=std::hypot(dx,dy);
        const float slop=std::max(threshold*.2f,std::abs(span-lastSpan_)*.32f);
        if(travel>slop){
            const float amount=(travel-slop)/travel;
            Orbit(dx*amount,dy*amount,side);
        }
        pose_.distance=std::clamp(pose_.distance*lastSpan_/span,600.f,6000.f);
    }
    lastX_=x;lastY_=y;lastSpan_=span;
}
std::array<float,3> WorldCamera::EyeOffset()const {
    constexpr float radians=3.141592654f/180.f;
    const float radius=view_.distance*std::sqrt(.08f*.08f+.75f*.75f+.8f*.8f);
    const float horizontal=radius*std::cos(view_.pitch*radians);
    return {horizontal*std::sin(view_.yaw*radians),-horizontal*std::cos(view_.yaw*radians),radius*std::sin(view_.pitch*radians)};
}
CameraTouchResult WorldCamera::Touch(TouchAction action,int changedId,const std::vector<TouchPoint>& points,
                                    float width,float height,float threshold,bool allowed){
    CameraTouchResult result;
    if(action==TouchAction::Cancel){result.cancelSingle=true;result.finished=true;CancelGesture();return result;}
    if(!Valid(points)||!std::isfinite(width)||!std::isfinite(height)||width<1||height<1||width>65536||height>65536||
       !std::isfinite(threshold)||threshold<=0){result.cancelSingle=true;mode_=Mode::Blocked;return result;}
    if(action==TouchAction::Down){
        CancelGesture();const auto* p=Find(points,changedId);
        if(points.size()!=1||!p){mode_=Mode::Blocked;result.cancelSingle=true;return result;}
        first_=p->id;downX_=lastX_=p->x;downY_=lastY_=p->y;
        mode_=allowed?Mode::Pending:Mode::Ui;result.forwardSingle=true;return result;
    }
    if(action==TouchAction::Up){
        // Android may coalesce motion into UP under rendering load.
        if(changedId==first_&&(mode_==Mode::Pending||mode_==Mode::Drag)){
            if(const auto* p=Find(points,first_)){
                if(mode_==Mode::Pending&&std::hypot(p->x-downX_,p->y-downY_)>threshold){
                    mode_=Mode::Drag;result.cancelSingle=true;++drags_;
                }
                if(mode_==Mode::Drag){
                    const auto old=pose_;Orbit(p->x-lastX_,p->y-lastY_,std::min(width,height));
                    result.changed=old.yaw!=pose_.yaw||old.pitch!=pose_.pitch;
                    if(result.changed)++revision_;
                }
            }
        }
        result.forwardSingle=(mode_==Mode::Pending||mode_==Mode::Ui)&&changedId==first_;
        result.finished=true;CancelGesture();return result;
    }
    if(mode_==Mode::Idle||mode_==Mode::Blocked)return result;
    if(action==TouchAction::PointerUp){
        const auto* p=Find(points,first_);const auto* q=Find(points,second_);
        if(mode_==Mode::Pinch&&points.size()==2&&p&&q&&(changedId==first_||changedId==second_)){
            const auto old=pose_;Pinch(*p,*q,std::min(width,height),threshold);
            result.changed=old.distance!=pose_.distance||old.yaw!=pose_.yaw||old.pitch!=pose_.pitch;
            if(result.changed)++revision_;
            const auto& remaining=changedId==first_?*q:*p;
            first_=remaining.id;second_=-1;lastX_=remaining.x;lastY_=remaining.y;
            mode_=Mode::Drag;
        }else mode_=Mode::Blocked;
        result.cancelSingle=true;return result;
    }
    if(action==TouchAction::PointerDown){
        result.cancelSingle=true;
        if(mode_==Mode::Ui||!allowed||points.size()!=2){mode_=Mode::Blocked;return result;}
        const auto* p=Find(points,first_);const auto* q=Find(points,changedId);
        if(!p||!q||p==q){mode_=Mode::Blocked;return result;}
        second_=q->id;lastSpan_=std::hypot(p->x-q->x,p->y-q->y);
        if(lastSpan_<2){mode_=Mode::Blocked;return result;}
        lastX_=(p->x+q->x)/2;lastY_=(p->y+q->y)/2;mode_=Mode::Pinch;++pinches_;return result;
    }
    if(action!=TouchAction::Move)return result;
    if(mode_==Mode::Ui){result.forwardSingle=points.size()==1;return result;}
    const auto old=pose_;const float side=std::min(width,height);
    if(mode_==Mode::Pinch){
        const auto* p=Find(points,first_);const auto* q=Find(points,second_);
        if(!p||!q||points.size()!=2){mode_=Mode::Blocked;result.cancelSingle=true;return result;}
        Pinch(*p,*q,side,threshold);
    }else{
        const auto* p=Find(points,first_);
        if(points.size()!=1||!p){mode_=Mode::Blocked;result.cancelSingle=true;return result;}
        if(mode_==Mode::Pending){
            if(std::hypot(p->x-downX_,p->y-downY_)<=threshold){result.forwardSingle=true;return result;}
            mode_=Mode::Drag;result.cancelSingle=true;++drags_;
        }
        Orbit(p->x-lastX_,p->y-lastY_,side);lastX_=p->x;lastY_=p->y;
    }
    result.changed=old.distance!=pose_.distance||old.yaw!=pose_.yaw||old.pitch!=pose_.pitch;
    if(result.changed)++revision_;
    return result;
}
}
