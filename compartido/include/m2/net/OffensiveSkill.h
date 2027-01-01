#pragma once
#include <m2/net/Skills.h>
#include <array>
#include <algorithm>
#include <cmath>
#include <vector>
#include <cstdint>
namespace m2::net {
// Original palbang Event02: stationary spherical hit process. The original
// weapon sweep is not implemented; the circular event is bounded separately.
inline constexpr unsigned SpinSkillId=2,SpinGroup=1,SpinMaxVictims=12;
inline constexpr float SpinRadius=200.f;
inline constexpr double SpinImpact=.992701,SpinWindow=.200000,SpinDuration=2.;
inline constexpr const char* SpinName="Giro de espada";
inline constexpr const char* SpinClip="palbang";
inline unsigned SpinMana(unsigned level){return level<=40?50+130*SkillPower[level]/100:0;}
inline unsigned OffensiveCooldownDuration(int speed,unsigned baseMs){
    if(speed<=0||speed>1000)return 0;
    return speed<100?baseMs*unsigned(200-speed)/100u:baseMs*100u/unsigned(speed);
}
inline unsigned SpinCooldown(int speed){return OffensiveCooldownDuration(speed,15000);}
struct OffensiveHitArea {
    double impact,window;
    float radius,forward;
    constexpr bool Active(double seconds)const{return window>0&&seconds>=impact&&seconds<=End();}
    constexpr double End()const{return impact+window;}
};
enum class OffensiveDelivery { TypedHit,SelfArea,TargetArea,Projectile,SelectedHit,Charge };
struct OffensiveRule {
    unsigned id,motionIndex,group,maxVictims,manaBase,manaScale,recoveryMs;
    const char* name;
    const char* clip;
    double duration;
    float minimumRange,castRange;
    std::array<OffensiveHitArea,3> areas;
    unsigned cooldownMs=15000;
    OffensiveDelivery delivery=OffensiveDelivery::TypedHit;
    unsigned job=0;
    bool arrows=false;
    constexpr double FirstImpact()const{return areas.front().impact;}
    constexpr double LastImpactEnd()const{
        double end=0;
        for(const auto& area:areas)if(area.End()>end)end=area.End();
        return end;
    }
};
inline constexpr unsigned PulseSkillId=16,StrikeSkillId=17,StompSkillId=18,SwordShotSkillId=20;
inline constexpr double StompImpact=1.240876;
inline constexpr double SwordShotRelease=.677859;
inline constexpr double DarkStrikeRelease=.738462,DarkStrikeDuration=1.466667;
inline constexpr unsigned DragonShotSkillId=92,DragonRoarSkillId=93;
inline constexpr double DragonShotRelease=1.069343;
inline constexpr unsigned DragonShotAreaLimit=5;
inline constexpr double FlyingTalismanDuration=1.5;
inline constexpr std::array<double,SkillMotionGrades> FlyingTalismanRelease{1.098540,1.098540,1.098540,1.094891};
inline constexpr double LightningShotDuration=1.5;
inline constexpr std::array<double,SkillMotionGrades> LightningShotRelease{1.076642,1.076642,1.076642,1.069343};
inline constexpr double FireArrowRelease=1.318735,FireArrowDuration=2.;
inline constexpr unsigned AmbushSkillId=31,QuickAttackSkillId=32,RollingDaggerSkillId=33,PoisonCloudSkillId=35,FireArrowSkillId=48,FingerStrikeSkillId=61,
    DarkStrikeSkillId=76,FlyingTalismanSkillId=91,LightningShotSkillId=106,LightningCallSkillId=107,LightningClawSkillId=108;
inline constexpr double LightningClawRelease=1.087591;
inline constexpr double LightningCallStart(unsigned grade){return grade?.321979:.326034;}
inline constexpr unsigned FlameStrikeSkillId=77,SpiritStrikeSkillId=80,DarkOrbSkillId=81;
inline constexpr unsigned DragonSwirlSkillId=62;
inline constexpr unsigned DispelSkillId=66;
inline constexpr unsigned RepeatedShotSkillId=46,ArrowShowerSkillId=47,PoisonArrowSkillId=50;
inline constexpr double PoisonArrowRelease(unsigned race,unsigned grade){
    constexpr double times[2][4]={{1.372263,1.304136,1.411192,1.304136},
                                  {1.236010,1.240876,1.318735,1.279805}};
    return times[race==5][grade];
}
inline constexpr double ArrowShowerRelease=1.45;
inline constexpr unsigned ArrowShowerLimit=8;
inline constexpr unsigned ArrowShowerCount(unsigned level){
    return level&&level<SkillPower.size()?std::min(ArrowShowerLimit,2u+6u*SkillPower[level]/100u):0u;
}
inline bool InArrowShowerFan(double aimX,double aimY,double dx,double dy){
    const double distance=std::hypot(dx,dy);
    if(!distance||(!aimX&&!aimY))return false;
    const auto halfAngle=(40.-.02*std::min(1000.,distance))*3.141592653589793/180.;
    return dx*aimX+dy*aimY>=distance*std::hypot(aimX,aimY)*std::cos(halfAngle);
}
inline constexpr double RepeatedShotLoopStart=1.250608,RepeatedShotLoopEnd=1.425791;
inline constexpr double RepeatedShotRelease=1.377129;
inline constexpr double RepeatedShotSpan=RepeatedShotLoopEnd-RepeatedShotLoopStart;
inline constexpr double RepeatedShotExtension(unsigned count){return count?(count-1)*RepeatedShotSpan:0.;}
struct RepeatedShotFrame {
    double clipTime;
    unsigned pass;
};
inline RepeatedShotFrame SampleRepeatedShot(double elapsed,unsigned motionCount){
    const unsigned count=motionCount?motionCount:7;
    if(elapsed<RepeatedShotLoopEnd)return {elapsed,0};
    constexpr double span=RepeatedShotLoopEnd-RepeatedShotLoopStart;
    const auto repeats=std::min(double(count-1),1.+std::floor((elapsed-RepeatedShotLoopEnd)/span));
    return {elapsed-repeats*span,unsigned(repeats)};
}
// PC assassin skill registrations available for playback on observed actors.
struct NinjaCastMotion {
    unsigned skill, index;
    const char* clip;
    const char* sound;
    double duration;
};
inline constexpr std::array<NinjaCastMotion,6> NinjaCastMotions{{
    {QuickAttackSkillId,2,"gungsin","gungsin",1.5}, {RollingDaggerSkillId,3,"charyun","charyun",1.4},
    {PoisonCloudSkillId,5,"sangong","sangong",1.5}, {RepeatedShotSkillId,16,"gwangyeok","yeonsa",2.},
    {ArrowShowerSkillId,17,"gwangyeok","gwangyeok",2.}, {PoisonArrowSkillId,20,"dokgigung","dokgigung",2.}
}};
inline const NinjaCastMotion* NinjaCastForSkill(unsigned skill){
    for(const auto& cast:NinjaCastMotions)if(cast.skill==skill)return &cast;
    return nullptr;
}
inline constexpr unsigned AmbushMaxVictims=6;
inline constexpr double AmbushImpact=.428224,AmbushHitWindow=.200000,AmbushDuration=1.333333;
inline double OffensiveApproachDistance(double targetRange){return std::clamp(targetRange-15.,1.,175.);}
inline constexpr double DispelRelease=1.189744,DispelDuration=2.;
inline constexpr double DragonSwirlDuration=1.333333;
inline constexpr std::array<double,SkillMotionGrades> DragonSwirlImpact{.506083,.519059,.541768,.541768};
inline constexpr std::array<unsigned,8> BlackMagicSkills{DarkStrikeSkillId,FlameStrikeSkillId,FlameSpiritSkillId,
    DarkProtectionSkillId,SpiritStrikeSkillId,DarkOrbSkillId,DarkSummonSkillId,DarkAuraSkillId};
inline constexpr double FlameStrikeImpact=.693431,SpiritStrikeRelease=.738462,DarkOrbRelease=1.389744;
// Both Sura models use the same four special attack events in swaeryeong*.msa.
// The PC client scans the sphere, and server skill_proto (61) allows four hits.
inline constexpr unsigned FingerStrikeMaxVictims=4;
inline constexpr double FingerStrikeDuration=1.533333,FingerStrikeHitWindow=.200000;
inline constexpr std::array<double,SkillMotionGrades> FingerStrikeImpact{
    .570803,.544688,.522303,.522303};
using SkillContactPoint = std::array<double,3>;
inline constexpr SkillContactPoint FingerStrikeCenter{0.,-90.,120.};
inline constexpr double FingerStrikeRadius=130.;
inline constexpr SkillContactPoint AmbushCenter(unsigned grade){return {0.,grade? -50.:-90.,100.};}

inline SkillContactPoint SkillSphereCenter(const SkillContactPoint& origin,float heading,const SkillContactPoint& offset){
    const double radians=heading*3.141592653589793/180.;
    const double c=std::cos(radians),s=std::sin(radians);
    return {origin[0]+offset[0]*c-offset[1]*s,origin[1]-offset[0]*s-offset[1]*c,origin[2]+offset[2]};
}
inline bool FingerStrikeTouches(const SkillContactPoint& impact,const SkillContactPoint& previous,
                                const SkillContactPoint& current,double defenseRadius,double attackRadius=FingerStrikeRadius){
    double segmentSquared=0.,projection=0.;
    for(unsigned i=0;i<3;++i){
        const auto step=current[i]-previous[i];
        segmentSquared+=step*step;
        projection+=(impact[i]-previous[i])*step;
    }
    const double t=segmentSquared>0.?std::clamp(projection/segmentSquared,0.,1.):0.;
    double distanceSquared=0.;
    for(unsigned i=0;i<3;++i){
        const auto d=previous[i]+(current[i]-previous[i])*t-impact[i];
        distanceSquared+=d*d;
    }
    const double radius=attackRadius+defenseRadius;
    return distanceSquared<=radius*radius;
}
inline constexpr unsigned ThreeWayCut=1,WarriorCharge=5;
inline constexpr std::array<OffensiveRule,28> OffensiveRules{{
    {WarriorCharge,5,1,4,60,120,800,"Rociada","tanhwan",.8,0,170,{},12000,OffensiveDelivery::Charge},
    {ThreeWayCut,1,1,6,40,100,1334,"Corte de tres maneras","samyeon",1.333333,0,200,
     {{{.162206,.2,120,200},{.434712,.2,120,200},{.849959,.2,170,200}}},12000},
    {SpinSkillId,2,SpinGroup,SpinMaxVictims,50,130,2000,SpinName,SpinClip,SpinDuration,0,SpinRadius,
     {{{SpinImpact,SpinWindow,SpinRadius,0}}}},
    {PulseSkillId,16,2,4,60,120,1667,"Pulso espiritual","gigongcham",1.666667,125,350,
     {{{.973236,.2,150,250}}}},
    {StrikeSkillId,17,2,8,60,150,2000,"Golpe","gyeoksan",2.,65,650,
     {{{.997567,.2,120,170},{1.046229,.2,115,380},{1.090024,.2,110,580}}}},
    {StompSkillId,18,2,10,50,140,2000,"Tocón","daejin",2.,0,0,
     {{{StompImpact,.3,0,0}}},25000,OffensiveDelivery::SelfArea},
    {SwordShotSkillId,20,2,1,40,120,1400,"Golpe de espada","geompung",1.4,0,1200,
     {{{SwordShotRelease,.25,0,0}}},20000,OffensiveDelivery::Projectile},
    {AmbushSkillId,1,1,AmbushMaxVictims,40,160,1334,"Emboscada",nullptr,AmbushDuration,0,170,
     {{{AmbushImpact,AmbushHitWindow,0,0}}},15000,OffensiveDelivery::SelectedHit,1},
    {RollingDaggerSkillId,3,1,12,50,140,1400,"Daga rodante",nullptr,1.4,0,0,
     {{{.3,.2,70,50},{.6,.2,70,150},{.9,.2,70,250}}},25000,OffensiveDelivery::SelectedHit,1},
    {QuickAttackSkillId,2,1,6,40,160,1500,"Ataque rápido",nullptr,1.5,0,800,
     {{{.542308,.2,100,190}}},20000,OffensiveDelivery::SelectedHit,1},
    {PoisonCloudSkillId,5,1,0,40,130,1500,"Nube tóxica",nullptr,1.5,0,800,
     {{{.638686,1.5-.638686,0,0}}},25000,OffensiveDelivery::Projectile,1},
    {RepeatedShotSkillId,16,2,1,40,130,2000,"Disparo repetido",nullptr,2.,0,2500,
     {{{RepeatedShotRelease,RepeatedShotSpan,0,0}}},15000,OffensiveDelivery::Projectile,1,true},
    {ArrowShowerSkillId,17,2,ArrowShowerLimit,30,130,2000,"Lluvia de flechas",nullptr,2.,0,2500,
     {{{ArrowShowerRelease,.25,0,0}}},18000,OffensiveDelivery::Projectile,1,true},
    {PoisonArrowSkillId,20,2,1,40,160,2000,"Flecha venenosa",nullptr,2.,0,2500,
     {{{PoisonArrowRelease(1,0),.25,0,0}}},25000,OffensiveDelivery::Projectile,1,true},
    {FireArrowSkillId,18,2,1,50,130,2000,"Flecha de fuego",nullptr,FireArrowDuration,0,2500,
     {{{FireArrowRelease,FireArrowDuration-FireArrowRelease,0,0}}},25000,OffensiveDelivery::Projectile,1,true},
    {FingerStrikeSkillId,1,1,FingerStrikeMaxVictims,30,140,1534,"Golpe de dedo",nullptr,FingerStrikeDuration,0,170,
     {{{FingerStrikeImpact[0],FingerStrikeHitWindow,0,0}}},10000,OffensiveDelivery::SelectedHit,2},
    {DragonSwirlSkillId,2,1,12,50,150,1334,"Remolino de Dragón",nullptr,DragonSwirlDuration,0,0,
     {{{DragonSwirlImpact[0],.2,0,0}}},15000,OffensiveDelivery::SelfArea,2},
    {DispelSkillId,6,1,5,30,120,2000,"Anular magia",nullptr,DispelDuration,0,1800,
     {{{DispelRelease,DispelDuration-DispelRelease,0,0}}},12000,OffensiveDelivery::Projectile,2},
    {DarkStrikeSkillId,16,2,1,30,140,1467,"Golpe oscuro",nullptr,DarkStrikeDuration,0,1500,
     {{{DarkStrikeRelease,.52,0,0}}},7000,OffensiveDelivery::Projectile,2},
    {DragonRoarSkillId,3,1,15,50,160,1667,"Rugido del Dragón",nullptr,1.666667,0,0,
     {{{.563666,.2,0,0},{1.528792,.2,0,0}}},20000,OffensiveDelivery::SelfArea,3},
    {DragonShotSkillId,2,1,10,50,160,1500,"Disparo del Dragón",nullptr,1.5,0,0,
     {{{1.193431,.2,200,200},{1.445256,.2,200,600}}},8000,OffensiveDelivery::SelectedHit,3},
    {FlyingTalismanSkillId,1,1,1,30,160,1500,"Talismán volador",nullptr,FlyingTalismanDuration,0,1800,
     {{{FlyingTalismanRelease[0],FlyingTalismanDuration-FlyingTalismanRelease[0],0,0}}},7000,OffensiveDelivery::Projectile,3},
    {LightningClawSkillId,18,2,7,40,180,1500,"Garra del relámpago",nullptr,1.5,0,2500,
     {{{LightningClawRelease,1.5-LightningClawRelease,0,0}}},10000,OffensiveDelivery::Projectile,3},
    {LightningCallSkillId,17,2,15,50,150,1667,"Llamada del relámpago",nullptr,1.666667,0,1500,
     {{{LightningCallStart(0),.2,400,0}}},15000,OffensiveDelivery::TargetArea,3},
    {LightningShotSkillId,16,2,1,30,150,1500,"Tiro relámpago",nullptr,LightningShotDuration,0,1800,
     {{{LightningShotRelease[0],LightningShotDuration-LightningShotRelease[0],0,0}}},7000,OffensiveDelivery::Projectile,3},
    {FlameStrikeSkillId,17,2,15,60,140,1500,"Golpe de Llama",nullptr,1.5,0,0,
     {{{FlameStrikeImpact,.3,0,0}}},12000,OffensiveDelivery::SelfArea,2},
    {SpiritStrikeSkillId,20,2,9,40,120,1467,"Golpe espiritual",nullptr,DarkStrikeDuration,0,1200,
     {{{SpiritStrikeRelease,DarkStrikeDuration-SpiritStrikeRelease,0,0}}},12000,OffensiveDelivery::Projectile,2},
    {DarkOrbSkillId,21,2,9,80,220,2000,"Orbe oscuro",nullptr,2.,0,1500,
     {{{DarkOrbRelease,2.-DarkOrbRelease,0,0}}},24000,OffensiveDelivery::Projectile,2}
}};
inline const OffensiveRule* OffensiveSkillRule(unsigned id){
    for(const auto& rule:OffensiveRules)if(rule.id==id)return &rule;
    return nullptr;
}
inline constexpr bool OffensiveRequiresWeapon(const OffensiveRule& rule){
    return rule.delivery!=OffensiveDelivery::SelfArea&&rule.id!=DispelSkillId&&rule.id!=PoisonCloudSkillId;
}
inline constexpr bool AimsAtCast(unsigned id){return id==LightningClawSkillId||id==LightningCallSkillId||id==DispelSkillId||id==PoisonCloudSkillId||id==RepeatedShotSkillId;}
inline constexpr double OffensiveFirstImpact(const OffensiveRule& rule,unsigned grade,unsigned race=0){
    if(rule.id==PoisonArrowSkillId)return PoisonArrowRelease(race,grade);
    if(rule.id==PoisonCloudSkillId){
        constexpr std::array<double,4> release{.638686,.554745,.562044,.562044};
        return grade==0&&race==5?.656934:release[grade];
    }
    if(rule.id==ThreeWayCut&&grade)return .139497;
    if(rule.id==DragonRoarSkillId&&grade)return .567721;
    if(rule.id==DragonSwirlSkillId)return DragonSwirlImpact[grade];
    if(rule.id==FlyingTalismanSkillId)return FlyingTalismanRelease[grade];
    if(rule.id==LightningCallSkillId)return LightningCallStart(grade);
    if(rule.id==LightningShotSkillId)return LightningShotRelease[grade];
    return rule.id==FingerStrikeSkillId?FingerStrikeImpact[grade]:rule.FirstImpact();
}
inline constexpr double OffensiveLastImpactEnd(const OffensiveRule& rule,unsigned grade,unsigned race=0){
    if(rule.id==PoisonArrowSkillId)return PoisonArrowRelease(race,grade)+rule.areas.front().window;
    if(rule.id==LightningCallSkillId)return LightningCallStart(grade)+rule.areas.front().window;
    if(rule.id==DragonRoarSkillId&&grade)return .567721+.2;
    if(rule.id==DragonSwirlSkillId)return DragonSwirlImpact[grade]+.2;
    return rule.id==FingerStrikeSkillId?FingerStrikeImpact[grade]+FingerStrikeHitWindow:rule.LastImpactEnd();
}
inline constexpr unsigned OffensiveMotionIndex(const OffensiveRule& rule,unsigned grade){
    return rule.motionIndex+grade*SkillMotionGradeGap;
}
inline const OffensiveRule* OffensiveSkillForMotion(unsigned job,unsigned index){
    if(index>=SkillMotionGradeGap*SkillMotionGrades)return nullptr;
    for(const auto& rule:OffensiveRules)
        if(rule.job==job&&rule.motionIndex==index%SkillMotionGradeGap)return &rule;
    return nullptr;
}
inline unsigned OffensiveMana(const OffensiveRule& rule,unsigned level){
    return level<=40?rule.manaBase+rule.manaScale*SkillPower[level]/100:0;
}
struct RemoteFlyTarget {
    std::uint32_t target=0,targetGeneration=0;
    std::int32_t x=0,y=0;
    bool valid=false;
};
struct GameOffensiveSkill {
    std::vector<RemoteFlyTarget> fan{};
    unsigned id=0;
    bool active=false,manaObserved=false,windowClosed=false;
    unsigned castsQueued=0,castsSent=0,motionsSent=0,hitsQueued=0,hitsSent=0;
    unsigned shotsQueued=0,shotsSent=0,motionCount=0;
    std::int32_t shotAimX=0,shotAimY=0;
    std::uint32_t shotTarget=0,shotTargetGeneration=0;
    unsigned damageEvents=0,positiveDamageEvents=0,cancellations=0,latestVictims=0;
    unsigned lastDamageFlags=0,revision=0;
};
}
