#pragma once
#include <array>
#include <cstdint>
#include <string>
namespace m2::ui {
struct HudGauge {
    std::int32_t current=0,maximum=0;
    double fill=0;
    bool known=false;
};
struct PlayerHudState {
    bool ready=false;
    std::uint32_t revision=0,level=0,experience=0,nextExperience=0;
    HudGauge hp,sp,stamina;
    std::array<double,4> experienceOrbs{};
    double experienceFill=0;
    bool LowHealth()const{return ready&&hp.known&&hp.current>0&&hp.fill<=.25;}
};
// Updated by received POINTS/POINT_CHANGE only; damage events never subtract HP.
class PlayerHud {
public:
    bool ReceivePoints(const std::array<std::int32_t,255>& points);
    void Reset();
    const PlayerHudState& State()const{return state_;}
private:
    std::array<std::int32_t,9> source_{};
    PlayerHudState state_;
};
// Standard LAN rules. The result always comes from the server, never from this display.
struct ArenaHud {
    unsigned type=~0u;
    float ourProgress=0,rivalProgress=0;
    std::int32_t ours=0,theirs=0;
    int goal=0;
    bool carrying=false;
    std::string title,score;
    bool Update(unsigned mode,std::int32_t local,std::int32_t rival,bool flag);
};
struct HudBox {float x=0,y=0,w=0,h=0;};
struct PlayerHudLayout {
    HudBox bounds,heading,gauges,experience,experienceText,hp,sp,stamina;
    std::array<HudBox,4> orbs{};
    float unit=0;
};
// Physical safe-area coordinates. Rendering backends convert once to their UI space.
PlayerHudLayout MakePlayerHudLayout(float left,float top,float right,float bottom,float uiScale);
HudBox MakeCompassLayout(HudBox playerHud,float rightColumnLeft,float safeTop,float center,float uiScale);
}
