#pragma once
// The launch point and the first actor sample share Y. A returning actor
// gets a second MOVE at t=101 ms, a recycled VID gets a new generation.
struct Scenario {const char* name;int distance,lateral;bool hit;};
constexpr Scenario cases[]={
    {"still",575,0,true},{"left",575,96,false},{"right",575,-96,false},
    {"inside",575,9,true},{"tangent",575,10,false},{"outside",575,11,false},
    {"return",575,96,true},{"lost",575,96,false},{"reuse",575,96,false},
    {"endpoint",600,10,false},{"near",9950,0,true},{"last",10000,0,false},{"beyond",10011,0,false}
};
constexpr int X=455000,Y=948400,Z=80;
constexpr int timeMs(int step){return step*1000/60+1;}
