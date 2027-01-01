#include <m2/input/WorldCamera.h>
#include <m2/world/CameraWave.h>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace m2::input;
void Check(bool v,const char* message){if(!v)throw std::runtime_error(message);}
CameraTouchResult Event(WorldCamera& c,TouchAction action,int changed,std::vector<TouchPoint> p,bool allowed=true){return c.Touch(action,changed,p,2340,1080,12,allowed);}
void CheckFlameStrikeCameraWave(){
    using namespace m2::world;
    constexpr std::array<float,3> rest{};
    CameraWave wave;
    Check(wave.Offset(123)==rest,"an idle camera wave has no offset");
    for(unsigned grade=0;grade<FlameStrikeCameraCues.size();++grade){
        const auto& cue=FlameStrikeCameraCues[grade];
        if(grade<2){
            Check(!CrossedCameraWaveCue(cue,800,800),"the first two grades have no camera event");
            continue;
        }
        const unsigned onset=grade==2?668u:665u;
        Check(!CrossedCameraWaveCue(cue,onset-1,15)&&CrossedCameraWaveCue(cue,onset+5,16)&&
              !CrossedCameraWaveCue(cue,onset+21,16),"the remote event fires once at its original motion time");
        Check(InCameraWaveRange(cue,120,160,0)&&!InCameraWaveRange(cue,120,160,1),
              "the original 200-unit cutoff includes height");
        wave.Start(cue,1000);
        bool moved=false;
        for(unsigned time=1000;time<1200;++time){
            const auto offset=wave.Offset(time);
            for(float axis:offset){
                Check(axis>=0&&axis<cue.power/10.f&&std::abs(axis*10-std::round(axis*10))<.0001f,
                      "camera wave preserves PC displacement in tenths");
                moved|=axis>0;
            }
        }
        Check(moved&&wave.Offset(1200)==rest,"camera wave lasts 200 ms and then returns to the exact origin");
    }
    wave.Start(FlameStrikeCameraCues[3],std::numeric_limits<std::uint32_t>::max()-5);
    Check(wave.Offset(10)!=rest,"camera wave survives the actor clock rolling over");
    wave.Reset();
    Check(wave.Offset(11)==rest,"leaving the map clears an active camera wave");
}
int main(){try{
    CheckFlameStrikeCameraWave();
    WorldCamera initial;
    initial.SetInitialYaw(-90);
    Check(initial.Pose().yaw==270&&initial.ViewPose().yaw==270&&initial.EyeOffset()[0]<0,"spawn camera snaps immediately");
    initial.LookAlong(0);
    initial.SetInitialYaw(0);
    Check(initial.Pose().yaw==180,"spawn camera respects player orientation");
    WorldCamera c;auto eye=c.EyeOffset();
    Check(std::abs(eye[0]-176)<.2f&&std::abs(eye[1]+1650)<.2f&&std::abs(eye[2]-1760)<.2f,"default preserves original framing");
    Check(Event(c,TouchAction::Down,4,{{4,1000,500}}).forwardSingle,"down can begin ordinary game tap");
    Check(Event(c,TouchAction::Move,4,{{4,1004,502}}).forwardSingle,"small jitter remains tap");
    Check(Event(c,TouchAction::Up,4,{{4,1004,502}}).forwardSingle&&c.Revision()==0,"tap can select or walk without camera change");
    Event(c,TouchAction::Down,4,{{4,1000,500}});
    auto drag=Event(c,TouchAction::Move,4,{{4,1300,700}});
    Check(drag.cancelSingle&&!drag.forwardSingle&&drag.changed&&c.Drags()==1,"drag cancels ground tap before orbit");
    Check(!Event(c,TouchAction::Up,4,{{4,1300,700}}).forwardSingle&&!c.Active(),"drag release cannot select or walk");
    c.Reset();Event(c,TouchAction::Down,4,{{4,1000,500}});
    Check(Event(c,TouchAction::PointerDown,9,{{4,1000,500},{9,1400,500}}).cancelSingle,"second finger cancels single tap");
    Event(c,TouchAction::Move,4,{{9,1600,500},{4,800,500}});
    Check(std::abs(c.Pose().distance-1100)<.01&&c.Pinches()==1,"spread zooms in regardless pointer order");
    Event(c,TouchAction::Move,4,{{4,1100,500},{9,1300,500}});
    Check(std::abs(c.Pose().distance-4400)<.01,"pinch zooms out");
    Event(c,TouchAction::PointerUp,4,{{4,1100,500},{9,1300,500}});
    Check(!Event(c,TouchAction::Move,9,{{9,1500,800}}).forwardSingle&&!Event(c,TouchAction::Up,9,{{9,1500,800}}).forwardSingle,"remaining finger cannot create ground movement");
    c.Reset();Event(c,TouchAction::Down,1,{{1,900,500}},false);
    Check(Event(c,TouchAction::Move,1,{{1,930,500}},false).forwardSingle,"UI drag stays owned by UI");
    Event(c,TouchAction::PointerDown,2,{{1,930,500},{2,1300,500}});
    Check(!Event(c,TouchAction::Up,1,{{1,930,500}}).forwardSingle&&c.Revision()==0,"multitouch beginning on UI cannot orbit or click button");
    c.Reset();Event(c,TouchAction::Down,1,{{1,900,500}});
    Event(c,TouchAction::PointerDown,2,{{1,900,500},{2,1300,500}});
    for(int i=0;i<20;++i){Event(c,TouchAction::Move,1,{{1,0,900},{2,2300,900}});Event(c,TouchAction::Move,1,{{1,1150,100},{2,1152,100}});}
    Check(c.Pose().distance>=600&&c.Pose().distance<=6000&&c.Pose().pitch>=5&&c.Pose().pitch<=75,"gesture extremes remain bounded");
    Event(c,TouchAction::Cancel,1,{});const auto pose=c.Pose();
    Check(!c.Active()&&!Event(c,TouchAction::Up,1,{{1,900,500}}).forwardSingle,"cancellation prevents delayed click");
    Event(c,TouchAction::Down,1,{{1,std::numeric_limits<float>::quiet_NaN(),500}});
    Check(c.Pose().distance==pose.distance&&std::isfinite(c.EyeOffset()[0]),"invalid input cannot corrupt camera");
    c.Reset();Event(c,TouchAction::Down,1,{{1,900,500}});
    Check(Event(c,TouchAction::PointerDown,1,{{1,900,500},{1,1300,500}}).cancelSingle,"duplicate pointer IDs cancelled");
    c.CancelGesture();Check(c.Pinches()==0&&!c.Active(),"gesture cancellation is independent of pose reset");
    c.Reset();Event(c,TouchAction::Down,1,{{1,900,900}});Event(c,TouchAction::Move,1,{{1,900,0}});
    Check(c.Pose().pitch==5&&c.EyeOffset()[2]>0,"low positive pitch exposes sky while preserving a valid camera");
    Event(c,TouchAction::Move,1,{{1,900,1080}});Check(c.Pose().pitch==75,"upper pitch remains bounded");
    c.Reset();Event(c,TouchAction::Down,1,{{1,900,900}});Event(c,TouchAction::Move,1,{{1,900,700}});
    const auto revision=c.Revision();auto released=Event(c,TouchAction::Up,1,{{1,900,100}});
    Check(released.changed&&released.finished&&!released.forwardSingle&&c.Pose().pitch==5&&c.Revision()>revision,"release commits a final coalesced drag sample without walking");
    c.Reset();Event(c,TouchAction::Down,1,{{1,900,500}});Event(c,TouchAction::PointerDown,2,{{1,900,500},{2,1300,500}});
    auto lifted=Event(c,TouchAction::PointerUp,2,{{1,700,500},{2,1500,500}});
    Check(lifted.changed&&lifted.cancelSingle&&std::abs(c.Pose().distance-1100)<.01,"lift commits a final coalesced pinch sample");
    const float before=c.Pose().yaw;
    Check(!Event(c,TouchAction::Move,1,{{1,700,500}}).changed,"pinch handoff has no jump");
    Check(Event(c,TouchAction::Move,1,{{1,850,525}}).changed&&c.Pose().yaw>before,"remaining finger continues orbiting");
    Check(!Event(c,TouchAction::Up,1,{{1,850,525}}).forwardSingle,"pinch remainder cannot become a game tap");
    c.Reset();Event(c,TouchAction::Down,1,{{1,930,500}});
    const auto coalesced=Event(c,TouchAction::Up,1,{{1,1350,500}});
    Check(coalesced.changed&&coalesced.cancelSingle&&!coalesced.forwardSingle,"coalesced drag never clicks ground on release");
    Check(c.ViewPose().yaw<c.Pose().yaw,"display yaw is not teleported by a touch event");
    c.Update(.016f);Check(c.ViewPose().yaw>6.1f&&c.ViewPose().yaw<c.Pose().yaw,"display eases toward the orbit target");
    c.Update(.5f);Check(std::abs(c.ViewPose().yaw-c.Pose().yaw)<.01f,"display settles to the requested yaw");
    c.Reset();Event(c,TouchAction::Down,1,{{1,900,500}});Event(c,TouchAction::PointerDown,2,{{1,900,500},{2,1300,500}});
    const float yaw=c.Pose().yaw;
    Event(c,TouchAction::Move,2,{{1,900,500},{2,1500,500}});
    Check(c.Pose().distance<1500&&c.Pose().yaw-yaw<9.f&&c.ViewPose().distance==2200,"asymmetric pinch mostly changes zoom");
    c.Update(.016f);Check(c.ViewPose().distance>c.Pose().distance&&c.ViewPose().distance<2200,"zoom smooths toward the correct ratio");
    Check(c.ResolveObstruction(.4f,.016f)==.4f,"camera immediately stops in front of a wall");
    const float recover=c.ResolveObstruction(1.f,.016f);
    Check(recover>.4f&&recover<.6f&&c.ResolveObstruction(1.f,2.f)==1.f,"camera eases back after leaving an obstacle");
    const auto orbit=[&](float sensitivity){
        c.SetSensitivity(sensitivity);c.Reset();
        const auto start=c.Pose();
        Event(c,TouchAction::Down,1,{{1,900,500}});
        Event(c,TouchAction::Up,1,{{1,1000,550}});
        return std::array<float,2>{c.Pose().yaw-start.yaw,c.Pose().pitch-start.pitch};
    };
    const auto slow=orbit(.5f),normal=orbit(1.f),fast=orbit(1.5f),limited=orbit(9.f);
    for(unsigned axis=0;axis<2;++axis){
        Check(std::abs(slow[axis]*2-normal[axis])<.01f,"0.5 gain scales the drag and survives a map reset");
        Check(std::abs(fast[axis]-normal[axis]*1.5f)<.01f&&limited[axis]==fast[axis],"the fast option is capped");
    }
    c.Reset();
    Event(c,TouchAction::Down,3,{{3,900,500}});
    Event(c,TouchAction::PointerDown,4,{{3,900,500},{4,1300,500}});
    Event(c,TouchAction::Move,4,{{3,750,480},{4,1450,530}});
    c.Update(.3f);
    const auto view=c.ViewPose();
    const auto changed=c.Revision();
    c.RecenterBehind(179.f);
    Check(c.Pose().yaw==359.f&&c.Pose().distance==CameraPose{}.distance&&c.Pose().pitch==CameraPose{}.pitch,
          "recenter aims behind the player and restores the initial distance and pitch");
    Check(!c.Active()&&c.Revision()==changed+1&&c.Pinches()==1&&c.ViewPose().distance==view.distance&&c.ViewPose().yaw==view.yaw,
          "recentering releases the gesture and preserves the current displayed pose and counters");
    c.Update(.016f);
    Check(c.ViewPose().distance>view.distance&&c.ViewPose().distance<CameraPose{}.distance,
          "restored distance eases from the current zoom");
    Check(std::abs(std::remainder(c.ViewPose().yaw-359.f,360.f))<std::abs(std::remainder(view.yaw-359.f,360.f)),
          "the turn takes the shortest path across north");
    c.RecenterBehind(-190.f);
    Check(c.Pose().yaw==350.f,"negative headings wrap to the canonical angle");
    c.RecenterBehind(270.f);c.Update(1);
    Check(c.ViewBearing()==270.f,"camera looking opposite the eastward offset faces west");
    c.RecenterBehind(180.f);c.Update(1);
    Check(c.ViewBearing()==0.f,"north wraps to zero");
    Check(c.DirectionTo(100,0)==CameraDirection::Right&&c.DirectionTo(-100,0)==CameraDirection::Left&&
          c.DirectionTo(0,100)==CameraDirection::Behind&&c.DirectionTo(0,-100)==CameraDirection::Ahead,
          "target hints follow map directions with a north-facing camera");
    c.RecenterBehind(90.f);
    Check(c.ViewBearing()==0.f,"compass follows the displayed camera instead of the pending turn");
    c.Update(1);Check(c.ViewBearing()==90.f,"camera looking opposite the westward offset faces east");
    Check(c.DirectionTo(100,0)==CameraDirection::Ahead&&c.DirectionTo(0,100)==CameraDirection::Right,
          "target directions rotate along with the displayed camera");
    Event(c,TouchAction::Down,5,{{5,900,500}});
    Event(c,TouchAction::PointerDown,6,{{5,900,500},{6,1300,500}});
    Event(c,TouchAction::Move,6,{{5,760,480},{6,1450,530}});
    c.Update(.2f);
    const auto zoomed=c.Pose();
    const auto beforeLook=c.ViewPose();
    const auto beforeLookRevision=c.Revision();
    c.LookAlong(180.f);
    Check(!c.Active()&&c.Revision()==beforeLookRevision+1&&c.Pose().yaw==0.f,
          "look action releases a gesture and sets the camera heading");
    Check(c.Pose().distance==zoomed.distance&&c.Pose().pitch==zoomed.pitch&&c.ViewPose().yaw==beforeLook.yaw,
          "look action preserves the chosen zoom and pitch and leaves interpolation to Update");
    c.Update(.016f);
    Check(std::abs(std::remainder(c.ViewPose().yaw,360.f))<std::abs(std::remainder(beforeLook.yaw,360.f)),
          "look action eases toward the desired heading");
    c.Update(1);
    Check(c.DirectionTo(0,-100)==CameraDirection::Ahead,
          "look action puts the target heading in front of the camera");
    std::cout<<"PASS camera: taps, orbit, sensitivity, pinch, UI ownership, handoff, cancellation and limits\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
