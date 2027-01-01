#pragma once
#include <m2/effects/SwordShotFlight.h>

namespace m2::effects {
inline constexpr HomingEffectProfile ShamanProjectileFlightProfile{2000.f,100.f,3.141592654f,2.5,5000.f,true};

// Carry the attachment basis along each shortest-arc homing turn.
class ProjectileAttachmentFrame {
    using Vec=SwordShotFlight::Position;
    Vec forward_{0,-1,0};
    Vec right_,up_;
    static Vec Cross(Vec a,Vec b){
        return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
    }
public:
    ProjectileAttachmentFrame(Vec right,Vec up):right_(right),up_(up){}
    m2::model::Matrix4 Update(const SwordShotFlight& flight){
        const auto transform=flight.Transform();
        const Vec direction{-transform[4],-transform[5],-transform[6]};
        const auto axis=Cross(forward_,direction);
        const float cosine=std::clamp(forward_[0]*direction[0]+forward_[1]*direction[1]+forward_[2]*direction[2],-1.f,1.f);
        const auto turn=[&](Vec v){
            if(cosine<-.999999f){
                // Pick an axis perpendicular to the previous heading in the antiparallel case.
                const auto u=forward_[0]*forward_[0]+forward_[1]*forward_[1]>.000001f?
                    Vec{-forward_[1],forward_[0],0}:Vec{1,0,0};
                const float dot=2.f*(v[0]*u[0]+v[1]*u[1]+v[2]*u[2])/(u[0]*u[0]+u[1]*u[1]+u[2]*u[2]);
                return Vec{dot*u[0]-v[0],dot*u[1]-v[1],dot*u[2]-v[2]};
            }
            const auto cross=Cross(axis,v), second=Cross(axis,cross);
            for(unsigned i=0;i<3;++i)v[i]+=cross[i]+second[i]/(1.f+cosine);
            return v;
        };
        right_=turn(right_);
        up_=turn(up_);
        forward_=direction;
        return {right_[0],right_[1],right_[2],0, -forward_[0],-forward_[1],-forward_[2],0,
                up_[0],up_[1],up_[2],0, flight.Location()[0],flight.Location()[1],flight.Location()[2],1};
    }
};

// The MSF uses a multi-line attachment with roll 270, distance 5, and
// an additional rotation of one degree per second around local Y.
class ShamanProjectileAttachment {
    ProjectileAttachmentFrame frame_{{0,0,1},{-1,0,0}};
public:
    m2::model::Matrix4 Update(const SwordShotFlight& flight){
        const auto basis=frame_.Update(flight);
        auto matrix=basis;
        const float angle=float(flight.Age())*.01745329252f;
        const float c=std::cos(angle),s=std::sin(angle);
        for(unsigned i=0;i<3;++i){
            matrix[i]=basis[i]*c-basis[8+i]*s;
            matrix[8+i]=basis[i]*s+basis[8+i]*c;
            matrix[12+i]+=matrix[i]*5.f;
        }
        return matrix;
    }
};
}
