#pragma once
#include <cstdint>
namespace m2::net {
// The nine rooms occupy three columns, bottom to top. Coordinates are
// global game units. Only call after the map has been resolved as 66.
inline unsigned TowerRoom(std::int32_t x,std::int32_t y){
    if(x<204800||x>=281600||y<665600||y>=742400)return 0;
    return 1+(x>=256800?6:x>=232500?3:0)+(y<693700?2:y<719100?1:0);
}
inline bool TowerLanding(int x,int y){
    return (x==263800&&y==729400)||(x==263800&&y==705900)||(x==263800&&y==681100);
}
// Match CHARACTER::CheckTarget and DISTANCE_APPROX in the local server.
inline bool TowerTargetInRange(int dx,int dy){
    const std::int64_t x=dx<0?-std::int64_t(dx):dx,y=dy<0?-std::int64_t(dy):dy;
    return (123*(x>y?x:y)+51*(x>y?y:x))/128<4800;
}
inline bool TowerKey(unsigned room,unsigned npc,unsigned item){
    return (room==5&&npc==20073&&item==50084)||(room==8&&npc==20366&&item==30304);
}
struct TowerStage {const char* title;const char* goal;const char* hint;unsigned primary,secondary,object;};
inline constexpr TowerStage TowerStages[]={
    {"Entrada","Habla con el guardián de la Torre.","Nivel mínimo 40 · Elige entrar en el diálogo.",20348,0,0},
    {"La primera piedra","Destruye el Metin para abrir el ascenso.","Busca la piedra al sureste de la entrada.",8015,0,0},
    {"La horda","Elimina a todos los enemigos de la sala.","El grupo avanza al despejar la planta.",0,0,0},
    {"El rey demonio","Derrota al rey y despeja la sala.","Si quedan enemigos, búscalos por el perímetro.",1091,0,0},
    {"Las siete piedras","Rompe el Metin y localiza la piedra real.","Las falsas desaparecen al perder salud.",8016,8017,0},
    {"Cinco sellos","Recoge las llaves y entrégalas a los sellos.","Busca una llave cada 50 bajas válidas.",20073,0,50084},
    {"El rey orgulloso","Vence al rey y habla con el herrero.","Usa el Taller antes de subir · Nivel 75.",1092,0,0},
    {"El mapa","Rompe cuatro piedras y busca los cofres.","Abre los cofres y usa el mapa verdadero.",8018,8019,30300},
    {"La llave verdadera","Busca la llave y entrégala al monumento.","La llave falsa no abre el paso.",20366,1040,30304},
    {"El segador","Derrota al jefe final de la Torre.","Recoge el botín antes del regreso automático.",1093,0,0}
};
struct TowerPoint {int x,y;};
// Public room landmarks, in local map metres.
inline constexpr TowerPoint TowerSearch[][4]={
    {},{},
    {{161,421},{120,398},{198,419},{151,456}},
    {{210,210},{142,162},{194,189},{155,218}},
    {{372,631},{418,634},{420,677},{369,679}},
    {{398,392},{428,414},{380,460},{359,426}},
    {{418,208},{376,190},{429,192},{425,216}},
    {{639,658},{611,637},{596,674},{629,670}},
    {{640,460},{600,405},{650,424},{618,455}},
    {{607,218},{649,182},{603,165},{648,212}}
};
inline constexpr unsigned TowerZoneCount(unsigned room){
    return room==5?5u:room>=2&&room<=9?4u:0u;
}
inline constexpr TowerPoint TowerZone(unsigned room,unsigned index){
    if(index>=TowerZoneCount(room))return {};
    return index==4?TowerPoint{421,452}:TowerSearch[room][index];
}
inline constexpr bool TowerAscentAllowed(int level){return level>=75;}
inline constexpr unsigned TowerLootPriority(int room,unsigned item){
    if(room==7&&item==30300)return 1;
    if((room==5&&item==50084)||(room==7&&item==30302)||(room==8&&item==30304))return 0;
    return 99;
}
inline unsigned TowerPriority(unsigned room,unsigned race,bool hostile,bool nearest,bool key){
    if(room>9||!race)return 99;
    if(nearest&&hostile)return 0;
    if(room==5||room==8){
        if(race==TowerStages[room].primary)return key&&!nearest?0:3;
        if(hostile&&((room==8&&race==1040)||(room==5&&race==1062)))return 1;
        return hostile?2:99;
    }
    if(race==TowerStages[room].primary)return 0;
    if(race==TowerStages[room].secondary)return 1;
    if(room==6&&race>=20074&&race<=20076)return 2;
    return hostile&&(room==2||room==3||room==6||room==7||room==9)?3:99;
}
}
