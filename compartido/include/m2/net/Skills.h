#pragma once
#include <array>
#include <cstdint>

namespace m2::net {
// Costs and cooldowns follow the server's skill_proto and skill power table.
struct SelfSkillRule {
    unsigned id,motionIndex,group,point;
    const char* name;
    const char* clip;
    int manaBase,manaScale,coolBase,coolScale;
    unsigned castMs;
    bool weapon;
    unsigned job=0;
    bool explicitSelfTarget=false;
    bool toggle=false;
    bool instant=false;
    unsigned allyRange=0;
    unsigned aimRange=0;
};
inline constexpr unsigned StealthSkillId=34,FeatherWalkSkillId=49,EnchantedArmorSkillId=65,
    EnchantedBladeSkillId=63,DarkProtectionSkillId=79,BlessingSkillId=94,SwiftSkillId=110,
    FlameSpiritSkillId=78,ReflectSkillId=95,DragonAidSkillId=96,HealingSkillId=109,AttackBuffSkillId=111,DarkSummonSkillId=82;
inline constexpr unsigned FearSkillId=64,DarkAuraSkillId=83;
inline constexpr std::array<SelfSkillRule,18> SelfSkillRules{{
    {4,4,1,95,"Aura de espada","geomgyeong",100,200,30,10,2000,true},
    {3,3,1,17,"Berserk","jeongwi",50,140,63,10,2667,false},
    {19,19,2,96,"Cuerpo fuerte","cheongeun",80,220,63,10,2000,false},
    {StealthSkillId,4,1,0,"Sigilo",nullptr,30,60,60,0,900,false,1},
    {FeatherWalkSkillId,19,2,19,"Camino pluma",nullptr,30,40,30,30,900,false,1},
    {EnchantedArmorSkillId,5,1,96,"Armadura encantada",nullptr,70,170,33,140,1000,false,2},
    {FearSkillId,4,1,68,"Miedo",nullptr,60,120,100,0,2000,false,2},
    {BlessingSkillId,4,1,99,"Bendición",nullptr,40,160,10,0,950,false,3,true,false,false,800},
    {SwiftSkillId,20,2,19,"Rapidez",nullptr,60,120,10,0,950,false,3,true,false,false,1000},
    {EnchantedBladeSkillId,3,1,95,"Hoja encantada",nullptr,20,240,0,0,950,true,2,false,true},
    {DarkProtectionSkillId,19,2,96,"Protección oscura",nullptr,20,30,63,10,2000,false,2,false,true},
    {ReflectSkillId,5,1,79,"Reflejar",nullptr,40,160,10,0,950,false,3,true,false,false,1000},
    {DragonAidSkillId,6,1,40,"Ayuda del Dragón",nullptr,40,160,10,0,950,false,3,true,false,false,1000},
    {AttackBuffSkillId,21,2,95,"Ataque",nullptr,60,120,10,0,950,false,3,true,false,false,1000},
    {HealingSkillId,19,2,5,"Curación",nullptr,40,200,10,0,950,false,3,true,false,true,1000},
    {FlameSpiritSkillId,18,2,0,"Espíritu de la llama",nullptr,20,30,43,30,2000,false,2,false,true},
    {DarkSummonSkillId,22,2,0,"Invocación oscura",nullptr,70,170,70,-30,2200,false,2,false,false,true},
    {DarkAuraSkillId,23,2,0,"Aura oscura",nullptr,90,210,30,-12,1350,false,2,false,false,true,0,1200}
}};
inline const SelfSkillRule* SelfSkill(unsigned id){for(const auto& s:SelfSkillRules)if(s.id==id)return &s;return nullptr;}
// PC skilldesc places 25 slots between consecutive grades.
inline constexpr unsigned SkillMotionGradeGap=25,SkillMotionGrades=4;
inline constexpr unsigned SelfSkillMotionIndex(const SelfSkillRule& rule,unsigned grade){
    return rule.motionIndex+grade*SkillMotionGradeGap;
}
inline const SelfSkillRule* SelfSkillForMotion(unsigned job,unsigned index){
    if(index>=SkillMotionGradeGap*SkillMotionGrades)return nullptr;
    for(const auto& rule:SelfSkillRules)
        if(rule.job==job&&rule.motionIndex==index%SkillMotionGradeGap)return &rule;
    return nullptr;
}
inline constexpr std::array<unsigned,41> SkillPower{{0,5,6,8,10,12,14,16,18,20,22,24,26,28,30,32,34,36,38,40,50,52,54,56,58,60,63,66,69,72,82,85,88,91,94,98,102,106,110,115,125}};
inline unsigned SkillMana(const SelfSkillRule& s,unsigned level){return level<=40?unsigned(s.manaBase+s.manaScale*SkillPower[level]/100):0;}
inline unsigned SkillCooldown(const SelfSkillRule& s,unsigned level,int castingSpeed){
    if(level>40||castingSpeed<=0||castingSpeed>1000)return 0;
    const unsigned seconds=(s.coolBase*100+s.coolScale*static_cast<int>(SkillPower[level]))/100;
    return castingSpeed<100?seconds*1000u*unsigned(200-castingSpeed)/100u:seconds*1000u*100u/unsigned(castingSpeed);
}
struct TrainingSkill {
    unsigned id,job,group,motionIndex;
    const char* name;
};
// Doctrine entries that can be trained before their Android cast is available.
inline constexpr std::array<TrainingSkill,2> TrainingOnlySkills{{
    {1,0,1,1,"Corte de tres maneras"},
    {5,0,1,5,"Rociada"}
}};
inline const TrainingSkill* TrainingOnlySkill(unsigned id){
    for(const auto& skill:TrainingOnlySkills)if(skill.id==id)return &skill;
    return nullptr;
}
struct GameSkillLevel {std::uint8_t master=0,level=0;};
struct GameSkillEffect {unsigned id=0,point=0;std::int32_t value=0,manaPerSecond=0;};
struct GameSkills {
    bool ready=false,pending=false,training=false,deactivating=false;
    unsigned requested=0;
    std::uint32_t targetVid=0,targetGeneration=0;
    std::uint32_t dispelStartedMs=0;
    std::array<GameSkillLevel,255> levels{};
    // Primary server affect for each supported self-cast.
    std::array<GameSkillEffect,SelfSkillRules.size()> effects{};
    unsigned revision=0,usesQueued=0,usesSent=0,motionsSent=0,confirmed=0,manaChanges=0,timeouts=0;
    unsigned trainingQueued=0,trainingSent=0,trainingConfirmed=0,deactivationsConfirmed=0;
};
}
