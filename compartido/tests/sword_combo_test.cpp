#include <m2/input/SwordCombo.h>
#include <limits>
#include <iostream>
#include <stdexcept>
void Check(bool ok){if(!ok)throw std::runtime_error("sword combo contract failed");}
int main(){try{using C=m2::input::SwordCombo;C c;
    Check(!c.Start(0,-1)&&!c.Start(1,-1)&&c.Start(5,10)&&!c.Start(6,10));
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
