#include <m2/input/SwordCombo.h>
#include <limits>
#include <m2/input/StrikeTouch.h>
#include <string_view>
#include <iostream>
#include <stdexcept>
void Check(bool ok){if(!ok)throw std::runtime_error("sword combo contract failed");}
int main(){try{using C=m2::input::SwordCombo;C c;
    using S=m2::input::SwordStyle;
    for(auto style:{S::OneHand,S::TwoHand,S::DualHand})
        Check(m2::input::ComboLength(style)==4);
    for(unsigned race=0;race<8;++race)for(auto style:{S::MountedOne,S::MountedTwo,S::MountedDual,S::MountedBell,S::MountedFan}){
        Check(m2::input::ComboLength(style)==3);
        C mounted;
        const bool valid=style==S::MountedOne?race%4!=3:
            style==S::MountedTwo?race%4==0:style==S::MountedDual?race%4==1:race%4==3;
        Check(m2::input::SupportsSwordCombo(race,style)==valid);
        if(!valid){Check(!mounted.Start(0,0,race,style));continue;}
        Check(mounted.Start(0,0,race,style));
        double start=0;
        for(unsigned i=0;i<3;++i){
            const auto& phase=m2::input::SwordComboForRace(race,style)[i];
            Check(mounted.Step()==i&&mounted.Tick(start+phase.impact+.001,true,true)==C::Event::Impact);
            Check(mounted.Tick(start+phase.impact+.002,true,true)==C::Event::None);
            Check(mounted.Queue(start+std::max(phase.preInput,phase.impact)+.003)==(i<2));
            start+=phase.directInput+.001;
            Check(mounted.Tick(start,true,true)==(i<2?C::Event::Next:C::Event::None));
        }
        Check(mounted.Tick(start+2,true,true)==C::Event::Finished&&!mounted.Active());
    }
    Check(!c.Start(0,-1)&&!c.Start(1,-1)&&c.Start(5,10)&&!c.Start(6,10));
    // The 1.0.206 trace jumped from 6 to 406 ms. Markers finished at
    // roughly 300 ms. Only the check at that point should consume contact.
    C slow;
    Check(slow.Start(0,0)&&slow.Tick(.00624,true)==C::Event::None);
    Check(!slow.ContactDue(.15)&&slow.ContactDue(.30));
    Check(slow.Tick(.30,true)==C::Event::Impact&&!slow.ContactDue(.31));
    Check(slow.Tick(.40584,true)==C::Event::None);
    slow.Cancel();
    Check(slow.Start(0,0)&&slow.Tick(.40584,true)==C::Event::Finished);
    C held;
    Check(held.Start(0,0)&&!held.BufferedStepDue(.55,true));
    Check(held.Tick(.22,true,true)==C::Event::Impact);
    Check(!held.BufferedStepDue(.52,true)&&held.BufferedStepDue(.55,true));
    Check(!held.BufferedStepDue(.55,false)&&!held.BufferedStepDue(.64,true));
    Check(held.Tick(.55,true,true)==C::Event::Next&&!held.BufferedStepDue(.56,true));
    Check(held.Tick(.8,true,true)==C::Event::Impact);
    Check(held.Tick(1.11,true,false)==C::Event::None);
    held.Cancel();
    Check(!held.BufferedStepDue(1.12,true));
    // Android 1.0.209 skipped the whole link window between these two frames.
    Check(held.Start(0,0));
    Check(held.Tick(.25370,true,true)==C::Event::Impact);
    Check(held.Tick(.52579,true,true)==C::Event::None&&!held.Buffered());
    Check(!held.BufferedStepDue(.64654,false)&&held.BufferedStepDue(.64654,true));
    Check(!held.BufferedStepDue(.74,true));
    auto released=held;
    released.ReleaseHold();
    Check(released.Tick(.64654,true,true)==C::Event::None);
    auto cancelled=held;
    Check(cancelled.Tick(.64654,false,true)==C::Event::Finished);
    Check(cancelled.Start(0,0)&&cancelled.Tick(.22,true,true)==C::Event::Impact);
    Check(!cancelled.BufferedStepDue(.64654,true));
    Check(held.Tick(.64654,true,true)==C::Event::Next&&held.Step()==1);
    Check(held.Tick(.647,true,true)==C::Event::None&&!held.Buffered());
    held.Cancel();
    C delayed;
    using m2::input::StrikeTouchTime;
    Check(delayed.Start(0,10));
    Check(delayed.Tick(10.22,true)==C::Event::Impact);
    // At 142% the tap is timely at 400 ms, but dispatch at 450 ms
    // is outside the input window and still inside the transition window.
    const auto tap=StrikeTouchTime(1400000000,1000000000,1450000000,10.,1.42);
    Check(tap&&std::abs(*tap-10.568)<1.e-8);
    Check(!delayed.Queue(10.639,.13)&&delayed.Queue(*tap,.13)&&!delayed.Queue(*tap,.13));
    Check(delayed.BufferedStepDue(10.639)&&delayed.Tick(10.639,true)==C::Event::Next);
    Check(!StrikeTouchTime(1400000000,1450000000,1500000000,10.639,1.42));
    Check(!StrikeTouchTime(1500000001,1450000000,1500000000,10.639,1.42));
    Check(!StrikeTouchTime(0,0,1500000000,10.639,1.42));
    C probe;
    const char* trace=nullptr;
    auto tick=[&](double t,bool eligible,C::Event event,std::string_view label){
        Check(probe.Tick(t,eligible,false,&trace)==event&&trace&&trace==label);
    };
    Check(probe.Start(0,0));
    tick(.1,true,C::Event::None,"waiting");
    tick(.39,true,C::Event::Impact,"impact");
    tick(1.,true,C::Event::Finished,"duration");
    Check(probe.Start(0,0));
    tick(.393,true,C::Event::Finished,"late");
    Check(probe.Start(0,0));
    tick(.25,false,C::Event::Finished,"ineligible");
    Check(probe.Start(0,1));
    tick(.99,true,C::Event::Finished,"clock");
    // At 142% speed a frame can span the entire transition window.
    Check(probe.Start(0,0)&&probe.Queue(.15,.13));
    Check(!probe.BufferedStepDue(.57)); // no contact yet
    tick(.229,true,C::Event::Impact,"impact");
    Check(!probe.BufferedStepDue(.467)&&probe.BufferedStepDue(.58));
    tick(.58,true,C::Event::Next,"next");
    Check(probe.Step()==1&&!probe.BufferedStepDue(.59));
    probe.Cancel();
    Check(probe.Start(0,0)&&!probe.BufferedStepDue(.58));
    probe.Cancel();
    Check(probe.Start(0,0,1,m2::input::SwordStyle::DualHand)&&probe.Queue(.30));
    tick(.31,true,C::Event::Impact,"impact");
    Check(!probe.BufferedStepDue(.74));
    tick(.62,true,C::Event::Impact,"impact");
    Check(probe.BufferedStepDue(.74)&&!probe.BufferedStepDue(1.0));
    probe.Cancel();
    // A second check inside the frame catches the two missed Android windows.
    Check(probe.Start(0,0));
    double start=0;
    for(unsigned i=0;i<4;++i){
        const auto& t=m2::input::WarriorSwordCombo[i];
        const double early=i==3?.63154:.12507;
        Check(!probe.ContactDue(start+early));
        tick(start+early,true,C::Event::None,"waiting");
        if(i<3)Check(probe.Queue(start+.2));
        const double contact=start+t.impact+.05;
        Check(probe.ContactDue(contact)&&probe.ContactDue(contact));
        tick(contact,true,C::Event::Impact,"impact");
        Check(!probe.ContactDue(contact+.001));
        tick(contact+.001,true,C::Event::None,"waiting");
        if(i<3){
            start+=t.directInput+.01;
            tick(start,true,C::Event::Next,"next");
        }
    }
    probe.Cancel();
    Check(!probe.ContactDue(.25)&&probe.Start(0,0));
    Check(!probe.ContactDue(.393)&&!probe.ContactDue(std::numeric_limits<double>::quiet_NaN()));
    tick(.393,true,C::Event::Finished,"late");
    Check(probe.Start(0,0,1,m2::input::SwordStyle::DualHand));
    Check(probe.ContactDue(.31));
    tick(.31,true,C::Event::Impact,"impact");
    Check(!probe.ContactDue(.32)&&probe.ContactDue(.62));
    tick(.62,true,C::Event::Impact,"impact");
    Check(!probe.ContactDue(.63));
    probe.Cancel();
    double now=10;
    for(unsigned step=0;step<4;++step){const auto& t=m2::input::WarriorSwordCombo[step];Check(c.Step()==step&&c.Victim()==5);
        Check(!c.Queue(now+.01));
        Check(c.Tick(now+t.impact+.001,true)==C::Event::Impact);
        Check(c.Tick(now+t.impact+.002,true)==C::Event::None);
        if(step<3){Check(c.Queue(now+t.preInput+.002)&&!c.Queue(now+t.preInput+.003));
            now+=t.directInput+.01;Check(c.Tick(now,true)==C::Event::Next&&!c.Buffered());}
        else{Check(!c.Queue(now+1.06));Check(c.Tick(now+t.duration+.01,true)==C::Event::Finished&&!c.Active());}
    }
    Check(c.Start(6,20)&&!c.Queue(20.7));Check(c.Tick(20.7,true)==C::Event::Finished&&!c.Active());
    Check(c.Start(6,22)&&!c.Queue(22.05)&&c.Queue(22.05,.13));
    Check(c.Tick(22.2,true)==C::Event::Impact&&c.Tick(22.3,true)==C::Event::None);
    Check(c.Tick(22.54,true)==C::Event::Next);c.Cancel();
    Check(c.Start(7,30)&&c.Queue(30.2));Check(c.Tick(30.21,false)==C::Event::Finished&&!c.Buffered());
    Check(c.Start(8,40)&&c.Tick(std::numeric_limits<double>::quiet_NaN(),true)==C::Event::Finished);
    Check(!c.Start(9,50,3)&&c.Start(9,50,4));c.Cancel();
    Check(c.Start(0,60)&&c.Tick(60.2,true,true)==C::Event::Impact);
    Check(c.Tick(60.54,true,true)==C::Event::Next&&c.Step()==1);
    Check(c.Tick(60.77,true,true)==C::Event::Impact);
    Check(c.Tick(61.09,true,false)==C::Event::None&&c.Step()==1);
    Check(c.Tick(61.48,true,false)==C::Event::Finished);
    Check(m2::input::SwordComboForRace(4)[2].duration>m2::input::SwordComboForRace(0)[2].duration);
    for(unsigned race:{1u,5u}){
        Check(!c.Start(0,100,race,m2::input::SwordStyle::TwoHand));
        Check(c.Start(0,100,race));now=100;
        for(unsigned step=0;step<4;++step){
            const auto& t=m2::input::SwordComboForRace(race)[step];
            Check(c.Step()==step&&c.Tick(now+t.impact-.005,true,true)==C::Event::None);
            Check(c.Tick(now+t.impact+.001,true,true)==C::Event::Impact);
            Check(c.Tick(now+t.impact+.002,true,true)==C::Event::None);
            if(step<3){now+=t.directInput+.001;Check(c.Tick(now,true,true)==C::Event::Next);}
            else Check(c.Tick(now+t.duration+.001,true,true)==C::Event::Finished);
        }
    }
    Check(m2::input::SwordComboForRace(5)[2].duration>m2::input::SwordComboForRace(1)[2].duration);
    for(unsigned race:{1u,5u}){
        constexpr auto style=m2::input::SwordStyle::DualHand;
        Check(c.Start(0,200,race,style));now=200;unsigned impacts=0;
        for(unsigned step=0;step<4;++step){
            const auto& timing=m2::input::SwordComboForRace(race,style)[step];
            for(unsigned hit=0;hit<m2::input::StrikeContactCount(style,step);++hit){
                const auto window=m2::input::StrikeContact(race,style,step,hit);
                Check(c.Tick(now+window.begin-.004,true,true)==C::Event::None);
                Check(c.Tick(now+window.begin+.001,true,true)==C::Event::Impact);++impacts;
                Check(c.Tick(now+window.begin+.002,true,true)==C::Event::None);
            }
            if(step<3){
                Check(c.Tick(now+timing.directInput-.004,true,true)==C::Event::None);
                now+=timing.directInput+.001;Check(c.Tick(now,true,true)==C::Event::Next);
            }
            else Check(c.Tick(now+timing.duration+.001,true,true)==C::Event::Finished);
        }
        Check(impacts==6&&!c.Active());
        Check(c.Start(0,300,race,style)&&c.Tick(300.3,true)==C::Event::Impact);
        Check(c.Tick(300.4,false)==C::Event::Finished&&c.Tick(300.61,true,true)==C::Event::None);
        Check(c.Start(0,301,race,style)&&c.Tick(301.5,true)==C::Event::Finished); // No late contact.
        Check(c.Start(0,400,race,style));unsigned slowFrameHits=0,nextMotions=0;
        for(unsigned frame=1;frame<200&&c.Active();++frame){
            const auto event=c.Tick(400+frame*2./26.,true,true); // 26 FPS, attack speed 200.
            if(event==C::Event::Impact)++slowFrameHits;
            if(event==C::Event::Next)++nextMotions;
        }
        Check(!c.Active()&&slowFrameHits==6&&nextMotions==3);
    }
    Check(!m2::input::SupportsSwordCombo(0,m2::input::SwordStyle::DualHand));
    std::cout<<"PASS sword combo: four original windows, one buffered input, four impacts, held repeat stops on release, stale/cancel/reset guards\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
