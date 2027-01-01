#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace m2::input {
enum class SwordStyle { OneHand, TwoHand, DualHand, MountedOne, MountedTwo, MountedDual, MountedBell, MountedFan };
inline constexpr bool MountedStyle(SwordStyle s){return s>=SwordStyle::MountedOne&&s<=SwordStyle::MountedFan;}
inline constexpr unsigned ComboLength(SwordStyle s){return MountedStyle(s)?3u:4u;}
inline constexpr int BasicMeleeAttackIntervalMs(int attackSpeed){
    return 100000/std::clamp(attackSpeed,50,200);
}
inline constexpr double FreeSwordReach(SwordStyle style){
    return style==SwordStyle::TwoHand?265.:240.;
}
struct SwordStrike {double duration,impact,preInput,directInput,inputLimit,contactEnd=0;};
// Mounted GR2 length and MSA input/contact windows. Last slot unused.
inline constexpr std::array<SwordStrike,4> RidingOne0{{
    {1.5000001, 0.4781020, 0.4270070, 0.7773720, 0.9124090, 0.6532850},
    {1.1000000, 0.2007300, 0.1766420, 0.5299270, 0.6476890, 0.3345500},
    {1.2000000, 0.1927010, 0.1605840, 0.5109490, 0.6598540, 0.3532850},
    {}
}};
inline constexpr std::array<SwordStrike,4> RidingTwo0{{
    {1.5000001, 0.4416060, 0.3941610, 0.7007300, 0.8394160, 0.6459850},
    {1.1000000, 0.1846720, 0.1445260, 0.5138690, 0.5000000, 0.4014600},
    {1.2000000, 0.2014600, 0.1664230, 0.5343070, 0.6481750, 0.3766420},
    {}
}};
inline constexpr std::array<SwordStrike,4> RidingOne1{{
    {1.5000001, 0.4087590, 0.4306570, 0.7919710, 0.9744530, 0.6605840},
    {1.1000000, 0.2034060, 0.3000000, 0.4000000, 0.5000000, 0.3345500},
    {1.2000000, 0.1810220, 0.1401460, 0.4992700, 0.6540150, 0.3532850},
    {}
}};
inline constexpr std::array<SwordStrike,4> RidingDual1{{
    {1.0000000, 0.3211680, 0.2992700, 0.6763990, 0.7785890, 0.5766420},
    {0.7333333, 0.1641520, 0.1391730, 0.5566910, 0.6102190, 0.3782640},
    {0.8000001, 0.1343070, 0.1265210, 0.5236010, 0.5897810, 0.3990270},
    {}
}};
inline constexpr std::array<SwordStrike,4> RidingOne2{{
    {1.5000001, 0.4708030, 0.3467150, 0.7919710, 0.9343070, 0.6496350},
    {1.1000000, 0.1927010, 0.1846720, 0.4790750, 0.5727490, 0.3532850},
    {1.2000000, 0.1693430, 0.1518250, 0.4905110, 0.5839420, 0.3649640},
    {}
}};
inline constexpr std::array<SwordStrike,4> RidingBell3{{
    {1.5000001, 0.4708030, 0.3828060, 0.7299270, 0.8856450, 0.7007300},
    {1.1000000, 0.1659370, 0.1364960, 0.4309000, 0.5727490, 0.3184910},
    {1.2000000, 0.1897810, 0.1583940, 0.4399840, 0.5556370, 0.4145990},
    {}
}};
inline constexpr std::array<SwordStrike,4> RidingFan3{{
    {1.5000001, 0.4087590, 0.3868610, 0.9817520, 1.1240880, 0.6605840},
    {1.1000000, 0.2034060, 0.2530410, 0.6788320, 0.7664230, 0.3345500},
    {1.2000000, 0.1810220, 0.3000000, 0.7749390, 0.8969990, 0.3532850},
    {}
}};
inline constexpr std::array<SwordStrike,4> RidingOne4{{
    {1.1666667, 0.4781020, 0.4270070, 0.7773720, 0.9124090, 0.6532850},
    {1.1666667, 0.2007300, 0.1766420, 0.5299270, 0.6476890, 0.3345500},
    {1.2666668, 0.1927010, 0.1605840, 0.5109490, 0.6598540, 0.3532850},
    {}
}};
inline constexpr std::array<SwordStrike,4> RidingTwo4{{
    {1.1666667, 0.4781020, 0.4270070, 0.7773720, 0.9124090, 0.6532850},
    {1.1666667, 0.2007300, 0.1766420, 0.5299270, 0.6476890, 0.3345500},
    {1.2666668, 0.1927010, 0.1605840, 0.5109490, 0.6598540, 0.3532850},
    {}
}};
inline constexpr std::array<SwordStrike,4> RidingOne5{{
    {1.2666668, 0.4087590, 0.4306570, 0.7919710, 0.9744530, 0.6605840},
    {1.1000000, 0.2034060, 0.3000000, 0.4000000, 0.5000000, 0.3345500},
    {1.2666668, 0.1810220, 0.1401460, 0.4992700, 0.6540150, 0.3532850},
    {}
}};
inline constexpr std::array<SwordStrike,4> RidingDual5{{
    {1.3333334, 0.3211680, 0.2992700, 0.6763990, 0.7785890, 0.5766420},
    {1.1666667, 0.1641520, 0.1391730, 0.5566910, 0.6102190, 0.3782640},
    {1.1666667, 0.1343070, 0.1265210, 0.5236010, 0.5897810, 0.3990270},
    {}
}};
inline constexpr std::array<SwordStrike,4> RidingOne6{{
    {1.5000001, 0.4708030, 0.3467150, 0.7919710, 0.9343070, 0.6496350},
    {1.1000000, 0.1927010, 0.1846720, 0.4790750, 0.5727490, 0.3532850},
    {1.2000000, 0.1693430, 0.1518250, 0.4905110, 0.5839420, 0.3649640},
    {}
}};
inline constexpr std::array<SwordStrike,4> RidingBell7{{
    {1.1666667, 0.4708030, 0.3828060, 0.7299270, 0.8856450, 0.7007300},
    {1.1666667, 0.1659370, 0.1364960, 0.4309000, 0.5727490, 0.3184910},
    {1.2666668, 0.1897810, 0.1583940, 0.4399840, 0.5556370, 0.4145990},
    {}
}};
inline constexpr std::array<SwordStrike,4> RidingFan7{{
    {1.5000001, 0.4087590, 0.3868610, 0.9817520, 1.1240880, 0.6605840},
    {1.1000000, 0.2034060, 0.2530410, 0.6788320, 0.7664230, 0.3345500},
    {1.2000000, 0.1810220, 0.3000000, 0.7749390, 0.8969990, 0.3532850},
    {}
}};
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
// PC dualhand_sword clips. Durations come from GR2; input and contacts from MSA.
inline constexpr std::array<SwordStrike,8> NinjaDaggerMotions{{
    {1.0,.287179,.287179,.731624,.817094},
    {1.1,.217179,.218803,.635897,.735043},
    {.9,.367949,.218803,.635897,.735043},
    {.666667,.167521,.666667,.666667,.666667},
    {1.166667,.221411,.3,.4,.5},
    {1.166667,.201541,.3,.4,.5},
    {1.166667,.428629,1.166667,1.166667,1.166667},
    {1.166667,.354826,1.166667,1.166667,1.166667}
}};
inline constexpr auto NinjaDaggerMotionsMale=[](){auto t=NinjaDaggerMotions;
    t[0].duration=t[1].duration=1.166667;t[6].impact=.354826;return t;}();
