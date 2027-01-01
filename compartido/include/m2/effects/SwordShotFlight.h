#pragma once
#include <m2/model/AttachmentPose.h>
#include <algorithm>
#include <cmath>
#include <deque>

namespace m2::effects {
struct HomingEffectProfile {
    float initialSpeed=2000.f, acceleration=3000.f, maxTurn=.104719755f;
    double maxAge=1.;
    float range=0.f;
    bool desktopIntegration=false;
    float homingDeadZoneSquared=0.f;
    bool accelerationFollowsHeading=false;
    float impactRadius=10.f;
    double trailLength=.15;
};
inline constexpr HomingEffectProfile DarkStrikeFlightProfile{3000.f,100.f,3.141592654f,4.,10000.f};
inline constexpr HomingEffectProfile SpiritStrikeFlightProfile{3000.f,100.f,3.141592654f,3.34,10000.f,true,.001f,true};
inline constexpr HomingEffectProfile DarkOrbFlightProfile{3000.f,100.f,3.141592654f,3.34,10000.f,true,.001f,true,50.f};
inline constexpr HomingEffectProfile PoisonCloudFlightProfile(unsigned grade){
    // PC clamps the homing quaternion to cos(3 degrees), a 6-degree vector turn.
    return {grade<2?2000.f:3000.f,9000.f,.104719755f,4.6,100000.f,true,.001f,true,10.f,.15};
}
inline constexpr HomingEffectProfile DispelFlightProfile(unsigned grade){
    return {grade==3?1500.f:1000.f,100.f,3.141592654f,3.,10000.f,true,.001f,true,10.f};
}

inline constexpr HomingEffectProfile LightningClawProfile{3000.f,0.f,0.f,3.34,10000.f,true};
inline constexpr HomingEffectProfile NinjaArrowFlightProfile{4000.f,0.f,3.141592654f,2500./4000.+1./60.,2500.f,true,0.f,true,20.f,.18};

// Presentation only. The server resolves the shot independently.
class SwordShotFlight {
public:
    using Position=std::array<float,3>;
    static constexpr double Step=1./60.;
    static constexpr double TrailLength=.15;
    void Start(Position hand,Position target,HomingEffectProfile profile={}){
        position_=hand;
        direction_=Unit(Minus(target,hand));
        launchDirection_=direction_;
        profile_=profile;
        speed_=profile.initialSpeed;
        distanceTraveled_=0.f;
        remainingRange_=profile.range;
        age_=0.;
        impacted_=false;
        trail_.clear();
        trail_.push_back(hand);
        flying_=Length(direction_)>0;
    }
    void Advance(double elapsed,Position target){
        Advance(elapsed,target,[](const SwordShotFlight&){});
    }
    template<class Observe>
    void Advance(double elapsed,Position target,Observe observe){
        if(!std::isfinite(elapsed))return;
        while(flying_&&age_+Step<=elapsed){
            if(age_>=profile_.maxAge){flying_=false;break;}
            if(profile_.desktopIntegration&&profile_.maxTurn==0.f&&profile_.acceleration==0.f){
                // Fixed velocity, live collision. Skip per-step steering and normalization.
                const auto previous=position_;
                const auto movement=Scaled(Scaled(direction_,speed_),float(Step));
                for(unsigned i=0;i<3;++i)position_[i]+=movement[i];
                // PC subtracts the step length before testing contact. Adding
                // distances instead can yield a spurious hit on the last step.
                remainingRange_-=std::sqrt(Dot(movement,movement));
                if(profile_.range>0.f&&remainingRange_<0.f){flying_=false;break;}
                if(SegmentDistanceSquared(position_,previous,target)<profile_.impactRadius*profile_.impactRadius){
                    Hit(position_);
                    break;
                }
            }else{
                const auto difference=Minus(target,position_);
                if(!profile_.desktopIntegration&&Length(difference)<=profile_.impactRadius){Hit(target);break;}
                const auto aim=Unit(difference);
                const auto headingDelta=Minus(direction_,aim);
                if(Dot(aim,aim)>0.f&&Dot(headingDelta,headingDelta)>=profile_.homingDeadZoneSquared)
                    direction_=Turn(direction_,aim,profile_.maxTurn);
                const float acceleration=profile_.acceleration*float(Step);
                if(profile_.desktopIntegration&&!profile_.accelerationFollowsHeading){
                    auto velocity=Scaled(direction_,speed_);
                    for(unsigned i=0;i<3;++i)velocity[i]+=launchDirection_[i]*acceleration;
                    speed_=Length(velocity);
                    direction_=Unit(velocity);
                }else speed_+=acceleration;
                const float distance=speed_*float(Step);
                distanceTraveled_+=distance;
                if(profile_.range>0.f&&distanceTraveled_>profile_.range){flying_=false;break;}
                const auto projection=std::clamp(Dot(difference,direction_),0.f,distance);
                const auto nearest=Minus(difference,Scaled(direction_,projection));
                if(Length(nearest)<=profile_.impactRadius){
                    if(profile_.desktopIntegration){
                        for(unsigned i=0;i<3;++i)position_[i]+=direction_[i]*distance;
                        Hit(position_);
                    }else Hit(target);
                    break;
                }
                for(unsigned i=0;i<3;++i)position_[i]+=direction_[i]*distance;
            }
            age_+=Step;
            trail_.push_back(position_);
            if(trail_.size()>1+unsigned(profile_.trailLength/Step+1e-6))trail_.pop_front();
            observe(*this);
        }
    }
    bool Flying()const{return flying_;}
    bool Impacted()const{return impacted_;}
    const std::deque<Position>& Trail()const{return trail_;}
    double Age()const{return age_;}
    const Position& Location()const{return position_;}
    m2::model::Matrix4 Transform()const{
        const auto y=Scaled(direction_,-1.f);
        // Local -Y points toward the target in the desktop projectile mesh.
        const auto up=std::abs(y[2])<.999f?Position{0,0,1}:Position{1,0,0};
        const auto x=Unit(Cross(y,up));
        const auto z=Cross(x,y);
        return {x[0],x[1],x[2],0, y[0],y[1],y[2],0, z[0],z[1],z[2],0,
                position_[0],position_[1],position_[2],1};
    }
private:
    Position position_{},direction_{},launchDirection_{};
    std::deque<Position> trail_;
    HomingEffectProfile profile_{};
    float speed_=0,distanceTraveled_=0,remainingRange_=0;
    double age_=0;
    bool flying_=false,impacted_=false;

