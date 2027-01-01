#pragma once
#include <m2/net/Tower.h>
#include <m2/net/Professions.h>
#include <array>
#include <cstdint>
#include <cstddef>
#include <ctime>
#include <deque>
#include <vector>
#include <memory>
#include <limits>
#include <map>
#include <string>
#include <m2/input/SwordCombo.h>
#include <m2/net/NpcInteraction.h>
#include <m2/net/QuestRoute.h>
#include <m2/net/Inventory.h>
#include <m2/net/Workshop.h>
#include <m2/net/WorldActions.h>
#include <m2/net/Skills.h>
#include <m2/net/OffensiveSkill.h>
#include <m2/ui/PlayerHud.h>
#include <vector>

namespace m2::net {
inline constexpr float BasicBowReach=1800.f;
inline constexpr std::uint16_t EquippedArrowCell=279;
struct GameEndpoint { std::string address; std::uint16_t port=0; };
enum class GameState { Idle,Connecting,Handshake,LoggingIn,Roster,ManagingCharacter,Selecting,Loading,Entering,World,Transferring,Rejected,Failed,Cancelled };
struct GameWorldTransfer {
    bool pending=false,fromSelection=false;
    unsigned sequence=0,completed=0;
    std::int32_t x=0,y=0;
    std::uint16_t port=0;
};
struct GameCharacter {
    std::uint8_t slot=0;
    std::uint32_t id=0;
    std::string name;
    std::uint8_t job=0;
    std::uint16_t level=0;
    std::uint8_t strength=0,vitality=0,dexterity=0,intelligence=0;
    std::uint16_t armor=0,hair=0;
    std::uint32_t playMinutes=0,guildId=0;
    std::string guildName;
    std::int32_t x=0,y=0;
    // Address is the four raw network-order IPv4 bytes from the roster.
    std::uint32_t address=0;
    std::uint16_t port=0;
    std::uint8_t skillGroup=0;
    bool changeName=false;
};

enum class ArenaMode { None, CannotAttack, Fighting };
struct GuildMate {
    std::string name;
    unsigned grade=0,level=0;
    bool online=false;
};
struct ShopListing {
    ItemPosition pos;
    InventoryItem item;
    unsigned price=0,height=1;
};
struct MarketState {
    std::map<unsigned,InventoryItem> stored;
    std::map<std::uint32_t,std::string> signs;
    unsigned capacity=0,revision=0;
    bool password=false,wrong=false;
};
struct TradeState {
    std::array<std::vector<unsigned>,2> order;
    std::map<unsigned,unsigned> heights;
    std::map<unsigned,unsigned> sources;
    std::uint32_t peer=0;
    std::uint64_t revision=0;
    std::string name;
    std::array<std::map<unsigned,InventoryItem>,2> items;
    std::array<unsigned,2> gold{};
    std::array<bool,2> accepted{};
    bool waiting=false,unsupported=false;
};
enum class GuildWarPhase : unsigned { Sent=1, Received=3, Waiting=4, Active=6 };
struct GuildWarStatus {
    GuildWarPhase phase=GuildWarPhase::Sent;
    unsigned type=0;
    std::int32_t ours=0,theirs=0;
};
// Last arena closed by the server in this login. The score alone does not decide the winner.
struct ArenaResult {
    std::uint32_t character=0,guild=0,rival=0;
    unsigned type=0;
    std::int32_t ours=0,theirs=0;
    std::string rivalName;
};
struct SocialState {
    std::map<std::uint32_t,std::string> guildNames;
    std::map<std::uint32_t,GuildWarStatus> wars;
    std::uint64_t warRevision=0;
    const GuildWarStatus* ArenaWar(const std::string& map)const{
        const unsigned type=map=="metin2_map_t4"?2:map=="metin2_map_t3"?1:0;
        // Field wars take place on ordinary maps, without a private arena.
        if(map.empty())return nullptr;
        const GuildWarStatus* match=nullptr;
        for(const auto& entry:wars){
            const auto& war=entry.second;
            if(war.type!=type||war.phase!=GuildWarPhase::Active)continue;
            if(match)return nullptr;
            match=&war;
        }
        return match;
    }
    std::string WarAction(const std::string& command)const;
    bool canFound=false,leader=false;
    std::map<std::string,bool> friends;
    std::deque<std::string> requests;
    std::map<std::uint32_t,GuildMate> members;
    std::string guildName,invitedBy;
    std::uint32_t guildId=0,invitation=0;
    unsigned level=0,capacity=0;
};
struct WhisperLine {
    std::string peer,text;
    bool outgoing=false;
    unsigned type=0;
    std::uint64_t sequence=0;
};
struct PartyMember {
    std::string name;
    std::uint32_t vid=0;
    unsigned role=0,hp=255;
};
struct PartyState {
    std::map<std::uint32_t,PartyMember> members;
    std::uint32_t self=0,inviter=0,revision=0;
    unsigned distribution=0;
    bool Leader()const{
        const auto it=members.find(self);
        return it!=members.end()&&it->second.role==1;
    }
};
inline constexpr unsigned WarFlagIndex(std::uint32_t high){
    return (high&8u)?1u:(high&16u)?2u:(high&32u)?3u:0u;
}
struct GameWorld {
    bool mainCharacterReady=false,pointsReady=false;
    std::uint32_t vid=0,mountVnum=0;
    // AFF_WAR_FLAG1..3 are flags 36..38 (one-based) in the server's affect.h.
    unsigned carryingWarFlag=0;
    void SetWarFlag(std::uint32_t highAffects){
        carryingWarFlag=WarFlagIndex(highAffects);
    }
    std::uint16_t race=0,appearanceRace=0;
    std::string name;
    std::string music;
    float musicVolume=.5f;
    std::int32_t x=0,y=0,z=0;
    std::uint8_t empire=0,skillGroup=0;
    ArenaMode arenaMode=ArenaMode::None;
    std::uint32_t arenaUpdates=0;
    std::array<std::int32_t,255> points{};
    std::uint32_t packetsReceived=0,ignoredPackets=0,entitiesSeen=0,itemsSeen=0;
    std::uint64_t experienceGained=0;
    // Only received server positions, never local prediction or a MOVE ack.
    std::uint32_t positionUpdates=0;
};

enum class CharacterAttribute { Vitality, Intelligence, Strength, Dexterity };
enum class AttributeUpgrade { Idle, Pending, Confirmed, Unconfirmed };
inline constexpr unsigned SkillRangeBonusPoint=34;
inline double SkillTargetRange(const GameWorld& world,double base){
    // PythonPlayerSkill::__GetSkillTargetRange adds POINT_BOW_DISTANCE * 100
    // for skill targeting, including Shaman support. Use wide arithmetic.
    return std::max(0.,base+double(world.points[SkillRangeBonusPoint])*100.);
}
inline double OffensiveTargetRange(const GameWorld& world,const OffensiveRule& rule,std::uint16_t race){
    // PC __ProcessEnemySkillTargetRange subtracts 200 from the distance to
    // IS_HUGE_RACE(2493). It does not enlarge the skill's actual hit spheres.
    const double range=SkillTargetRange(world,rule.castRange);
    // PC skips the approach when the skill table and bow bonus give zero.
    if(rule.id==DragonShotSkillId&&range==0.)return std::numeric_limits<double>::infinity();
    return range+(race==2493?200.:0.);
}
constexpr std::array<unsigned,4> CharacterAttributePoints{13,15,12,14};
constexpr unsigned UnspentAttributePoint=26;

struct GameMovement {
    bool clockReady=false,moving=false,hasRequestedPosition=false;
    bool hasWalkingRequest=false,walkingRequested=false;
    bool walkModeReady=false,walking=false;
    // Queued and socket-sent frames are transport diagnostics, not acceptance.
    std::uint32_t movePacketsQueued=0,stopPacketsQueued=0;
    std::uint32_t movePacketsSent=0,stopPacketsSent=0;
    std::uint32_t walkModePacketsQueued=0,walkModePacketsSent=0;
    std::int32_t lastRequestedX=0,lastRequestedY=0;
    std::uint32_t lastPacketTime=0;
};

// Actor identity and coordinates are received data. Names remain in memory;
// diagnostics should expose aggregate counts rather than names or VIDs.
struct RemoteSwordCast {
    std::uint32_t serial=0,startedMs=0,target=0,targetGeneration=0;
    std::int32_t x=0,y=0,targetX=0,targetY=0;
    float heading=0;
    bool active=false,aimed=false;
};
struct RemoteClassProjectile {
    unsigned skill=0;
    std::uint32_t startedMs=0,launchedMs=0;
    std::int32_t x=0,y=0,targetX=0,targetY=0;
    bool launched=false;
    std::uint32_t target=0,targetGeneration=0;
    float heading=0;
    bool poseInterrupted=false;
    unsigned grade=0;
};
struct RemoteBasicSwing {
    unsigned step=0; // Zero is idle. The network's eight combo slots are 14 through 21.
    std::uint32_t startedMs=0;
    float heading=0;
    std::uint32_t serial=0,weapon=0;
};
inline constexpr unsigned RemoteBasicSwingStep(unsigned function,unsigned argument){
    if(function==2||(function==3&&argument==13))return 1;
    if(function==3&&argument>=14&&argument<=21)return argument-13;
    return 0;
}
struct RemoteSkillMotion {
    unsigned skill=0;
    std::uint32_t startedMs=0;
    std::int32_t x=0,y=0;
    float heading=0;
    unsigned grade=0;
    unsigned motionCount=0;
    RemoteFlyTarget aim{};
    std::vector<RemoteFlyTarget> fan{};
};
struct RemoteSkillAura {unsigned skill,flag,alternate=0;};
inline constexpr unsigned FearAffectFlag=21,DarkProtectionAffectFlag=26,FlameSpiritAffectFlag=27;
inline constexpr unsigned DispelAffectFlag=33;
inline constexpr std::array<RemoteSkillAura,13> RemoteSkillAuras{{
    {3,15}, {4,16}, {19,17,34},
    {FeatherWalkSkillId,18}, {EnchantedBladeSkillId,20}, {EnchantedArmorSkillId,22},
    {BlessingSkillId,23}, {ReflectSkillId,24}, {SwiftSkillId,25}, {DarkProtectionSkillId,DarkProtectionAffectFlag},
    {DragonAidSkillId,30}, {AttackBuffSkillId,31}, {FlameSpiritSkillId,FlameSpiritAffectFlag}
}};
inline constexpr unsigned SkillAuraPulseDurationMs=780;
inline constexpr std::uint16_t DarkSummonMaleRace=36100,DarkSummonFemaleRace=36101;
inline constexpr bool IsDarkSummonRace(std::uint16_t race){
    return race==DarkSummonMaleRace||race==DarkSummonFemaleRace;
}

enum class DuelState { None, Requested, Challenge, Revenge, Fighting };
struct GameActor {
    float renderScale=1.f;
    std::uint32_t vid=0;
    std::uint8_t type=0;
    std::uint16_t race=0,movingSpeed=0,attackSpeed=0;
    std::int32_t x=0,y=0,z=0;
    float rotation=0;
    std::array<std::uint16_t,4> parts{};
    std::array<std::uint32_t,2> affects{};
    std::uint8_t stateFlags=0,empire=0,pkMode=0;
    std::uint32_t guildId=0,level=0,mountVnum=0;
    std::int16_t alignment=0;
    std::string name;
    bool nameReceived=false,walking=false,dead=false,stunned=false,pvpFightWithLocal=false,guildWarWithLocal=false;
    DuelState duel=DuelState::None;
    // Interpolation uses a local monotonic clock, independent of PING changes.
    // x/y remain the last server coordinates while startX/Y is the sampled
    // presentation position reached before the latest MOVE was received.
    float startX=0,startY=0;
    std::int32_t targetX=0,targetY=0;
    std::uint32_t movementStartedMs=0,durationMs=0,moveServerTimeMs=0;
    std::uint8_t moveFunction=0,moveArgument=0;
    // Received presentation events, independent of locomotion snapshots.
    std::uint32_t generation=0,attackSerial=0,attackStartedMs=0,hitSerial=0,hitStartedMs=0,deathStartedMs=0;
    RemoteSwordCast swordCast;
    RemoteClassProjectile classProjectile;
    RemoteSkillMotion meleeSkill,buffCast;
    RemoteBasicSwing basicSwing;
    std::uint32_t basicSwingSerial=0;
    RemoteFlyTarget flyTarget;
    std::uint32_t dispelStartedMs=0;
    std::array<std::uint32_t,RemoteSkillAuras.size()> auraPulseStartedMs{};
    std::uint32_t auraPulseMask=0;
};
struct GameActorPose {
    float x=0,y=0,z=0,rotation=0;
    bool moving=false,walking=false,dead=false,stunned=false;
};
struct GameActorStats {
    std::uint32_t added=0,replaced=0,removed=0,updated=0,moves=0,synced=0,dropped=0,unknown=0,durationFallbacks=0,attackApproaches=0;
    std::uint32_t attacks=0,hits=0,deaths=0;
};

// A request is not a server acknowledgement. Only GC_TARGET for requestedVid
// confirms vid and exposes the real enemy HP percentage. The original client
// does not display merchant/NPC HP. No absolute HP or name is in this packet.
struct GameTarget {
    std::uint32_t requestedVid=0,vid=0;
    std::uint8_t hpPercent=0;
    bool hpKnown=false;
    std::uint32_t hpArenaUpdate=0; // HP updates reopen the PC target board in packet order.
    std::uint32_t requestsQueued=0,requestsSent=0,clearRequestsQueued=0,clearRequestsSent=0;
    std::uint32_t updatesReceived=0,staleUpdates=0,clears=0,revision=0;
};

inline bool IsCombatTargetType(std::uint8_t type){
    // Original character types MONSTER and STONE.
    return type==0||type==2;
}
inline bool ActorHasAffect(const GameActor& actor,unsigned flag){
    // The server numbers affect flags starting at one.
    if(!flag||flag>actor.affects.size()*32)return false;
    const auto bit=flag-1;
    return (actor.affects[bit/32]&(std::uint32_t(1)<<(bit%32)))!=0;
}
inline bool IsPlayerActor(const GameActor& actor){
    constexpr unsigned invisibility=2,stealth=19;
    return actor.type==6&&actor.race<8&&actor.nameReceived&&
        !ActorHasAffect(actor,invisibility)&&!ActorHasAffect(actor,stealth);
}
// CInstanceBase::IsAttackableInstance for two players without a duel or a war:
// a different empire always makes a player hostile, and the killer mark (state
// bit 3) does it too unless both share a party.
inline bool IsHostilePlayer(const GameWorld& world,const GameActor& actor,bool companion=false){
    constexpr std::uint8_t killer=1u<<3;
    return actor.type==6&&world.vid&&actor.vid&&actor.vid!=world.vid&&
        ((!companion&&(actor.stateFlags&killer))||(world.empire&&actor.empire&&actor.empire!=world.empire));
}
inline bool IsSupportAlly(const GameWorld& world,const GameActor& actor){
    // PC ONLY_FOR_ALLIANCE excludes attackable players. Arena mode takes
    // precedence over empire and ordinary PVP, including during a pause.
    return world.vid&&actor.vid&&actor.vid!=world.vid&&IsPlayerActor(actor)&&!actor.dead&&
        !actor.pvpFightWithLocal&&(world.arenaMode!=ArenaMode::None||
            (world.empire&&actor.empire==world.empire));
}
inline std::uint32_t RemoteSkillAuraMask(const GameActor& actor){
    if(actor.dead||!IsPlayerActor(actor))return 0;
    std::uint32_t mask=0;
    for(unsigned i=0;i<RemoteSkillAuras.size();++i){
        const auto& aura=RemoteSkillAuras[i];
        if(ActorHasAffect(actor,aura.flag)||ActorHasAffect(actor,aura.alternate))mask|=std::uint32_t(1)<<i;
    }
    return mask;
}
inline bool IsHorseMount(std::uint32_t race){return race>=20101&&race<=20109;}
inline bool IsBeginnerHorse(std::uint32_t race){return IsHorseMount(race)&&race<=20103;}
inline std::uint32_t VisibleHorse(const GameActor& actor){
    return IsPlayerActor(actor)&&!actor.dead&&IsHorseMount(actor.mountVnum)?actor.mountVnum:0;
}
inline bool IsSelectableActorType(std::uint8_t type){
    return IsCombatTargetType(type)||type==1;
}
inline bool IsSelectableActor(const GameActor& actor){
    return IsSelectableActorType(actor.type)||IsPlayerActor(actor);
}
// GC_TARGET is rounded: 0% is not GC_DEAD. A server-stunned monster can
// still receive the finishing hit, as in the original PC client.
inline bool IsDispelPlayerTarget(const GameActor& actor){
    return actor.vid&&!actor.dead&&actor.pvpFightWithLocal&&IsPlayerActor(actor);
}
inline bool IsBasicAttackEnemy(const GameActor& actor){
    return actor.vid&&!actor.dead&&(IsCombatTargetType(actor.type)||IsDispelPlayerTarget(actor));
}
inline bool IsAttackableMeleeTarget(const GameActor& actor,const GameTarget& target){
    return IsBasicAttackEnemy(actor)&&target.requestedVid==actor.vid&&target.vid==actor.vid&&
        (IsCombatTargetType(actor.type)?target.hpKnown:actor.pvpFightWithLocal);
}
inline bool IsAttackableOffensiveTarget(unsigned skill,const GameActor& actor,const GameTarget& target){
    const auto* rule=OffensiveSkillRule(skill);
    return (IsCombatTargetType(actor.type)&&IsAttackableMeleeTarget(actor,target))||
        (rule&&IsDispelPlayerTarget(actor)&&
         actor.vid==target.requestedVid&&actor.vid==target.vid);
}

// Received damage is an event, not an attack acknowledgement or an HP total.
// The latest event is diagnostic state; presentation must not subtract it from
// POINT_HP or GC_TARGET. Flags and signed amount retain the server's bytes.
struct GameDamage {
    std::uint32_t victimVid=0;
    std::uint8_t flags=0;
    std::int32_t amount=0;
};
inline constexpr std::uint8_t DodgedDamageFlag=1u<<2;
inline constexpr std::uint8_t BlockedDamageFlag=1u<<3;
inline constexpr std::uint8_t AvoidedDamageFlags=DodgedDamageFlag|BlockedDamageFlag;
inline constexpr std::uint8_t CriticalDamageFlag=1u<<5;
struct GameDamagePopup {
    GameDamage damage;
    std::uint32_t receivedMs=0;
    float x=0,y=0,z=0;
    std::uint64_t sequence=0;
    bool received=false;
};
struct GameExperienceFlight {
    std::uint32_t receivedMs=0;
    float x=0,y=0,z=0;
};
// GC_CREATE_FLY carries only the original effect type and two actor IDs.
struct GameSkillFlight {
    std::uint64_t sequence=0;
    std::uint32_t receivedMs=0,source=0,target=0,targetGeneration=0;
    GameActorPose origin,destination;
};
using GameFlameSpiritFlight=GameSkillFlight;
enum class LadderAction { Open, Close, Rank, Roster, Challenge, Join, Leave };
struct LadderRow {unsigned place=0;bool bot=false;std::uint32_t id=0;unsigned division=1;int points=0,wins=0,losses=0,low=0,high=0;bool locked=false;std::string name;};
struct LadderFighter {std::string name;unsigned job=0,level=1,tone=0;int skill=0,power=100;};
struct LadderMatch {std::uint32_t id=0;unsigned kind=0,warmup=0,remaining=0;int score[3]={};std::string rival;};
struct LadderHud {unsigned kind=0,team=0,lives=0,division=0;int score[3]={},target=0,remaining=0,warmup=0,recover=0;std::string rival;};
struct LadderState {
    std::uint32_t guild=0;bool leader=false;unsigned cleared=0,target=0,expected=0;std::uint64_t revision=0;
    std::vector<LadderRow> rows;std::map<std::uint32_t,std::vector<LadderFighter>> rosters;
    std::vector<LadderMatch> matches;std::map<std::uint32_t,std::string> titles;LadderHud hud;
};
enum class FieldAction { Ride, Feed, SendBack, Sync, Close, Accept, Trial, Return, Claim,
                         Summon, Hide, Attack, Follow, Skill, Fish, Mine, TogglePetAuto };
struct FieldState {
    enum class Fishing { Idle, Waiting, Bite, Success, Failed };
    struct Pet {
        int level=0,hp=0,maxHp=0,energy=0,experience=0,next=0,points=0;
        std::array<int,4> ranks{};
        int automatic=0;
    };
    struct Cost { int gold=0,essence=0,level=0; };
    static Cost UpgradeCost(int rank){
        constexpr Cost costs[]={{1000000,1,20},{10000000,2,40},{50000000,4,60},{200000000,8,80}};
        return rank>=1&&rank<=4?costs[rank-1]:Cost{};
    }
    int essence=0;
    bool CanToggleAuto(unsigned role,unsigned slot)const{
        return synced&&unlocked&&role<pets.size()&&active==int(role)&&
               slot>=1&&slot<=3&&pets[role].ranks[slot]>0;
    }
    bool CanTrain(unsigned role,unsigned slot,int expected,std::int64_t gold)const{
        if(!synced||!unlocked||role>=pets.size()||slot>=4)return false;
        const auto& pet=pets[role];const auto cost=UpgradeCost(expected);
        return cost.gold&&pet.ranks[slot]==expected&&pet.points>0&&pet.level>=cost.level&&
            gold>=cost.gold&&essence>=cost.essence;
    }
    std::array<Pet,5> pets{};
    int active=-1,bossMask=0;
    bool synced=false,unlocked=false,accepted=false;
    Fishing fishing=Fishing::Idle;
    std::uint32_t fish=0,ore=0;
    unsigned swings=0,digSequence=0;
    std::uint64_t revision=0;
};
struct GameChatLine {
    std::uint8_t channel=0;
    std::string text;
    std::uint64_t sequence=0;
    std::time_t receivedAt=0;
};
struct GameCombat {
    bool dead=false,stunned=false;
    std::uint32_t attacksQueued=0,attacksSent=0;
    std::uint32_t damagePacketsReceived=0,unknownDamagePackets=0,revision=0;
    std::uint32_t ownDamagePackets=0,targetDamagePackets=0,selectedEnemyDeaths=0;
    std::uint32_t selectedContacts=0,otherContacts=0;
    std::uint32_t ownDeathPackets=0,deathPhases=0;
    std::uint32_t comboMotionsQueued=0,comboMotionsSent=0;
    GameDamage lastDamage;
};

// Single polling-thread owner. Numeric IPv4 only. Receives the real account
// roster and explicitly selected world session. Actions require explicit calls.
struct GameDarkAura {
    std::int32_t x=0,y=0;
    unsigned radius=0;
    std::uint32_t appearsMs=0,expiresMs=0;
};

class GameClient {
public:
    using Endpoint=GameEndpoint;
    using State=GameState;
    GameClient();
    ~GameClient();
    GameClient(const GameClient&)=delete;
    GameClient& operator=(const GameClient&)=delete;
    bool Start(const Endpoint&,const std::string& login,std::uint32_t loginKey,std::uint32_t timeoutMs=10000);
    bool SelectCharacter(std::uint8_t slot);
    bool CanUpgradeAttribute() const;
    bool UpgradeAttribute(CharacterAttribute attribute);
    AttributeUpgrade AttributeUpgradeState() const;
    const GameQuestJournal& Quests() const;
    std::uint16_t GuildWarLetter(std::uint32_t rival) const;
    bool OpenQuest(std::uint16_t id,bool details);
    const GameQuestRoute& QuestRoute() const;
    bool ListQuestDestinations(std::uint16_t id);
    bool StartQuestRoute(unsigned destination);
    bool ReplanQuestRoute(QuestWaypoint obstacle);
    void StopQuestRoute();
    void FinishQuestRoute();
    // Call only after the map resources have loaded. Requires MAIN and POINTS.
    bool EnterWorld();
    void EnableWorldTransfers(std::vector<std::uint16_t> gamePorts);
    const GameWorldTransfer& WorldTransfer() const;
    bool ContinueWorldTransfer();
    void DeclineWorldTransfer();
    // Global game coordinates and degrees, as in the PC CG_MOVE protocol.
    // Nonblocking: true means queued, not accepted by the server. Poll drains
    // the encrypted stream. World().x/y remain received server coordinates.
    // MOVE is bounded to 500 units per request and one request per 100 ms;
    // the caller must additionally check map bounds, collision and speed.
    bool SendMove(std::int32_t x,std::int32_t y,float headingDegrees);
    // FUNC_WAIT ends an active movement, including immediately after MOVE.
    bool SendStop(std::int32_t x,std::int32_t y,float headingDegrees);
    // Original fixed /set_walk_mode or /set_run_mode server command. The
    // server consumes it before public chat; no arbitrary text is accepted.
    // A request and received GC_WALK_MODE state are recorded separately.
    bool SetWalking(bool walking);
    // Original CG_TARGET, with zero to clear. Accepts only a live announced
    // enemy/NPC; the caller must also check on-screen visibility and distance.
    // Repeated identity requests are ignored, changes are limited to 100 ms,
    // and clearing remains immediate. Returns true only when a frame is queued.
    bool SendTarget(std::uint32_t vid);
    const GameTarget& Target()const;
    // One basic CG_ATTACK (type 0), never an automatic repeat or skill. Only
    // the acknowledged, living enemy target within 250 units is eligible.
    // Uses the latest requested player position for a conservative local
    // distance guard; the server still decides position, range and damage.
    // Caller must provide the matching melee weapon/motion and visibility.
    // Rejects movement, modal NPC/item operations, death/stun and rapid calls.
    // True means queued; neither it nor attacksSent confirms a landed hit.
    bool SendMeleeAttack(std::uint32_t vid);
    bool SendBowAttack(std::uint32_t vid,std::uint32_t bowVnum);
    bool BeginBowAttack(std::uint32_t vid,std::uint32_t bowVnum,float headingDegrees);
    void CancelBowAttack();
    // Original warrior sword combo type 0. Queues CG_MOVE/FUNC_COMBO with
    // arguments 14..17 at the current requested position, without displacement.
    // A motion grants one timed impact; no hit is confirmed by this call.
    bool BeginMeleeCombo(std::uint32_t vid,unsigned step,float headingDegrees,
                         input::SwordStyle style=input::SwordStyle::OneHand);
    // Stops future impacts, retaining recovery time to prevent restart spam.
    // A combo begun with VID zero swings in place. Resolve its impact even
    // if there is no enemy within range and in front of the actor.
    // A preferred VID takes priority only if still selected and in the sweep.
    bool ResolveFreeMeleeImpact(std::uint32_t preferredVid=0,bool selectOnContact=false);
    bool SyncMeleePosition(std::int32_t x,std::int32_t y,float headingDegrees);
    void CancelMeleeCombo();
    const GameCombat& Combat()const;
    const std::deque<GameDamagePopup>& DamagePopups()const;
    const std::deque<GameExperienceFlight>& ExperienceFlights()const;
    const std::deque<GameFlameSpiritFlight>& FlameSpiritFlights()const;
    const std::deque<GameSkillFlight>& LightningJumps()const;
    const FieldState& Field()const;
    const LadderState& Ladder()const;
    bool LadderRequest(LadderAction action,std::uint32_t id=0);
    bool TrainPet(unsigned role,unsigned slot,int expectedRank);
    bool FieldRequest(FieldAction action,std::uint32_t argument=0);
    bool SendLocalChat(const std::string& text);
    bool RequestDuel(std::uint32_t vid);
    // A live, in-range actor for a challenge shortcut. Never grants permission to fight.
    const GameActor* PendingDuel()const;
    const PartyState& Party()const;
    bool InviteParty(std::uint32_t vid);
    bool AnswerParty(std::uint32_t inviter,bool accept);
    bool LeaveParty();
    bool SendPartyChat(const std::string& text);
    bool SendShoutChat(const std::string& text);
    unsigned ShoutCooldownSeconds()const;
    bool SendGuildChat(const std::string& text);
    const SocialState& Social()const;
    const ArenaResult* LastArenaResult()const;
    bool RequestFriend(const std::string& peer);
    bool RemoveFriend(const std::string& peer);
    bool AnswerFriend(const std::string& peer,bool accept);
    bool FoundGuild(const std::string& name);
    bool SendGuildWarCommand(const std::string& command);
    bool SetGuildGrade(std::uint32_t pid,unsigned grade);
    const TradeState& Trade()const;
    bool StartTrade(std::uint32_t vid);
    bool OfferItem(ItemPosition pos,const InventoryItem& expected,unsigned height=1);
    bool OfferYang(unsigned amount);
    const MarketState& Market()const;
    bool RequestStorage();
    bool UnlockStorage(const std::string& password);
    bool CloseStorage();
    bool MoveStorage(bool deposit,unsigned bag,unsigned slot,const InventoryItem& expected);
    bool PublishShop(const std::string& title,const std::vector<ShopListing>& items);
    bool VisitShop(std::uint32_t vid);
    bool EndShop();
    bool AcceptTrade(std::uint64_t revision);
    bool CancelTrade();
    bool InviteGuild(std::uint32_t vid);
    bool AnswerGuild(std::uint32_t id,bool accept);
    bool SendWhisper(const std::string& peer,const std::string& message);
    const std::deque<WhisperLine>& Whispers()const;
    const std::deque<GameChatLine>& ChatLines()const;
    const GameSkills& Skills()const;
    bool UseSelfSkill(unsigned id,float headingDegrees);
    // PC support skills redirect an acknowledged enemy selection to self.
    bool UseSupportSkill(unsigned id,std::uint32_t allyVid,float headingDegrees);
    bool UseAimedSkill(unsigned id,std::int32_t x,std::int32_t y,std::int32_t mapBaseY,float headingDegrees);
    unsigned DarkAuraAimRadius()const;
    const std::map<std::uint32_t,GameDarkAura>& DarkAuras()const;
    bool CanSupportTarget(unsigned id,std::uint32_t allyVid)const;
    // Original player /skillup command; levels and points change only on GC.
    bool UpgradeSelfSkill(unsigned id);
    unsigned SkillCooldownMs(unsigned id)const;
    unsigned SkillActiveMs(unsigned id)const;
    const GameSkillEffect* SkillEffect(unsigned id)const;
    unsigned SkillCastMs()const;
    bool UpgradeSkill(unsigned id);
    // Original circular palbang event: one typed hit per announced enemy,
    // only in its 200 ms source window, within 200 units and at most 12.
    bool PrepareWarriorCharge(std::uint32_t victim);
    bool BeginOffensiveSkill(unsigned id,std::uint32_t victim,float headingDegrees,const std::vector<std::uint32_t>& visible={});
    double OffensiveElapsed()const;
    bool SyncRollingDaggerPosition(std::int32_t x,std::int32_t y,float heading);
    bool SyncQuickAttackWarp(std::uint32_t victim,std::uint32_t generation,std::int32_t x,std::int32_t y,float heading);
    bool PulseOffensiveSkill(const std::vector<std::uint32_t>& visibleEnemies,unsigned event=3);
    void CancelOffensiveSkill(); // retain cooldown/recovery
    const GameOffensiveSkill& OffensiveSkill()const;
    const GameGroundItems& GroundItems()const;
    // Nearby announced item; foreign reservations rejected. DEL plus an
    // inventory/Yang increase is observed, never inferred from socket send.
    bool PickUpItem(std::uint32_t vid);
    const GameRevival& Revival()const;
    // Original /restart_here. Confirmation needs CloseRestartWindow, a fresh
    // own ADD with non-dead state and positive server HP, in any packet order.
    bool ReviveHere();
    // /restart_town requests the server's recall point or the guild base.
    // A server transfer starts a new world session instead of an in-place revive.
    bool ReviveAtTown();
    // Dialogues and NPC shop sessions. Item operations below remain server-authoritative.
    bool ClickNpc(std::uint32_t vid);
    bool GiveTowerKey(unsigned vid,unsigned slot,const InventoryItem& expected);
    bool AnswerDialogue(unsigned answer);
    bool CloseDialogue();
    bool CancelDialogue();
    bool SubmitQuestText(std::uint32_t revision,const std::string& text);
    bool SubmitQuestItem(std::uint32_t revision,unsigned cell,const InventoryItem& expected);
    bool CloseShop();
    const GameNpcInteraction& NpcInteraction()const;
    const GameInventory& Inventory()const;
    const WorkshopState& Workshop()const;
    bool AskSmith(unsigned vid,unsigned slot,const InventoryItem&,unsigned scrollSlot=270);
    bool PrepareCraft(unsigned recipe);
    bool ConfirmWorkshop(unsigned revision);
    void CancelWorkshop();
    bool SyncInventory();
    bool SplitTradeStack(ItemPosition from,ItemPosition to,const InventoryItem& expected,unsigned amount);
    bool MoveItem(ItemPosition from,ItemPosition to);
    // One consumable from the main bag. Caller offers supported prototype
    // types only and holds this complete snapshot across confirmation. Success
    // requires a received one-unit decrease/removal, never just a socket write.
    bool UseItem(ItemPosition,const InventoryItem& expected);
    bool BuyShopItem(unsigned position,std::uint32_t expectedVnum,std::uint32_t expectedPrice);
    bool QuoteSale(ItemPosition);
    bool QuoteBatchSale(const std::vector<ItemPosition>&);
    bool ConfirmSale(std::uint32_t token);
    bool SortInventory();
    bool ExpandInventory(unsigned expectedRank);
    // Explicit account operations; not used by the Android UI in this phase.
    bool ChooseEmpire(std::uint8_t empire);
    bool CreateCharacter(std::uint8_t slot,const std::string& name,std::uint16_t race=0,std::uint8_t shape=0);
    bool DeleteCharacter(std::uint8_t slot,const std::string& social);
    // Keep polling while Connected(), including Roster: the existing socket
    // stays open and answers encrypted server pings without extending login.
    void Poll();
    void Cancel();
    State GetState() const;
    bool Busy() const;
    bool Connected() const;
    bool Secure() const;
    const std::string& Code() const;
    const std::string& Message() const;
    const std::array<GameCharacter,4>& Characters() const;
    const GameWorld& World() const;
    const m2::ui::PlayerHudState& PlayerHud()const;
    const GameMovement& Movement() const;
    static constexpr std::size_t MaxActors=4096;
    const std::map<std::uint32_t,GameActor>& Actors()const;
    const GameActorStats& ActorStats()const;
    GameActorPose SampleActor(const GameActor&)const;
    static GameActorPose SampleActorAt(const GameActor&,std::uint32_t monotonicMs);
    static std::uint32_t ActorTimeMs();
    // Estimated monotonic server milliseconds, synchronized from key/PING.
    // GC_TIME is epoch metadata and never participates in this clock.
    std::uint32_t ServerTimeMs() const;
    std::uint8_t Empire() const;
    std::uint32_t PingsAnswered() const;
    std::uint16_t LastPacketHeader() const;
    std::uint16_t LastPacketLength() const;
    // Bounded header/length metadata only, never payloads or credentials.
    const std::string& PacketTrace() const;
    static const char* StateName(State);
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
