#pragma once
#include <m2/input/WorldCamera.h>
#include <array>
#include <map>
namespace m2::input {
struct TouchBox {
    float x=0,y=0,w=0,h=0;
    bool ContainsDisc(float px,float py)const;
};
struct TouchDisk {float x=0,y=0,r=0;};
inline constexpr unsigned MaxSkillShortcuts=6;
// stickZone (optional): a wider area where any touch grabs the stick at the finger.
struct TouchControlsLayout {TouchDisk stick;TouchBox attack,target;std::array<TouchBox,MaxSkillShortcuts> skills{};std::array<bool,MaxSkillShortcuts> skillEnabled{};TouchBox stickZone{};};
// Player tuning of the stick: size multiplier, offsets in UI units, wide grab zone.
struct TouchStickTuning {float size=1,offsetX=0,offsetY=0;bool wideZone=false;};
// Pixels inside the OS safe area; uniform scale of the existing 1024x768 UI.
TouchControlsLayout MakeTouchControlsLayout(float left,float top,float right,float bottom,float scale,
                                           std::array<bool,MaxSkillShortcuts> enabled={},bool leftHanded=false,
                                           TouchStickTuning tuning={});
struct TouchControlsResult {
    bool cameraEvent=false,attackStarted=false,target=false,stickStarted=false,stickReleased=false;
    TouchAction cameraAction=TouchAction::Cancel;
    int cameraChanged=-1,skill=-1;
    std::vector<TouchPoint> cameraPoints;
};
// Capture belongs to a pointer ID until release, never to its array index.
// Unclaimed fingers form a separate camera stream (up to two camera fingers).
class TouchControls {
public:
    TouchControlsResult Touch(TouchAction,int changedId,const std::vector<TouchPoint>&,const TouchControlsLayout&);
    void Cancel(); // Held fingers stay suppressed until a new DOWN sequence.
    void Reset();
    std::array<float,2> Axis()const{return axis_;}
    std::array<float,2> StickOrigin()const{return stickOrigin_;}
    bool StickHeld()const;
    bool AttackHeld()const;
    bool TargetHeld()const;
    bool SkillHeld(unsigned i)const;
    unsigned StickGestures()const{return stickGestures_;}
    unsigned AttackClicks()const{return attackClicks_;}
    unsigned TargetClicks()const{return targetClicks_;}
    unsigned InvalidSequences()const{return invalid_;}
private:
    enum class Role {World,Stick,Attack,Target,Skill0,Skill1,Skill2,Skill3,Skill4,Skill5,Suppressed};
    struct Pointer {Role role;TouchPoint point;bool buttonInside=true;};
    std::map<int,Pointer> pointers_;
    std::array<float,2> axis_{},stickOrigin_{};
    bool blocked_=false;
    unsigned stickGestures_=0,attackClicks_=0,targetClicks_=0,invalid_=0;
    bool Held(Role)const;
    void Sample(const TouchControlsLayout&);
};
}
