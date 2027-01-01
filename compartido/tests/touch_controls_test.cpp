#include <m2/input/TouchControls.h>
#include <m2/input/AnalogMovement.h>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace m2::input;
void Check(bool v,const char* message){if(!v)throw std::runtime_error(message);}
int main(){try{
    for(const auto screen:std::vector<std::array<float,6>>{{1024,768,0,0,1024,768},{2340,1080,48,24,2250,1040},{1280,720,0,0,1280,720},{800,600,0,0,800,600}}){
        const float scale=std::min((screen[4]-screen[2])/1024,(screen[5]-screen[3])/768);
        auto l=MakeTouchControlsLayout(screen[2],screen[3],screen[4],screen[5],scale,{true,true,true,true,true});
        Check(l.stick.x-l.stick.r>=screen[2]+45*scale-.01f&&l.stick.y+l.stick.r<=screen[5],"stick avoids transient side navigation too");
        Check(l.attack.x>=screen[2]&&l.attack.x+l.attack.w<=screen[4]&&l.attack.y+l.attack.h<screen[5]-50*scale,"attack avoids bottom menu");
        Check(l.target.y>=screen[3]&&l.target.y+l.target.h<l.attack.y,"target above attack without overlap");
        const std::array<TouchBox,7> buttons{l.attack,l.target,l.skills[0],l.skills[1],l.skills[2],l.skills[3],l.skills[4]};
        for(unsigned i=0;i<buttons.size();++i){
            const auto& b=buttons[i];
            Check(b.w==b.h&&b.x>=screen[2]&&b.x+b.w<=screen[4]&&b.y>=screen[3]&&b.y+b.h<=screen[5],"combat discs stay inside the safe area");
            Check(!b.ContainsDisc(b.x,b.y)&&b.ContainsDisc(b.x+b.w/2,b.y+b.h/2),"only the visible disc captures input");
            for(unsigned j=i+1;j<buttons.size();++j){
                const auto& q=buttons[j];
                Check(std::hypot(b.x+b.w/2-q.x-q.w/2,b.y+b.h/2-q.y-q.h/2)>(b.w+q.w)/2,"buttons leave a gap for thumbs");
            }
        }
        Check(l.skills[0].y>l.attack.y&&l.skills[1].x<l.attack.x&&l.skills[2].y<l.skills[1].y,"five skills form an arc around the attack");
        const auto six=MakeTouchControlsLayout(screen[2],screen[3],screen[4],screen[5],scale,{true,true,true,true,true,true});
        const std::array<TouchBox,8> blackMagic{six.attack,six.target,six.skills[0],six.skills[1],six.skills[2],
                                               six.skills[3],six.skills[4],six.skills[5]};
        for(unsigned i=0;i<blackMagic.size();++i){
            const auto& box=blackMagic[i];
            Check(box.w>0&&box.x>=screen[2]&&box.y>=screen[3]&&box.x+box.w<=screen[4]&&box.y+box.h<screen[5]-50*scale,
                  "six skills stay clear of the bottom controls");
            for(unsigned j=0;j<i;++j){
                const auto& other=blackMagic[j];
                Check(std::hypot((box.x+box.w/2)-(other.x+other.w/2),(box.y+box.h/2)-(other.y+other.h/2))>
                      (box.w+other.w)/2,"six skill shortcuts must not overlap");
            }
        }
        TouchControls input;
        const auto& sixth=six.skills[5];
        const std::vector<TouchPoint> tap{{7,sixth.x+sixth.w/2,sixth.y+sixth.h/2}};
        input.Touch(TouchAction::Down,7,tap,six);
        Check(input.Touch(TouchAction::Up,7,tap,six).skill==5,"the sixth shortcut dispatches the sixth skill");
        const auto mirrored=MakeTouchControlsLayout(screen[2],screen[3],screen[4],screen[5],scale,
                                                    {true,true,true,true,true},true);
        const float edgeSum=screen[2]+screen[4];
        Check(std::abs(l.stick.x+mirrored.stick.x-edgeSum)<.01f&&l.stick.y==mirrored.stick.y,
              "left-handed joystick mirrors across the safe area even with asymmetric insets");
        const std::array<TouchBox,7> actions{mirrored.attack,mirrored.target,mirrored.skills[0],mirrored.skills[1],
                                          mirrored.skills[2],mirrored.skills[3],mirrored.skills[4]};
        for(unsigned i=0;i<actions.size();++i){
            const auto& box=actions[i];
            Check(std::abs(box.x+box.w+buttons[i].x-edgeSum)<.01f&&box.y>=screen[3]&&box.y+box.h<screen[5]-72*scale,
                  "mirrored action discs leave clearance for the bottom bar");
        }
    }
    {
        TouchControls controls;
        const auto left=MakeTouchControlsLayout(0,0,1024,768,1,{false,false,true},true);
        const TouchPoint stick{4,left.stick.x,left.stick.y};
        const TouchPoint moved{4,left.stick.x-45,left.stick.y};
        const TouchPoint attack{7,left.attack.x+left.attack.w/2,left.attack.y+left.attack.h/2};
        const TouchPoint skill{8,left.skills[2].x+left.skills[2].w/2,left.skills[2].y+left.skills[2].h/2};
        Check(controls.Touch(TouchAction::Down,4,{stick},left).stickStarted,"right-side stick captures a thumb");
        controls.Touch(TouchAction::Move,4,{moved},left);
        Check(controls.Axis()[0]<-.9f,"a left drag keeps its direction in either layout");
        Check(controls.Touch(TouchAction::PointerDown,7,{moved,attack},left).attackStarted&&controls.StickHeld(),
              "left-side attack and right-side stick work together");
        controls.Touch(TouchAction::PointerUp,7,{moved,attack},left);
        controls.Touch(TouchAction::PointerDown,8,{moved,skill},left);
        Check(controls.Touch(TouchAction::PointerUp,8,{moved,skill},left).skill==2&&controls.StickHeld(),
              "mirrored shortcuts keep their assigned slot");
    }
    {TouchControls skills;auto l=MakeTouchControlsLayout(0,0,1024,768,1,{true,true,false});
    const TouchPoint a{4,l.skills[0].x+20,l.skills[0].y+20},b{1,l.skills[1].x+20,l.skills[1].y+20};
    Check(skills.Touch(TouchAction::Down,4,{a},l).skill==-1&&skills.SkillHeld(0),"skill captures down without casting");
    skills.Touch(TouchAction::PointerDown,1,{b,a},l);
    Check(skills.Touch(TouchAction::PointerUp,4,{b,a},l).skill==0&&skills.SkillHeld(1),"skill release uses stable pointer id");
    l.skillEnabled[1]=false;Check(skills.Touch(TouchAction::Up,1,{b},l).skill==-1,"hidden skill cancels held cast");
    skills.Touch(TouchAction::Down,4,{a},l);skills.Cancel();Check(skills.Touch(TouchAction::Up,4,{a},l).skill==-1,"modal cancellation cannot cast");}
    {TouchControls controls;auto l=MakeTouchControlsLayout(0,0,1024,768,1,{true,true,true});
    TouchPoint skill{11,l.skills[2].x+20,l.skills[2].y+20},stick{4,l.stick.x,l.stick.y};
    controls.Touch(TouchAction::Down,4,{stick},l);controls.Touch(TouchAction::PointerDown,11,{skill,stick},l);
    Check(controls.SkillHeld(2)&&controls.StickHeld(),"third skill has independent pointer capture");
    Check(controls.Touch(TouchAction::PointerUp,11,{stick,skill},l).skill==2&&controls.StickHeld(),"third skill triggers once while stick remains captured");
    controls.Cancel();Check(!controls.SkillHeld(2),"third skill clears on modal cancellation");}
    {TouchControls skills;
    const auto none=MakeTouchControlsLayout(0,0,1024,768,1);
    const auto one=MakeTouchControlsLayout(0,0,1024,768,1,{false,false,true});
    const auto all=MakeTouchControlsLayout(0,0,1024,768,1,{true,true,true});
    Check(one.skills[2].x==all.skills[1].x&&one.skills[2].y==all.skills[1].y&&
          !one.skills[0].w&&!one.skills[1].w,"only the learned shortcut is present and it centers in the arc");
    TouchPoint touch{8,one.skills[2].x+36,one.skills[2].y+36};
    Check(skills.Touch(TouchAction::Down,8,{touch},none).cameraEvent,"hidden shortcut does not capture the world");
    skills.Touch(TouchAction::Down,8,{touch},one);
    Check(skills.Touch(TouchAction::Up,8,{touch},one).skill==2,"compacted shortcut keeps its original skill index");}
    {TouchControls controls;const auto l=MakeTouchControlsLayout(0,0,1024,768,1,{true,true,true,true});
    const auto box=l.skills[3];TouchPoint touch{15,box.x+box.w/2,box.y+box.h/2};
    Check(controls.Touch(TouchAction::Down,15,{touch},l).skill==-1&&controls.SkillHeld(3),"fourth skill captures down");
    Check(controls.Touch(TouchAction::Up,15,{touch},l).skill==3&&!controls.SkillHeld(3),"fourth skill releases once");}
    {TouchControls controls;const auto l=MakeTouchControlsLayout(0,0,1024,768,1,{false,false,false,false,true});
    const auto box=l.skills[4];TouchPoint touch{16,box.x+box.w/2,box.y+box.h/2};
    Check(!l.skills[3].w&&controls.Touch(TouchAction::Down,16,{touch},l).skill==-1&&controls.SkillHeld(4),"fifth skill captures after slot compaction");
    Check(controls.Touch(TouchAction::Up,16,{touch},l).skill==4&&!controls.SkillHeld(4),"fifth skill releases once");}
    {const auto plain=MakeTouchControlsLayout(0,0,1024,768,1);
    const auto tuned=MakeTouchControlsLayout(0,0,1024,768,1,{true,true,true},false,{1.3f,60,40,true});
    Check(!plain.stickZone.w&&tuned.stickZone.w>0&&tuned.stick.r>plain.stick.r&&tuned.stick.x>plain.stick.x&&tuned.stick.y<plain.stick.y,
          "stick tuning grows, moves and opens a grab zone");
    Check(tuned.stickZone.x+tuned.stickZone.w<tuned.attack.x&&tuned.stick.x-tuned.stick.r>=0&&tuned.stick.y+tuned.stick.r<=768,
          "tuned stick stays on screen and clear of the attack button");
    TouchControls zone;const TouchPoint grab{9,tuned.stickZone.x+tuned.stickZone.w-4,tuned.stickZone.y+6};
    Check(std::hypot(grab.x-tuned.stick.x,grab.y-tuned.stick.y)>tuned.stick.r,"grab point is outside the stick disc");
    const auto down=zone.Touch(TouchAction::Down,9,{grab},tuned);
    Check(down.stickStarted&&zone.StickHeld()&&zone.StickOrigin()[0]==grab.x&&zone.Axis()[0]==0,"wide zone grabs a floating stick at the finger");
    const TouchPoint drag{9,grab.x+80,grab.y};
    zone.Touch(TouchAction::Move,9,{drag},tuned);
    Check(zone.Axis()[0]>.5f,"floating stick steers from its grab point");
    Check(zone.Touch(TouchAction::Up,9,{drag},tuned).stickReleased&&!zone.StickHeld(),"floating stick releases");
    auto mirrored=MakeTouchControlsLayout(0,0,1024,768,1,{true},true,{1,0,0,true});
    Check(mirrored.stickZone.x>512&&mirrored.stickZone.x+mirrored.stickZone.w<=1024.5f,"left-handed zone mirrors to the right");}
    TouchControls c;WorldCamera camera;auto l=MakeTouchControlsLayout(0,0,1024,768,1);
    const TouchPoint stick{7,l.stick.x,l.stick.y},pressed{7,l.stick.x+100,l.stick.y};
    const TouchPoint attack{2,l.attack.x+50,l.attack.y+50},target{3,l.target.x+30,l.target.y+30};
    auto event=[&](TouchAction action,int id,std::vector<TouchPoint> p){auto r=c.Touch(action,id,p,l);if(r.cameraEvent)camera.Touch(r.cameraAction,r.cameraChanged,r.cameraPoints,1024,768,8,true);return r;};
    Check(event(TouchAction::Down,7,{stick}).stickStarted&&c.StickHeld()&&c.Axis()[0]==0,"center dead zone");
    event(TouchAction::Move,7,{pressed});Check(std::abs(c.Axis()[0]-1)<.001&&c.Axis()[1]==0,"stick clamps strength");
    Check(event(TouchAction::PointerDown,2,{attack,pressed}).attackStarted&&c.AttackHeld()&&!camera.Active(),"attack starts on contact without disturbing stick or camera");
    Check(!event(TouchAction::PointerUp,2,{pressed,attack}).attackStarted&&!c.AttackHeld()&&c.StickHeld()&&c.AttackClicks()==1,"attack release stops hold and cannot trigger a new swing");
    Check(event(TouchAction::Up,7,{pressed}).stickReleased&&!c.StickHeld()&&c.Axis()[0]==0&&c.AttackClicks()==1,"stick release stops without extra attack");
    // Three fingers: stick + orbit/pinch, with IDs reordered on every move.
    event(TouchAction::Down,7,{stick});event(TouchAction::Move,7,{pressed});
    event(TouchAction::PointerDown,11,{pressed,{11,500,300}});
    event(TouchAction::Move,11,{{11,600,320},pressed});Check(camera.Drags()==1&&c.StickHeld(),"second physical finger can orbit independently");
    event(TouchAction::PointerDown,14,{{14,800,320},pressed,{11,600,320}});
    event(TouchAction::Move,14,{{14,900,320},{11,500,320},pressed});
    Check(camera.Pinches()==1&&camera.Pose().distance<1500&&c.Axis()[0]>.99,"two camera fingers pinch while moving");
    auto up=event(TouchAction::PointerUp,11,{{14,900,320},pressed,{11,500,320}});Check(!up.attackStarted&&c.StickHeld(),"camera lift does not release stick");
    event(TouchAction::PointerUp,14,{{14,900,320},pressed});
    Check(!camera.Active()&&c.StickHeld(),"last camera finger fully released even with stick held");event(TouchAction::Up,7,{pressed});
    // World first, stick second; ending the world finger cannot emit stick UP as a ground tap.
    c.Reset();camera.Reset();event(TouchAction::Down,4,{{4,500,300}});
    auto r=event(TouchAction::PointerDown,7,{{4,500,300},stick});Check(r.stickStarted&&r.cameraAction==TouchAction::Move,"stick does not become camera pinch");
    r=event(TouchAction::PointerUp,4,{stick,{4,500,300}});Check(r.cameraAction==TouchAction::Up&&r.cameraPoints.size()==1,"world ends independently");
    r=event(TouchAction::Up,7,{stick});Check(!r.cameraEvent,"last stick lift cannot generate a world tap");
    c.Reset();
    const TouchPoint offCenter{7,l.stick.x+40,l.stick.y+30};
    Check(event(TouchAction::Down,7,{offCenter}).stickStarted&&c.Axis()==std::array<float,2>{},"stick acquisition at the edge starts neutral");
    event(TouchAction::Move,7,{{7,offCenter.x-100,offCenter.y}});Check(c.Axis()[0]<-.99f,"stick use is relative to touch down");
    event(TouchAction::Up,7,{offCenter});
    r=event(TouchAction::Down,2,{{2,l.attack.x+2,l.attack.y+2}});
    Check(r.cameraAction==TouchAction::Down&&!c.AttackHeld(),"rounded attack corners belong to the world");
    event(TouchAction::Up,2,{{2,l.attack.x+2,l.attack.y+2}});
    // Leaving a button cancels it permanently for that press, including reentry.
    c.Reset();event(TouchAction::Down,2,{attack});event(TouchAction::Move,2,{{2,10,10}});
    Check(!c.AttackHeld(),"drag out stops held attack");
    event(TouchAction::Move,2,{attack});
    Check(!c.AttackHeld()&&!event(TouchAction::Up,2,{attack}).attackStarted,"old finger cannot restart an attack after leaving");
    event(TouchAction::Down,3,{target});Check(event(TouchAction::Up,3,{target}).target&&c.TargetClicks()==1,"target control has its own press");
    event(TouchAction::Down,7,{pressed});c.Cancel();
    Check(!event(TouchAction::Up,7,{pressed}).stickReleased&&c.Axis()[0]==0,"modal/pause cancellation quarantines old fingers");
    event(TouchAction::Down,7,{pressed});r=event(TouchAction::Move,7,{{7,100,100},{7,200,100}});
    Check(r.cameraAction==TouchAction::Cancel&&!c.StickHeld()&&c.InvalidSequences()==1,"duplicate IDs fail closed");
    event(TouchAction::Down,7,{pressed});r=event(TouchAction::Move,7,{{8,100,100}});
    Check(r.cameraAction==TouchAction::Cancel&&!c.StickHeld(),"missing pointer cannot stick movement");
    event(TouchAction::Down,7,{{7,std::numeric_limits<float>::quiet_NaN(),100}});Check(!c.StickHeld(),"invalid coordinates fail closed");
    c.Reset();Check(c.StickGestures()==0&&c.AttackClicks()==0&&c.TargetClicks()==0&&c.InvalidSequences()==0,"session reset clears controls");
    auto axis=CameraRelativeAxis({0,-1},0);Check(std::abs(axis[0])<.001&&axis[1]<-.99,"up walks away from camera");
    axis=CameraRelativeAxis({0,-1},90);Check(axis[0]<-.99&&std::abs(axis[1])<.001,"camera-relative direction rotates");
    axis=CameraRelativeAxis({1,1},0);Check(std::hypot(axis[0],axis[1])<=1.001,"diagonal cannot exceed normal speed");
    auto free=[](float x,float y){return !(x>=100&&x<200&&y<100);};
    Check(!WallSlideAxis(.008f,1.f,.7f)&&!WallSlideAxis(-.008f,1.f,-.02f),"normal pressure ignores rounded stick drift");
    Check(WallSlideAxis(-.75f,.65f,-15.f)&&WallSlideAxis(.02f,-1.f,.5f),"intentional slides preserved");
    Check(!AnalogStepFree(95,95,105,105,free),"diagonal corner cut blocked");
    Check(AnalogStepFree(95,195,105,205,free),"free diagonal allowed");
    Check(!AnalogStepFree(90,50,190,50,free),"sweep stops at blocked cell");
    Check(AnalogStepFree(150,50,205,50,free),"initially blocked spawn can leave for free terrain");
    Check(!AnalogStepFree(10,10,210,10,free),"large frame jump rejected");
    Check(!AnalogStepFree(10,10,-10,10,free),"negative map positions rejected");
    std::cout<<"PASS touch controls: safe anchors, pointer capture, simultaneous stick/attack/camera, pinch, cancellation, camera-relative axes and swept collision\n";
    return 0;
}catch(const std::exception& e){std::cerr<<"FAIL touch controls: "<<e.what()<<'\n';return 1;}}
