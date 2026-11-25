#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace m2::input {
enum class SwordStyle { OneHand, TwoHand };
inline constexpr int BasicMeleeAttackIntervalMs(int attackSpeed){
    return 100000/std::clamp(attackSpeed,50,200);
}
inline constexpr double FreeSwordReach(SwordStyle style){
    return style==SwordStyle::TwoHand?265.:240.;
}
struct SwordStrike {double duration,impact,preInput,directInput,inputLimit;};
// Original warrior/warrior_w onehand_sword combo type 0 (14,15,16,17).
// The fourth hit is MotionEventType 4, rather than its empty HitData00.
inline constexpr std::array<SwordStrike,4> WarriorSwordCombo{{
    {1.0,.192308,.167094,.533333,.602564},
    {.933333,.215385,.100513,.543248,.636581},
    {1.066667,.180513,.084786,.418462,.664615},
    {1.266667,.659316,1.057692,1.057692,.730769}
}};
inline constexpr auto WarriorSwordComboFemale=[](){auto t=WarriorSwordCombo;t[2].duration=1.166667;return t;}();
// Both warriors register the same timing for twohand_sword/combo_01..04.
inline constexpr std::array<SwordStrike,4> WarriorTwoHandCombo{{
    {1.666667,.474359,.307692,.931624,1.068376},
    {1.5,.423077,.323077,.846154,.923077},
    {1.333333,.509402,.283761,.878632,.998291},
    {1.6,.652308,1.530257,1.530257,1.530257}
}};
// Both Sura races and doctrines register these onehand_sword motions.
inline constexpr std::array<SwordStrike,7> SuraSwordMotions{{
    {1.0,.238462,.401709,.666667,1.072650},
    {1.0,.212821,.304274,.541026,.746154},
    {1.166667,.233333,.179487,.478633,.655128},
    {1.166667,.545641,1.266667,1.266667,1.266667},
    {1.0,.194647,.160584,.574209,.700730},
    {1.166667,.207218,.139092,.615977,.769262},
    {1.166667,.451338,1.166667,1.166667,1.166667}
}};
inline constexpr std::array<SwordStrike,4> SuraSwordCombo{{
    SuraSwordMotions[0],SuraSwordMotions[1],SuraSwordMotions[2],SuraSwordMotions[3]
}};
inline constexpr auto SuraSwordComboFemale=[](){auto t=SuraSwordCombo;t[2].duration=1.0;return t;}();
inline constexpr bool IsSuraSwordRace(unsigned race){return race==2||race==6;}
// Assassin/assassin_w onehand_sword: seven registered PC motions, base combo 1..4.
// combo_04 delivers its hit through MotionEventType 4 at .434359 seconds.
inline constexpr std::array<SwordStrike,7> NinjaSwordMotions{{
    {1.0,.224359,.215385,.592308,.969231},
    {1.0,.232479,.229744,.508718,.834188},
    {1.133333,.296410,.238291,.488205,.851453},
    {1.266667,.434359,1.266667,1.266667,1.266667},
    {1.1,.272993,.235523,.586131,.786861},
    {1.333333,.295215,.259530,.862936,.707218},
    {1.266667,.468451,1.266667,1.266667,1.266667}
}};
inline constexpr std::array<SwordStrike,4> NinjaSwordCombo{{
    NinjaSwordMotions[0],NinjaSwordMotions[1],NinjaSwordMotions[2],NinjaSwordMotions[3]
}};
// The male GR2 clip is longer than its MSA MotionDuration, as in the PC asset.
inline constexpr auto NinjaSwordComboMale=[](){auto t=NinjaSwordCombo;t[2].duration=1.166667;return t;}();
inline constexpr bool IsNinjaSwordRace(unsigned race){return race==1||race==5;}
inline constexpr bool SupportsSwordCombo(unsigned race,SwordStyle style){
    return race==0||race==4||((IsSuraSwordRace(race)||IsNinjaSwordRace(race))&&style==SwordStyle::OneHand);
}
inline constexpr const std::array<SwordStrike,4>& SwordComboForRace(unsigned race,SwordStyle style=SwordStyle::OneHand){
    if(IsSuraSwordRace(race))return race==6?SuraSwordComboFemale:SuraSwordCombo;
    if(IsNinjaSwordRace(race))return race==5?NinjaSwordComboMale:NinjaSwordCombo;
    if(style==SwordStyle::TwoHand)return WarriorTwoHandCombo;
    return race==4?WarriorSwordComboFemale:WarriorSwordCombo;
}
// Ground-plane accumulation from combo_01..04.msa, identical for both races.
// PC stores forward along negative Y. The second component here is forward distance.
inline constexpr std::array<std::array<float,2>,4> SwordAdvance(SwordStyle style,unsigned race=0){
    if(IsSuraSwordRace(race))return {{{0,126.02f},{0,80.07f},{0,133.56f},{0,115.82f}}};
    if(IsNinjaSwordRace(race))return {{{0,113.80f},{0,51.48f},{0,129.35f},{0,117.30f}}};
    if(style==SwordStyle::TwoHand)return {{{0,139.49f},{-12.75f,106.62f},{0,155.03f},{0,139.85f}}};
    return {{{0,131.76f},{0,85.25f},{0,143.01f},{-12.89f,105.52f}}};
}
class SwordCombo {
public:
    enum class Event {None,Impact,Next,Finished};
    bool Start(std::uint32_t victim,double now,unsigned race=0,SwordStyle style=SwordStyle::OneHand){
        if(active_||!std::isfinite(now)||now<0||!SupportsSwordCombo(race,style))return false;
        active_=true;victim_=victim;step_=0;race_=race;style_=style;started_=now;queued_=hit_=false;return true;
    }
    bool Queue(double now,double earlyBuffer=0){
        if(!active_||queued_||step_==3||!std::isfinite(now)||now<started_)return false;
        const auto elapsed=now-started_;const auto& t=SwordComboForRace(race_,style_)[step_];
        // Keep input within this swing and let Tick advance at the original
        // direct-input time, even when a quick second tap arrives early.
        const double first=std::max(.035,t.preInput-earlyBuffer);
        if(elapsed<first||elapsed>t.inputLimit)return false;
        queued_=true;return true;
    }
    Event Tick(double now,bool eligible,bool held=false){
        if(!active_)return Event::None;
        if(!eligible||!std::isfinite(now)||now<started_){Cancel();return Event::Finished;}
        const auto elapsed=now-started_;const auto& t=SwordComboForRace(race_,style_)[step_];
        if(elapsed>=t.duration){Cancel();return Event::Finished;}
        if(!hit_&&elapsed>=t.impact){
            hit_=true;if(elapsed>t.impact+.2){Cancel();return Event::Finished;}return Event::Impact;
        }
        const bool heldInWindow=held&&step_<3&&elapsed<=t.inputLimit+.03;
        if((queued_||heldInWindow)&&hit_&&elapsed>=t.directInput){
            ++step_;started_=now;queued_=hit_=false;return Event::Next;
        }
        return Event::None;
    }
    void Cancel(){active_=queued_=hit_=false;victim_=0;step_=0;}
    bool Active()const{return active_;}
    bool Buffered()const{return queued_;}
    unsigned Step()const{return step_;}
    double Elapsed(double now)const{return now-started_;}
    std::uint32_t Victim()const{return victim_;}
private:
    bool active_=false,queued_=false,hit_=false;unsigned step_=0,race_=0;
    SwordStyle style_=SwordStyle::OneHand;
    std::uint32_t victim_=0;double started_=0;
};
}