    void Hit(Position target){position_=target;flying_=false;impacted_=true;}

    static Position Minus(Position a,Position b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
    static Position Scaled(Position v,float s){return {v[0]*s,v[1]*s,v[2]*s};}
    static float Length(Position v){return std::hypot(v[0],v[1],v[2]);}
    static float Dot(Position a,Position b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
    static Position Cross(Position a,Position b){
        return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
    }
    // Match EterLib/GrpMath.h, including the endpoints in world coordinates.
    static float SegmentDistanceSquared(Position a,Position b,Position target){
        const auto segment=Minus(b,a),delta=Minus(target,a);
        const float projection=Dot(delta,segment),length2=Dot(segment,segment);
        if(projection<=0.f)return Dot(delta,delta);
        if(projection>=length2){
            const auto end=Minus(target,b);
            return Dot(end,end);
        }
        const auto normal=Cross(delta,segment);
        return Dot(normal,normal)/length2;
    }
    static Position Unit(Position value){
        const float length=Length(value);
        return length>1e-5f&&std::isfinite(length)?Scaled(value,1.f/length):Position{};
    }
    static Position Turn(Position current,Position target,float maxTurn){
        const float dot=std::clamp(Dot(current,target),-1.f,1.f);
        if(dot>=std::cos(maxTurn))return target;
        auto axis=Unit(Minus(target,Scaled(current,dot)));
        if(Length(axis)==0.f){
            const auto reference=std::abs(current[2])<.999f?Position{0,0,1}:Position{1,0,0};
            axis=Unit(Cross(current,reference));
        }
        return Minus(Scaled(current,std::cos(maxTurn)),Scaled(axis,-std::sin(maxTurn)));
    }
};
}