inline constexpr std::array<SwordStrike,4> NinjaDaggerCombo{{NinjaDaggerMotions[0],NinjaDaggerMotions[1],NinjaDaggerMotions[2],NinjaDaggerMotions[3]}};
inline constexpr std::array<SwordStrike,4> NinjaDaggerComboMale{{NinjaDaggerMotionsMale[0],NinjaDaggerMotionsMale[1],NinjaDaggerMotionsMale[2],NinjaDaggerMotionsMale[3]}};
inline constexpr const auto& NinjaDaggerMotionsForRace(unsigned race){return race==5?NinjaDaggerMotionsMale:NinjaDaggerMotions;}
struct MeleeContact {double begin,end;};
// Keep the existing bounded catch-up allowance when a frame crosses a contact.
// The authored window stays unchanged; the controller also checks the prior frame.
inline constexpr double MeleeContactDeadline(MeleeContact contact){return std::max(contact.end,contact.begin+.2);}
inline constexpr std::array<unsigned,8> NinjaDaggerContactCounts{{2,2,1,1,2,2,1,1}};
inline constexpr std::array<std::array<MeleeContact,2>,8> NinjaDaggerContacts{{
    {{{.287179,.392308},{.605128,.712821}}},
    {{{.217179,.318718},{.558462,.603590}}},
    {{{.367949,.436752},{0,0}}},
    {{{.167521,.292308},{0,0}}},
    {{{.221411,.317924},{.244120,.394566}}},
    {{{.201541,.346310},{.201541,.442822}}},
    {{{.428629,.598946},{0,0}}},
    {{{.354826,.553528},{0,0}}}
}};
inline constexpr bool SupportsSwordCombo(unsigned race,SwordStyle style){
    if(race>=8)return false;
    if(MountedStyle(style)){
        switch(race%4){
        case 0:return style==SwordStyle::MountedOne||style==SwordStyle::MountedTwo;
        case 1:return style==SwordStyle::MountedOne||style==SwordStyle::MountedDual;
        case 2:return style==SwordStyle::MountedOne;
        default:return style==SwordStyle::MountedBell||style==SwordStyle::MountedFan;
        }
    }
    if(style==SwordStyle::DualHand)return IsNinjaSwordRace(race);
    return race==0||race==4||((IsSuraSwordRace(race)||IsNinjaSwordRace(race))&&style==SwordStyle::OneHand);
}
inline constexpr const std::array<SwordStrike,4>& SwordComboForRace(unsigned race,SwordStyle style=SwordStyle::OneHand){
    if(race==0&&style==SwordStyle::MountedOne)return RidingOne0;
    if(race==0&&style==SwordStyle::MountedTwo)return RidingTwo0;
    if(race==1&&style==SwordStyle::MountedOne)return RidingOne1;
    if(race==1&&style==SwordStyle::MountedDual)return RidingDual1;
    if(race==2&&style==SwordStyle::MountedOne)return RidingOne2;
    if(race==3&&style==SwordStyle::MountedBell)return RidingBell3;
    if(race==3&&style==SwordStyle::MountedFan)return RidingFan3;
    if(race==4&&style==SwordStyle::MountedOne)return RidingOne4;
    if(race==4&&style==SwordStyle::MountedTwo)return RidingTwo4;
    if(race==5&&style==SwordStyle::MountedOne)return RidingOne5;
    if(race==5&&style==SwordStyle::MountedDual)return RidingDual5;
    if(race==6&&style==SwordStyle::MountedOne)return RidingOne6;
    if(race==7&&style==SwordStyle::MountedBell)return RidingBell7;
    if(race==7&&style==SwordStyle::MountedFan)return RidingFan7;
    if(style==SwordStyle::DualHand)return race==5?NinjaDaggerComboMale:NinjaDaggerCombo;
    if(IsSuraSwordRace(race))return race==6?SuraSwordComboFemale:SuraSwordCombo;
    if(IsNinjaSwordRace(race))return race==5?NinjaSwordComboMale:NinjaSwordCombo;
    if(style==SwordStyle::TwoHand)return WarriorTwoHandCombo;
    return race==4?WarriorSwordComboFemale:WarriorSwordCombo;
}
inline constexpr unsigned StrikeContactCount(SwordStyle style,unsigned step){
    return style==SwordStyle::DualHand&&step<8?NinjaDaggerContactCounts[step]:1;
}
inline constexpr MeleeContact StrikeContact(unsigned race,SwordStyle style,unsigned step,unsigned contact){
    if(style==SwordStyle::DualHand){
        if(race==5&&step==6)return {.354826,.553528};
        return NinjaDaggerContacts[step][contact];
    }
    if(MountedStyle(style)){const auto& t=SwordComboForRace(race,style)[step];return {t.impact,t.contactEnd};}
    const auto impact=SwordComboForRace(race,style)[step].impact;
    return {impact,impact+.2};
}
// Ground-plane accumulation from combo_01..04.msa, identical for both races.
// PC stores forward along negative Y. The second component here is forward distance.
inline constexpr std::array<std::array<float,2>,4> SwordAdvance(SwordStyle style,unsigned race=0){
    if(MountedStyle(style))return {};
    if(style==SwordStyle::DualHand)return {{{0,88.08f},{0,103.95f},{0,81.03f},{0,53.27f}}};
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
        active_=true;victim_=victim;step_=0;race_=race;style_=style;started_=now;previousElapsed_=0;queued_=false;hits_=0;return true;
    }
    bool Queue(double now,double earlyBuffer=0){
        if(!active_||queued_||step_+1>=ComboLength(style_)||!std::isfinite(now)||now<started_)return false;
        const auto elapsed=now-started_;const auto& t=SwordComboForRace(race_,style_)[step_];
        // Keep input within this swing and let Tick advance at the original
        // direct-input time, even when a quick second tap arrives early.
        const double first=std::max(.035,t.preInput-earlyBuffer);
        if(elapsed<first||elapsed>t.inputLimit)return false;
        queued_=true;return true;
    }
    Event Tick(double now,bool eligible,bool held=false,const char** trace=nullptr){
        if(trace)*trace="waiting";
        auto finish=[&](const char* reason){
            if(trace)*trace=reason;
            Cancel();
            return Event::Finished;
        };
        if(!active_)return Event::None;
        if(!eligible)return finish("ineligible");
        if(!std::isfinite(now)||now<started_)return finish("clock");
        const auto elapsed=now-started_;const auto& t=SwordComboForRace(race_,style_)[step_];
        if(elapsed>=t.duration)return finish("duration");
        if(!held)ReleaseHold();
        const double previous=previousElapsed_;previousElapsed_=elapsed;
        const auto count=StrikeContactCount(style_,step_);
        if(hits_<count){
            const auto contact=StrikeContact(race_,style_,step_,hits_);
            if(elapsed>=contact.begin){
                if(elapsed>MeleeContactDeadline(contact)||previous>contact.end)return finish("late");
                if(trace)*trace="impact";
                ++hits_;return Event::Impact;
            }
        }
        if(BufferedStepDue(now,held)){
            if(trace)*trace="next";
            ReleaseHold();
            ++step_;started_=now;previousElapsed_=0;queued_=false;hits_=0;return Event::Next;
        }
        // Remember a held sample after contact, within the original pre-input
        // window. A slow frame may cross the entire direct-input window.
        if(held&&step_+1<ComboLength(style_)&&hits_==count&&elapsed>=t.preInput&&elapsed<t.directInput&&elapsed<=t.inputLimit)
            heldSample_=elapsed;
        return Event::None;
    }
    void ReleaseHold(){heldSample_=-1;}
    void Cancel(){ReleaseHold();active_=queued_=false;victim_=0;step_=hits_=0;}
    bool Active()const{return active_;}
    bool Buffered()const{return queued_;}
    // Read-only probe. Tick remains the only consumer of a contact.
    bool ContactDue(double now)const{
        if(!active_||hits_>=StrikeContactCount(style_,step_))return false;
        const auto contact=StrikeContact(race_,style_,step_,hits_);
        const auto elapsed=Elapsed(now);
        return elapsed>=contact.begin&&elapsed<=MeleeContactDeadline(contact)&&
               previousElapsed_<=contact.end&&elapsed<SwordComboForRace(race_,style_)[step_].duration;
    }
    // Both a buffered tap and a still-held button can advance the combo,
    // but only after every contact of this step has been consumed.
    bool BufferedStepDue(double now,bool held=false)const{
        if(!active_||step_+1>=ComboLength(style_)||hits_!=StrikeContactCount(style_,step_))return false;
        const auto& t=SwordComboForRace(race_,style_)[step_];
        const auto elapsed=Elapsed(now);
        const bool crossed=heldSample_>=0&&elapsed>=heldSample_&&elapsed-heldSample_<=.2;
        const bool heldInWindow=held&&(elapsed<=t.inputLimit+.03||crossed);
        return (queued_||heldInWindow)&&elapsed>=t.directInput&&elapsed<t.duration;
    }
    unsigned Step()const{return step_;}
    double Elapsed(double now)const{return now-started_;}
    std::uint32_t Victim()const{return victim_;}
private:
    double heldSample_=-1;
    bool active_=false,queued_=false;unsigned step_=0,race_=0,hits_=0;
    SwordStyle style_=SwordStyle::OneHand;
    std::uint32_t victim_=0;double started_=0,previousElapsed_=0;
};
}
