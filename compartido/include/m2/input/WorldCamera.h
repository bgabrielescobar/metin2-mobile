#pragma once
#include <array>
#include <cstdint>
#include <vector>
namespace m2::input {
struct TouchPoint {int id=0;float x=0,y=0;};
enum class TouchAction {Down,Up,Move,PointerDown,PointerUp,Cancel};
struct CameraPose {float distance=2200,yaw=6.088529f,pitch=46.68636f;};
enum class CameraDirection {Ahead,Behind,Left,Right};
struct CameraTouchResult {bool forwardSingle=false,cancelSingle=false,changed=false,finished=false;};
// Tap still belongs to the game. A drag cancels that tap before orbiting; a
// pinch consumes the complete sequence, including the last remaining finger.
class WorldCamera {
public:
    CameraTouchResult Touch(TouchAction,int changedId,const std::vector<TouchPoint>&,
                            float width,float height,float dragThreshold,bool cameraAllowed);
    void CancelGesture();
    void Reset();
    void SetInitialYaw(float yaw);
    void RecenterBehind(float heading);
    void LookAlong(float heading);
    void SetSensitivity(float multiplier);
    const CameraPose& Pose()const{return pose_;}
    const CameraPose& ViewPose()const{return view_;}
    float ViewBearing()const;
    CameraDirection DirectionTo(float dx,float dy)const;
    void Update(float deltaSeconds);
    float ResolveObstruction(float safeFraction,float deltaSeconds);
    std::array<float,3> EyeOffset()const;
    bool Active()const{return mode_==Mode::Drag||mode_==Mode::Pinch||mode_==Mode::Blocked;}
    std::uint32_t Revision()const{return revision_;}
    std::uint32_t Drags()const{return drags_;}
    std::uint32_t Pinches()const{return pinches_;}
private:
    enum class Mode {Idle,Pending,Ui,Drag,Pinch,Blocked};
    Mode mode_=Mode::Idle;
    CameraPose pose_,view_;
    float obstruction_=1.f;
    float sensitivity_=1.f;
    int first_=-1,second_=-1;
    float downX_=0,downY_=0,lastX_=0,lastY_=0,lastSpan_=0;
    std::uint32_t revision_=0,drags_=0,pinches_=0;
    void Orbit(float dx,float dy,float shortSide);
    void Pinch(const TouchPoint&,const TouchPoint&,float shortSide,float threshold);
};
}
