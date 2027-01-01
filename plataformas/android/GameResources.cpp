#include "SkillAuraBatch.h"
#include "NearbyMix.h"
#include "WorldFrameGate.h"
#include "WorldMemoryPolicy.h"
#include <m2/model/RemoteBowAttack.h>
#include <m2/model/BowLocomotion.h>
#include <m2/model/LoopSoundCursor.h>
#include <m2/model/RootMotion.h>
#include <cstdlib>
#include <m2/input/BowAttack.h>
#include "GameResources.h"
#include <m2/input/StrikeTouch.h>
#include "PythonRuntime.h"
#include "TextInput.h"
#include "TerrainView.h"
#include "SkyView.h"
#include "PortalGlow.h"
#include "CameraClearance.h"
#include "ObjectView.h"
#include "TreeView.h"
#include "WaterView.h"
#include "DynamicShadowView.h"
#include <m2/world/ShadowCadence.h>
#include "CharacterView.h"
#include "EffectView.h"
#include "EffectGlState.h"
#include "ActivityCall.h"
#include <m2/effects/BakedEffect.h>
#include "FlightLifetime.h"
#include "EffectPass.h"
#include <m2/effects/FlameSpiritOrbit.h>
#include <m2/effects/DarkProtection.h>
#include <m2/effects/FlameSpiritFlight.h>
#include <m2/effects/SwordShotFlight.h>
#include <m2/effects/ShamanProjectileFlight.h>
#include <m2/model/AttachmentPose.h>
#include <m2/effects/ParticleAttachment.h>
#include <m2/model/AnimationSet.h>
#include <m2/model/SkillBodyMotion.h>
#include "ActorView.h"
#include <m2/model/ModelData.h>
#include <m2/model/Skinning.h>
#include <m2/model/LocalPose.h>
#include <m2/model/ActorMotion.h>
#include <m2/model/ActorResidency.h>
#include <m2/world/MapTerrain.h>
#include <m2/world/TerrainNavigation.h>
#include <m2/world/TerrainScene.h>
#include <m2/world/WorldCollision.h>
#include <m2/world/CameraWave.h>
#include <m2/world/ActorShadow.h>
#include <m2/world/ActorPicking.h>
#include <m2/net/AuthClient.h>
#include <m2/net/GameClient.h>
#include <m2/input/SwordCombo.h>
#include <m2/input/TouchControls.h>
#include <m2/input/LeaveCountdown.h>
#include <m2/input/AnalogMovement.h>
#include <rapidjson/document.h>
#include "d3d9lite.h"
#include <m2/assets/PackReader.h>
#include <m2/assets/TextureDecoder.h>
#include <m2/assets/SubImage.h>
#include <android/asset_manager.h>
#include <android/input.h>
#include <android/log.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <sodium.h>
#include <unistd.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <EGL/egl.h>
#include <jni.h>
#include <cstdio>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <iterator>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <malloc.h>
#include <android/api-level.h>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

namespace {
using namespace m2::assets;
// Drop unused allocator pages only after a load batch, never in the draw loop.
void ReleaseLoadingPages(){
    if(android_get_device_api_level()>=28)mallopt(M_PURGE,0);
}
constexpr const char* Ui = "d:/ymir work/ui/";
constexpr float CanvasWidth = 1024, CanvasHeight = 768;
struct Rect { float x, y, w, h; };
struct LocalRenderPose {
    std::array<float,3> position;
    float heading;
    std::optional<m2::model::Matrix4> tilt={};
};
struct LocalWeaponFrame {
    std::array<m2::model::Matrix4,2> attachments{};
    std::size_t count=0;
    std::uint32_t sampledFrame=0;
};
struct Texture { unsigned id = 0; unsigned w = 0, h = 0; };
struct Sprite { Texture texture; float l = 0, t = 0, r = 1, b = 1; };
struct Vertex { float x, y, z, rhw; std::uint32_t color; float u, v; };
struct Glyph { int x=0,y=0,w=0,h=0,left=0,top=0,advance=0; };
struct PythonElement { std::string name,type,text,sprite,down;Rect rect{};float textCenter=0,baseline=0; };
std::vector<unsigned> Codepoints(const std::string& text) {
    std::vector<unsigned> result;
    result.reserve(text.size());
    for(std::size_t i=0;i<text.size();) {
        const auto c=static_cast<unsigned char>(text[i++]);unsigned value=c;
        if(c>=0xc2 && c<=0xdf && i<text.size())value=((c&31)<<6)|(static_cast<unsigned char>(text[i++])&63);
        else if(c>=0xe0 && c<=0xef && i+1<text.size()) {value=(c&15)<<12;value|=(static_cast<unsigned char>(text[i++])&63)<<6;value|=static_cast<unsigned char>(text[i++])&63;}
        else if(c>=0xf0 && c<=0xf4 && i+2<text.size()) {value=(c&7)<<18;value|=(static_cast<unsigned char>(text[i++])&63)<<12;value|=(static_cast<unsigned char>(text[i++])&63)<<6;value|=static_cast<unsigned char>(text[i++])&63;}
        else if(c>=0x80)value='?';
        result.push_back(value<256?value:'?');
    }
    return result;
}
std::string Quote(const std::string& value) {
    std::string out = "\"";
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') out += '\\';
        if (c >= 32) out += static_cast<char>(c);
    }
    return out + '"';
}
std::string Hash(const unsigned char* bytes, std::size_t size) {
    unsigned char digest[crypto_hash_sha256_BYTES];
    crypto_hash_sha256(digest, bytes, size);
    char out[crypto_hash_sha256_BYTES*2+1];
    sodium_bin2hex(out,sizeof(out),digest,sizeof(digest));
    return out;
}
bool Inside(Rect r, float x, float y) { return x>=r.x && x<r.x+r.w && y>=r.y && y<r.y+r.h; }
std::atomic_bool streamingPaused{false};
std::atomic_bool modelTrimRequested{false};

enum class Diagnostic : std::size_t { Resources, Auth, Game, World, Count };
class DiagnosticWriter {
public:
    ~DiagnosticWriter(){
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            stopping_=true;
        }
        changed_.notify_one();
        if(worker_.joinable())worker_.join();
    }
    void Queue(Diagnostic kind,const std::string& directory,std::string contents){
        constexpr std::array<const char*,static_cast<std::size_t>(Diagnostic::Count)> names{
            "original-resources.json","auth-state.json","game-state.json","world-state.json"
        };
        const auto index=static_cast<std::size_t>(kind);
        Snapshot snapshot{directory+"/"+names[index],std::move(contents)};
        std::unique_lock<std::mutex> lock(mutex_);
        if(!worker_.joinable()){
            try{
                worker_=std::thread([this]{Run();});
            }catch(const std::system_error&){
                lock.unlock();
                Write(snapshot);
                return;
            }
        }
        pending_[index]=std::move(snapshot);
        lock.unlock();
        changed_.notify_one();
    }
private:
    struct Snapshot {std::string path,contents;};
    bool purgePending_=false;
public:
    // The writer already runs off the GL thread. Coalesce warnings while
    // writes are pending and never retain a model or a GL handle here.
    void ReleasePages(){
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if(!worker_.joinable())return;
            purgePending_=true;
        }
        changed_.notify_one();
    }
private:
    static void Write(const Snapshot& snapshot){
        const auto temporary=snapshot.path+".tmp";
        FILE* file=std::fopen(temporary.c_str(),"wb");
        if(!file)return;
        const auto bytes=std::fwrite(snapshot.contents.data(),1,snapshot.contents.size(),file);
        const auto closed=std::fclose(file);
        if(bytes!=snapshot.contents.size()||closed!=0||std::rename(temporary.c_str(),snapshot.path.c_str())!=0)
            std::remove(temporary.c_str());
    }
    void Run(){
        for(;;){
            std::optional<Snapshot> current;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                changed_.wait(lock,[this]{
                    return stopping_||purgePending_||std::any_of(pending_.begin(),pending_.end(),[](const auto& item){return item.has_value();});
                });
                for(std::size_t offset=0;offset<pending_.size();++offset){
                    const auto index=(next_+offset)%pending_.size();
                    if(!pending_[index])continue;
                    current=std::exchange(pending_[index],std::nullopt);
                    next_=(index+1)%pending_.size();
                    break;
                }
                if(!current && purgePending_){
                    purgePending_=false;
                    lock.unlock();
                    ReleaseLoadingPages();
                    continue;
                }
                if(!current)return; // Shutdown drains one latest snapshot per file.
            }
            try{
                Write(*current);
            }catch(const std::exception&){
                __android_log_print(ANDROID_LOG_WARN,"M2Portable","Unable to write diagnostic snapshot");
            }
        }
    }
    std::mutex mutex_;
    std::condition_variable changed_;
    std::array<std::optional<Snapshot>,static_cast<std::size_t>(Diagnostic::Count)> pending_;
    std::size_t next_=0;
    bool stopping_=false;
    std::thread worker_;
};
}

extern "C" JNIEXPORT void JNICALL Java_dev_metin2local_portable_GameActivity_nativeSetStreamingPaused(
    JNIEnv*,jclass,jboolean paused){
    streamingPaused.store(paused==JNI_TRUE,std::memory_order_relaxed);
}
extern "C" JNIEXPORT void JNICALL Java_dev_metin2local_portable_GameActivity_nativeRequestModelTrim(JNIEnv*,jclass){
    modelTrimRequested.store(true,std::memory_order_relaxed);
}

struct GameResources::Impl {
    ANativeActivity* activity = nullptr;
    std::string directory, error;
    mutable DiagnosticWriter diagnosticWriter;
    PackReader etc, icons, root, locale, scripts,outdoorA,outdoorB,outdoorC,outdoorA3,outdoorB3,outdoorC3,playerPc,playerPc2,npcPack,monsterPack;
    std::map<std::string,Texture> textures;
    std::map<std::string,Sprite> sprites;
    mutable std::set<std::string> missingSprites;
    std::map<std::string,std::string> records, packs;
    std::array<Glyph,256> glyphs{};
    std::vector<PythonElement> login;
    Texture font;
    bool ready=false,exitPressed=false,connectPressed=false;
    int focus=0,pythonVisits=0;
    int page=0, taps=0, transitions=0, initializations=0, width=0, height=0;
    float scale=1, originX=0, originY=0;
    Rect pythonButton{0,0,CanvasWidth,CanvasHeight},loginExit{},loginConnect{},userField{},passwordField{};
    m2::net::AuthClient auth;
    m2::net::AuthClient::State lastAuth=m2::net::AuthClient::State::Idle;
    m2::net::AuthEndpoint endpoint;
    m2::net::GameClient game;
    std::array<std::string,4> hudLabels{},hudTexts{};
    std::uint32_t hudTextRevision=~0u;
    std::uint64_t hudDraws=0;
    bool hudTextReady=false;
    m2::net::GameState lastGame=m2::net::GameState::Idle;
    m2::net::GameEndpoint gameEndpoint;
    std::array<Rect,4> slotButtons{};
    Rect selectLeft{384,646,192,43},selectRight{714,646,192,43},selectExit{96,674,176,54},selectStart{752,674,176,54},worldBack{832,696,176,42};
    int selectedSlot=0,slotPressed=-1,selectArrowPressed=0,selectionVisits=0;
    std::uint32_t lastGamePings=0;
    bool rosterSeen=false,selectExitPressed=false,selectStartPressed=false,worldBackPressed=false;
    m2::world::TerrainScene terrainScene;
    TerrainView terrainView;
    SkyView skyView;
    PortalGlow portalGlow;
    float terrainCameraLift=0;
    ObjectView objectView;
    m2::world::ShadowCadence shadowCadence;
    bool shadowReusable=false;
    m2::world::CollisionVec lastShadowOrigin{};
    DynamicShadowView dynamicShadow;std::string dynamicShadowSha;std::uint32_t frameActorTime=0;double frameActorSeconds=0;
    std::map<std::pair<unsigned,unsigned>,std::vector<std::uint8_t>> actorShadowCells;std::string actorShadowSha,actorShadowMap;
    std::array<float,3> actorShadowLocalTint{1,1,1};std::uint64_t actorShadowTintedDraws=0;
    WaterView waterView;m2::world::WaterAnimation waterAnimation;std::string waterSha,waterMap,terrainShadowSha,terrainShadowMap;float waterFogSplit=19200;
    m2::world::TerrainShadowLight backgroundLight,characterLight;
    TreeView treeView;std::string treesSha,treesMap;m2::world::WorldCollision treeCollision;
    std::string objectsSha,objectsMap,collisionSha;
    m2::world::WorldCollision worldCollision;
    unsigned collisionBlocks=0,cameraCollisionFrames=0,cameraCollisionProperty=0;float cameraCollisionFraction=1,cameraEffectiveDistance=0,cameraUnobstructedDistance=0;
    std::string skySha,skyMap;
    m2::world::FogEnvironment fogEnvironment;
    std::string fogSha,fogMap;
    std::chrono::steady_clock::time_point skyStarted{};
    std::string terrainMaterialsSha;
    m2::input::WorldCamera camera;
    m2::input::TouchControls touchControls;
    WorldFrameGate visualClock;
    double visualSeconds=0;
    std::chrono::steady_clock::time_point cameraFrame{};
    bool manualDriving=false,manualBlocked=false;
    unsigned manualSteps=0,manualBlocks=0,manualWallContacts=0,manualWallProperty=0;
    float manualDistance=0;
    CharacterView characterView;
    ActorView weaponView;
    m2::input::SwordCombo strike;
    float strikeSpeed=1;
    double strikeModelStarted=0;
    std::chrono::steady_clock::time_point strikeWallStarted{};
    m2::world::TerrainPoint strikeOrigin{};
    float strikeOriginHeight=0;
    double strikeAdvanceFraction=0;
    bool strikeAdvancePending=false;
    unsigned comboInputsQueued=0,comboStageMask=0,comboRenderMask=0,comboSyncMask=0;
    using BattleBones=std::map<std::string,std::shared_ptr<const m2::model::BoneAnimation>>;
    BattleBones battleBones;
    std::set<std::uint32_t> battleSwords,battleGreatswords;
    m2::input::SwordStyle strikeStyle=m2::input::SwordStyle::OneHand;
    std::string battleSha,battleError;
    std::uint32_t strikeWeapon=0,strikePreferredVid=0,strikesStarted=0,strikesCancelled=0,strikeDraws=0;
    bool attackPressed=false,deathPose=false;
    double deathStarted=0;
    bool lootOpen=false,lootButtonPressed=false,wasDeathModal=false;
    std::vector<std::uint32_t> lootRows;
    unsigned lootPage=0,actionFocus=0;
    int actionPressed=0;
    std::uint32_t pendingLoot=0,lootPressedVid=0,groundUiRevision=~0u,revivalUiRevision=~0u,seenLootRewards=0,seenLootTimeouts=0;
    std::chrono::steady_clock::time_point lootApproachStarted{};
    std::string lootMessage;
    struct ArmorAppearance {std::string key;std::map<std::string,std::string> skins;std::vector<bool> cutouts;};
    std::uint64_t armorBoneBytes=0,armorMeshBytes=0,armorRebuildUs=0;
    unsigned armorRebuiltClips=0;
    std::map<std::uint32_t,std::uint32_t> armorItems;
    std::map<std::pair<unsigned,unsigned>,ArmorAppearance> armorAppearances;
    std::string armorKey,armorError,armorManifestSha;
    std::uint32_t armorVnum=~0u,armorShape=0,armorChanges=0,armorLoads=0;
    bool armorSupported=true;
    struct WeaponEntry {std::string key;unsigned hands=0;};
    std::map<std::uint32_t,WeaponEntry> weaponCatalog;
    std::map<std::string,std::string> weaponModels;
    using WeaponTracks=std::map<std::string,m2::model::AttachmentPose>;
    WeaponTracks weaponTracks;
    std::string weaponKey,weaponError,weaponManifestSha;
    std::uint32_t weaponVnum=~0u,weaponHands=0,weaponChanges=0,weaponDraws=0,weaponFrame=0;
    ActorView actorView,playerView,remoteGearView{48u*1024u*1024u};
    struct ActorClipFile {
        std::string name,file,sha;
        std::size_t bytes=0;
        unsigned index=0;
    };
    struct ActorAsset {
        std::map<std::string,m2::model::AttachmentPose> saddles;
        std::vector<ActorClipFile> files;
        std::array<float,3> minimum{},maximum{};
        m2::model::ActorMotionDurations durations{};
        std::array<m2::model::AnimationClip,3> locomotion{};
        std::uint64_t gpuBytes=0;
        bool declaredBounds=false;
    };
    struct ActorDecodeResult {
        ActorView::PreparedModel model;
        std::map<std::string,std::string> records;
        std::string failure;
        std::uint64_t elapsedUs=0;
        bool ready=false;
    };
    struct ActorDecodeJob {
        std::string key;
        std::uint32_t observedTarget=0;
        std::shared_ptr<std::atomic_bool> cancelled;
        std::future<ActorDecodeResult> result;
    };
    static constexpr std::size_t ActorDecodeLimit=64u*1024u*1024u;
    std::map<std::string,ActorAsset> actorAssets;
    std::array<std::optional<ActorAsset>,8> playerAssets;
    std::array<bool,8> failedPlayerAssets{};
    bool streamActorModels=false;
    std::set<std::string> unavailableActorModels;
    std::map<std::string,std::chrono::steady_clock::time_point> actorModelRetries;
    std::optional<ActorDecodeJob> actorDecodeJob;
    std::uint64_t actorDecodeJobs=0,actorDecodeDiscarded=0,actorDecodeTotalUs=0;
    std::uint64_t actorDecodePreemptions=0;
    static constexpr std::size_t StreamedTransferBytesPerTurn=2u*1024u*1024u;
    std::unique_ptr<ActorView::PendingUpload> pendingActorUpload;
    bool recoveringRequiredActors=false;
    std::uint64_t actorUploadSlicedModels=0,actorUploadDiscarded=0;
    enum class ModelUpload : std::size_t { Actor,Player,Equipment,Ground,Summon,LocalWeapon,LocalBody,Neighbor,Count };
    struct ModelUploadStats {
        // Render thread time, including reservation and GL submission.
        std::uint64_t attempts=0,totalUs=0,peakUs=0,deferred=0;
        std::uint64_t preparationDeferred=0;
        std::uint64_t preparationCancelled=0;
    };
    static constexpr auto ModelUploadCount=static_cast<std::size_t>(ModelUpload::Count);
    std::array<ModelUploadStats,ModelUploadCount> modelUploadStats{};
    std::size_t nextModelUpload=0;
    // Count ready results and partial uploads too: both may still hold CPU buffers.
    static constexpr unsigned MaxOutstandingModelPreparations=2;
    std::array<std::function<void()>,ModelUploadCount> modelPreparationRequests;
    std::size_t nextModelPreparation=0;
    unsigned peakModelPreparations=0;
    std::uint64_t modelCacheTrims=0,modelTrimEvictedBytes=0;
    bool modelUploadUsed=false;
    struct ActorFrameMotion {
        std::string clip;
        double elapsed=0;
        bool loop=true,authoredBuff=false;
        std::optional<float> classSkillHeading{};
        double blendSeconds=.1;
        m2::model::ActorPoseBlend previous{};
    };
    struct ActorWeaponPose {
        std::string key;
        std::array<m2::model::Matrix4,2> hands{};
        std::size_t count=0;
    };
    struct FrameActorRender {
        ActorFrameMotion motion;
        LocalRenderPose body;
        ActorWeaponPose weapon;
        std::optional<CharacterView::PreparedPose> animation;
        std::string mountKey;
        std::optional<CharacterView::PreparedPose> mountPose;
    };
    struct FrameActor {
        struct Placement {
            m2::net::GameActorPose pose;
            float x,y,distance;
        };
        const m2::net::GameActor* actor;
        std::optional<Placement> placement;
        bool heightChecked=false;
        std::optional<float> ground;
        std::optional<std::size_t> renderIndex;
    };
    std::vector<FrameActor> frameActors;
    std::array<bool,2> frameDarkSummonRaces{};
    std::vector<FrameActorRender> frameActorRenders;
    // Populated only after a successful body draw. frameActors is stable
    // between BeginActorFrame and the end of the world overlay passes.
    std::vector<const FrameActor*> visiblePlayers;
    unsigned remotePlayersVisible=0,remoteActorPasses=0;
    unsigned remoteAuraRings=0,remoteSupportMask=0,remoteAuraBatches=0;
    std::map<std::uint16_t,std::string> actorRaces;
    struct ActorClock {std::string clip;double started=0;std::uint32_t generation=0;};
    std::map<std::uint32_t,ActorClock> actorClocks;
    std::set<std::uint32_t> actorVisibleLast;
    unsigned enemyAttackDraws=0,enemyDamageDraws=0,enemyDeadDraws=0,actorFrustumCulls=0,actorBudgetCulls=0;
    unsigned enemyAttackingVisible=0,enemyHurtVisible=0,enemyDeadVisible=0;
    std::string actorError,actorManifestSha;
    ActorView groundView;
    struct GroundAsset {std::string package,file;std::array<float,3> minimum{},maximum{};};
    std::map<std::string,GroundAsset> groundModels;std::map<std::uint32_t,std::string> groundCatalog;
    std::set<std::string> groundUnavailable;
    std::map<std::string,std::chrono::steady_clock::time_point> groundRetry;
    std::string groundFallback,groundError,groundManifestSha;
    unsigned groundVisible=0,groundCulled=0,groundUnsupported=0,groundBudgetCulls=0,groundLoadFailures=0;
    unsigned actorsVisible=0,npcsVisible=0,enemiesVisible=0,actorsUnsupported=0,actorsCulled=0;
    std::uint64_t npcDraws=0,enemyDraws=0,actorIdleDraws=0,actorWalkDraws=0,actorRunDraws=0;
    std::uint64_t enemyWalkDraws=0,enemyRunDraws=0;
    struct ActorPlacement {std::string key;float x=0,y=0,z=0,sx=0,sy=0;};
    std::vector<ActorPlacement> actorPlacements;
    std::vector<m2::world::ActorPickCandidate> pickCandidates;
    struct ActorLabel {std::string name;unsigned level=0;};
    struct ActorDefenseSphere {m2::net::SkillContactPoint offset;double radius;};
    struct PreparedActorCatalog {
        std::map<std::string,ActorAsset> assets;
        std::map<std::uint16_t,std::string> races;
        std::map<std::uint16_t,ActorLabel> labels;
        std::map<std::string,ActorDefenseSphere> defenseSpheres;
        std::array<ActorDefenseSphere,8> playerDefenseSpheres{};
        std::string manifestSha,labelsSha;
        bool streamModels=false;
    };
    struct PreparedGroundCatalog {
        std::map<std::string,GroundAsset> models;
        std::map<std::uint32_t,std::string> items;
        std::string fallback,manifestSha;
    };
    std::map<std::string,ActorDefenseSphere> actorDefenseSpheres;
    std::array<ActorDefenseSphere,8> playerDefenseSpheres{};
    std::map<std::uint16_t,ActorLabel> targetLabels;
    std::string targetLabelsSha,targetName;
    unsigned targetLevel=0;
    std::uint32_t targetRevision=~0u,targetMetadataRevision=~0u,targetPickSuccesses=0;
    std::uint32_t targetBoardArenaUpdate=0;
    Rect worldTargetTest{};
    std::string targetProbeKind="none";
    bool targetClosePressed=false,targetNextPressed=false,targetLookPressed=false,targetApproachPressed=false;
    bool targetDuelPressed=false;
    std::uint32_t duelPressedVid=0,duelPressedGeneration=0;
    m2::net::DuelState duelPressedState=m2::net::DuelState::None;
    bool stopTargetApproachOnPress=false;
    struct TargetApproach {
        std::uint32_t vid=0,generation=0;
        float routedX=0,routedY=0;
        std::chrono::steady_clock::time_point deadline{},nextRoute{};
        bool attackOnArrival=false;
    } targetApproach;
    static constexpr auto TargetApproachLimit=std::chrono::seconds(10);
    static constexpr auto TargetRouteInterval=std::chrono::milliseconds(500);
    m2::world::CollisionVec frameCameraEye{};
    struct ItemLabel {std::string name,icon;unsigned size=1,wear=0,use=0,level=0;std::string searchName;};
    std::map<std::uint32_t,ItemLabel> itemLabels;
    std::string itemLabelsSha,npcMessage;
    Texture shopAtlas;
    std::map<std::uint32_t,Sprite> shopIcons;
    std::uint32_t npcRevision=~0u,shopAtlasRevision=~0u,pendingNpc=0,shopItemSelections=0;
    unsigned shopTab=0,npcPage=0,shopMissingIcons=0;
    int shopSelected=-1,npcPressed=0,npcFocus=0;
    bool talkPressed=false;
    std::chrono::steady_clock::time_point npcApproachStarted{};
    bool inventoryOpen=false,inventoryMoveMode=false,inventoryAwaitQuote=false;
    int inventorySelected=-1,inventoryPressed=0,itemConfirm=0;
    int inventoryCursor=0,itemConfirmFocus=0;
    bool inventoryKeyboardFocus=false;
    unsigned equipmentPage=0,inventoryPage=0,confirmSlot=0,confirmVnum=0,confirmPrice=0;
    m2::net::InventoryItem confirmItem;
    std::uint32_t inventoryUiRevision=~0u;
    std::chrono::steady_clock::time_point lastInventorySync{};
    Texture inventoryAtlas;
    std::map<std::uint32_t,Sprite> inventoryIcons;
    std::vector<std::uint32_t> inventoryIconIds;
    std::string inventoryMessage;
    m2::model::ModelData characterModel;
    std::array<m2::model::AnimationClip,3> localBodyTiming{};
    std::string modelError,modelSha;
    std::uint16_t modelRace=0;
    std::chrono::steady_clock::time_point modelStarted{};
    mutable std::chrono::steady_clock::time_point lastWorldReport{};
    mutable bool worldPacketReportPending=false;
    std::chrono::steady_clock::time_point lastMovement{},lastMovePacket{};
    m2::world::TerrainPoint localPosition{},lastTarget{};
    std::vector<m2::world::TerrainPoint> route;
    std::size_t routeIndex=0;
    float localHeight=0,heading=0,predictedDistance=0,walkSpeed=0,runSpeed=0;
    double modelSeconds=0;
    bool moving=false,runMode=true,settingsButtonPressed=false,groundPressed=false,movementCellValid=true;
    float groundDownX=0,groundDownY=0;
    std::uint32_t movementArrivals=0,seenPositionUpdates=0;
    std::string movementMessage;
    Rect worldWalkTest{};
    Rect worldSeamTest{};
    std::uint32_t sceneCellChanges=0;
    bool seamSearchAttempted=false,walkSearchAttempted=false,qaTerrainControls=false;
    bool terrainAttempted=false;
    unsigned handledWorldTransfer=0;
    std::string terrainError;
    std::uint32_t observedWorldPackets=0;
    std::string gameMessage;
    std::string username,password,authMessage;
    std::string savedLogin,pendingSavedPassword,savedLoginStatus;
    bool saveLoginChecked=false,usingSavedLogin=false;
    bool secondChannel=false;
    int quickLoginPressed=0,quickLoginFocus=0;
    m2::input::LeaveCountdown worldMenu;
    int worldMenuFocus=1,worldMenuPressed=0,reportedMenuSeconds=0;
    m2::input::Field editing=m2::input::Field::None;
    int imeBottom=0,editRevisions=0,passwordClears=0,authAttempts=0,authSuccesses=0;
    bool imeVisible=false,connectionLoaded=false,acceptEdits=false;
    ARect safeContent{};
    std::array<int,4> systemInsets{};
    bool systemInsetsKnown=false;
    static void Erase(std::string& value){if(!value.empty())sodium_memzero(value.data(),value.size());value.clear();}
    ~Impl(){Erase(storageKey);Erase(password);Erase(pendingSavedPassword);}
    float LoginOffset() const {
        if(!imeVisible || scale<=0)return 0;
        return std::min(0.f,(height-imeBottom-24-originY)/scale-(loginConnect.y+loginConnect.h));
    }
    Rect LoginRect(Rect value)const{value.y+=LoginOffset();return value;}

#include "SessionUi.inc"
#include "SettingsUi.inc"
#include "StartPresentationUi.inc"
#include "CharacterCreationUi.inc"

    void Report() const {
        if (directory.empty()) return;
        std::ostringstream json;
        json << "{\"resources_loaded\":" << (ready?"true":"false") << ",\"error\":" << Quote(error)
             << ",\"process_id\":" << getpid()
             << ",\"page\":" << page << ",\"taps\":" << taps << ",\"transitions\":" << transitions
             << ",\"context_initializations\":" << initializations << ",\"surface\":[" << width << ',' << height
             << "],\"background_rect\":[0,0," << width << ',' << height << "],\"background_mode\":\"stretch\""
             << ",\"canvas\":[1024,768],\"scale\":" << scale << ",\"origin\":[" << originX << ',' << originY
             << "],\"python_button\":[" << originX+pythonButton.x*scale << ',' << originY+pythonButton.y*scale << ','
             << pythonButton.w*scale << ',' << pythonButton.h*scale << "],\"login_exit\":[" << originX+loginExit.x*scale << ',' << originY+(loginExit.y+LoginOffset())*scale << ','
             << loginExit.w*scale << ',' << loginExit.h*scale << "],\"python_visits\":" << pythonVisits << ",\"python_elements\":" << login.size()
             << ",\"login_connect\":[" << originX+loginConnect.x*scale << ',' << originY+(loginConnect.y+LoginOffset())*scale << ',' << loginConnect.w*scale << ',' << loginConnect.h*scale
             << "],\"user_field\":[" << originX+userField.x*scale << ',' << originY+(userField.y+LoginOffset())*scale << ',' << userField.w*scale << ',' << userField.h*scale
             << "],\"password_field\":[" << originX+passwordField.x*scale << ',' << originY+(passwordField.y+LoginOffset())*scale << ',' << passwordField.w*scale << ',' << passwordField.h*scale
             << "],\"user_bytes\":" << username.size() << ",\"password_bytes\":" << password.size() << ",\"text_revisions\":" << editRevisions
             << ",\"password_clears\":" << passwordClears << ",\"ime_visible\":" << (imeVisible?"true":"false") << ",\"ime_bottom\":" << imeBottom
             << ",\"selection_visits\":" << selectionVisits << ",\"selection_previews\":" << rosterPreviews.size()
             << ",\"entry_transition\":" << static_cast<int>(entryPhase)
             << ",\"select_previous\":[" << originX+selectLeft.x*scale << ',' << originY+selectLeft.y*scale << ',' << selectLeft.w*scale << ',' << selectLeft.h*scale
             << "],\"select_next\":[" << originX+selectRight.x*scale << ',' << originY+selectRight.y*scale << ',' << selectRight.w*scale << ',' << selectRight.h*scale
             << "],\"select_back\":[" << originX+selectExit.x*scale << ',' << originY+selectExit.y*scale << ',' << selectExit.w*scale << ',' << selectExit.h*scale << ']'
             << ",\"select_start\":[" << originX+selectStart.x*scale << ',' << originY+selectStart.y*scale << ',' << selectStart.w*scale << ',' << selectStart.h*scale << ']'
             ;
        CreationDiagnostics(json);
        json
             << ",\"world_settings\":[" << originX+SettingsButtonRect().x*scale << ',' << originY+SettingsButtonRect().y*scale << ',' << SettingsButtonRect().w*scale << ',' << SettingsButtonRect().h*scale << ']'
             << ",\"settings_open\":" << (settingsOpen?"true":"false")
             << ",\"hud_size_percent\":" << SettingValue(Setting::Hud)
             << ",\"camera_center\":[" << originX+CameraCenterButton().x*scale << ',' << originY+CameraCenterButton().y*scale << ','
             << CameraCenterButton().w*scale << ',' << CameraCenterButton().h*scale << ']'
             << ",\"direct_route_stop\":[" << originX+DirectRouteButton().x*scale << ',' << originY+DirectRouteButton().y*scale << ','
             << DirectRouteButton().w*scale << ',' << DirectRouteButton().h*scale << ']'
             << ",\"world_walk_test\":[" << worldWalkTest.x << ',' << worldWalkTest.y << ',' << worldWalkTest.w << ',' << worldWalkTest.h << ']'
             << ",\"world_seam_test\":[" << worldSeamTest.x << ',' << worldSeamTest.y << ',' << worldSeamTest.w << ',' << worldSeamTest.h << ']'
             << ",\"world_target_test\":["<<worldTargetTest.x<<','<<worldTargetTest.y<<','<<worldTargetTest.w<<','<<worldTargetTest.h<<']'
             << ",\"target_probe_kind\":"<<Quote(targetProbeKind)<<",\"target_probe_available\":"<<(worldTargetTest.w>0?"true":"false")
             << ",\"world_target_close\":["<<originX+TargetCloseRect().x*scale<<','<<originY+TargetCloseRect().y*scale<<','
             <<TargetCloseRect().w*scale<<','<<TargetCloseRect().h*scale<<']'
             << ",\"world_npc_talk\":["<<originX+TalkRect().x*scale<<','<<originY+TalkRect().y*scale<<','<<TalkRect().w*scale<<','<<TalkRect().h*scale<<']'
             << ",\"world_attack\":["<<originX+AttackRect().x*scale<<','<<originY+AttackRect().y*scale<<','<<AttackRect().w*scale<<','<<AttackRect().h*scale<<']'
             << ",\"world_npc_close\":["<<originX+NpcCloseRect().x*scale<<','<<originY+NpcCloseRect().y*scale<<','<<NpcCloseRect().w*scale<<','<<NpcCloseRect().h*scale<<']'
             << ",\"world_shop_first_item\":["<<originX+ShopCellRect(0).x*scale<<','<<originY+ShopCellRect(0).y*scale<<','<<ShopCellRect(0).w*scale<<','<<ShopCellRect(0).h*scale<<']'
             ; DuelDiagnostics(json);QuickPotionDiagnostics(json);ChatDiagnostics(json);SettingsDiagnostics(json);InventoryControls(json);SessionControls(json);MobileControlsReport(json,true);SkillDiagnostics(json,true);CharacterDiagnostics(json,true);json << ",\"gameplay_ready\":false,\"packs\":[";
        bool first=true;
        for (const auto& item:packs) { if(!first)json<<',';first=false;json<<item.second; }
        json << "],\"resources\":[";first=true;
        for (const auto& item:records) { if(!first)json<<',';first=false;json<<item.second; }
        json << "]}\n";
        diagnosticWriter.Queue(Diagnostic::Resources,directory,json.str());
    }
    void AuthReport()const {
        if(directory.empty())return;
        std::ostringstream json;json<<"{\"state\":"<<Quote(m2::net::AuthClient::StateName(auth.GetState()))
            <<",\"code\":"<<Quote(auth.Code())<<",\"secure\":"<<(auth.Secure()?"true":"false")
            <<",\"attempts\":"<<authAttempts<<",\"successes\":"<<authSuccesses<<",\"host\":"<<Quote(endpoint.address)<<",\"port\":"<<endpoint.port
            <<",\"gameplay_ready\":false}\n";
        diagnosticWriter.Queue(Diagnostic::Auth,directory,json.str());
    }
    void GameReport()const {
        if(directory.empty())return;
        unsigned count=0;for(const auto& character:game.Characters())if(character.id)++count;
        std::ostringstream json;json<<"{\"state\":"<<Quote(m2::net::GameClient::StateName(game.GetState()))
            <<",\"code\":"<<Quote(game.Code())<<",\"secure\":"<<(game.Secure()?"true":"false")
            <<",\"occupied_slots\":"<<count<<",\"slot_count\":4,\"selected_slot\":"<<selectedSlot
            <<",\"success\":"<<(game.GetState()==m2::net::GameState::Roster?"true":"false")
            <<",\"empire\":"<<unsigned(game.Empire())<<",\"page\":"<<page
            <<",\"host\":"<<Quote(gameEndpoint.address)<<",\"port\":"<<gameEndpoint.port
            <<",\"roster_received\":"<<(rosterSeen?"true":"false")<<",\"pings_answered\":"<<game.PingsAnswered()
            <<",\"gameplay_ready\":false,\"slot_controls\":[";
        for(std::size_t i=0;i<slotButtons.size();++i){if(i)json<<',';const auto& r=slotButtons[i];
            json<<'['<<originX+r.x*scale<<','<<originY+r.y*scale<<','<<r.w*scale<<','<<r.h*scale<<']';}
        json<<"],\"left_control\":["<<originX+selectLeft.x*scale<<','<<originY+selectLeft.y*scale<<','<<selectLeft.w*scale<<','<<selectLeft.h*scale
            <<"],\"right_control\":["<<originX+selectRight.x*scale<<','<<originY+selectRight.y*scale<<','<<selectRight.w*scale<<','<<selectRight.h*scale
            <<"],\"exit_control\":["<<originX+selectExit.x*scale<<','<<originY+selectExit.y*scale<<','<<selectExit.w*scale<<','<<selectExit.h*scale<<"]}\n";
        diagnosticWriter.Queue(Diagnostic::Game,directory,json.str());
    }
    std::string LightingReport()const {
        std::ostringstream out;out<<",\"lighting_map\":"<<Quote(terrainShadowMap);
        const std::pair<const char*,const m2::world::TerrainShadowLight*> roles[]={{"background",&backgroundLight},{"character",&characterLight}};
        for(const auto& [name,light]:roles){
            out<<",\""<<name<<"_light\":{\"enabled\":"<<(light->enabled?"true":"false");
            const std::pair<const char*,const std::array<float,3>*> values[]={{"direction",&light->direction},{"ambient",&light->ambient},{"diffuse",&light->diffuse},{"material_diffuse",&light->materialDiffuse},{"material_ambient",&light->materialAmbient},{"emissive",&light->emissive}};
            for(const auto& [key,value]:values){out<<",\""<<key<<"\":["<<(*value)[0]<<','<<(*value)[1]<<','<<(*value)[2]<<']';}out<<'}';
        }
        out<<",\"object_lighting_draws\":"<<objectView.Stats().lightingDraws<<",\"character_lighting_draws\":"<<characterView.Stats().lightingDraws
           <<",\"weapon_lighting_draws\":"<<LocalWeaponStats().lightingDraws<<",\"actor_lighting_draws\":"<<actorView.Stats().lightingDraws;return out.str();
    }
    std::uint64_t riderDraws=0,horseDraws=0,petDraws=0;
    std::uint64_t remoteRiderDraws=0,remoteMountedGearDraws=0,mountedGearDraws=0;
    unsigned remoteHorseRace=0,remoteRideMask=0;
    unsigned lastPetRace=0;
    std::string rideClip;
    std::string MountedKey()const{
        const auto race=game.World().mountVnum;
        if(!m2::net::IsHorseMount(race)||game.Combat().dead)return {};
        const auto it=actorRaces.find(race);
        return it==actorRaces.end()?std::string{}:it->second;
    }
    void WorldReport()const {
        if(directory.empty())return;
        lastWorldReport=std::chrono::steady_clock::now();
        worldPacketReportPending=false;
        const auto& terrain=terrainScene.Center();const auto& gpu=terrainView.Stats();
        const auto& world=game.World();
        const auto& interaction=game.NpcInteraction();
        unsigned shopItems=0;for(const auto& tab:interaction.shop.tabs)for(const auto& item:tab.items)if(item.vnum)++shopItems;
        const m2::net::GameShopItem* selectedItem=interaction.shop.open&&shopTab<interaction.shop.tabs.size()&&shopSelected>=0&&shopSelected<40?&interaction.shop.tabs[shopTab].items[shopSelected]:nullptr;
        std::ostringstream json;json<<"{\"state\":"<<Quote(m2::net::GameClient::StateName(game.GetState()))
            <<",\"secure\":"<<(game.Secure()?"true":"false")<<",\"main_character_ready\":"<<(world.mainCharacterReady?"true":"false")
            <<",\"points_ready\":"<<(world.pointsReady?"true":"false")<<",\"terrain_loaded\":"<<(terrainView.Ready()?"true":"false")
            <<",\"terrain_entry_pending\":"<<((terrainEntryUpload||
                (terrainEntryJob&&!terrainEntryJob->cancelled->load(std::memory_order_relaxed)))?"true":"false")
            <<",\"terrain_entry_cells_uploaded\":"<<(terrainEntryUpload&&terrainEntryUpload->stage!=TerrainEntryStage::Cells&&terrainScene.Ready()?gpu.cells:terrainView.StagedCells())
            <<",\"terrain_entry_cells_total\":"<<(terrainEntryUpload?
                (terrainScene.Ready()?terrainScene.Cells().size():terrainEntryUpload->prepared.scene.Cells().size()):0)
            <<",\"terrain_entry_stage\":"<<Quote(TerrainEntryStageName())
            <<",\"terrain_recovery_pending\":"<<(terrainRecoveryPending?"true":"false")
            <<",\"terrain_entry_tree_models_total\":"<<(terrainEntryUpload?terrainEntryUpload->prepared.trees.meshes.size():0)
            <<",\"terrain_entry_water_frames_uploaded\":"<<(terrainEntryUpload?terrainEntryUpload->prepared.water.uploadedFrames:0)
            <<",\"terrain_entry_material_layers_uploaded\":"<<(terrainEntryUpload?
                terrainView.Stats().materialLayers+terrainView.StagedMaterialLayers():0)
            <<",\"terrain_entry_actor_models_uploaded\":"<<(terrainEntryUpload?actorView.Stats().models:0)
            <<",\"terrain_entry_turns\":"<<terrainEntryTurns
            <<",\"terrain_entry_mesh_batches_extra\":"<<terrainEntryExtraBatches
            <<",\"terrain_entry_upload_peak_us\":"<<terrainEntryUploadPeakUs
            <<",\"terrain_map_mesh_peak_transfer_bytes\":"<<terrainMapMeshPeakBytes
            <<",\"terrain_cell_peak_transfer_bytes\":"<<terrainCellPeakTransferBytes
            <<",\"terrain_water_peak_transfer_bytes\":"<<waterPeakTransferBytes
            <<",\"terrain_entry_install_peak_us\":"<<terrainEntryInstallPeakUs
            <<",\"terrain_entry_cpu_us\":"<<terrainEntryCpuUs<<",\"terrain_entry_publish_us\":"<<terrainEntryPublishUs
            <<",\"render_intervals\":"<<shadowCadence.frames<<",\"render_over33\":"<<shadowCadence.over33
            <<",\"render_over50\":"<<shadowCadence.over50<<",\"render_over100\":"<<shadowCadence.over100
            <<",\"render_peak_us\":"<<shadowCadence.peakUs<<",\"shadow_reuses\":"<<shadowCadence.reuses
            <<",\"shadow_pressure_frames\":"<<shadowCadence.pressureFrames
            <<DynamicShadowReport()<<ActorShadowReport()<<WaterReport()<<LightingReport()
            <<",\"trees_ready\":"<<(treeView.Ready()?"true":"false")<<",\"trees_map\":"<<Quote(treesMap)<<",\"trees_manifest_sha256\":"<<Quote(treesSha)
            <<",\"trees_models\":"<<treeView.Stats().models<<",\"trees_textures\":"<<treeView.Stats().textures<<",\"trees_placements\":"<<treeView.Stats().placements
            <<",\"trees_visible\":"<<treeView.Stats().visible<<",\"trees_cell_culls\":"<<treeView.Stats().cellCulls<<",\"trees_frustum_culls\":"<<treeView.Stats().frustumCulls
            <<",\"trees_visibility_builds\":"<<treeView.Stats().visibilityBuilds
            <<",\"trees_visibility_hits\":"<<treeView.Stats().visibilityHits
            <<",\"trees_instance_uploads\":"<<treeView.Stats().instanceUploads
            <<",\"trees_instance_batches\":"<<treeView.Stats().instanceBatches
            <<",\"trees_frames\":"<<treeView.Stats().frames<<",\"trees_draws\":"<<treeView.Stats().draws<<",\"trees_instances\":"<<treeView.Stats().instances<<",\"trees_leaf_draws\":"<<treeView.Stats().leafDraws<<",\"trees_shadow_draws\":"<<treeView.Stats().shadowDraws<<",\"trees_fog_draws\":"<<treeView.Stats().fogDraws
            <<",\"trees_lod_changes\":"<<treeView.Stats().lodChanges<<",\"trees_drawn_indices\":"<<treeView.Stats().drawnIndices<<",\"trees_drawn_triangles\":"<<treeView.Stats().drawnIndices/3
            <<",\"trees_geometry_bytes\":"<<treeView.Stats().geometryBytes<<",\"trees_texture_bytes\":"<<treeView.Stats().textureBytes<<",\"trees_leaf_table_bytes\":"<<treeView.Stats().leafTableBytes<<",\"trees_pose_changes\":"<<treeView.Stats().poseChanges
            <<",\"trees_wind_strength\":"<<treeView.Stats().windStrength<<",\"trees_wind_time\":"<<treeView.Stats().windTime<<",\"trees_wind_updates\":"<<treeView.Stats().windUpdates<<",\"trees_wind_changes\":"<<treeView.Stats().windChanges
            <<",\"trees_wind_vertices\":"<<treeView.Stats().windVertices<<",\"trees_wind_weighted_vertices\":"<<treeView.Stats().windWeightedVertices<<",\"trees_wind_probe_weight\":"<<treeView.Stats().windProbeWeight<<",\"trees_wind_probe_matrix\":"<<treeView.Stats().windProbeMatrix;
            const std::pair<const char*,const std::array<float,3>*> windVectors[]={{"trees_wind_probe_rest",&treeView.Stats().windProbeRest},{"trees_wind_probe_current",&treeView.Stats().windProbeCurrent}};
            for(const auto& [name,values]:windVectors){json<<','<<Quote(name)<<':';json<<'[';for(unsigned i=0;i<values->size();++i){if(i)json<<',';json<<(*values)[i];}json<<']';}
            json<<",\"trees_wind_matrices\":[";bool firstWind=true;for(const auto& matrix:treeView.Stats().windMatrices)for(float value:matrix){if(!firstWind)json<<',';firstWind=false;json<<value;}json<<']';
            const std::pair<const char*,const std::array<std::uint64_t,TreeViewStats::MaxLods>*> lodReports[]={{"trees_lod_instances",&treeView.Stats().lodInstances},{"trees_lod_indices",&treeView.Stats().lodIndices},{"trees_lod_instance_totals",&treeView.Stats().lodInstanceTotals}};
            for(const auto& [name,values]:lodReports){json<<','<<Quote(name)<<':';json<<'[';for(unsigned i=0;i<values->size();++i){if(i)json<<',';json<<(*values)[i];}json<<']';}json
            <<",\"trees_collision_ready\":"<<(treeCollision.Ready()?"true":"false")<<",\"trees_collision_shapes\":"<<treeCollision.Shapes()<<",\"trees_collision_index_entries\":"<<treeCollision.IndexEntries()
            <<",\"objects_ready\":"<<(objectView.Ready()?"true":"false")<<",\"objects_map\":"<<Quote(objectsMap)<<",\"objects_manifest_sha256\":"<<Quote(objectsSha)
            <<",\"objects_models\":"<<objectView.Stats().models<<",\"objects_textures\":"<<objectView.Stats().textures<<",\"objects_placements\":"<<objectView.Stats().placements
            <<",\"objects_visible\":"<<objectView.Stats().visible<<",\"objects_cell_culls\":"<<objectView.Stats().cellCulls<<",\"objects_frustum_culls\":"<<objectView.Stats().frustumCulls
            <<",\"objects_occlusion_culls\":"<<objectView.Stats().occlusionCulls<<",\"objects_occluders\":"<<objectView.Stats().occluders
            <<",\"objects_occlusion_queries\":"<<objectView.Stats().occlusionQueries<<",\"objects_occlusion_query_draws\":"<<objectView.Stats().occlusionQueryDraws
            <<",\"objects_visibility_builds\":"<<objectView.Stats().visibilityBuilds
            <<",\"objects_visibility_hits\":"<<objectView.Stats().visibilityHits
            <<",\"objects_instance_uploads\":"<<objectView.Stats().instanceUploads
            <<",\"objects_instance_batches\":"<<objectView.Stats().instanceBatches
            <<",\"objects_batch_builds\":"<<objectView.Stats().batchBuilds
            <<",\"objects_query_scans\":"<<objectView.Stats().queryScans
            <<",\"objects_frames\":"<<objectView.Stats().frames<<",\"objects_draws\":"<<objectView.Stats().draws<<",\"objects_instances\":"<<objectView.Stats().instances<<",\"objects_fog_draws\":"<<objectView.Stats().fogDraws
            <<",\"objects_texture_bytes\":"<<objectView.Stats().textureBytes<<",\"objects_geometry_bytes\":"<<objectView.Stats().geometryBytes
            <<",\"collision_ready\":"<<(worldCollision.Ready()?"true":"false")<<",\"collision_manifest_sha256\":"<<Quote(collisionSha)
            <<",\"collision_shapes\":"<<worldCollision.Shapes()<<",\"collision_height_triangles\":"<<worldCollision.Triangles()<<",\"collision_index_entries\":"<<worldCollision.IndexEntries()
            <<",\"collision_blocks\":"<<collisionBlocks<<",\"camera_collision_frames\":"<<cameraCollisionFrames<<",\"camera_collision_fraction\":"<<cameraCollisionFraction
            <<",\"camera_collision_property\":"<<cameraCollisionProperty<<",\"camera_effective_distance\":"<<cameraEffectiveDistance<<",\"camera_unobstructed_distance\":"<<cameraUnobstructedDistance
            <<",\"fog_mode\":"<<unsigned(fogEnvironment.mode)<<",\"fog_density\":"<<fogEnvironment.density
            <<",\"fog_color\":["<<fogEnvironment.color[0]<<','<<fogEnvironment.color[1]<<','<<fogEnvironment.color[2]<<']'
            <<",\"fog_map\":"<<Quote(fogMap)<<",\"fog_manifest_sha256\":"<<Quote(fogSha)
            <<",\"fog_terrain_draws\":"<<gpu.fogDraws<<",\"fog_actor_draws\":"<<actorView.Stats().fogDraws
            <<",\"fog_character_draws\":"<<characterView.Stats().fogDraws<<",\"fog_weapon_draws\":"<<LocalWeaponStats().fogDraws
            <<",\"sky_ready\":"<<(skyView.Ready()?"true":"false")<<",\"sky_map\":"<<Quote(skyMap)<<",\"sky_manifest_sha256\":"<<Quote(skySha)
            <<",\"portal_draws\":"<<portalGlow.draws<<",\"portal_failed\":"<<(portalGlow.Failed()?"true":"false")<<",\"terrain_camera_lift\":"<<terrainCameraLift
            <<",\"sky_draws\":"<<skyView.Stats().draws<<",\"cloud_draws\":"<<skyView.Stats().cloudDraws
            <<",\"sky_vertices\":"<<skyView.Stats().vertices<<",\"sky_faces\":"<<skyView.Stats().faces<<",\"sky_gpu_bytes\":"<<skyView.Stats().bytes
            <<",\"cloud_offset_u\":"<<skyView.Stats().cloudOffset[0]<<",\"cloud_offset_v\":"<<skyView.Stats().cloudOffset[1]
            <<",\"character_loaded\":"<<(characterView.Ready()?"true":"false")<<",\"model_race\":"<<modelRace
            <<",\"model_vertices\":"<<characterView.Stats().vertices<<",\"model_frames\":"<<characterView.Stats().frames
            <<",\"character_draws\":"<<characterView.Stats().draws<<",\"animation_changes\":"<<characterView.Stats().frameChanges
            <<",\"local_skeleton_draws\":"<<characterView.Stats().skeletonDraws<<",\"local_skeleton_shadow_draws\":"<<characterView.Stats().skeletonShadowDraws
            <<",\"local_skeleton_poses\":"<<characterView.Stats().skeletonPoses
            <<",\"static_pose_source_bytes\":"<<characterView.Stats().poseBytes
            <<",\"static_pose_gpu_bytes\":"<<characterView.Stats().staticPoseGpuBytes
            <<",\"local_skeleton_cache_hits\":"<<characterView.Stats().skeletonCacheHits
            <<",\"local_skeleton_pose_failures\":"<<characterView.Stats().skeletonPoseFailures
            <<",\"local_skeleton_blend_total_ns\":"<<characterView.Stats().skeletonBlendTotalNs
            <<",\"local_skeleton_deform_total_ns\":"<<characterView.Stats().skeletonDeformTotalNs
            <<",\"local_skeleton_deform_peak_ns\":"<<characterView.Stats().skeletonDeformPeakNs
            <<",\"local_skeleton_upload_bytes\":"<<characterView.Stats().skeletonUploadBytes
            <<",\"animation_frame\":"<<characterView.Stats().sampledFrame<<",\"model_sha256\":"<<Quote(modelSha)
            <<",\"model_error\":"<<Quote(modelError)
            <<",\"walking\":"<<(moving?"true":"false")<<",\"run_mode\":"<<(runMode?"true":"false")
            <<",\"movement_base_speed\":"<<LocalMovementSpeed()<<",\"movement_gr2_extraction\":"<<(NinjaBowSelected()&&!game.World().mountVnum?"true":"false")
            <<",\"movement_root_controls\":"<<bowRootMixer.Controls()
            <<",\"local_x\":"<<GlobalX()<<",\"local_y\":"<<GlobalY()
            <<",\"local_height\":"<<localHeight<<",\"spawn_terrain_height\":"<<terrain.spawnHeight
            <<",\"requested_x\":"<<game.Movement().lastRequestedX<<",\"requested_y\":"<<game.Movement().lastRequestedY
            <<",\"last_target_x\":"<<terrain.baseX+int(std::lround(lastTarget.x))
            <<",\"last_target_y\":"<<terrain.baseY+int(std::lround(lastTarget.y))
            <<",\"movement_packets_sent\":"<<game.Movement().movePacketsSent<<",\"stop_packets_sent\":"<<game.Movement().stopPacketsSent
            <<",\"movement_motion\":"<<Quote(characterView.CurrentAnimation())<<",\"motion_changes\":"<<characterView.Stats().motionChanges
            <<",\"motion_count\":"<<characterView.Stats().animations<<",\"movement_arrivals\":"<<movementArrivals
            <<",\"predicted_distance\":"<<predictedDistance<<",\"path_remaining\":"<<(route.size()-std::min(route.size(),routeIndex))
            <<",\"walk_marker_active\":"<<(walkMarkerActive?"true":"false")
            <<",\"walk_marker_arrived\":"<<(walkMarkerArrived==WalkMarkerClock::time_point{}?"false":"true")
            <<",\"walk_marker_draws\":"<<walkMarkerDraws
            <<",\"direct_route_remaining\":"<<DirectRouteRemaining()
            <<",\"quest_route_remaining\":"<<QuestTravelRemaining().value_or(-1.)
            <<",\"quest_waypoint_marker_visible\":"<<(questMarkerVisible?"true":"false")
            <<",\"quest_waypoint_marker_draws\":"<<questMarkerDraws
            <<",\"quest_waypoint_direction\":"<<Quote(QuestWaypointDirection())
            <<",\"server_position_updates\":"<<world.positionUpdates<<",\"server_position_confirmed\":false"
            <<",\"walk_mode_confirmed\":"<<(game.Movement().walkModeReady&&game.Movement().walking==!runMode?"true":"false")
            <<",\"movement_message\":"<<Quote(movementMessage)
            <<",\"map_name\":"<<Quote(terrain.mapName)<<",\"cell_x\":"<<terrain.cellX<<",\"cell_y\":"<<terrain.cellY
            <<",\"vertices\":"<<terrain.vertices.size()<<",\"indices\":"<<terrain.Indices().size()
            <<",\"scene_cells\":"<<terrainScene.Cells().size()<<",\"scene_revision\":"<<terrainScene.Revision()<<",\"scene_cell_changes\":"<<sceneCellChanges
            <<",\"scene_neighbor_jobs\":"<<neighborLoads<<",\"scene_neighbor_hits\":"<<neighborHits
            <<",\"scene_neighbor_route_jobs\":"<<neighborRouteLoads
            <<",\"scene_neighbor_gpu_hits\":"<<neighborGpuHits
            <<",\"scene_neighbor_rejected_windows\":"<<neighborRejectedWindows
            <<",\"scene_neighbor_cells_uploaded\":"<<(preparedNeighbors?preparedNeighbors->uploaded:0)
            <<",\"scene_neighbor_peak_transfer_bytes\":"<<neighborPeakTransferBytes
            <<",\"scene_neighbor_partial_reused_bytes\":"<<neighborPartialReusedBytes
            <<",\"scene_neighbor_partial_cpu_hits\":"<<neighborPartialCpuHits
            <<",\"scene_neighbor_retarget_reused_cells\":"<<neighborRetargetReusedCells
            <<",\"scene_neighbor_retarget_gpu_cells\":"<<neighborRetargetGpuCells
            <<",\"scene_neighbor_plan_lookahead\":"<<neighborPlanLookAhead
            <<",\"scene_neighbor_cells_prepared\":"<<(preparedNeighbors?preparedNeighbors->cells.size():0)
            <<",\"scene_neighbor_pending\":"<<(neighborJob&&!neighborJob->cancelled->load(std::memory_order_relaxed)?"true":"false")
            <<",\"scene_neighbor_ready\":"<<(preparedNeighbors&&!preparedNeighbors->cells.empty()&&
                preparedNeighbors->cells.size()==preparedNeighbors->plan.missing.size()?"true":"false")
            <<",\"scene_gpu_cells\":"<<gpu.cells<<",\"scene_vertices\":"<<gpu.vertices<<",\"scene_indices\":"<<gpu.indices
            <<",\"terrain_material_layers\":"<<gpu.materialLayers<<",\"terrain_anisotropy\":"<<gpu.anisotropy<<",\"terrain_material_manifest\":"<<Quote(terrainMaterialsSha)
            <<",\"scene_indices_considered\":"<<gpu.indicesConsidered<<",\"scene_indices_submitted\":"<<gpu.indicesSubmitted
            <<",\"scene_cells_culled\":"<<gpu.cellsCulled<<",\"render_stalls\":"<<shadowCadence.stalls
            <<",\"render_stall_peak_us\":"<<shadowCadence.stallPeakUs
            <<",\"scene_draws\":"<<gpu.draws<<",\"scene_uploads\":"<<gpu.uploads<<",\"scene_evictions\":"<<gpu.evictions
            <<",\"scene_texture_bytes\":"<<gpu.textureBytes<<",\"scene_geometry_bytes\":"<<gpu.geometryBytes
            <<",\"terrain_shadow_ready\":"<<(gpu.shadowCells>0&&gpu.shadowCells==gpu.cells?"true":"false")<<",\"terrain_shadow_manifest\":"<<Quote(terrainShadowSha)<<",\"terrain_shadow_map\":"<<Quote(terrainShadowMap)<<",\"terrain_shadow_cells\":"<<gpu.shadowCells<<",\"terrain_shadow_bytes\":"<<gpu.shadowBytes<<",\"terrain_shadow_draws\":"<<gpu.shadowDraws
            <<",\"actors_announced\":"<<game.Actors().size()<<",\"actors_added\":"<<game.ActorStats().added
            <<",\"actors_removed\":"<<game.ActorStats().removed<<",\"actors_replaced\":"<<game.ActorStats().replaced<<",\"actors_synced\":"<<game.ActorStats().synced<<",\"actor_moves\":"<<game.ActorStats().moves
            <<",\"actor_attack_approaches\":"<<game.ActorStats().attackApproaches<<",\"actor_duration_fallbacks\":"<<game.ActorStats().durationFallbacks
            <<",\"actors_dropped\":"<<game.ActorStats().dropped<<",\"actor_unknown_updates\":"<<game.ActorStats().unknown
            <<",\"remote_ride_mask\":"<<remoteRideMask<<",\"remote_rider_draws\":"<<remoteRiderDraws<<",\"remote_horse_race\":"<<remoteHorseRace
            <<",\"remote_mounted_gear_draws\":"<<remoteMountedGearDraws<<",\"mounted_gear_draws\":"<<mountedGearDraws
            <<",\"rider_draws\":"<<riderDraws<<",\"horse_draws\":"<<horseDraws<<",\"pet_draws\":"<<petDraws
            <<",\"pet_race\":"<<lastPetRace<<",\"ride_clip\":\""<<rideClip<<"\""
            <<",\"actor_streaming\":"<<(streamActorModels?"true":"false")<<",\"actor_catalog_models\":"<<actorAssets.size()
            <<",\"actor_models_loaded\":"<<actorView.Stats().models<<",\"actor_animations\":"<<actorView.Stats().animations
            <<",\"actors_visible\":"<<actorsVisible<<",\"npcs_visible\":"<<npcsVisible<<",\"enemies_visible\":"<<enemiesVisible
            <<",\"actors_unsupported\":"<<actorsUnsupported<<",\"actors_culled\":"<<actorsCulled<<",\"actor_frustum_culls\":"<<actorFrustumCulls<<",\"actor_budget_culls\":"<<actorBudgetCulls
            <<",\"enemy_attack_draws\":"<<enemyAttackDraws<<",\"enemy_damage_draws\":"<<enemyDamageDraws<<",\"enemy_dead_draws\":"<<enemyDeadDraws
            <<",\"enemy_attacking_visible\":"<<enemyAttackingVisible<<",\"enemy_hurt_visible\":"<<enemyHurtVisible<<",\"enemy_dead_visible\":"<<enemyDeadVisible
            <<",\"actor_attack_events\":"<<game.ActorStats().attacks<<",\"actor_hit_events\":"<<game.ActorStats().hits<<",\"actor_death_events\":"<<game.ActorStats().deaths
            <<",\"actor_draws\":"<<actorView.Stats().draws<<",\"actor_npc_draws\":"<<npcDraws<<",\"actor_enemy_draws\":"<<enemyDraws
            <<",\"actor_idle_draws\":"<<actorIdleDraws<<",\"actor_walk_draws\":"<<actorWalkDraws<<",\"actor_run_draws\":"<<actorRunDraws
            <<",\"actor_enemy_walk_draws\":"<<enemyWalkDraws<<",\"actor_enemy_run_draws\":"<<enemyRunDraws
            <<",\"actor_animation_changes\":"<<ActorFrameChanges()
            <<",\"actor_gpu_bytes\":"<<actorView.Stats().totalBytes<<",\"actor_model_evictions\":"<<actorView.Stats().evictions
            <<",\"actor_model_evicted_bytes\":"<<actorView.Stats().evictedBytes
            <<",\"actor_decode_pending\":"<<(actorDecodeJob&&!actorDecodeJob->cancelled->load(std::memory_order_relaxed)?"true":"false")
            <<",\"actor_decode_jobs\":"<<actorDecodeJobs<<",\"actor_decode_discarded\":"<<actorDecodeDiscarded
            <<",\"actor_decode_preemptions\":"<<actorDecodePreemptions
            <<",\"actor_decode_total_us\":"<<actorDecodeTotalUs
            <<",\"actor_upload_attempts\":"<<modelUploadStats[static_cast<std::size_t>(ModelUpload::Actor)].attempts
            <<",\"actor_upload_total_us\":"<<modelUploadStats[static_cast<std::size_t>(ModelUpload::Actor)].totalUs
            <<",\"actor_upload_peak_us\":"<<modelUploadStats[static_cast<std::size_t>(ModelUpload::Actor)].peakUs
            <<",\"actor_upload_pending\":"<<(pendingActorUpload?"true":"false")
            <<",\"actor_recovery_pending\":"<<(recoveringRequiredActors?"true":"false")
            <<",\"actor_upload_sliced_models\":"<<actorUploadSlicedModels
            <<",\"actor_upload_discarded\":"<<actorUploadDiscarded
            <<ModelUploadReport()
            <<",\"actor_manifest_sha256\":"<<Quote(actorManifestSha)
            <<",\"actor_error\":"<<Quote(actorError)
            <<",\"dark_summon_models\":"<<darkSummonView.Stats().models
            <<",\"dark_summon_model_pending\":"<<((darkSummonModelJob||darkSummonModelUpload)?"true":"false")
            <<",\"dark_summon_model_error\":"<<Quote(darkSummonModelError)
            <<",\"remote_player_pending\":"<<(remotePlayerJob&&!remotePlayerJob->cancelled->load(std::memory_order_relaxed)?"true":"false")
            <<",\"remote_player_upload_pending\":"<<(remotePlayerUpload?"true":"false")
            <<",\"remote_player_upload_sliced\":"<<remotePlayerSliced
            <<",\"remote_players_visible\":"<<remotePlayersVisible<<",\"remote_actor_passes\":"<<remoteActorPasses
            <<",\"remote_flights_started\":"<<remoteFlightStats.started<<",\"remote_flights_impacted\":"<<remoteFlightStats.impacted
            <<",\"remote_claw_misses\":"<<remoteFlightStats.clawMisses
            <<",\"remote_flights_released\":"<<remoteFlightStats.released<<",\"remote_flights_timeout\":"<<remoteFlightStats.timedOut
            <<",\"remote_flights_active\":"<<remoteClassSkillFlights.size()<<",\"remote_flights_peak\":"<<remoteFlightStats.peak
            <<",\"remote_flying_peak\":"<<remoteFlightStats.flyingPeak<<",\"remote_flight_mask\":"<<remoteFlightStats.mask
            <<",\"remote_trail_frames\":"<<remoteFlightStats.trailFrames
            <<",\"remote_flight_draw_mask\":"<<remoteFlightStats.drawMask
            <<",\"remote_flight_impact_mask\":"<<remoteFlightStats.impactMask
            <<",\"remote_flight_trail_mask\":"<<remoteFlightStats.trailMask
            <<",\"remote_aura_rings\":"<<remoteAuraRings<<",\"remote_support_mask\":"<<remoteSupportMask
            <<",\"remote_aura_batches\":"<<remoteAuraBatches
            <<",\"remote_player_loads\":"<<remotePlayerLoads<<",\"remote_player_failures\":"<<remotePlayerFailures
            <<",\"remote_player_discarded\":"<<remotePlayerDiscarded<<",\"remote_player_gpu_bytes\":"<<playerView.Stats().totalBytes
            <<",\"remote_player_error\":"<<Quote(remotePlayerError)
            <<",\"remote_equipment_pending\":"<<(remoteEquipmentJob&&!remoteEquipmentJob->cancelled->load(std::memory_order_relaxed)?"true":"false")
            <<",\"remote_equipment_upload_pending\":"<<(remoteEquipmentUpload?"true":"false")
            <<",\"remote_equipment_upload_sliced\":"<<remoteEquipmentSliced
            <<",\"remote_equipment_loads\":"<<remoteEquipmentLoads<<",\"remote_equipment_failures\":"<<remoteEquipmentFailures
            <<",\"remote_equipment_discarded\":"<<remoteEquipmentDiscarded<<",\"remote_equipment_gpu_bytes\":"<<remoteGearView.Stats().totalBytes
            <<",\"remote_equipment_error\":"<<Quote(remoteEquipmentError)
            <<",\"target_selected\":"<<(SelectedActor()?"true":"false")<<",\"target_kind\":"<<Quote(TargetKind())
            <<",\"target_server_confirmed\":"<<(SelectedActor()&&game.Target().vid==game.Target().requestedVid?"true":"false")
            <<",\"target_name_present\":"<<(!targetName.empty()&&SelectedActor()?"true":"false")
            <<",\"target_hp_known\":"<<(SelectedActor()&&game.Target().hpKnown?"true":"false")
            <<",\"target_hp_percent\":"<<(SelectedActor()&&game.Target().hpKnown?unsigned(game.Target().hpPercent):0)
            <<",\"target_bar_visible\":"<<(SelectedActor()?"true":"false")
            <<",\"target_hp_bar_visible\":"<<(SelectedActor()&&m2::net::IsCombatTargetType(SelectedActor()->type)&&game.Target().hpKnown?"true":"false")
            <<",\"target_requests\":"<<game.Target().requestsSent<<",\"target_updates\":"<<game.Target().updatesReceived
            <<",\"target_clears\":"<<game.Target().clearRequestsSent<<",\"target_pick_successes\":"<<targetPickSuccesses
            <<",\"target_labels_count\":"<<targetLabels.size()<<",\"target_labels_sha256\":"<<Quote(targetLabelsSha)
            <<",\"flag_ground_draws\":"<<groundFlagsDrawn<<",\"flag_carrier_draws\":"<<carriersDrawn<<",\"flag_color\":"<<game.World().carryingWarFlag<<",\"flag_error\":"<<Quote(flagError)
            <<",\"camera_distance\":"<<camera.Pose().distance<<",\"camera_yaw\":"<<camera.Pose().yaw<<",\"camera_pitch\":"<<camera.Pose().pitch
            <<",\"camera_revision\":"<<camera.Revision()<<",\"camera_drags\":"<<camera.Drags()<<",\"camera_pinches\":"<<camera.Pinches()
            <<",\"local_heading\":"<<heading
            <<",\"camera_gesture_active\":"<<(camera.Active()?"true":"false")
            <<",\"npc_approaching\":"<<(pendingNpc?"true":"false")<<",\"npc_modal\":"<<(NpcModal()?"true":"false")
            <<",\"npc_clicks_queued\":"<<interaction.clicksQueued<<",\"npc_clicks_sent\":"<<interaction.clicksSent
            <<",\"npc_answers_sent\":"<<interaction.answersSent<<",\"npc_script_packets\":"<<interaction.scriptPackets
            <<",\"npc_dialogue_visible\":"<<(interaction.dialogue.visible?"true":"false")<<",\"npc_dialogue_choices\":"<<interaction.dialogue.choices.size()
            <<",\"npc_dialogue_text_bytes\":"<<interaction.dialogue.text.size()<<",\"npc_dialogue_unsupported\":"<<(interaction.dialogue.unsupported?"true":"false")
            <<",\"npc_waiting\":"<<(interaction.awaitingReply||interaction.answerPending?"true":"false")
            <<",\"shop_open\":"<<(interaction.shop.open?"true":"false")<<",\"shop_closing\":"<<(interaction.shopClosing?"true":"false")
            <<",\"shop_tabs\":"<<interaction.shop.tabs.size()<<",\"shop_items\":"<<shopItems<<",\"shop_packets\":"<<interaction.shopPackets
            <<",\"shop_opens\":"<<interaction.shopOpens<<",\"shop_ends\":"<<interaction.shopEnds<<",\"shop_closes_sent\":"<<interaction.shopClosesSent
            <<",\"shop_item_selections\":"<<shopItemSelections<<",\"shop_selected_vnum\":"<<(selectedItem?selectedItem->vnum:0)
            <<",\"shop_selected_price\":"<<(selectedItem?selectedItem->price:0)<<",\"shop_selected_count\":"<<(selectedItem?unsigned(selectedItem->count):0)
            <<",\"shop_icons\":"<<shopIcons.size()<<",\"shop_missing_icons\":"<<shopMissingIcons<<",\"shop_atlas_bytes\":"<<(shopAtlas.id?512*1024*4:0)
            <<",\"item_labels_count\":"<<itemLabels.size()<<",\"item_labels_sha256\":"<<Quote(itemLabelsSha)
            <<",\"world_entered\":"<<(game.GetState()==m2::net::GameState::World?"true":"false")
            <<",\"world_packets\":"<<world.packetsReceived<<",\"ignored_packets\":"<<world.ignoredPackets
            <<",\"last_header\":"<<game.LastPacketHeader()<<",\"last_length\":"<<game.LastPacketLength()
            <<",\"entities_seen\":"<<world.entitiesSeen<<",\"pings_answered\":"<<game.PingsAnswered()
            <<",\"scene_loaded_cells\":[";
        bool first=true;for(const auto& item:terrainScene.Cells()){
            if(!first)json<<',';first=false;json<<"{\"x\":"<<item.first.first<<",\"y\":"<<item.first.second<<'}';
        }
        json<<"],\"actor_catalog_draws\":[";first=true;
        for(const auto& model:actorView.Stats().clips)for(const auto& clip:model.second){
            if(!first)json<<',';first=false;json<<"{\"key\":"<<Quote(model.first)<<",\"clip\":"<<Quote(clip.first)
                <<",\"draws\":"<<clip.second.draws<<",\"frame_changes\":"<<clip.second.frameChanges<<'}';
        }
        json<<"],\"actor_render_samples\":[";first=true;
        for(const auto& item:actorPlacements){if(!first)json<<',';first=false;
            json<<"{\"key\":"<<Quote(item.key)<<",\"x\":"<<item.x<<",\"y\":"<<item.y<<",\"height\":"<<item.z
                <<",\"screen_x\":"<<item.sx<<",\"screen_y\":"<<item.sy<<'}';}
        json<<']';HudDiagnostics(json);CharacterDiagnostics(json,false);ActorCombatDiagnostics(json);InventoryDiagnostics(json);WeaponDiagnostics(json);ArmorDiagnostics(json);BattleDiagnostics(json);WorldActionDiagnostics(json);GroundItemDiagnostics(json);MobileControlsReport(json,false);SkillDiagnostics(json,false);OffensiveDiagnostics(json);SpinEffectDiagnostics(json);PulseEffectDiagnostics(json);StrikeEffectDiagnostics(json);StompEffectDiagnostics(json);SwordShotEffectDiagnostics(json);json<<",\"remote_warrior_sound_requests\":"<<remoteWarriorSoundRequests<<",\"remote_class_sound_requests\":"<<remoteClassSoundRequests;json<<",\"error\":"<<Quote(terrainError)<<",\"page\":"<<page<<",\"gameplay_ready\":false}\n";
        diagnosticWriter.Queue(Diagnostic::World,directory,json.str());
    }
    void FlushPeriodicWorldReport()const{
        const bool worldDrawn=ready&&page==4&&(terrainEntryJob||terrainEntryUpload||terrainRecoveryPending||recoveringRequiredActors||
            localBodyMode==LocalBodyMode::EnterWorld||
            (entryPhase!=EntryPhase::Loading&&(characterView.Ready()||RecoveringLocalBody())));
        if(!worldPacketReportPending&&!worldDrawn)return;
        if(std::chrono::steady_clock::now()-lastWorldReport>=std::chrono::milliseconds(250))
            WorldReport();
    }
    bool towerTransfer=false;
    void ResetWorld(bool keepQuestTravel=false,bool keepPinnedQuest=false) {
        shadowCadence={};shadowReusable=false;
        towerTransfer=false;towerNearestRoom=-1;reportedTowerRoom=-1;
        for(auto& step:towerSearchStep)step=0;
        CloseChat();ResetPrivate();ReadLatestChat();partyDraft.clear();chatDraft.clear();shoutDraft.clear();chatStatus.clear();
        remoteSkillSounds.clear();localBuffSound={};remoteWarriorSoundRequests=remoteClassSoundRequests=0;
        lootReceiptStarted={};
        lootHistoryOpen=lootAvailableOnly=false;lootHistoryPage=0;lootButtonApproach=0;
        lootApproachMarker.location.reset();lootMarkerDraws=0;lootMarkerVisible=false;
        EndWalkMarker(false);walkMarkerDraws=0;
        hudDraws=receivedDamageDraws=0;hudTextRevision=~0u;hudTextReady=false;hudTexts={};damageOffsets.clear();
        targetHealthTrail={};
        ResetTargetDefeatFeedback();
        swingWithoutContact.reset();
        combatTargetMarker.location.reset();
        characterOpen=characterMenuPressed=false;
        characterPressed=characterFocus=-1;
        journalOpen=journalFromCharacter=journalObjectives=journalFromTracker=pinnedQuestPressed=false;
        journalPage=journalListPage=journalFocus=0;journalFilter=JournalFilter::All;
        journalPressed={};
        pinnedQuestObserved=false;
        if(!keepPinnedQuest)pinnedQuest=0;
        questTravel=keepQuestTravel;
        questSegment=questStopPressed=questTravelJournalSeen=false;
        questWaypoint=questValidatedToken=0;
        questRouteTail.clear();
        questWaypointMarker.location.reset();questMarkerDraws=0;questMarkerVisible=false;
        questTravelHp=0;
        if(!keepQuestTravel)questTravelGoal.clear();
        questTravelNotice.clear();
        touchControls.Reset();manualDriving=manualBlocked=false;manualSteps=manualBlocks=manualWallContacts=manualWallProperty=0;manualDistance=0;
        lootOpen=lootButtonPressed=wasDeathModal=false;lootRows.clear();lootPage=actionFocus=0;actionPressed=0;pendingLoot=lootPressedVid=seenLootRewards=seenLootTimeouts=0;groundUiRevision=revivalUiRevision=~0u;lootMessage.clear();lootApproachStarted={};
        enemyAttackingVisible=enemyHurtVisible=enemyDeadVisible=0;ResetSpinEffects();ResetPulseEffects();ResetFingerStrikeEffects();ResetAmbushEffects();ResetClassSkillFlights();localFlyingTalisman.reset();strikeEffects.ResetStats();ResetStompEffects();ResetSwordShotEffects();offensiveEnemy=offensiveEnemyGeneration=offensiveApproaches=offensiveDraws=offensiveSyncedDraws=0;offensiveAnimationStarted=0;pendingOffensiveSkill=0;offensiveEffect={};remoteClassTargets.clear();
        classSkillMotionEnds=0;
        skillsOpen=skillMenuPressed=skillAnimating=false;skillPressed=skillFocus=0;skillDraws=skillRenderMask=buffCueId=buffCueConfirmed=buffCueStarted=buffCueTarget=buffCueGeneration=0;skillAnimation.clear();skillMessage.clear();
        CancelLocalBodyLoad();requestedArmorShape.reset();localBodyMode=LocalBodyMode::Equipment;localArmorRestores=0;
        bodySkillStarted.reset();strike.Cancel();strikeSpeed=1;strikeAdvancePending=false;comboInputsQueued=comboStageMask=comboRenderMask=comboSyncMask=0;battleBones.clear();battleError.clear();strikeWeapon=strikePreferredVid=strikesStarted=strikesCancelled=strikeDraws=0;targetedSlashStarted.reset();ResetNinjaBow();targetedAttackHold={};attackPressed=deathPose=false;deathStarted=0;
        armorKey.clear();armorError.clear();armorVnum=~0u;armorShape=armorChanges=armorLoads=0;armorSupported=true;
        armorBoneBytes=armorMeshBytes=armorRebuildUs=0;armorRebuiltClips=0;
        ResetLocalWeaponModel();weaponTracks.clear();weaponError.clear();weaponVnum=~0u;weaponHands=weaponChanges=weaponDraws=weaponFrame=0;
        inventoryOpen=inventoryMoveMode=inventoryAwaitQuote=inventoryComparing=false;inventoryDrag={};inventorySelected=-1;inventoryPressed=itemConfirm=0;inventoryPage=equipmentPage=0;confirmItem={};inventoryUiRevision=~0u;lastInventorySync={};inventoryMessage.clear();inventoryIconIds.clear();inventoryIcons.clear();
        StopInventorySearch();inventorySearch.clear();inventorySearchKey.clear();inventoryFilter=InventoryFilter::All;
        quickPotions={};quickPotionsRevision=~0u;quickPotionsLevel=quickPotionPressed=-1;
        ClearQuestReply();pendingNpc=0;talkPressed=false;npcPressed=npcFocus=0;npcPage=shopTab=shopItemSelections=0;shopSelected=-1;npcRevision=shopAtlasRevision=~0u;shopIcons.clear();shopMissingIcons=0;npcMessage.clear();
        ResetGuildFlags();camera.Reset();cameraFrame={};terrainCameraLift=0;visualClock.Reset();visualSeconds=0;ResetFlameStrikeCamera();ResetFlameSpiritEffects();ResetDarkProtectionEffects();ResetDarkSummonCasts();ResetDragonSwirls();ResetFearEffects();ResetDispelAuras();
        visiblePlayers.clear();
        remotePlayersVisible=remoteActorPasses=0;
        remoteAuraRings=remoteSupportMask=remoteAuraBatches=0;
        ClearActorResources();actorClocks.clear();actorVisibleLast.clear();enemyAttackDraws=enemyDamageDraws=enemyDeadDraws=actorFrustumCulls=actorBudgetCulls=0;actorError.clear();
        actorsVisible=npcsVisible=enemiesVisible=actorsUnsupported=actorsCulled=0;
        npcDraws=enemyDraws=actorIdleDraws=actorWalkDraws=actorRunDraws=0;
        enemyWalkDraws=enemyRunDraws=0;
        actorPlacements.clear();
        pickCandidates.clear();worldTargetTest={};targetProbeKind="none";targetClosePressed=targetNextPressed=targetLookPressed=targetDuelPressed=targetApproachPressed=false;
        targetName.clear();targetLevel=0;
        targetRevision=targetMetadataRevision=~0u;targetPickSuccesses=0;
        characterView.Destroy();characterModel={};localBodyTiming={};quickAttackEffect.reset();remoteQuickAttackEffects.clear();localRollTrail.reset();remoteRollTrails.clear();localDragonShot.reset();localDragonRoar.reset();lightningCalls.clear();dragonDefenders.clear();localPoisonCloud.reset();remotePoisonClouds.clear();modelError.clear();modelSha.clear();modelRace=0;
        CancelTerrainEntry(false);
        terrainRecoveryPending=false;
        CancelNeighborLoad();neighborHits=neighborLoads=neighborRouteLoads=neighborGpuHits=neighborRejectedWindows=0;
        neighborPeakTransferBytes=neighborPartialReusedBytes=neighborPartialCpuHits=neighborRetargetReusedCells=neighborRetargetGpuCells=0;
        ClearTerrainResources();
        collisionBlocks=cameraCollisionFrames=cameraCollisionProperty=0;cameraCollisionFraction=1;cameraEffectiveDistance=cameraUnobstructedDistance=0;
        terrainAttempted=false;terrainError.clear();
        terrainEntryTurns=terrainEntryExtraBatches=0;
        terrainEntryCpuUs=terrainEntryPublishUs=terrainEntryUploadPeakUs=terrainEntryInstallPeakUs=terrainMapMeshPeakBytes=terrainCellPeakTransferBytes=waterPeakTransferBytes=0;
        selectStartPressed=worldBackPressed=false;observedWorldPackets=0;worldPacketReportPending=false;
        localPosition={};lastTarget={};route.clear();routeIndex=0;localHeight=heading=predictedDistance=0;
        CancelDarkAuraAim();darkAuraSurfaces.clear();
        walkSpeed=runSpeed=0;modelSeconds=0;moving=settingsButtonPressed=groundPressed=false;runMode=true;CloseSettings();
        movementArrivals=seenPositionUpdates=0;movementMessage.clear();worldWalkTest={};lastMovement={};lastMovePacket={};
        movementCellValid=true;
        sceneCellChanges=0;worldSeamTest={};seamSearchAttempted=walkSearchAttempted=qaTerrainControls=false;
    }
    void StartWorld() {
        if(page!=3||!SelectedCharacter()||EntryBusy())return;
        entryPhase=EntryPhase::Cover;entryStarted=PresentationClock::now();selectionError.clear();
    }
    void CommitWorldEntry() {
        if(page!=3||!SelectedCharacter())return;
        ResetWorld();
        qaTerrainControls=m2::input::TestInputEnabled();
        if(game.SelectCharacter(static_cast<std::uint8_t>(selectedSlot))) {
            rosterPreviews.clear();
            page=4;++transitions;gameMessage=game.Message();lastGame=game.GetState();
            GameReport();WorldReport();Report();
        }else selectionError="No se pudo entrar al mundo";
    }
    static CharacterView::TextureReader CharacterTextures(AAssetManager* manager,const PackReader& pc,const PackReader& pc2,
        std::map<std::string,std::string>& records,const std::atomic_bool* cancelled){
        return [manager,&pc,&pc2,&records,cancelled](const std::string& entry,std::vector<std::uint8_t>& bytes,std::string& failure){
            if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
            if(entry.rfind("textures/",0)==0 && entry.find("..") == entry.npos && entry.find('\\')==entry.npos && entry.find(':')==entry.npos)
                return ReadAssetBytes(manager,"armors/"+entry,bytes,failure,ActorView::MaxTextureBytes,cancelled);
            const bool first=entry.rfind("ymir work/pc/",0)==0,second=entry.rfind("ymir work/pc2/",0)==0;
            if(!first && !second){failure="Textura de personaje fuera de los recursos originales";return false;}
            const auto& source=first?pc:pc2;const std::string pack=first?"PC.pck":"pc2.pck",canonical="d:/"+entry;
            if(!source.Read(canonical,bytes,&failure))return false;
            if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
            records[pack+":"+canonical]="{\"entry\":"+Quote(canonical)+",\"pack\":"+Quote(pack)+",\"resource_bytes\":"+
                std::to_string(bytes.size())+",\"resource_sha256\":"+Quote(Hash(bytes.data(),bytes.size()))+"}";
            return true;
        };
    }
    CharacterView::TextureReader CharacterTextures(){
        return CharacterTextures(activity?activity->assetManager:nullptr,playerPc,playerPc2,records,nullptr);
    }
    static bool ReadAssetBytes(AAssetManager* manager,const std::string& path,std::vector<std::uint8_t>& bytes,
                               std::string& failure,std::size_t maximum,const std::atomic_bool* cancelled=nullptr){
        if(!manager){failure="No hay acceso al catálogo de recursos.";return false;}
        if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
        std::unique_ptr<AAsset,decltype(&AAsset_close)> asset(
            AAssetManager_open(manager,path.c_str(),AASSET_MODE_STREAMING),AAsset_close);
        if(!asset){failure="Falta un modelo original convertido";return false;}
        const auto length=AAsset_getLength64(asset.get());
        if(length<1||std::uint64_t(length)>maximum){failure="Tamaño de recurso inválido";return false;}
        bytes.resize(static_cast<std::size_t>(length));std::size_t offset=0;
        while(offset<bytes.size()){
            if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
            const int count=AAsset_read(asset.get(),bytes.data()+offset,std::min<std::size_t>(65536,bytes.size()-offset));
            if(count<=0)break;
            offset+=count;
        }
        if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
        if(offset!=bytes.size()){failure="Recurso incompleto";return false;}
        return true;
    }
    bool AssetBytes(const std::string& path,std::vector<std::uint8_t>& bytes,std::string& failure,
                    std::size_t maximum=64*1024*1024){
        return ReadAssetBytes(activity?activity->assetManager:nullptr,path,bytes,failure,maximum);
    }
    static bool ReadMotionSpeed(AAssetManager* manager,const std::string& path,float& speed,
                                std::string& error,const std::atomic_bool& cancelled) {
        std::vector<std::uint8_t> bytes;
        if(!ReadAssetBytes(manager,path+".json",bytes,error,1024*1024,&cancelled))return false;
        rapidjson::Document info;info.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(info.HasParseError()||!info.IsObject()||!info.HasMember("motion")||!info["motion"].IsObject())return false;
        const auto& motion=info["motion"];
        if(!motion.HasMember("msa_duration")||!motion["msa_duration"].IsNumber()||!motion.HasMember("msa_accumulation")||
           !motion["msa_accumulation"].IsArray()||motion["msa_accumulation"].Size()!=3)return false;
        for(const auto& value:motion["msa_accumulation"].GetArray())if(!value.IsNumber())return false;
        const double duration=motion["msa_duration"].GetDouble();
        if(!std::isfinite(duration)||duration<=0)return false;
        speed=float(std::hypot(motion["msa_accumulation"][0].GetDouble(),motion["msa_accumulation"][1].GetDouble())/duration);
        return std::isfinite(speed)&&speed>=50&&speed<=1200;
    }
    static ActorView::TextureReader ActorTextures(AAssetManager* manager,const PackReader& npcPack,
                                                   const PackReader& monsterPack,std::map<std::string,std::string>& records,
                                                   const std::atomic_bool* cancelled=nullptr) {
        return [manager,&npcPack,&monsterPack,&records,cancelled](const std::string& entry,std::vector<std::uint8_t>& bytes,std::string& failure){
            if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
            if(entry.rfind("season1/npc/",0)==0)
                return ReadAssetBytes(manager,"actors/textures/"+entry,bytes,failure,ActorView::MaxTextureBytes,cancelled);
            const bool npc=entry.rfind("ymir work/npc/",0)==0,monster=entry.rfind("ymir work/monster/",0)==0;
            if(!npc&&!monster){failure="Textura fuera del catálogo original de actores";return false;}
            const auto& source=npc?npcPack:monsterPack;
            const std::string pack=npc?"NPC.pck":"Monster.pck",canonical="d:/"+entry;
            if(!source.Read(canonical,bytes,&failure))return false;
            if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
            records[pack+":"+canonical]="{\"entry\":"+Quote(canonical)+",\"pack\":"+Quote(pack)+",\"resource_bytes\":"+
                std::to_string(bytes.size())+",\"resource_sha256\":"+Quote(Hash(bytes.data(),bytes.size()))+"}";
            return true;
        };
    }
    static bool ReadActorClips(AAssetManager* manager,const ActorAsset& asset,ActorView::Clips& clips,
                               std::string& failure,const std::atomic_bool* cancelled){
        std::vector<std::uint8_t> bytes;
        for(const auto& clip:asset.files){
            if(!ReadAssetBytes(manager,clip.file,bytes,failure,clip.bytes,cancelled))return false;
            if(bytes.size()!=clip.bytes||Hash(bytes.data(),bytes.size())!=clip.sha){
                failure="El archivo de animación no coincide con el catálogo.";
                return false;
            }
            if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
            m2::model::ModelData data;
            if(!m2::model::DecodeModel(bytes.data(),bytes.size(),data,failure,m2::model::DefaultModelByteLimit,cancelled))return false;
            if(asset.declaredBounds&&
               (asset.durations[clip.index]!=data.duration||
                data.minX<asset.minimum[0]||data.minY<asset.minimum[1]||data.minZ<asset.minimum[2]||
                data.maxX>asset.maximum[0]||data.maxY>asset.maximum[1]||data.maxZ>asset.maximum[2])){
                failure="Los límites o la duración del modelo difieren del catálogo.";
                return false;
            }
            clips.emplace_back(clip.name,std::move(data));
        }
        return true;
    }
    void ReapCancelledActorDecode(){
        if(actorDecodeJob&&actorDecodeJob->cancelled->load(std::memory_order_relaxed)&&
           actorDecodeJob->result.wait_for(std::chrono::seconds(0))==std::future_status::ready)
            actorDecodeJob.reset();
    }
    void ResetActorDecoding(){
        // World changes leave the packs open. Retire old work without waiting.
        if(actorDecodeJob)actorDecodeJob->cancelled->store(true,std::memory_order_relaxed);
        ReapCancelledActorDecode();
        actorDecodeJobs=actorDecodeDiscarded=actorDecodeTotalUs=actorDecodePreemptions=0;
        pendingActorUpload.reset();
        actorUploadSlicedModels=actorUploadDiscarded=0;
        modelUploadStats={};
        modelUploadUsed=false;
        nextModelUpload=0;
        modelPreparationRequests={};
        nextModelPreparation=0;
        peakModelPreparations=0;
    }
    void JoinActorDecoding(){
        if(actorDecodeJob){
            actorDecodeJob->cancelled->store(true,std::memory_order_relaxed);
            actorDecodeJob.reset(); // Pack and activity handles cannot outlive this wait.
        }
    }
    bool BeginActorViews(){
        ResetActorDecoding();
        actorView.Destroy();ResetPlayerModels();unavailableActorModels.clear();actorModelRetries.clear();actorError.clear();
        playerView.SetLighting(characterLight);remoteGearView.SetLighting(characterLight);
        if(!actorView.SetLighting(characterLight)){actorError="Luz Character original inválida";return false;}
        ResetDarkSummonModels();
        return true;
    }
    static bool ReadActorCatalog(AAssetManager* manager,const std::string& mapName,
                                 PreparedActorCatalog& prepared,std::string& failure,
                                 const std::atomic_bool& cancelled) {
        std::vector<std::uint8_t> bytes;
        if(!ReadAssetBytes(manager,"actors/manifest.json",bytes,failure,1024*1024,&cancelled))return false;
        prepared.manifestSha=Hash(bytes.data(),bytes.size());rapidjson::Document catalog;
        catalog.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        const auto fail=[&](){failure="Catálogo de actores inválido";return false;};
        if(catalog.HasParseError()||!catalog.IsObject()||!catalog.HasMember("format")||!catalog["format"].IsString()||
           !catalog.HasMember("models")||!catalog["models"].IsArray()||
           catalog["models"].Empty()||catalog["models"].Size()>88)return fail();
        const bool companions=catalog.HasMember("companions")&&catalog["companions"].IsTrue();
        prepared.streamModels=companions;
        const std::string format=catalog["format"].GetString();
        const bool declaredBounds=format=="m2actors-v6";
        const bool measured=declaredBounds||format=="m2actors-v5";
        const bool scoped=measured||format=="m2actors-v4";
        if(!scoped&&format!="m2actors-v3"&&format!="m2actors-v2"&&format!="m2actors-v1")return fail();
        std::set<std::string> activeKeys,allKeys;
        std::set<std::uint16_t> catalogueRaces;
        if(measured){
            if(!catalog.HasMember("streamed_maps")||!catalog["streamed_maps"].IsArray()||catalog["streamed_maps"].Size()>64)return fail();
            for(const auto& map:catalog["streamed_maps"].GetArray()){
                if(!map.IsString())return fail();
                if(map.GetString()==mapName)prepared.streamModels=true;
            }
        }
        if(scoped){
            if(!catalog.HasMember("rosters")||!catalog["rosters"].IsObject())return fail();
            const auto& rosters=catalog["rosters"];
            const auto roster=rosters.FindMember(rosters.HasMember(mapName.c_str())?mapName.c_str():"default");
            if(roster==rosters.MemberEnd()||!roster->value.IsArray()||roster->value.Empty()||roster->value.Size()>catalog["models"].Size())return fail();
            for(const auto& key:roster->value.GetArray()){
                if(!key.IsString()||!activeKeys.emplace(key.GetString()).second)return fail();
            }
        }
        for(const auto& model:catalog["models"].GetArray()){
            if(cancelled.load(std::memory_order_relaxed))return false;
            if(!model.IsObject()||!model.HasMember("key")||!model["key"].IsString()||!model.HasMember("races")||
               !model["races"].IsArray()||!model.HasMember("animations")||!model["animations"].IsObject())return fail();
            const std::string key=model["key"].GetString();
            if(key.empty()||key.size()>32||key.front()<'a'||key.front()>'z'||
               !std::all_of(key.begin(),key.end(),[](unsigned char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_';})||!allKeys.insert(key).second)return fail();
            const bool active=!scoped||activeKeys.count(key);
            const auto& races=model["races"];
            if(races.Empty()||races.Size()>256)return fail();
            for(const auto& race:races.GetArray()){
                if(!race.IsUint()||!race.GetUint()||race.GetUint()>65535||catalogueRaces.size()>=512||
                   !catalogueRaces.insert(std::uint16_t(race.GetUint())).second)return fail();
                if(active)prepared.races.emplace(std::uint16_t(race.GetUint()),key);
            }
            if(!active)continue;
            auto& asset=prepared.assets[key];const auto& animations=model["animations"];
            if(measured){
                if(!model.HasMember("gpu_bytes")||!model["gpu_bytes"].IsUint64()||!model["gpu_bytes"].GetUint64()||
                   model["gpu_bytes"].GetUint64()>ActorView::DefaultGpuBudget)return fail();
                asset.gpuBytes=model["gpu_bytes"].GetUint64();
            }
            asset.declaredBounds=declaredBounds;
            if(declaredBounds){
                const auto readBound=[&model](const char* name,std::array<float,3>& values){
                    if(!model.HasMember(name)||!model[name].IsArray()||model[name].Size()!=values.size())return false;
                    for(unsigned axis=0;axis<values.size();++axis){
                        if(!model[name][axis].IsNumber())return false;
                        values[axis]=model[name][axis].GetFloat();
                        if(!std::isfinite(values[axis])||std::abs(values[axis])>10000000.f)return false;
                    }
                    return true;
                };
                if(!readBound("bounds_min",asset.minimum)||!readBound("bounds_max",asset.maximum))return fail();
                for(unsigned axis=0;axis<3;++axis)if(asset.minimum[axis]>asset.maximum[axis])return fail();
            }
            if(!animations.HasMember("idle")||animations.MemberCount()>(measured?8u:7u))return fail();
            const auto clipCount=measured?asset.durations.size():asset.durations.size()-1;
            std::size_t modelBytes=0;
            for(unsigned clipIndex=0;clipIndex<clipCount;++clipIndex){
                const auto* clip=m2::model::ActorMotionName(static_cast<m2::model::ActorMotion>(clipIndex));
                if(!animations.HasMember(clip))continue;
                const auto& animation=animations[clip];
                const std::string relative=key+"/"+clip+".m2model";
                if(!animation.IsObject()||!animation.HasMember("file")||!animation["file"].IsString()||animation["file"].GetString()!=relative||
                   !animation.HasMember("sha256")||!animation["sha256"].IsString()||animation["sha256"].GetStringLength()!=64||
                   !animation.HasMember("bytes")||!animation["bytes"].IsUint64())return fail();
                const auto size=animation["bytes"].GetUint64();
                if(!size||size>ActorDecodeLimit-modelBytes)return fail();
                modelBytes+=size;
                if(declaredBounds){
                    if(!animation.HasMember("duration")||!animation["duration"].IsNumber())return fail();
                    const auto duration=animation["duration"].GetFloat();
                    if(!std::isfinite(duration)||duration<=0||duration>3600)return fail();
                    asset.durations[clipIndex]=duration;
                }
                asset.files.push_back({clip,"actors/"+relative,animation["sha256"].GetString(),static_cast<std::size_t>(size),clipIndex});
            }
            if(asset.files.size()!=animations.MemberCount())return fail();
            if(companions&&races[0].GetUint()>=20101&&races[0].GetUint()<=20109){
                for(const std::string gait:LocalLocomotion){
                    auto& track=asset.saddles[gait];
                    if(!ReadAssetBytes(manager,"riders/"+key+"-"+gait+".m2attach",bytes,failure,128032,&cancelled)||
                       !m2::model::DecodeAttachment(bytes.data(),bytes.size(),track,failure)||track.hands!=1)return fail();
                }
            }
            if(!declaredBounds){
                ActorView::Clips clips;
                if(!ReadActorClips(manager,asset,clips,failure,&cancelled))return false;
                for(unsigned i=0;i<clips.size();++i){
                    const auto& data=clips[i].second;
                    const std::array<float,3> low{data.minX,data.minY,data.minZ},high{data.maxX,data.maxY,data.maxZ};
                    for(unsigned axis=0;axis<3;++axis){
                        asset.minimum[axis]=i?std::min(asset.minimum[axis],low[axis]):low[axis];
                        asset.maximum[axis]=i?std::max(asset.maximum[axis],high[axis]):high[axis];
                    }
                    asset.durations[asset.files[i].index]=data.duration;
                }
            }
        }
        if(scoped&&prepared.assets.size()!=activeKeys.size())return fail();
        return ReadActorDefense(manager,allKeys,prepared,failure,&cancelled)&&
            ReadTargetLabels(manager,catalogueRaces,prepared,failure,&cancelled);
    }
    static bool ReadTargetLabels(AAssetManager* manager,const std::set<std::uint16_t>& catalogueRaces,
                                 PreparedActorCatalog& prepared,std::string& failure,
                                 const std::atomic_bool* cancelled) {
        std::vector<std::uint8_t> bytes;if(!ReadAssetBytes(manager,"target-labels-es.json",bytes,failure,128*1024,cancelled))return false;
        rapidjson::Document data;data.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        const auto fail=[&](){failure="Nombres originales de objetivos inválidos";return false;};
        if(data.HasParseError()||!data.IsObject()||!data.HasMember("format")||!data["format"].IsString()||
           std::string(data["format"].GetString())!="m2target-labels-v1"||!data.HasMember("actor_manifest_sha256")||
           !data["actor_manifest_sha256"].IsString()||data["actor_manifest_sha256"].GetString()!=prepared.manifestSha||
           !data.HasMember("labels")||!data["labels"].IsArray()||data["labels"].Empty()||data["labels"].Size()>512)return fail();
        for(const auto& row:data["labels"].GetArray()){
            if(!row.IsObject()||!row.HasMember("race")||!row["race"].IsUint()||row["race"].GetUint()>65535||
               !catalogueRaces.count(std::uint16_t(row["race"].GetUint()))||!row.HasMember("name")||!row["name"].IsString()||
               !row["name"].GetStringLength()||row["name"].GetStringLength()>128||!row.HasMember("level")||!row["level"].IsUint()||row["level"].GetUint()>1000)return fail();
            const std::string name(row["name"].GetString(),row["name"].GetStringLength());
            if(std::any_of(name.begin(),name.end(),[](unsigned char c){return c<32;})||
               !prepared.labels.emplace(std::uint16_t(row["race"].GetUint()),ActorLabel{name,row["level"].GetUint()}).second)return fail();
        }
        prepared.labelsSha=Hash(bytes.data(),bytes.size());return true;
    }
    void PublishActorCatalog(PreparedActorCatalog&& prepared){
        actorAssets=std::move(prepared.assets);
        actorRaces=std::move(prepared.races);
        actorManifestSha=std::move(prepared.manifestSha);
        targetLabels=std::move(prepared.labels);
        targetLabelsSha=std::move(prepared.labelsSha);
        actorDefenseSpheres=std::move(prepared.defenseSpheres);
        playerDefenseSpheres=prepared.playerDefenseSpheres;
        streamActorModels=prepared.streamModels;
    }
    const m2::net::GameActor* SelectedActor()const {
        const auto found=game.Actors().find(game.Target().requestedVid);
        return found!=game.Actors().end()&&!found->second.dead&&(m2::net::IsPlayerActor(found->second)||(m2::net::IsSelectableActorType(found->second.type)&&actorRaces.count(found->second.race)))?&found->second:nullptr;
    }
    bool TargetBoardVisible()const{
        // PC closes the board on DUEL_START while retaining the combat target.
        const auto update=game.World().arenaUpdates;
        return (targetBoardArenaUpdate==update||(game.Target().hpKnown&&game.Target().hpArenaUpdate==update))&&SelectedActor();
    }
    std::string TargetKind()const {const auto* actor=SelectedActor();return !actor?"none":m2::net::IsPlayerActor(*actor)?"player":m2::net::IsCombatTargetType(actor->type)?"enemy":"npc";}
    Rect TargetRect()const {
        // Keep the board below the 49-unit compass even with transient system bars.
        const float top=scale>0?std::max({72.f,(safeContent.top-originY)/scale+12.f,
                                        (HudSafeArea()[1]-originY)/scale+72.f}):72.f;
        const auto* actor=SelectedActor();
        return {322,top,380,actor?(m2::net::IsPlayerActor(*actor)?
            (game.World().arenaMode==m2::net::ArenaMode::None?114.f:68.f):actor->type==1?123.f:114.f):68.f};
    }
    Rect TargetCloseRect()const{const auto r=TargetRect();return {r.x+r.w-44,r.y+4,40,40};}
    Rect TargetActionRect(unsigned index)const{
        const auto r=TargetRect();
        return {r.x+18+116.f*index,r.y+65,112,38};
    }
    Rect TargetNextRect()const{return TargetActionRect(0);}
    Rect TargetLookRect()const{return TargetActionRect(1);}
    Rect TargetApproachRect()const{return TargetActionRect(2);}
    Rect TargetDuelRect()const{const auto r=TargetRect();return {r.x+r.w/2-88,r.y+65,176,38};}
    const char* TargetDuelLabel()const{
        const auto* actor=SelectedActor();
        if(!actor)return "";
        if(actor->guildWarWithLocal)return "Guerra de gremios";
        switch(actor->duel){
        case m2::net::DuelState::Requested:return "Esperando respuesta";
        case m2::net::DuelState::Challenge:return "Aceptar duelo";
        case m2::net::DuelState::Revenge:return "Venganza";
        case m2::net::DuelState::Fighting:return "Duelo activo";
        default:return "Duelo";
        }
    }
    bool HitTargetDuel(float x,float y)const{
        const auto* actor=SelectedActor();
        return TargetBoardVisible()&&game.World().arenaMode==m2::net::ArenaMode::None&&
            actor&&game.Target().vid==actor->vid&&m2::net::IsPlayerActor(*actor)&&!actor->dead&&actor->empire==game.World().empire&&
            actor->duel!=m2::net::DuelState::Requested&&!actor->pvpFightWithLocal&&
            ManualEligible()&&Inside(TargetDuelRect(),x,y);
    }
    void ActivateTargetDuel(){
        const auto* actor=SelectedActor();
        if(!actor||actor->vid!=duelPressedVid||actor->generation!=duelPressedGeneration||actor->duel!=duelPressedState)return;
        if(game.RequestDuel(actor->vid)){
            movementMessage=actor->duel==m2::net::DuelState::Challenge?"Aceptación enviada":
                actor->duel==m2::net::DuelState::Revenge?"Venganza solicitada":"Solicitud de duelo enviada";
        }else movementMessage="Espera antes de solicitar el duelo";
        WorldReport();Report();
    }
    bool HitTargetNext(float x,float y)const{
        const auto* actor=SelectedActor();
        return TargetBoardVisible()&&actor&&m2::net::IsCombatTargetType(actor->type)&&ManualEligible()&&Inside(TargetNextRect(),x,y);
    }
    Rect WorldStatusRect()const{return hudArtReady?MobileHud().bounds:HudRect(HudLayout().bounds);}
    std::uint32_t duelNoticePressed=0,duelNoticeGeneration=0;
    m2::net::DuelState duelNoticeState=m2::net::DuelState::None;
    const m2::net::GameActor* DuelNotice()const{
        if(!CanRecenterCamera()||game.Social().ArenaWar(terrainScene.Center().mapName))return nullptr;
        const auto* selected=SelectedActor();
        if(selected&&selected->pvpFightWithLocal)return nullptr;
        const auto* rival=game.PendingDuel();
        return rival&&rival!=selected?rival:nullptr;
    }
    const m2::net::GameActor* HitDuelNotice(float x,float y)const{
        const auto box=CompassRect();
        return box.w>0&&Inside(box,x,y)&&ManualEligible()?DuelNotice():nullptr;
    }
    void SelectDuelNotice(float x,float y){
        const auto* rival=HitDuelNotice(x,y);
        if(!rival||rival->vid!=duelNoticePressed||rival->generation!=duelNoticeGeneration||rival->duel!=duelNoticeState)return;
        // Only request selection. Acceptance always needs another, acknowledged tap.
        if(!game.SendTarget(rival->vid))return;
        targetBoardArenaUpdate=game.World().arenaUpdates;
        CancelQuestTravel();CancelLootApproach();CancelCombat();CancelNpcApproach();
        StopMovement();SyncTargetView();
    }
    void DuelDiagnostics(std::ostringstream& out)const{
        if(!qaTerrainControls||page!=4||scale<=0)return;
        auto rect=[&](const char* key,Rect box){
            out<<",\""<<key<<"\":["<<originX+box.x*scale<<','<<originY+box.y*scale<<','<<box.w*scale<<','<<box.h*scale<<']';
        };
        const auto* rival=DuelNotice();
        const auto* actor=SelectedActor();
        const auto compass=CompassRect();
        if(rival&&compass.w>0)rect("duel_notice",compass);
        if(const auto* last=game.LastArenaResult();last&&socialOpen&&guildTab&&!tradeTab&&game.Social().wars.empty()){
            out<<",\"last_arena_type\":"<<last->type<<",\"last_arena_ours\":"<<last->ours
               <<",\"last_arena_theirs\":"<<last->theirs;
        }
        if(const auto* war=game.Social().ArenaWar(terrainScene.Center().mapName);war&&compass.w>0){
            const auto& hud=ArenaDisplay(*war);
            rect("war_board",compass);
            out<<",\"war_type\":"<<hud.type<<",\"war_our_progress\":"<<hud.ourProgress
               <<",\"war_rival_progress\":"<<hud.rivalProgress<<",\"war_tracks\":"<<(hudArtReady&&hud.goal?"true":"false")
               <<",\"war_goal\":"<<hud.goal<<",\"war_ours\":"<<hud.ours<<",\"war_theirs\":"<<hud.theirs
               <<",\"war_carrier\":"<<(hud.carrying?"true":"false");
        }
        out<<",\"duel_notice_phase\":"<<(rival?int(rival->duel):0)
           <<",\"duel_target_phase\":"<<(actor?int(actor->duel):0);
        const auto action=TargetDuelRect();
        if(HitTargetDuel(action.x+action.w/2,action.y+action.h/2))rect("duel_action",action);
    }
    bool cameraCenterPressed=false;
    bool CanRecenterCamera()const{
        return WorldToolbarAvailable()&&!chatOpen&&characterView.Ready()&&terrainScene.Ready();
    }
    Rect CameraCenterButton()const{
        const auto chat=ChatButton();
        return {chat.x+chat.w-160,chat.y+49,160,42};
    }
    void RecenterCamera(){
        camera.RecenterBehind(heading);
        worldWalkTest={};worldSeamTest={};
        walkSearchAttempted=seamSearchAttempted=false;
        WorldReport();Report();
    }
    bool CanLookAtTarget()const{
        const auto* target=SelectedActor();
        return target&&m2::net::IsCombatTargetType(target->type)&&CanRecenterCamera();
    }
    bool HitTargetLook(float x,float y)const{
        return TargetBoardVisible()&&CanLookAtTarget()&&Inside(TargetLookRect(),x,y);
    }
    void LookAtTarget(){
        if(!CanLookAtTarget())return;
        const auto pose=game.SampleActor(*SelectedActor());
        const auto& cell=terrainScene.Center();
        const float dx=pose.x-cell.baseX-localPosition.x;
        const float dy=pose.y-cell.baseY-localPosition.y;
        if(std::hypot(dx,dy)<=.0001f)return;
        camera.LookAlong(std::atan2(dx,dy)*180.f/3.141592654f);
        WorldReport();Report();
    }
    bool CanApproachTarget()const{
        const auto* target=SelectedActor();
        return target&&m2::net::IsAttackableMeleeTarget(*target,game.Target())&&
            BasicAttackWeaponEquipped()&&ManualEligible()&&WorldToolbarAvailable();
    }
    bool HitTargetApproach(float x,float y)const{
        return TargetBoardVisible()&&CanApproachTarget()&&Inside(TargetApproachRect(),x,y);
    }
    bool BasicTargetInReach(const m2::net::GameActorPose& pose,double reach=0)const{
        const auto& cell=terrainScene.Center();
        const float x=pose.x-cell.baseX,y=pose.y-cell.baseY;
        if(std::hypot(double(x-localPosition.x),double(y-localPosition.y))>(reach>0?reach:BasicAttackReach()))return false;
        float ground=pose.z;
        return WorldHeight(x,y,ground)&&!CombatTargetLineBlocked(x,y,ground);
    }
    void ApproachSelectedTarget(bool keepTouches=false){
        if(!CanApproachTarget())return;
        const auto* target=SelectedActor();
        const auto pose=game.SampleActor(*target);
        if(BasicTargetInReach(pose)){
            if(targetApproach.vid)StopMovement(true);
            movementMessage="Objetivo al alcance";
        }else{
            CancelQuestTravel();
            // An attack press keeps its finger on the button during the approach.
            if(keepTouches){SuspendManualMovement();camera.CancelGesture();}else CancelMobileControls();
            CancelCombat();CancelNpcApproach();CancelLootApproach();StopMovement();
            if(RouteNearEnemy(pose,true)){
                if(moving){
                    const auto now=std::chrono::steady_clock::now();
                    targetApproach={target->vid,target->generation,pose.x,pose.y,
                                    now+TargetApproachLimit,now+TargetRouteInterval};
                }
            }else{
                movementMessage="No hay una ruta al objetivo";
            }
        }
        WorldReport();Report();
    }
    void ActivateTargetApproach(bool stopRequested){
        // A route can finish between the press and release of the same button.
        if(!CanApproachTarget()||stopRequested!=(targetApproach.vid!=0))return;
        if(stopRequested)CancelDirectRoute();
        else ApproachSelectedTarget();
    }
    void UpdateTargetApproach(std::chrono::steady_clock::time_point now){
        if(!targetApproach.vid)return;
        const auto* target=SelectedActor();
        if(!target||target->vid!=targetApproach.vid||target->generation!=targetApproach.generation||!CanApproachTarget()){
            StopMovement();
            return;
        }

        const auto pose=game.SampleActor(*target);
        // Stop well inside the reach, not at its edge, so a monster that
        // shifts a little is still hit by the first swing.
        if(BasicTargetInReach(pose,ApproachStopReach())||(routeIndex>=route.size()&&BasicTargetInReach(pose))){
            const auto& cell=terrainScene.Center();
            const float dx=pose.x-cell.baseX-localPosition.x,dy=pose.y-cell.baseY-localPosition.y;
            if(std::hypot(dx,dy)>.0001f){
                heading=std::atan2(dx,dy)*180.f/3.141592654f;
                if(heading<0)heading+=360.f;
            }
            const bool attack=targetApproach.attackOnArrival;
            StopMovement(true);
            movementMessage="Objetivo al alcance";
            if(attack){++approachAttacks;StartTouchAttack();}
            WorldReport();Report();
            return;
        }
        if(now>=targetApproach.deadline){
            StopMovement();
            movementMessage="Acercamiento detenido";
            WorldReport();Report();
            return;
        }

        const bool routeFinished=routeIndex>=route.size();
        const float drift=std::hypot(pose.x-targetApproach.routedX,pose.y-targetApproach.routedY);
        constexpr float refreshDistance=120.f;
        if(!routeFinished&&(now<targetApproach.nextRoute||drift<refreshDistance))return;

        auto next=targetApproach;
        next.nextRoute=now+TargetRouteInterval;
        const auto previousMessage=movementMessage;
        if(RouteNearEnemy(pose,true)&&moving){
            next.routedX=pose.x;
            next.routedY=pose.y;
            targetApproach=next;
        }else if(routeFinished||!moving){
            StopMovement();
            movementMessage="No hay una ruta al objetivo";
            WorldReport();Report();
        }else{
            targetApproach=next;
            movementMessage=previousMessage;
        }
    }
    bool WorldUiHit(float x,float y)const {
        const auto compass=CompassRect();
        const auto tracker=PinnedQuestRect();
        return chatOpen||(WorldToolbarAvailable()&&(Inside(ChatButton(),x,y)||Inside(PartyButton(),x,y)||Inside(FieldButton(),x,y)))||
            (CanRecenterCamera()&&Inside(CameraCenterButton(),x,y))||HitQuickPotion(x,y)>=0||
            (game.PlayerHud().LowHealth()&&Inside(LowHealthRect(),x,y))||
            (compass.w>0&&Inside(compass,x,y))||(tracker.w>0&&Inside(tracker,x,y))||HitDirectRoute(x,y)||
            (questTravel&&Inside(QuestTravelStopRect(),x,y))||journalOpen||characterOpen||Inside(CharacterButtonRect(),x,y)||skillsOpen||Inside(SkillsButtonRect(),x,y)||MobileUiHit(x,y)||WorldActionModal()||ItemOverlay()||NpcModal()||Inside(LootButtonRect(),x,y)||Inside(InventoryButtonRect(),x,y)||(game.PlayerHud().ready&&Inside(WorldStatusRect(),x,y))||Inside(SettingsButtonRect(),x,y)||(TargetBoardVisible()&&Inside(TargetRect(),x,y));
    }
    void SyncTargetView() {
        if(targetRevision==game.Target().revision&&targetMetadataRevision==game.ActorStats().updated)return;
        targetRevision=game.Target().revision;targetMetadataRevision=game.ActorStats().updated;
        if(!game.Target().hpKnown){
            targetHealthTrail={};
            swingWithoutContact.reset();
        }
        targetName.clear();targetLevel=0;
        if(const auto* actor=SelectedActor()){
            const auto label=targetLabels.find(actor->race);
            targetName=actor->name;if(m2::net::IsPlayerActor(*actor))targetLevel=actor->level;
            else if(label!=targetLabels.end()){if(targetName.empty())targetName=label->second.name;targetLevel=label->second.level;}
        }
        WorldReport();Report();
    }
    bool TargetTap(float screenX,float screenY) {
        if(width<=0||height<=0)return false;
        const auto id=m2::world::PickActor(terrainView.WorldToClip(),pickCandidates,screenX/width,screenY/height,width,height,12*scale);
        if(!id)return false;
        targetBoardArenaUpdate=game.World().arenaUpdates;
        CancelQuestTravel();
        if(id==game.Target().requestedVid&&SelectedActor()&&SelectedActor()->type==1){TalkToNpc();return true;}
        CancelLootApproach();CancelCombat();CancelNpcApproach();
        if(game.SendTarget(id)){++targetPickSuccesses;StopMovement();SyncTargetView();}
        return true;
    }
    void ClearTarget() {CancelLootApproach();CancelCombat();CancelNpcApproach();game.SendTarget(0);targetClosePressed=false;SyncTargetView();}
    void FindTargetTest() {
        Rect next{};std::string kind="none";
        if(qaTerrainControls&&width>0&&height>0&&scale>0){
            for(const auto& candidate:pickCandidates){
                m2::world::ActorScreenBounds bounds;if(!m2::world::ProjectActorBounds(terrainView.WorldToClip(),candidate,bounds))continue;
                const float sx=(bounds.left+bounds.right)/2,sy=(bounds.top+bounds.bottom)/2;
                const float px=sx*width,py=sy*height;
                if(WorldUiHit((px-originX)/scale,(py-originY)/scale)||sx<.03f||sx>.97f||sy<.08f||sy>.90f||
                   m2::world::PickActor(terrainView.WorldToClip(),pickCandidates,sx,sy,width,height,12*scale)!=candidate.id)continue;
                const auto found=game.Actors().find(candidate.id);if(found==game.Actors().end())continue;
                // ADB dispatch is asynchronous. A moving actor can leave the hit area
                // before the tap arrives, turning selection into a ground movement.
                const bool enemy=m2::net::IsCombatTargetType(found->second.type);
                if(enemy){
                    const auto pose=game.SampleActor(found->second);
                    if(pose.moving||pose.dead)continue;
                }
                const bool player=m2::net::IsPlayerActor(found->second);
                if(player&&game.SampleActor(found->second).moving)continue;
                next={px-4,py-4,8,8};kind=player?"player":enemy?"enemy":"npc";break;
            }
        }
        if(std::abs(next.x-worldTargetTest.x)>1||std::abs(next.y-worldTargetTest.y)>1||next.w!=worldTargetTest.w||kind!=targetProbeKind){worldTargetTest=next;targetProbeKind=kind;Report();}
    }
    std::uint64_t ActorFrameChanges()const {
        std::uint64_t changes=0;for(const auto& model:actorView.Stats().clips)for(const auto& clip:model.second)changes+=clip.second.frameChanges;return changes;
    }
    void BeginActorFrame(){
        remotePlayersVisible=remoteActorPasses=0;
        remoteAuraRings=remoteSupportMask=remoteAuraBatches=0;
        actorView.BeginFrame();
        remoteGearView.BeginFrame();
        groundView.BeginFrame();
        visiblePlayers.clear();
        frameActors.clear();
        frameDarkSummonRaces={};
        frameActorRenders.clear();
        if(game.GetState()!=m2::net::GameState::World||!terrainScene.Ready())return;
        const auto& actors=game.Actors();
        frameActors.reserve(actors.size());
        // Demand here comes from world state. A camera turn alone should not cancel decoding.
        bool actorWanted=!actorDecodeJob||actorDecodeJob->cancelled->load(std::memory_order_relaxed);
        bool playerWanted=!remotePlayerJob||remotePlayerJob->cancelled->load(std::memory_order_relaxed);
        bool equipmentWanted=!remoteEquipmentJob||remoteEquipmentJob->cancelled->load(std::memory_order_relaxed);
        for(const auto& entry:actors){
            const auto& actor=entry.second;
            frameActors.push_back({&actor,{},false,{},{}});
            if(m2::net::IsDarkSummonRace(actor.race))frameDarkSummonRaces[actor.race-m2::net::DarkSummonMaleRace]=true;
            if(!actorWanted&&(m2::net::IsSelectableActorType(actor.type)||m2::net::VisibleHorse(actor))){
                const auto horse=m2::net::VisibleHorse(actor);
                const auto race=actorRaces.find(horse?horse:actor.race);
                actorWanted=race!=actorRaces.end()&&race->second==actorDecodeJob->key;
            }
            if((!playerWanted||!equipmentWanted)&&m2::net::IsPlayerActor(actor)&&!actor.dead){
                if(!playerWanted)playerWanted=actor.race==remotePlayerJob->race;
                if(!equipmentWanted)equipmentWanted=WantsRemoteEquipment(actor);
            }
        }
        if(!actorWanted&&actorDecodeJob->key!=MountedKey())CancelUnneededPreparation(ModelUpload::Actor,*actorDecodeJob->cancelled);
        if(!playerWanted)CancelUnneededPreparation(ModelUpload::Player,*remotePlayerJob->cancelled);
        if(!equipmentWanted)CancelUnneededPreparation(ModelUpload::Equipment,*remoteEquipmentJob->cancelled);
    }
    const FrameActor* FindFrameActor(std::uint32_t vid)const{
        const auto found=std::lower_bound(frameActors.begin(),frameActors.end(),vid,
            [](const auto& item,std::uint32_t id){return item.actor->vid<id;});
        return found!=frameActors.end()&&found->actor->vid==vid?&*found:nullptr;
    }
    const FrameActor::Placement& ActorFramePlacement(FrameActor& item){
        if(!item.placement){
            const auto pose=m2::net::GameClient::SampleActorAt(*item.actor,frameActorTime);
            const auto& terrain=terrainScene.Center();
            const float x=pose.x-terrain.baseX,y=pose.y-terrain.baseY;
            item.placement=FrameActor::Placement{pose,x,y,std::hypot(x-localPosition.x,y-localPosition.y)};
        }
        return *item.placement;
    }
    const std::optional<float>& ActorFrameGround(FrameActor& item){
        if(!item.heightChecked){
            const auto& placement=ActorFramePlacement(item);
            float ground=0;
            if(WorldHeight(placement.x,placement.y,ground))item.ground=ground;
            item.heightChecked=true;
        }
        return item.ground;
    }
    void PrioritizeSelectedActor(ActorDecodeJob& job,std::chrono::steady_clock::time_point now){
        const auto selected=game.Target().requestedVid;
        if(job.observedTarget==selected||job.cancelled->load(std::memory_order_relaxed))return;
        job.observedTarget=selected;
        const auto* actor=SelectedActor();
        if(!actor||!m2::net::IsSelectableActorType(actor->type))return;
        const auto race=actorRaces.find(actor->race);
        if(race==actorRaces.end())return;
        const auto& key=race->second;
        if(key==job.key||actorView.HasModel(key)||unavailableActorModels.count(key))return;
        const auto retry=actorModelRetries.find(key);
        if(retry!=actorModelRetries.end()&&now<retry->second)return;
        const auto placement=std::find_if(frameActors.begin(),frameActors.end(),
                                          [actor](const auto& item){return item.actor==actor;});
        if(placement==frameActors.end()||ActorFramePlacement(*placement).distance>5500||!ActorFrameGround(*placement))return;
        job.cancelled->store(true,std::memory_order_relaxed);
        ++actorDecodePreemptions;
    }
    void FailActorLoad(const std::string& key,const std::string& failure,bool retryable,
                       std::chrono::steady_clock::time_point now){
        actorError=key+": "+(failure.empty()?"No se pudo cargar el modelo.":failure);
        if(retryable)actorModelRetries[key]=now+std::chrono::seconds(2);
        else{
            unavailableActorModels.insert(key);
            actorModelRetries.erase(key);
        }
    }
    void UpdateActorResidency(){
        if(!streamActorModels||game.GetState()!=m2::net::GameState::World||!terrainScene.Ready())return;
        if(pendingActorUpload&&DeferModelUpload(ModelUpload::Actor))return;
        const auto now=std::chrono::steady_clock::now();
        if(actorDecodeJob){
            if(actorDecodeJob->result.wait_for(std::chrono::seconds(0))!=std::future_status::ready){
                PrioritizeSelectedActor(*actorDecodeJob,now);
                return;
            }
            if(actorDecodeJob->cancelled->load(std::memory_order_relaxed))actorDecodeJob.reset();
            else if(DeferModelUpload(ModelUpload::Actor))return;
        }
        std::vector<m2::model::ActorModelRequest> requests;
        std::map<std::string_view,std::size_t> requestIndices;
        const auto mount=actorAssets.find(MountedKey());
        if(mount!=actorAssets.end()&&!unavailableActorModels.count(mount->first)){
            const auto retry=actorModelRetries.find(mount->first);
            if(retry==actorModelRetries.end()||now>=retry->second){
                requestIndices.emplace(mount->first,requests.size());
                requests.push_back({mount->first,-2.f,mount->second.gpuBytes});
            }
        }
        const auto local=ActorPosition();
        const auto selectedVid=game.Target().requestedVid;
        const std::string* selectedModel=nullptr;
        for(auto& item:frameActors){
            const auto& actor=*item.actor;
            const auto vid=actor.vid;
            const auto horse=m2::net::VisibleHorse(actor);
            const auto race=actorRaces.find(horse?horse:actor.race);
            if(race==actorRaces.end()||(!horse&&!m2::net::IsSelectableActorType(actor.type)))continue;
            const auto& key=race->second;
            if(unavailableActorModels.count(key))continue;
            const auto retry=actorModelRetries.find(key);
            if(retry!=actorModelRetries.end()&&now<retry->second)continue;
            const auto& [pose,x,y,distance]=ActorFramePlacement(item);
            if(distance>5500)continue;
            const auto& ground=ActorFrameGround(item);
            if(!ground)continue;
            const auto& asset=actorAssets.at(key);
            float priority=-1.f;
            if(vid!=selectedVid){
                const m2::world::ActorPickCandidate bounds{vid,{x,-y,*ground},asset.minimum,asset.maximum,pose.rotation,true};
                const bool visible=m2::world::ActorIntersectsFrustum(terrainView.WorldToClip(),bounds);
                if(!visible&&(actor.dead||!m2::world::DynamicShadowCaster(local,{x,-y,*ground},dynamicShadow.Pass().config.radius)))
                    continue;
                priority=distance*(actorVisibleLast.count(vid)?.9f:1.f)+(visible?0.f:5500.f);
            }else selectedModel=&key;
            const auto [entry,inserted]=requestIndices.try_emplace(std::string_view(key),requests.size());
            if(inserted)requests.push_back({key,priority,asset.gpuBytes});
            else requests[entry->second].priority=std::min(requests[entry->second].priority,priority);
        }
        const auto plan=m2::model::PlanActorModels(std::move(requests),ActorView::DefaultGpuBudget,ActorView::MaxResidentModels);
        for(const auto& key:plan)actorView.MarkNeeded(key);
        if(pendingActorUpload){
            const auto& key=pendingActorUpload->Key();
            const bool selectedFirst=selectedModel&&!plan.empty()&&plan.front()==*selectedModel&&
                                     key!=*selectedModel&&!actorView.HasModel(*selectedModel);
            if(selectedFirst||std::find(plan.begin(),plan.end(),key)==plan.end()){
                ++actorUploadDiscarded;
                pendingActorUpload.reset();
                return;
            }
            std::string failure;
            const auto progress=StepStreamedModel(ModelUpload::Actor,actorView,*pendingActorUpload,failure);
            if(progress==ActorView::UploadProgress::Pending)return;
            if(progress==ActorView::UploadProgress::Failed)FailActorLoad(key,failure,false,now);
            else actorModelRetries.erase(key);
            pendingActorUpload.reset();
            return;
        }
        if(actorDecodeJob){
            auto job=std::move(*actorDecodeJob);
            actorDecodeJob.reset();
            try{
                auto decoded=job.result.get(); // The zero-duration poll above already completed.
                actorDecodeTotalUs+=decoded.elapsedUs;
                if(std::find(plan.begin(),plan.end(),job.key)==plan.end()||actorView.HasModel(job.key)){
                    ++actorDecodeDiscarded;
                    return;
                }
                const std::set<std::string> keep(plan.begin(),plan.end());
                for(auto& [key,record]:decoded.records)records.insert_or_assign(key,std::move(record));
                bool retryable=false;
                if(decoded.ready&&decoded.model.TransferBytes()>StreamedTransferBytesPerTurn){
                    pendingActorUpload=BeginStreamedModel(ModelUpload::Actor,actorView,job.key,
                        std::move(decoded.model),decoded.failure,keep,&retryable);
                    if(pendingActorUpload)++actorUploadSlicedModels;
                    else FailActorLoad(job.key,decoded.failure,retryable,now);
                    return;
                }
                const bool uploaded=decoded.ready&&UploadStreamedModel(ModelUpload::Actor,actorView,job.key,
                    std::move(decoded.model),decoded.failure,keep,&retryable);
                if(!uploaded)FailActorLoad(job.key,decoded.failure,retryable,now);
                else actorModelRetries.erase(job.key);
            }catch(const std::exception& cause){
                FailActorLoad(job.key,cause.what(),true,now);
            }
            return;
        }

        const auto next=std::find_if(plan.begin(),plan.end(),[this](const auto& key){return !actorView.HasModel(key);});
        if(next==plan.end())return;
        RequestModelPreparation(ModelUpload::Actor,[this,key=*next,now]{
            std::string failure;
            if(!StartActorDecode(key,failure))FailActorLoad(key,failure,true,now);
        });
    }
    bool StartActorDecode(const std::string& key,std::string& failure){
        try{
            ActorDecodeJob job;
            job.key=key;
            job.observedTarget=game.Target().requestedVid;
            job.cancelled=std::make_shared<std::atomic_bool>(false);
            // Each worker owns its AAsset handles and diagnostic records.
            // PackReader permits concurrent reads. Init and Term join before reopening or closing packs.
            job.result=std::async(std::launch::async,
                [manager=activity?activity->assetManager:nullptr,asset=actorAssets.at(key),cancelled=job.cancelled,
                 npc=&npcPack,monster=&monsterPack]{
                    ActorDecodeResult decoded;
                    const auto started=std::chrono::steady_clock::now();
                    ActorView::Clips clips;
                    if(ReadActorClips(manager,asset,clips,decoded.failure,cancelled.get())&&
                       !cancelled->load(std::memory_order_relaxed)){
                        const auto reader=ActorTextures(manager,*npc,*monster,decoded.records,cancelled.get());
                        decoded.ready=ActorView::PrepareModel(std::move(clips),reader,decoded.model,decoded.failure,asset.gpuBytes,*cancelled);
                    }
                    decoded.elapsedUs=std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now()-started).count();
                    return decoded;
                });
            actorDecodeJob.emplace(std::move(job));
            ++actorDecodeJobs;
            return true;
        }catch(const std::exception& cause){
            failure=cause.what();
            return false;
        }
    }
#include "RemoteEquipment.inc"
#include "RemotePlayers.inc"
    struct ActorCandidate {FrameActor* item;float priority;m2::world::ActorPickCandidate bounds;ActorVisual visual;};
    std::vector<ActorCandidate> actorCandidates;
    void DrawActors(const m2fxgl::State& entry) {
        actorsVisible=npcsVisible=enemiesVisible=actorsUnsupported=actorsCulled=0;
        PruneDarkSummonCasts();
        actorFrustumCulls=actorBudgetCulls=0;enemyAttackingVisible=enemyHurtVisible=enemyDeadVisible=0;actorPlacements.clear();pickCandidates.clear();
        for(auto it=actorClocks.begin();it!=actorClocks.end();)if(!game.Actors().count(it->first))it=actorClocks.erase(it);else ++it;
        auto& candidates=actorCandidates;
        candidates.clear();
        for(auto& item:frameActors){
            const auto& actor=*item.actor;
            auto visual=FindActorVisual(actor);
            if(!visual.asset){++actorsUnsupported;continue;}
            const auto& [pose,x,y,distance]=ActorFramePlacement(item);
            if(distance>5500){++actorsCulled;continue;}
            const auto& ground=ActorFrameGround(item);
            if(!ground){++actorsCulled;continue;}
            const auto& asset=*visual.asset;
            m2::world::ActorPickCandidate bounds{actor.vid,{x,-y,*ground},asset.minimum,asset.maximum,pose.rotation,true};
            if(const auto mount=m2::net::VisibleHorse(actor)){
                const auto key=actorRaces.find(mount);
                if(key!=actorRaces.end()&&actorView.HasModel(key->second)){
                    const auto& horse=actorAssets.at(key->second);
                    for(unsigned axis=0;axis<3;++axis){
                        bounds.minimum[axis]=std::min(bounds.minimum[axis],horse.minimum[axis]);
                        bounds.maximum[axis]=std::max(bounds.maximum[axis],horse.maximum[axis]);
                    }
                    bounds.maximum[2]=std::max(bounds.maximum[2],horse.maximum[2]+asset.maximum[2]*.5f);
                }
            }
            for(auto& axis:bounds.minimum)axis*=actor.renderScale;
            for(auto& axis:bounds.maximum)axis*=actor.renderScale;
            if(!m2::world::ActorIntersectsFrustum(terrainView.WorldToClip(),bounds)){++actorsCulled;++actorFrustumCulls;continue;}
            const float priority=game.Target().requestedVid==actor.vid?-1.f:distance*(actorVisibleLast.count(actor.vid)?.9f:1.f);
            candidates.push_back({&item,priority,bounds,std::move(visual)});
        }
        std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){return a.priority==b.priority?a.item->actor->vid<b.item->actor->vid:a.priority<b.priority;});
        std::set<std::uint32_t> visible;
        // Consecutive ordinary actors share the same depth and texture state.
        std::optional<CharacterView::DrawPass> actorPass;
        for(const auto& candidate:candidates){
            if(actorsVisible>=96){++actorsCulled;++actorBudgetCulls;continue;}
            const auto& actor=*candidate.item->actor;
            const auto& visual=candidate.visual;
            const auto& key=visual.key;
            if(!visual.view->HasModel(key)){++actorsCulled;++actorBudgetCulls;continue;}
            const auto& [motion,body,weapon,animation,mountKey,mountPose]=ResolveActorFrame(*candidate.item,visual);
            if(!animation)continue;
            const auto& clip=motion.clip;
            const double elapsed=motion.elapsed;
            const float x=candidate.item->placement->x,y=candidate.item->placement->y;
            const auto tint=ActorTint(x,y);
            {
                if(!actorPass){actorPass.emplace(width,height,&entry);++remoteActorPasses;}
                auto& pass=*actorPass;
                const bool mounted=mountPose&&actorView.DrawPrepared(mountKey,*mountPose,terrainView.WorldToClip(),
                    body.position,body.heading,width,height,tint,nullptr,&pass);
                if(!visual.view->DrawPrepared(key,*animation,terrainView.WorldToClip(),body.position,body.heading,
                                              width,height,tint,body.tilt?&*body.tilt:nullptr,&pass))continue;
                CountActorTint(tint);
                if(mounted){++remoteRiderDraws;++horseDraws;remoteHorseRace=actor.mountVnum;
                    if(clip.rfind("attack_ride_",0)==0&&actor.basicSwing.step>=1&&actor.basicSwing.step<=3)
                        remoteRideMask|=1u<<(actor.basicSwing.step-1);}
                if(actor.race>=36001&&actor.race<=36005){lastPetRace=actor.race;++petDraws;}
                if(actor.race>=20101&&actor.race<=20109)++horseDraws;
                for(std::size_t hand=0;hand<weapon.count;++hand)
                    if(remoteGearView.DrawAttached(weapon.key,terrainView.WorldToClip(),body.position,body.heading,
                                                weapon.hands[hand],width,height,tint,&pass)&&mounted)++remoteMountedGearDraws;
            }
            const bool player=m2::net::IsPlayerActor(actor);
            if(player)visiblePlayers.push_back(candidate.item);
            // Keep idle players and locomotion in the geometry pass. Effects
            // that outlive their cast still need their draw and expiry logic.
            const auto needsEffects=[&]{
                using namespace m2::net;
                if(ActorHasAffect(actor,DispelAffectFlag))return true;
                if(!player||actor.race%4==0)return false;
                if(clip!="idle"&&clip!="walk"&&clip!="run")return true;
                if(actor.classProjectile.skill==FlyingTalismanSkillId&&
                   std::uint32_t(frameActorTime-actor.classProjectile.startedMs)<=1750u)return true;
                return actor.buffCast.skill==FlameSpiritSkillId||ActorHasAffect(actor,FearAffectFlag)||
                    remoteFear.count(actor.vid)||remoteAmbushEffects.count(actor.vid)||
                    remoteFlameSpirits.count(actor.vid)||remoteDarkProtection.count(actor.vid)||
                    remoteDarkSummonCasts.count(actor.vid);
            };
            if(needsEffects()){
                actorPass.reset();
                {
                    m2fxgl::EffectPass preparation(&entry);
                    if(clip=="maryeong"){
                        DrawRemoteDarkStrikePrep(actor,elapsed,body);
                        DrawRemoteSpiritStrikePrep(actor,elapsed,body);
                    }
                    if(clip=="geomhwan")DrawRemoteDarkOrbPrep(actor,elapsed,body);
                    if(clip=="pabeop")DrawRemoteDispelPrep(actor,elapsed,body);
                    DrawRemoteFlyingTalismanPrep(actor);
                    if(clip=="shoot"){
                        DrawRemoteLightningShotPrep(actor,elapsed,body);
                        if(actor.classProjectile.skill==m2::net::LightningClawSkillId)
                            DrawLightningClawPrep(actor.race,actor.classProjectile.grade,elapsed,body);
                    }
                }
                if(clip=="hwajo")DrawRemoteFireArrowPrep(actor,elapsed,body);
                DrawRemoteAmbushEffects(actor,motion,body);
                if(clip=="hwayeom")DrawRemoteFlameStrikeEffects(actor,elapsed,body);
                TrackRemoteDragonSwirl(actor,body,clip);
                DrawRemoteFlameSpiritSummon(actor,body,clip,elapsed);
                DrawRemoteFlameSpirit(actor,body);
                DrawRemoteDarkProtection(actor,body);
                DrawRemoteDarkSummonCast(actor,body,clip);
                DrawRemoteFear(actor,body,clip);
                DrawRemoteDispelAura(actor,motion,body);
            }
            visible.insert(actor.vid);auto bounds=candidate.bounds;bounds.enabled=!actor.dead;
            if(!actor.dead)pickCandidates.push_back(bounds);
            float sx=0,sy=0;
            const float ground=*candidate.item->ground;
            if(qaTerrainControls&&actorPlacements.size()<16&&m2::world::ProjectTerrain(terrainView.WorldToClip(),x,-y,ground+80,sx,sy))actorPlacements.push_back({key,x,y,ground,sx,sy});
            ++actorsVisible;if(actor.type==1){++npcsVisible;++npcDraws;}else if(m2::net::IsCombatTargetType(actor.type)){++enemiesVisible;++enemyDraws;}
            if(clip=="idle")++actorIdleDraws;else if(clip=="walk")++actorWalkDraws;else if(clip=="run")++actorRunDraws;
            if(m2::net::IsCombatTargetType(actor.type)){if(clip=="walk")++enemyWalkDraws;else if(clip=="run")++enemyRunDraws;
                else if(clip=="attack"||clip=="attack2"||clip=="attack3"){++enemyAttackDraws;++enemyAttackingVisible;}else if(clip=="damage"){++enemyDamageDraws;++enemyHurtVisible;}else if(clip=="dead"){++enemyDeadDraws;++enemyDeadVisible;}}
        }
        remotePlayersVisible=static_cast<unsigned>(visiblePlayers.size());
        candidates.clear();
        actorVisibleLast=std::move(visible);
    }
    std::int32_t GlobalX()const{return terrainScene.Center().baseX+std::int32_t(std::lround(localPosition.x));}
    std::int32_t GlobalY()const{return terrainScene.Center().baseY+std::int32_t(std::lround(localPosition.y));}
    bool WorldHeight(float x,float y,float& z)const {
        if(!terrainScene.Height(x,y,z))return false;
        worldCollision.Height(x,-y,z);return true;
    }
    bool WorldRayBlocked(const m2::world::CollisionVec& from,const m2::world::CollisionVec& to)const {
        m2::world::CollisionHit hit;
        return worldCollision.Sweep(from,to,0,hit)||treeCollision.Sweep(from,to,0,hit);
    }
    bool CombatTargetLineBlocked(float x,float y,float ground)const {
        constexpr float torsoHeight=100.f;
        const m2::world::CollisionVec from{localPosition.x,-localPosition.y,localHeight+torsoHeight};
        const m2::world::CollisionVec to{x,-y,ground+torsoHeight};
        return WorldRayBlocked(from,to);
    }
    bool CollisionStepFree(m2::world::TerrainPoint from,m2::world::TerrainPoint to,unsigned* wall=nullptr)const {
        float a=0,b=0;if(!WorldHeight(from.x,from.y,a)||!WorldHeight(to.x,to.y,b))return false;
        m2::world::CollisionHit hit;
        if(worldCollision.Sweep({from.x,-from.y,a+100},{to.x,-to.y,b+100},40,hit)){
            if(wall)*wall=hit.property;
            return false;
        }
        return !treeCollision.Sweep({from.x,-from.y,a+100},{to.x,-to.y,b+100},40,hit);
    }
    bool WorldPath(m2::world::TerrainPoint from,m2::world::TerrainPoint to,std::vector<m2::world::TerrainPoint>& out,std::string& error)const {
        return terrainScene.Path(from,to,out,error,[this](auto a,auto b){return CollisionStepFree(a,b);});
    }
    std::array<float,3> ActorPosition()const{return {localPosition.x,-localPosition.y,localHeight};}
    void StopMovement(bool arrived=false) {
        EndWalkMarker(arrived);
        if(moving){game.SendStop(GlobalX(),GlobalY(),heading);if(arrived){++movementArrivals;worldWalkTest={};worldSeamTest={};seamSearchAttempted=walkSearchAttempted=false;}}
        moving=false;route.clear();routeIndex=0;SelectBowRootGait(m2::model::RootGait::Idle,std::chrono::steady_clock::now());if(!deathPose&&!game.SkillCastMs())ApplyLocalLocomotion();
    }
    bool StartRoute(m2::world::TerrainPoint destination,bool markGroundDestination=false) {
        if(page!=4||skillsOpen||game.Skills().pending||game.SkillCastMs()||game.GetState()!=m2::net::GameState::World||!characterView.Ready()||!movementCellValid||game.Combat().dead||game.Combat().stunned||game.World().points[5]<=0||game.GroundItems().pending||game.Revival().pending)return false;
        std::vector<m2::world::TerrainPoint> next;std::string failure;
        if(!WorldPath(localPosition,destination,next,failure)){movementMessage=failure;WorldReport();return false;}
        if(std::hypot(destination.x-localPosition.x,destination.y-localPosition.y)<5){StopMovement();return true;}
        if(!(game.Movement().hasWalkingRequest&&game.Movement().walkingRequested==!runMode) && !game.SetWalking(!runMode)){
            movementMessage="Esperando al servidor para mover";return false;
        }
        // Snapshot the position already reached, as the original PC client does.
        // No waypoint or predicted destination is sent ahead of the actor.
        route=std::move(next);routeIndex=0;lastTarget=destination;moving=true;movementMessage.clear();worldWalkTest={};worldSeamTest={};seamSearchAttempted=walkSearchAttempted=false;
        EndWalkMarker(false);
        if(markGroundDestination){TrackDirectRoute();StartWalkMarker(route.back());}
        const auto now=std::chrono::steady_clock::now();lastMovement=now;
        SelectBowRootGait(runMode?m2::model::RootGait::Run:m2::model::RootGait::Walk,now);
        ApplyLocalLocomotion();
        if(game.SendMove(GlobalX(),GlobalY(),heading))lastMovePacket=now;
        WorldReport();return true;
    }
    void ToggleRun() {
        if(game.GetState()!=m2::net::GameState::World||strike.Active()||bowAttack.Active())return;
        const bool next=!runMode;if(!game.SetWalking(!next))return;runMode=next;
        if(moving){SelectBowRootGait(runMode?m2::model::RootGait::Run:m2::model::RootGait::Walk,std::chrono::steady_clock::now());ApplyLocalLocomotion();}
        WorldReport();Report();
    }
    void UpdateMovement() {
        const auto now=std::chrono::steady_clock::now();
        if(page!=4||terrainRecoveryPending||!terrainView.Ready()||!characterView.Ready()){lastMovement=now;return;}
        const float elapsed=lastMovement.time_since_epoch().count()?std::max(0.f,std::chrono::duration<float>(now-lastMovement).count()):0.f;
        const float delta=std::min(elapsed,.1f);
        lastMovement=now;
        const auto clockUs=std::chrono::duration_cast<std::chrono::microseconds>(now-modelStarted).count();
        visualSeconds=visualClock.Step(clockUs)*1e-6;
        camera.Update(visualClock.DeltaUs()?float(visualClock.DeltaUs())*1e-6f:delta);
        const auto& world=game.World();
        if(world.positionUpdates!=seenPositionUpdates){
            seenPositionUpdates=world.positionUpdates;
            if(strike.Active()||bowAttack.Active())CancelCombat();
            // Received corrections have priority over local prediction.
            const float x=float(world.x-terrainScene.Center().baseX);
            const float y=float(world.y-terrainScene.Center().baseY);float z=0;
            if(std::hypot(x-localPosition.x,y-localPosition.y)>3){
                worldWalkTest={};worldSeamTest={};
                if(EnsureScene(world.x,world.y) && WorldHeight(x,y,z)){
                    localPosition={x,y};localHeight=z;StopMovement();movementMessage="Posición ajustada por el servidor";
                }else{
                    // A teleport to another map needs resources from a new
                    // session; never overwrite it with a stale local position.
                    moving=false;route.clear();routeIndex=0;movementCellValid=false;EndWalkMarker(false);
                    characterView.SetAnimation("idle",modelSeconds);movementMessage="Cambio de mapa: vuelve a entrar";
                }
            }
        }
        if(game.GetState()!=m2::net::GameState::World){StopMovement();return;}
        if((game.Combat().dead||game.Combat().stunned||world.points[5]<=0)&&moving)StopMovement();
        if(UpdateManualMovement(delta,now))return;
        UpdateTargetApproach(now);
        const float speedFactor=std::clamp(world.points[19]/100.f,0.f,3.f);
        // Timed impact packets use real elapsed time, including slow frames.
        if(bowAttack.Active())modelSeconds=bowModelStarted+std::max(0.,std::chrono::duration<double>(now-bowWallStarted).count())*bowSpeed;
        // A touch can start a strike between updates. Exclude time before that touch.
        else if(strike.Active())modelSeconds=StrikeModelTime(now);
        else if(skillAnimating&&(classSkillMotionEnds||skillAnimation=="daejin"||skillAnimation=="geompung"))modelSeconds+=elapsed;
        else modelSeconds+=delta*(moving?speedFactor:1.f);
        if(!moving)return;
        float remaining=LocalMovementDistance(delta,speedFactor);
        while(remaining>0 && routeIndex<route.size()){
            const auto destination=route[routeIndex];const float dx=destination.x-localPosition.x,dy=destination.y-localPosition.y;
            const float distance=std::hypot(dx,dy);
            if(distance<.01f){++routeIndex;continue;}
            heading=std::atan2(dx,dy)*180.f/3.141592654f;if(heading<0)heading+=360;
            const float step=std::min(distance,remaining);const m2::world::TerrainPoint next{localPosition.x+dx*step/distance,localPosition.y+dy*step/distance};
            float z=0;
            const auto& center=terrainScene.Center();
            if(!EnsureScene(center.baseX+std::int32_t(std::lround(next.x)),center.baseY+std::int32_t(std::lround(next.y)))||
               !WorldHeight(next.x,next.y,z)){movementMessage="No se pudo cargar el siguiente terreno";StopMovement();return;}
            if(!CollisionStepFree(localPosition,next)){++collisionBlocks;movementMessage="El camino está bloqueado por una estructura";StopMovement();return;}
            localPosition=next;localHeight=z;predictedDistance+=step;remaining-=step;
            if(step>=distance)++routeIndex;
        }
        if(now-lastMovePacket>=std::chrono::milliseconds(125) && game.SendMove(GlobalX(),GlobalY(),heading))lastMovePacket=now;
        if(routeIndex>=route.size()){
            if(targetApproach.vid)UpdateTargetApproach(now);
            else StopMovement(true);
        }
    }
    void FindWalkTest() {
        if(!qaTerrainControls||moving||!movementCellValid||walkSearchAttempted||worldWalkTest.w>0||width<=0||height<=0||scale<=0)return;
        walkSearchAttempted=true;
        constexpr float directions[][2]={{1,0},{0,1},{-1,0},{0,-1},{.7071f,.7071f},{-.7071f,.7071f},{.7071f,-.7071f},{-.7071f,-.7071f}};
        for(const auto& direction:directions){
            const m2::world::TerrainPoint target{localPosition.x+350*direction[0],localPosition.y+350*direction[1]};
            std::vector<m2::world::TerrainPoint> path;std::string failure;float z=0,sx=0,sy=0;
            if(!WorldHeight(target.x,target.y,z)||
               !m2::world::ProjectTerrain(terrainView.WorldToClip(),target.x,-target.y,z,sx,sy))continue;
            const float px=sx*width,py=sy*height,lx=(px-originX)/scale,ly=(py-originY)/scale;
            if(sx<.08f||sx>.92f||sy<.15f||sy>.85f||WorldUiHit(lx,ly)||
               m2::world::PickActor(terrainView.WorldToClip(),pickCandidates,sx,sy,width,height,12*scale))continue;
            m2::world::TerrainPoint visible;
            if(!WorldPath(localPosition,target,path,failure)||path.size()>10||
               !terrainScene.Pick(terrainView.WorldToClip(),sx,sy,visible)||std::hypot(visible.x-target.x,visible.y-target.y)>8)continue;
            worldWalkTest={px-8,py-8,16,16};Report();return;
        }
    }
    void GroundTap(float x,float y) {
        if(width<=0||height<=0)return;
        if(TargetTap(x,y))return;
        if(!tapToMove)return;
        CancelQuestTravel();
        CancelMobileControls();
        m2::world::TerrainPoint destination;
        if(terrainScene.Pick(terrainView.WorldToClip(),x/width,y/height,destination)){ClearTarget();StartRoute(destination,true);}
    }
    void FindSeamTest() {
        if(!qaTerrainControls||moving||!movementCellValid||seamSearchAttempted||worldSeamTest.w>0||width<=0||height<=0||scale<=0||!terrainScene.Ready())return;
        seamSearchAttempted=true;
        const unsigned cellX=unsigned(localPosition.x/25600),cellY=unsigned(localPosition.y/25600);
        // The QA point is a genuine ground tap beyond a nearby cell edge.
        // It never moves the actor automatically or changes server coordinates.
        for(unsigned axis=0;axis<2;++axis)for(int direction:{1,-1})for(int offset:{0,100,-100,200,-200,400,-400}){
            auto target=localPosition;
            const float edge=float((axis?cellY:cellX)+(direction>0?1:0))*25600;
            if(axis){target.y=edge+direction*250;target.x+=offset;}else{target.x=edge+direction*250;target.y+=offset;}
            if(std::hypot(target.x-localPosition.x,target.y-localPosition.y)>2400)continue;
            std::vector<m2::world::TerrainPoint> path;std::string failure;float z=0,sx=0,sy=0;
            if(!WorldHeight(target.x,target.y,z)||
               !m2::world::ProjectTerrain(terrainView.WorldToClip(),target.x,-target.y,z,sx,sy))continue;
            const float px=sx*width,py=sy*height,lx=(px-originX)/scale,ly=(py-originY)/scale;
            if(sx<.04f||sx>.96f||sy<.12f||sy>.85f||WorldUiHit(lx,ly)||
               m2::world::PickActor(terrainView.WorldToClip(),pickCandidates,sx,sy,width,height,12*scale))continue;
            m2::world::TerrainPoint visible;
            if(!WorldPath(localPosition,target,path,failure)||path.size()>45||
               !terrainScene.Pick(terrainView.WorldToClip(),sx,sy,visible)||std::hypot(visible.x-target.x,visible.y-target.y)>8)continue;
            worldSeamTest={px-8,py-8,16,16};Report();return;
        }
    }
    struct TerrainPacks {
        AAssetManager* manager;
        std::array<const PackReader*,7> original;
    };
    TerrainPacks MapPacks()const{return {activity?activity->assetManager:nullptr,
        {&root,&outdoorA,&outdoorB,&outdoorC,&outdoorA3,&outdoorB3,&outdoorC3}};}
    static bool CityMap(const std::string& map){
        return map=="metin2_map_a1"||map=="metin2_map_a3"||map=="metin2_map_b1"||
               map=="metin2_map_b3"||map=="metin2_map_c1"||map=="metin2_map_c3";
    }
    static std::string MapCatalog(const std::string& map,const std::string& group){
        return CityMap(map)?group+"/manifest.json":"regions/"+group+".json";
    }
    static m2::world::ResourceReader TerrainReader(const TerrainPacks& packs,std::map<std::string,std::string>& observed,
                                                  const std::atomic_bool* cancelled=nullptr){
        return [packs,&observed,cancelled](const std::string& pack,const std::string& entry,std::vector<std::uint8_t>& bytes,std::string& failure){
            if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
            constexpr std::array<std::string_view,7> names{
                "root.pck","OutdoorA1.pck","OutdoorB1.pck","OutdoorC1.pck","OutdoorA3.pck","OutdoorB3.pck","OutdoorC3.pck"};
            const auto found=std::find(names.begin(),names.end(),pack);
            if(pack=="regions"||(pack=="root.pck"&&entry=="atlasinfo.txt")){
                const auto path=pack=="regions"?"regions/"+entry:std::string("regions/atlas.txt");
                if(!ReadAssetBytes(packs.manager,path,bytes,failure,4*1024*1024,cancelled))return false;
            }else{
                if(found==names.end()){failure="Mapa fuera de esta fase del port";return false;}
                if(!packs.original[found-names.begin()]->Read(entry,bytes,&failure))return false;
            }
            if(cancelled&&cancelled->load(std::memory_order_relaxed))return false;
            observed[pack+":"+entry]="{\"entry\":"+Quote(entry)+",\"pack\":"+Quote(pack)+",\"resource_bytes\":"+
                std::to_string(bytes.size())+",\"resource_sha256\":"+Quote(Hash(bytes.data(),bytes.size()))+"}";
            return true;
        };
    }
    m2::world::ResourceReader TerrainReader(){return TerrainReader(MapPacks(),records);}
    enum class MapInstallProgress { Pending, Complete, Failed };
    struct TerrainEnvironment {
        std::vector<TerrainMaterial> materials;
        SkyView::Geometry sky;
        m2::assets::DecodedTexture clouds;
        m2::world::FogEnvironment fog;
        std::string materialsSha,skySha,fogSha;
    };
    static bool ReadTerrainMaterials(AAssetManager* manager,const std::string& map,TerrainEnvironment& result,
                                     std::string& failure,const std::atomic_bool* cancelled){
        std::vector<std::uint8_t> bytes;
        if(!ReadAssetBytes(manager,MapCatalog(map,"terrain-materials"),bytes,failure,1024*1024,cancelled))return false;
        rapidjson::Document d;d.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(d.HasParseError()||!d.IsObject()||!d.HasMember("format")||!d["format"].IsString()||std::string(d["format"].GetString())!="m2terrain-materials-v1"||!d.HasMember("maps")||!d["maps"].IsObject()||!d["maps"].HasMember(map.c_str())||!d["maps"][map.c_str()].IsArray()||d["maps"][map.c_str()].Empty()||d["maps"][map.c_str()].Size()>32){failure="Catálogo de materiales de terreno incompatible";return false;}
        result.materialsSha=Hash(bytes.data(),bytes.size());
        auto& materials=result.materials;
        for(const auto& row:d["maps"][map.c_str()].GetArray()){
            if(!row.IsObject()||!row.HasMember("index")||!row["index"].IsUint()||row["index"].GetUint()!=materials.size()+1||!row.HasMember("file")||!row["file"].IsString()||!row.HasMember("uv")||!row["uv"].IsArray()||row["uv"].Size()!=4){failure="Material de terreno inválido";return false;}
            const std::string name=row["file"].GetString();if(name.size()!=77||name.rfind("textures/",0)||name.substr(73)!=".dds"||!std::all_of(name.begin()+9,name.begin()+73,[](char c){return(c>='a'&&c<='f')||(c>='0'&&c<='9');})){failure="Ruta de textura del terreno inválida";return false;}
            TerrainMaterial m;for(unsigned i=0;i<4;++i){if(!row["uv"][i].IsNumber()){failure="Escala del terreno inválida";return false;}m.uv[i]=row["uv"][i].GetFloat();}
            if(!ReadAssetBytes(manager,"terrain-materials/"+name,bytes,failure,1024*1024,cancelled)||
               !m2::assets::DecodeTexture(bytes.data(),bytes.size(),m.image,failure,1024*1024,cancelled))return false;
            materials.push_back(std::move(m));
        }
        return true;
    }
    static bool ReadTerrainEnvironment(AAssetManager* manager,const std::string& map,TerrainEnvironment& result,
                                       std::string& failure,const std::atomic_bool* cancelled=nullptr){
        if(!ReadTerrainMaterials(manager,map,result,failure,cancelled))return false;
        std::vector<std::uint8_t> bytes;
        if(!ReadAssetBytes(manager,"skybox/manifest.json",bytes,failure,65536,cancelled))return false;
        result.skySha=Hash(bytes.data(),bytes.size());
        m2::world::SkyEnvironment sky;
        if(!ReadAssetBytes(manager,"skybox/"+map+".m2sky",bytes,failure,1112,cancelled)||
           !m2::world::DecodeSkyEnvironment(bytes.data(),bytes.size(),sky,failure)||
           !SkyView::PrepareGeometry(std::move(sky),result.sky,failure)||
           !ReadAssetBytes(manager,CityMap(map)?"skybox/clouds_zone01.tga":"skybox/"+map+".cloud",bytes,failure,1024*1024,cancelled)||
           !m2::assets::DecodeTexture(bytes.data(),bytes.size(),result.clouds,failure,4*1024*1024,cancelled)||
           !ReadAssetBytes(manager,"fog/manifest.json",bytes,failure,65536,cancelled))return false;
        result.fogSha=Hash(bytes.data(),bytes.size());
        if(result.sky.environment.textured){
            for(unsigned i=0;i<result.sky.faces.size();++i){
                m2::assets::DecodedTexture face;
                if(!ReadAssetBytes(manager,"skybox/"+map+".face"+std::to_string(i)+".dds",bytes,failure,524416,cancelled)||
                   !m2::assets::DecodeTexture(bytes.data(),bytes.size(),face,failure,4*1024*1024,cancelled)||
                   !result.sky.SetFace(i,face,failure))return false;
            }
        }
        return ReadAssetBytes(manager,"fog/"+map+".m2fog",bytes,failure,36,cancelled)&&
            m2::world::DecodeFogEnvironment(bytes.data(),bytes.size(),result.fog,failure);
    }
    MapInstallProgress StepTerrainEnvironment(TerrainEnvironment& result){
        const auto progress=skyView.StepLoad(result.sky,result.clouds,terrainError);
        if(progress==SkyView::LoadProgress::Pending)return MapInstallProgress::Pending;
        if(progress==SkyView::LoadProgress::Failed)return MapInstallProgress::Failed;
        const auto& map=terrainScene.Center().mapName;
        terrainMaterialsSha=std::move(result.materialsSha);
        result.sky.faces={};
        skySha=std::move(result.skySha);skyMap=map;skyStarted=std::chrono::steady_clock::now();
        fogSha=std::move(result.fogSha);fogMap=map;fogEnvironment=result.fog;
        return MapInstallProgress::Complete;
    }
    struct PreparedBuildings {
        std::vector<ObjectView::PreparedMesh> meshes;
        CharacterView::DecodedTextures images;
        std::vector<ObjectView::Placement> placements;
        m2::world::WorldCollision collision;
        std::string manifestSha,collisionSha;
        std::size_t uploaded=0;
        bool started=false;
    };
    static bool ReadBuildings(AAssetManager* manager,const std::string& map,PreparedBuildings& result,
                              std::string& failure,const std::atomic_bool* cancelled=nullptr){
        std::vector<std::uint8_t> bytes;
        if(!ReadAssetBytes(manager,MapCatalog(map,"world-objects"),bytes,failure,4*1024*1024,cancelled))return false;
        result.manifestSha=Hash(bytes.data(),bytes.size());
        rapidjson::Document catalog;
        catalog.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(catalog.HasParseError()||!catalog.IsObject()||!catalog.HasMember("format")||!catalog["format"].IsString()||
           std::string_view(catalog["format"].GetString())!="m2world-objects-v1"||
           !catalog.HasMember("maps")||!catalog["maps"].IsObject()||!catalog["maps"].HasMember(map.c_str())||
           !catalog.HasMember("models")||!catalog["models"].IsObject()){
            failure="Catálogo de edificios incompatible";
            return false;
        }
        const auto& scene=catalog["maps"][map.c_str()];
        if(!scene.IsObject()||!scene.HasMember("models")||!scene["models"].IsArray()||
           scene["models"].Size()>512){
            failure="Escena de edificios incompatible";
            return false;
        }
        if(scene["models"].Empty())return !CityMap(map);
        if(!ReadAssetBytes(manager,MapCatalog(map,"world-collision"),bytes,failure,1024*1024,cancelled))return false;
        rapidjson::Document collision;
        collision.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(collision.HasParseError()||!collision.IsObject()||!collision.HasMember("world_manifest_sha256")||
           !collision["world_manifest_sha256"].IsString()||collision["world_manifest_sha256"].GetString()!=result.manifestSha){
            failure="Colisiones de otra versión de edificios";
            return false;
        }
        result.collisionSha=Hash(bytes.data(),bytes.size());
        const auto readTexture=[manager,cancelled](const std::string& name,std::vector<std::uint8_t>& data,std::string& error){
            return ReadAssetBytes(manager,"world-objects/"+name,data,error,16*1024*1024,cancelled);
        };
        std::map<std::uint32_t,m2::world::AttributeData> attributes;
        std::size_t gpuBytes=0;
        result.meshes.reserve(scene["models"].Size());
        for(const auto& id:scene["models"].GetArray()){
            if(!id.IsUint()||!id.GetUint()||attributes.count(id.GetUint())){
                failure="Propiedad de edificio inválida o duplicada";
                return false;
            }
            const auto key=std::to_string(id.GetUint());
            const auto& models=catalog["models"];
            if(!models.HasMember(key.c_str())){failure="Falta modelo de edificio";return false;}
            const auto& row=models[key.c_str()];
            if(!row.IsObject()||!row.HasMember("blend")||!row["blend"].IsArray()||
               row["blend"].Empty()||row["blend"].Size()>128){
                failure="Material de edificio incompatible";
                return false;
            }
            std::vector<bool> blend;
            for(const auto& value:row["blend"].GetArray()){
                if(!value.IsBool()){failure="Opacidad de edificio inválida";return false;}
                blend.push_back(value.GetBool());
            }
            m2::model::ModelData mesh;
            if(!ReadAssetBytes(manager,"world-objects/models/"+key+".m2model",bytes,failure,16*1024*1024,cancelled)||
               !m2::model::DecodeModel(bytes.data(),bytes.size(),mesh,failure,m2::model::DefaultModelByteLimit,cancelled)||
               !ObjectView::PrepareMesh(id.GetUint(),std::move(mesh),std::move(blend),readTexture,
                                        result.images,gpuBytes,result.meshes.emplace_back(),failure,cancelled))return false;
            if(!ReadAssetBytes(manager,"world-collision/models/"+key+".mdatr",bytes,failure,8*1024*1024,cancelled)||
               !m2::world::DecodeAttribute(bytes.data(),bytes.size(),attributes[id.GetUint()],failure))return false;
        }
        std::vector<m2::world::WorldObject> objects;
        return ReadAssetBytes(manager,"world-objects/"+map+".m2objects",bytes,failure,12+8192*32,cancelled)&&
            m2::world::DecodeWorldObjects(bytes.data(),bytes.size(),objects,failure)&&
            ObjectView::PreparePlacements(objects,result.meshes,result.placements,failure,cancelled)&&
            result.collision.Build(objects,attributes,failure,cancelled);
    }
    MapInstallProgress StepBuildings(PreparedBuildings& prepared){
        if(prepared.meshes.empty()){
            objectView.Destroy();worldCollision.Clear();objectsMap=terrainScene.Center().mapName;
            objectsSha=std::move(prepared.manifestSha);collisionSha.clear();
            return MapInstallProgress::Complete;
        }
        if(!prepared.started){
            if(!objectView.Begin(terrainError))return MapInstallProgress::Failed;
            if(!objectView.SetLighting(backgroundLight)){
                terrainError="Luz Background original inválida";
                return MapInstallProgress::Failed;
            }
            prepared.started=true;
            return MapInstallProgress::Pending;
        }
        if(prepared.uploaded==prepared.meshes.size()){
            if(!objectView.PublishPlacements(std::move(prepared.placements),terrainError))return MapInstallProgress::Failed;
            worldCollision=std::move(prepared.collision);
            objectsSha=std::move(prepared.manifestSha);
            collisionSha=std::move(prepared.collisionSha);
            objectsMap=terrainScene.Center().mapName;
            return MapInstallProgress::Complete;
        }
        return UploadMapMeshes(objectView,prepared);
    }
    template<class View,class Prepared>
    MapInstallProgress UploadMapMeshes(View& view,Prepared& prepared){
        // Let small meshes share a loading frame, never a recovery frame.
        // Both limits apply to the entire batch including the texture pass.
        const bool fastEntry=terrainEntryUpload&&!terrainEntryUpload->target.recoveryRevision;
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(4);
        const unsigned maxMeshes=fastEntry?12u:4u;
        m2mapgl::TransferBudget budget{StreamedTransferBytesPerTurn,8};
        auto progress=view.StepTextures(prepared.images,budget,terrainError);
        if(progress==m2mapgl::Progress::Complete){
            unsigned extensions=0;
            for(unsigned count=0;count<maxMeshes&&budget.bytes&&prepared.uploaded<prepared.meshes.size();++count){
                if(!budget.operations){
                    if(!fastEntry||extensions==2||std::chrono::steady_clock::now()>=deadline||
                       streamingPaused.load(std::memory_order_relaxed))break;
                    budget.operations=8;
                    ++extensions;
                    ++terrainEntryExtraBatches;
                }
                auto& mesh=prepared.meshes[prepared.uploaded];
                progress=view.StepMesh(mesh,budget,terrainError);
                if(progress!=m2mapgl::Progress::Complete)break;
                mesh={};
                ++prepared.uploaded;
            }
        }
        terrainMapMeshPeakBytes=std::max(terrainMapMeshPeakBytes,StreamedTransferBytesPerTurn-budget.bytes);
        return progress==m2mapgl::Progress::Failed?MapInstallProgress::Failed:MapInstallProgress::Pending;
    }
    struct PreparedTrees {
        std::vector<TreeView::PreparedMesh> meshes;
        CharacterView::DecodedTextures images;
        std::vector<TreeView::Placement> placements;
        m2::world::WorldCollision collision;
        std::string manifestSha;
        std::size_t uploaded=0;
        bool started=false;
    };
    static bool ReadTrees(AAssetManager* manager,const std::string& map,PreparedTrees& result,
                          std::string& failure,const std::atomic_bool* cancelled=nullptr){
        std::vector<std::uint8_t> bytes;
        if(!ReadAssetBytes(manager,MapCatalog(map,"world-trees"),bytes,failure,2*1024*1024,cancelled))return false;
        result.manifestSha=Hash(bytes.data(),bytes.size());
        rapidjson::Document catalog;
        catalog.Parse(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        if(catalog.HasParseError()||!catalog.IsObject()||!catalog.HasMember("format")||!catalog["format"].IsString()||
           std::string_view(catalog["format"].GetString())!="m2trees-v3"||
           !catalog.HasMember("maps")||!catalog["maps"].IsObject()||!catalog["maps"].HasMember(map.c_str())){
            failure="Catálogo de árboles incompatible";
            return false;
        }
        const auto& scene=catalog["maps"][map.c_str()];
        if(!scene.IsObject()||!scene.HasMember("models")||!scene["models"].IsArray()||
           scene["models"].Size()>128){
            failure="Escena de árboles incompatible";
            return false;
        }
        if(scene["models"].Empty())return !CityMap(map);
        const auto readTexture=[manager,cancelled](const std::string& name,std::vector<std::uint8_t>& data,std::string& error){
            return ReadAssetBytes(manager,"world-trees/"+name,data,error,16*1024*1024,cancelled);
        };
        std::map<std::uint32_t,m2::world::AttributeData> attributes;
        TreeView::PreparationBudget budget;
        result.meshes.reserve(scene["models"].Size());
        for(const auto& id:scene["models"].GetArray()){
            if(!id.IsUint()||!id.GetUint()||attributes.count(id.GetUint())){
                failure="Propiedad de árbol inválida o duplicada";
                return false;
            }
            const auto key=std::to_string(id.GetUint());
            m2::world::TreeGeometry mesh;
            if(!ReadAssetBytes(manager,"world-trees/models/"+key+".m2tree",bytes,failure,16*1024*1024,cancelled)||
               !m2::world::DecodeTree(bytes.data(),bytes.size(),mesh,failure,cancelled)||
               !TreeView::PrepareMesh(id.GetUint(),std::move(mesh),readTexture,result.images,budget,
                                      result.meshes.emplace_back(),failure,cancelled)||
               !ReadAssetBytes(manager,"world-trees/models/"+key+".mdatr",bytes,failure,1024*1024,cancelled)||
               !m2::world::DecodeAttribute(bytes.data(),bytes.size(),attributes[id.GetUint()],failure))return false;
        }
        std::vector<m2::world::WorldObject> objects;
        return ReadAssetBytes(manager,"world-trees/"+map+".m2objects",bytes,failure,12+4096*32,cancelled)&&
            m2::world::DecodeWorldObjects(bytes.data(),bytes.size(),objects,failure)&&
            TreeView::PreparePlacements(objects,result.meshes,result.placements,failure,cancelled)&&
            result.collision.Build(objects,attributes,failure,cancelled);
    }
    MapInstallProgress StepTrees(PreparedTrees& prepared){
        if(prepared.meshes.empty()){
            treeView.Destroy();treeCollision.Clear();treesMap=terrainScene.Center().mapName;
            treesSha=std::move(prepared.manifestSha);
            return MapInstallProgress::Complete;
        }
        if(!prepared.started){
            if(!treeView.Begin(terrainError))return MapInstallProgress::Failed;
            prepared.started=true;
            return MapInstallProgress::Pending;
        }
        if(prepared.uploaded<prepared.meshes.size())return UploadMapMeshes(treeView,prepared);
        if(!treeView.PublishPlacements(std::move(prepared.placements),terrainError))return MapInstallProgress::Failed;
        treeCollision=std::move(prepared.collision);
        treesSha=std::move(prepared.manifestSha);
        treesMap=terrainScene.Center().mapName;
        return MapInstallProgress::Complete;
    }
#include "ActorCombatDiagnostics.inc"
#include "WaterResources.inc"
#include "TerrainShadowResources.inc"
#include "ActorShadowResources.inc"
#include "DynamicShadowResources.inc"
#include "TerrainNeighbors.inc"
    void ClearActorResources(){
        ResetActorDecoding();
        actorView.Destroy();ResetDarkSummonModels();ResetPlayerModels();ClearGroundView();
        streamActorModels=recoveringRequiredActors=false;unavailableActorModels.clear();actorModelRetries.clear();
        actorAssets.clear();actorRaces.clear();actorManifestSha.clear();
        riderDraws=horseDraws=petDraws=lastPetRace=0;rideClip.clear();
        remoteRiderDraws=remoteMountedGearDraws=mountedGearDraws=remoteHorseRace=remoteRideMask=0;
        targetLabels.clear();targetLabelsSha.clear();
        actorDefenseSpheres.clear();playerDefenseSpheres={};
    }
    void ClearTerrainResources(bool keepScene=false){
        shadowReusable=false;dynamicShadow.Destroy();dynamicShadowSha.clear();
        actorShadowCells.clear();actorShadowSha.clear();actorShadowMap.clear();
        actorShadowLocalTint={1,1,1};actorShadowTintedDraws=0;
        waterView.Destroy();waterAnimation.Reset();waterSha.clear();waterMap.clear();waterFogSplit=19200;
        treeView.Destroy();treesSha.clear();treesMap.clear();treeCollision.Clear();
        objectView.Destroy();objectsSha.clear();objectsMap.clear();worldCollision.Clear();collisionSha.clear();
        fogEnvironment={};fogSha.clear();fogMap.clear();backgroundLight={};characterLight={};
        portalGlow.Destroy();terrainCameraLift=0;skyView.Destroy();skySha.clear();skyMap.clear();skyStarted={};
        terrainView.Destroy();
        if(!keepScene)terrainScene.Clear();
        terrainMaterialsSha.clear();terrainShadowSha.clear();terrainShadowMap.clear();
    }
    struct TerrainEntryResult {
        m2::world::TerrainScene scene;
        TerrainEnvironment environment;
        TerrainLighting lighting;
        TerrainView::ShadowImages shadows;
        PreparedActorShadows actorShadows;
        PreparedDynamicShadows dynamicShadows;
        PreparedBuildings buildings;
        PreparedTrees trees;
        PreparedWater water;
        PreparedActorCatalog actorCatalog;
        PreparedGroundCatalog groundCatalog;
        std::map<std::string,std::string> resources;
        std::string failure,actorFailure;
        std::uint64_t cpuUs=0;
        bool ready=false;
    };
    struct TerrainEntryTarget {
        std::uint32_t vid;
        std::int32_t x,y;
        std::optional<std::uint64_t> recoveryRevision;
        bool Matches(const m2::net::GameWorld& world,const m2::world::TerrainScene& scene)const{
            if(vid!=world.vid)return false;
            if(recoveryRevision)return scene.Ready()&&scene.Revision()==*recoveryRevision;
            return x==world.x&&y==world.y;
        }
    };
    struct TerrainEntryJob {
        TerrainEntryTarget target;
        std::shared_ptr<std::atomic_bool> cancelled;
        std::future<TerrainEntryResult> result;
    };
    enum class TerrainEntryStage {
        Cells, Terrain, Materials, Environment, ActorShadows, DynamicShadows, Buildings, Trees, Water, Actors, Count
    };
    struct TerrainEntryUpload {
        TerrainEntryTarget target;
        TerrainEntryResult prepared;
        TerrainEntryStage stage=TerrainEntryStage::Cells;
        bool actorCatalogReady=false;
    };
    bool terrainRecoveryPending=false;
    std::optional<TerrainEntryJob> terrainEntryJob;
    std::optional<TerrainEntryUpload> terrainEntryUpload;
    std::size_t terrainMapMeshPeakBytes=0,terrainCellPeakTransferBytes=0,waterPeakTransferBytes=0;
    std::uint64_t terrainEntryTurns=0,terrainEntryExtraBatches=0;
    std::uint64_t terrainEntryCpuUs=0,terrainEntryPublishUs=0,terrainEntryUploadPeakUs=0,terrainEntryInstallPeakUs=0;
    const char* TerrainEntryStageName()const{
        if(!terrainEntryUpload)return terrainEntryJob?"preparing":"idle";
        constexpr std::array<const char*,static_cast<std::size_t>(TerrainEntryStage::Count)> names{
            "cells","terrain","materials","environment","actor_shadows","dynamic_shadows","buildings","trees","water","actors"};
        return names[static_cast<std::size_t>(terrainEntryUpload->stage)];
    }
    void CancelTerrainEntry(bool clearInstalled=true){
        if(clearInstalled&&terrainEntryUpload){
            const auto stage=terrainEntryUpload->stage;
            if(stage==TerrainEntryStage::Actors)ClearActorResources();
            if(stage>=TerrainEntryStage::Terrain&&terrainScene.Ready())
                ClearTerrainResources(terrainEntryUpload->target.recoveryRevision.has_value());
        }
        terrainView.CancelLoad();
        terrainEntryUpload.reset();
        if(!terrainEntryJob)return;
        terrainEntryJob->cancelled->store(true,std::memory_order_relaxed);
        if(terrainEntryJob->result.wait_for(std::chrono::seconds(0))==std::future_status::ready)
            terrainEntryJob.reset();
    }
    void JoinTerrainEntry(){
        CancelTerrainEntry();
        terrainEntryJob.reset();
    }
    static bool ReadTerrainEntryResources(AAssetManager* manager,const std::string& map,
                                          const m2::world::TerrainScene::CellMap& cells,
                                          TerrainEntryResult& result,const std::atomic_bool& cancelled){
        return ReadTerrainEnvironment(manager,map,result.environment,result.failure,&cancelled)&&
            ReadTerrainLighting(manager,map,result.lighting,result.failure,&cancelled)&&
            ReadTerrainShadows(manager,cells,result.shadows,result.failure,cancelled)&&
            ReadActorShadows(manager,map,cells,result.actorShadows,result.failure,&cancelled)&&
            ReadDynamicShadows(manager,result.dynamicShadows,result.failure,&cancelled)&&
            ReadBuildings(manager,map,result.buildings,result.failure,&cancelled)&&
            ReadTrees(manager,map,result.trees,result.failure,&cancelled)&&
            ReadWater(manager,map,cells,result.water,result.failure,&cancelled);
    }
    static TerrainEntryResult PrepareTerrainRecovery(AAssetManager* manager,const std::string& map,
                                                     const m2::world::TerrainScene::CellMap& cells,
                                                     const std::atomic_bool& cancelled){
        const auto started=std::chrono::steady_clock::now();
        TerrainEntryResult result;
        result.ready=ReadTerrainEntryResources(manager,map,cells,result,cancelled)&&
            !cancelled.load(std::memory_order_relaxed);
        result.cpuUs=std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now()-started).count();
        return result;
    }
    static TerrainEntryResult PrepareTerrainEntry(AAssetManager* manager,const TerrainPacks& packs,
                                                  std::int32_t x,std::int32_t y,const std::atomic_bool& cancelled,bool upperTower){
        const auto started=std::chrono::steady_clock::now();
        TerrainEntryResult result;
        const auto read=TerrainReader(packs,result.resources,&cancelled);
        result.ready=result.scene.Load(read,x,y,result.failure,&cancelled,upperTower)&&
            ReadTerrainEntryResources(manager,result.scene.Center().mapName,result.scene.Cells(),result,cancelled)&&
            ReadActorCatalog(manager,result.scene.Center().mapName,result.actorCatalog,result.actorFailure,cancelled)&&
            ReadGroundCatalog(manager,result.groundCatalog,result.failure,cancelled)&&
            !cancelled.load(std::memory_order_relaxed);
        result.cpuUs=std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now()-started).count();
        return result;
    }
    bool InstallTerrainEntryStage(TerrainEntryUpload& upload){
        switch(upload.stage){
            case TerrainEntryStage::Terrain:{
                auto reader=TerrainShadowReader(activity?activity->assetManager:nullptr);
                if(!upload.target.recoveryRevision)terrainScene.Swap(upload.prepared.scene);
                if(!terrainView.CommitLoad(terrainScene.Revision(),upload.prepared.lighting.background,std::move(reader),terrainError))
                    return false;
                PublishTerrainLighting(std::move(upload.prepared.lighting));
                return true;
            }
            case TerrainEntryStage::ActorShadows:
                PublishActorShadows(std::move(upload.prepared.actorShadows));
                return true;
            case TerrainEntryStage::DynamicShadows: return InstallDynamicShadows(std::move(upload.prepared.dynamicShadows));
            default: return false;
        }
    }
    MapInstallProgress StepEntryActors(TerrainEntryUpload& upload){
        if(!upload.actorCatalogReady){
            if(!InstallGroundCatalog(std::move(upload.prepared.groundCatalog))||!BeginActorViews())
                return MapInstallProgress::Failed;
            PublishActorCatalog(std::move(upload.prepared.actorCatalog));
            upload.actorCatalogReady=true;
            return streamActorModels?MapInstallProgress::Complete:MapInstallProgress::Pending;
        }
        return StepRequiredActorModels();
    }
    MapInstallProgress StepRequiredActorModels(){
        if(pendingActorUpload){
            const auto progress=StepStreamedModel(ModelUpload::Actor,actorView,*pendingActorUpload,actorError);
            if(progress==ActorView::UploadProgress::Pending)return MapInstallProgress::Pending;
            pendingActorUpload.reset();
            if(progress==ActorView::UploadProgress::Failed)return MapInstallProgress::Failed;
            return actorView.Stats().models==actorAssets.size()?MapInstallProgress::Complete:MapInstallProgress::Pending;
        }
        ReapCancelledActorDecode();
        if(actorDecodeJob){
            if(actorDecodeJob->cancelled->load(std::memory_order_relaxed)||
               actorDecodeJob->result.wait_for(std::chrono::seconds(0))!=std::future_status::ready)
                return MapInstallProgress::Pending;
            auto job=std::move(*actorDecodeJob);
            actorDecodeJob.reset();
            try{
                auto decoded=job.result.get();
                actorDecodeTotalUs+=decoded.elapsedUs;
                if(!decoded.ready){
                    actorError=decoded.failure.empty()?"No se pudo preparar un habitante del mapa.":std::move(decoded.failure);
                    return MapInstallProgress::Failed;
                }
                std::set<std::string> keep;
                for(const auto& entry:actorAssets)keep.insert(entry.first);
                pendingActorUpload=BeginStreamedModel(ModelUpload::Actor,actorView,job.key,
                    std::move(decoded.model),actorError,keep,nullptr);
                if(!pendingActorUpload)return MapInstallProgress::Failed;
                for(auto& [key,record]:decoded.records)records.insert_or_assign(key,std::move(record));
                ++actorUploadSlicedModels;
            }catch(const std::exception& cause){
                actorError=cause.what();
                return MapInstallProgress::Failed;
            }
            return MapInstallProgress::Pending;
        }
        const auto next=std::find_if(actorAssets.begin(),actorAssets.end(),[this](const auto& entry){
            return !actorView.HasModel(entry.first);
        });
        if(next==actorAssets.end())return MapInstallProgress::Complete;
        if(OutstandingModelPreparations()>=MaxOutstandingModelPreparations)return MapInstallProgress::Pending;
        return StartActorDecode(next->first,actorError)?MapInstallProgress::Pending:MapInstallProgress::Failed;
    }
    void AdvanceRequiredActorRecovery(){
        if(streamingPaused.load(std::memory_order_relaxed)||DeferModelUpload(ModelUpload::Actor))return;
        try{
            const auto progress=StepRequiredActorModels();
            if(progress==MapInstallProgress::Pending)return;
            recoveringRequiredActors=false;
            if(progress==MapInstallProgress::Complete){
                WorldReport();
                return;
            }
        }catch(const std::exception& cause){
            actorError=cause.what();
            recoveringRequiredActors=false;
        }
        pendingActorUpload.reset();
        if(actorError.empty())actorError="No se pudieron recuperar los habitantes del mapa.";
        if(game.GetState()==m2::net::GameState::Loading){
            localBodyMode=LocalBodyMode::Equipment;
            FailTerrainEntry();
        }else WorldReport();
    }
    bool FinishTerrainRecovery(){
        if(!actorAssets.empty()&&!BeginActorViews())return false;
        if(!groundModels.empty()&&!groundView.SetLighting(characterLight)){
            terrainError="No se pudo recuperar la iluminación de los objetos del suelo";
            return false;
        }
        recoveringRequiredActors=!actorAssets.empty()&&!streamActorModels;
        return true;
    }
    void FailTerrainEntry(){
        if(terrainError.empty()&&actorError.empty()&&!groundError.empty())terrainError=groundError;
        CancelTerrainEntry();
        terrainAttempted=true;
        if(terrainError.empty()&&actorError.empty())terrainError="No se pudo preparar el mapa.";
        if(terrainRecoveryPending){
            terrainRecoveryPending=false;
            ready=false;
            error=terrainError.empty()?actorError:terrainError;
            __android_log_print(ANDROID_LOG_ERROR,"M2Assets","world graphics recovery: %s",error.c_str());
        }
        if(game.WorldTransfer().pending)game.DeclineWorldTransfer();
        WorldReport();GameReport();Report();
    }
    void StepTerrainEntryCells(){
        auto& upload=*terrainEntryUpload;
        const auto started=std::chrono::steady_clock::now();
        const auto& scene=upload.target.recoveryRevision?terrainScene:upload.prepared.scene;
        m2mapgl::TransferBudget budget{StreamedTransferBytesPerTurn,8};
        const auto progress=terrainView.StepLoad(scene,upload.prepared.shadows,budget,terrainError);
        terrainCellPeakTransferBytes=std::max(terrainCellPeakTransferBytes,StreamedTransferBytesPerTurn-budget.bytes);
        const auto elapsed=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now()-started).count());
        terrainEntryPublishUs+=elapsed;
        terrainEntryUploadPeakUs=std::max(terrainEntryUploadPeakUs,elapsed);
        if(progress==TerrainView::LoadProgress::Failed){
            FailTerrainEntry();
            return;
        }
        if(progress==TerrainView::LoadProgress::Complete)upload.stage=TerrainEntryStage::Terrain;
    }
    void AdvanceTerrainInstall(){
        try{
            auto& upload=*terrainEntryUpload;
            const auto started=std::chrono::steady_clock::now();
            auto progress=MapInstallProgress::Complete;
            if(upload.stage==TerrainEntryStage::Materials){
                constexpr unsigned LayersPerTurn=StreamedTransferBytesPerTurn/TerrainView::MaterialLayerBytes;
                const auto materials=terrainView.StepMaterials(upload.prepared.environment.materials,LayersPerTurn,terrainError);
                if(materials==TerrainView::LoadProgress::Pending)progress=MapInstallProgress::Pending;
                if(materials==TerrainView::LoadProgress::Failed)progress=MapInstallProgress::Failed;
            }else if(upload.stage==TerrainEntryStage::Environment)progress=StepTerrainEnvironment(upload.prepared.environment);
            else if(upload.stage==TerrainEntryStage::Buildings)progress=StepBuildings(upload.prepared.buildings);
            else if(upload.stage==TerrainEntryStage::Trees)progress=StepTrees(upload.prepared.trees);
            else if(upload.stage==TerrainEntryStage::Water)progress=StepWater(upload.prepared.water);
            else if(upload.stage==TerrainEntryStage::Actors)progress=StepEntryActors(upload);
            else if(!InstallTerrainEntryStage(upload))progress=MapInstallProgress::Failed;
            const auto elapsed=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now()-started).count());
            terrainEntryPublishUs+=elapsed;
            terrainEntryInstallPeakUs=std::max(terrainEntryInstallPeakUs,elapsed);
            if(progress==MapInstallProgress::Failed){
                FailTerrainEntry();
                return;
            }
            if(progress==MapInstallProgress::Pending)return;
            if(upload.target.recoveryRevision&&upload.stage==TerrainEntryStage::Water){
                if(!FinishTerrainRecovery()){
                    FailTerrainEntry();
                    return;
                }
                terrainEntryUpload.reset();
                terrainRecoveryPending=false;
                WorldReport();GameReport();Report();
                return;
            }
            if(upload.stage!=TerrainEntryStage::Actors){
                upload.stage=static_cast<TerrainEntryStage>(static_cast<unsigned>(upload.stage)+1);
                return;
            }
            records.merge(upload.prepared.resources);
            terrainEntryUpload.reset();
            ReleaseLoadingPages();
            terrainAttempted=true;
            const auto& terrain=terrainScene.Center();
            const auto& world=game.World();
            const auto size=m2::world::MapTerrain::CellSize;
            localPosition=lastTarget={terrain.cellX*size+terrain.spawnX,terrain.cellY*size+terrain.spawnY};
            // The static floor is already installed. Resolve it before the first
            // frame, just as we do when the player takes a step.
            localHeight=terrain.spawnHeight;
            worldCollision.Height(localPosition.x,-localPosition.y,localHeight);
            seenPositionUpdates=world.positionUpdates;
            modelRace=world.race;
            localBodyMode=LocalBodyMode::EnterWorld;
            WorldReport();GameReport();Report();
        }catch(const std::exception& cause){
            terrainError=cause.what();
            FailTerrainEntry();
        }
    }
    void AdvanceTerrainEntry(){
        const auto& world=game.World();
        const auto state=game.GetState();
        const bool entering=!terrainAttempted&&state==m2::net::GameState::Loading&&world.mainCharacterReady&&world.pointsReady;
        const bool recovering=terrainRecoveryPending&&terrainScene.Ready()&&
            (state==m2::net::GameState::Loading||state==m2::net::GameState::Entering||state==m2::net::GameState::World);
        if(page!=4||(!recovering&&!entering)){
            CancelTerrainEntry();
            terrainRecoveryPending=false;
            return;
        }
        if(streamingPaused.load(std::memory_order_relaxed)){
            CancelTerrainEntry();
            return;
        }
        if(terrainEntryUpload){
            if(!terrainEntryUpload->target.Matches(world,terrainScene)){
                CancelTerrainEntry();
                return;
            }
            ++terrainEntryTurns;
            if(terrainEntryUpload->stage==TerrainEntryStage::Cells)StepTerrainEntryCells();
            else AdvanceTerrainInstall();
            return;
        }
        if(terrainEntryJob){
            auto& pending=*terrainEntryJob;
            if(pending.cancelled->load(std::memory_order_relaxed)||
               !pending.target.Matches(world,terrainScene)){
                CancelTerrainEntry();
                return;
            }
            if(pending.result.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
            const auto target=pending.target;
            auto job=std::move(pending.result);
            terrainEntryJob.reset();
            try{
                auto result=job.get();
                terrainEntryCpuUs=result.cpuUs;
                if(!result.ready){
                    actorError=std::move(result.actorFailure);
                    terrainError=std::move(result.failure);
                    FailTerrainEntry();
                    return;
                }
                terrainEntryUpload.emplace(TerrainEntryUpload{target,std::move(result)});
            }catch(const std::exception& cause){
                terrainError=cause.what();
                FailTerrainEntry();
            }
            return;
        }
        if(OutstandingModelPreparations()>=MaxOutstandingModelPreparations)return;
        try{
            terrainEntryTurns=terrainEntryExtraBatches=0;
            terrainEntryCpuUs=terrainEntryPublishUs=terrainEntryUploadPeakUs=terrainEntryInstallPeakUs=terrainMapMeshPeakBytes=terrainCellPeakTransferBytes=waterPeakTransferBytes=0;
            auto cancelled=std::make_shared<std::atomic_bool>(false);
            auto* manager=activity?activity->assetManager:nullptr;
            TerrainEntryTarget target{world.vid,world.x,world.y,{}};
            std::future<TerrainEntryResult> result;
            if(recovering){
                // The worker needs only coordinates and height scale for the shadow and water files.
                m2::world::TerrainScene::CellMap cells;
                for(const auto& [key,source]:terrainScene.Cells()){
                    auto& cell=cells[key];
                    cell.cellX=source.cellX;cell.cellY=source.cellY;
                    cell.mapName=source.mapName;cell.heightScale=source.heightScale;
                }
                target.recoveryRevision=terrainScene.Revision();
                result=std::async(std::launch::async,
                    [manager,map=terrainScene.Center().mapName,cells=std::move(cells),cancelled]{
                        return PrepareTerrainRecovery(manager,map,cells,*cancelled);
                    });
            }else{
                result=std::async(std::launch::async,[manager,packs=MapPacks(),x=world.x,y=world.y,cancelled,upperTower=towerTransfer]{
                    return PrepareTerrainEntry(manager,packs,x,y,*cancelled,upperTower);
                });
            }
            terrainEntryJob.emplace(TerrainEntryJob{target,std::move(cancelled),std::move(result)});
        }catch(const std::exception& cause){
            terrainError=cause.what();
            FailTerrainEntry();
        }
    }
    void AdvanceWorldBody(){
        // The entry/loading screen is drawn before the world renderer runs.
        if(localBodyMode!=LocalBodyMode::EnterWorld)return;
        if(page!=4||game.GetState()!=m2::net::GameState::Loading){
            CancelLocalBodyLoad();
            localBodyMode=LocalBodyMode::Equipment;
            return;
        }
        if(streamingPaused.load(std::memory_order_relaxed))return;
        modelUploadUsed=false;
        UpdateLocalBody();
        StartRequestedModelPreparations();
        if(!characterView.Ready()&&modelError.empty())return;
        localBodyMode=LocalBodyMode::Equipment;
        if(modelError.empty()){
            if(game.EnterWorld()){
                modelStarted=lastMovement=std::chrono::steady_clock::now();
                gameMessage=game.Message();
            }else modelError="No se pudo confirmar la entrada al mundo.";
        }
        if(!modelError.empty()&&game.WorldTransfer().pending)game.DeclineWorldTransfer();
        WorldReport();GameReport();Report();
    }
    void LoadConnection() {
        if(connectionLoaded)return;
        AAsset* asset=AAssetManager_open(activity->assetManager,"connection.json",AASSET_MODE_BUFFER);
        if(!asset)throw std::runtime_error("Falta la configuración del servidor");
        const auto size=AAsset_getLength64(asset);
        std::string text(size>0 && size<4096?static_cast<std::size_t>(size):0,'\0');
        const bool read=!text.empty() && AAsset_read(asset,text.data(),text.size())==static_cast<int>(text.size());AAsset_close(asset);
        rapidjson::Document config;if(read)config.Parse(text.data(),text.size());
        if(!read || config.HasParseError() || !config.IsObject() || !config.HasMember("host") || !config["host"].IsString() ||
           !config.HasMember("auth_port") || !config["auth_port"].IsUint() || !config["auth_port"].GetUint() || config["auth_port"].GetUint()>65535)
            throw std::runtime_error("Configuración del servidor inválida");
        unsigned gamePort=11011;
        if(config.HasMember("game_port")) {
            if(!config["game_port"].IsUint() || !config["game_port"].GetUint() || config["game_port"].GetUint()>65535)
                throw std::runtime_error("Puerto del canal de juego inválido");
            gamePort=config["game_port"].GetUint();
        }
        endpoint={config["host"].GetString(),static_cast<std::uint16_t>(config["auth_port"].GetUint())};
        secondChannel=gamePort==11011 && config.HasMember("second_channel") &&
                      config["second_channel"].IsBool() && config["second_channel"].GetBool();
        gameEndpoint={endpoint.address,static_cast<std::uint16_t>(gamePort)};
        game.EnableWorldTransfers(gamePort==11011?std::vector<std::uint16_t>{11011,11012,11013,11991}:
                                                  std::vector<std::uint16_t>{static_cast<std::uint16_t>(gamePort)});
        connectionLoaded=true;savedLogin=m2::input::SavedLoginUser(activity,LoginServer());AuthReport();GameReport();WorldReport();
    }
    bool CanConnect()const{return !auth.Busy() && !username.empty() && !password.empty();}
    void StartAuth(bool quick=false) {
        if(!CanConnect())return;
        acceptEdits=false;
        game.Cancel();ResetWorld();handledWorldTransfer=0;lastGame=game.GetState();lastGamePings=0;rosterSeen=false;selectedSlot=0;
        ++authAttempts;
        usingSavedLogin=quick;savedLoginStatus.clear();
        Erase(pendingSavedPassword);
        if(!quick&&saveLoginChecked&&password.size()<=16)pendingSavedPassword=password;
        m2::net::AuthCredentials credentials{username,password};
        auth.Start(endpoint,credentials,10000);Erase(credentials.password);Erase(password);++passwordClears;
        editing=m2::input::Field::None;m2::input::Clear(activity);
        if(!auth.Busy())Erase(pendingSavedPassword);
        lastAuth=auth.GetState();authMessage=auth.Message();AuthReport();GameReport();Report();
    }
    void BeginEdit(m2::input::Field field) {
        if(auth.Busy())return;
        acceptEdits=true;editing=field;authMessage.clear();quickLoginFocus=0;
        m2::input::Show(activity,field,field==m2::input::Field::Username?username:password,field==m2::input::Field::Password,field==m2::input::Field::Username?19:16);
    }
    bool pauseHandled=false;
    void CancelEntry(bool background) {
        // Java posts BACKGROUND before NativeActivity reports APP_CMD_PAUSE.
        // Either can arrive first on the render thread. Cancel the session once.
        if(background && streamingPaused.load(std::memory_order_relaxed)){
            if(pauseHandled && page!=3 && page!=4 && !game.Connected() && !auth.Busy())return;
            pauseHandled=true;
        }
        entryPhase=EntryPhase::Idle;rosterPreviews.clear();slotButtons={};selectionError.clear();
        ResetCharacterCreation();
        CloseWorldMenu();
        Erase(pendingSavedPassword);usingSavedLogin=false;quickLoginPressed=quickLoginFocus=0;
        CancelQuestTravel();CancelMobileControls();StopMovement();game.Poll();
        game.Cancel();ResetWorld();handledWorldTransfer=0;lastGame=game.GetState();gameMessage.clear();rosterSeen=false;
        if(auth.Busy() || auth.GetState()==m2::net::AuthClient::State::Authenticated)auth.Cancel();
        lastAuth=auth.GetState();acceptEdits=false;Erase(password);++passwordClears;editing=m2::input::Field::None;
        imeVisible=false;imeBottom=0;exitPressed=connectPressed=false;
        slotPressed=-1;selectArrowPressed=0;selectExitPressed=false;
        if(background && (page==3 || page==4)){page=2;++transitions;acceptEdits=true;}
        m2::input::Clear(activity);authMessage.clear();AuthReport();GameReport();WorldReport();Report();
    }
    void Pump() {
        if(!streamingPaused.load(std::memory_order_relaxed))pauseHandled=false;
        bool changed=false;
        for(auto& event:m2::input::Drain()) {
            switch(event.type) {
            case m2::input::EventType::Changed:
                if(event.field==m2::input::Field::QuestAnswer){
                    if(EditingQuest()&&QuestInputActive()){questDraft=event.text;questFeedback.clear();changed=true;}
                    Erase(event.text);break;
                }
                if(event.field>=m2::input::Field::Yang){
                    if(editing==event.field&&tradeTab){
                        if(event.field==m2::input::Field::StorageKey){Erase(storageKey);storageKey=event.text;}
                        else if(event.field==m2::input::Field::Yang)yangDraft=event.text;
                        else shopTitle=event.text;
                        marketConfirm.clear();changed=true;
                    }
                    if(event.field==m2::input::Field::StorageKey)Erase(event.text);
                    break;
                }
                if(event.field==m2::input::Field::GuildName){
                    if(editing==event.field&&game.Social().canFound){guildDraft=event.text;foundConfirm.clear();changed=true;}
                    break;
                }
                if(event.field==m2::input::Field::WhisperPeer||event.field==m2::input::Field::WhisperBody){
                    if(privateOpen&&editing==event.field){
                        if(event.field==m2::input::Field::WhisperPeer)privatePeer=event.text;
                        else privateBody=event.text;
                        changed=true;
                    }
                    break;
                }
                if(event.field==m2::input::Field::Chat){
                    if(chatOpen&&!privateOpen&&editing==event.field){chatDraft=event.text;changed=true;}
                    break;
                }
                if(event.field==m2::input::Field::InventorySearch){
                    if(inventoryOpen&&EditingInventorySearch()){SetInventorySearch(event.text);changed=true;WorldReport();}
                    break;
                }
                if(event.field==m2::input::Field::CharacterName){
                    if(creationOpen&&!creationPending&&editing==event.field){creationName=event.text;changed=true;}
                    break;
                }
                if(page!=2 || auth.Busy() || !acceptEdits)break;
                if(event.field==m2::input::Field::Username)username=event.text;
                else if(event.field==m2::input::Field::Password){Erase(password);password=event.text;}
                ++editRevisions;changed=true;break;
            case m2::input::EventType::Next:if(page==2)BeginEdit(m2::input::Field::Password);break;
            case m2::input::EventType::Done:
                if(event.field==m2::input::Field::QuestAnswer){
                    if(EditingQuest()){FinishQuestEdit();changed=true;}
                    break;
                }
                if(event.field==m2::input::Field::WhisperBody&&editing==event.field)SendPrivate();
                else if(event.field==m2::input::Field::Chat&&!privateOpen&&editing==event.field)SendChat();
                else if((event.field==m2::input::Field::Username||event.field==m2::input::Field::Password)&&page==2)StartAuth();
                break;
            case m2::input::EventType::Hidden:
                if(event.field==editing){editing=m2::input::Field::None;if(event.field==m2::input::Field::InventorySearch)WorldReport();ReadPrivate();}
                changed=true;break;
            case m2::input::EventType::Insets:CancelChatGesture();imeVisible=event.imeVisible;imeBottom=event.imeVisible?event.imeBottomPx:0;changed=true;break;
            case m2::input::EventType::SystemInsets:
                if(!systemInsetsKnown||systemInsets!=event.systemInsets){systemInsetsKnown=true;systemInsets=event.systemInsets;CancelChatGesture();CancelMobileControls();changed=true;WorldReport();}
                break;
            case m2::input::EventType::Background:CancelEntry(true);break;
            }
        }
        auth.Poll();
        if(lastAuth!=auth.GetState()) {
            lastAuth=auth.GetState();authMessage=auth.Message();
            if(lastAuth==m2::net::AuthClient::State::Authenticated) {
                if(!pendingSavedPassword.empty()&&auth.Secure()){
                    if(m2::input::SaveLogin(activity,LoginServer(),username,pendingSavedPassword))savedLogin=username;
                    else savedLoginStatus="No se pudo guardar el acceso en este teléfono.";
                }
                ++authSuccesses;acceptEdits=false;editing=m2::input::Field::None;imeVisible=false;imeBottom=0;
                m2::input::Clear(activity);page=3;focus=0;selectedSlot=0;rosterSeen=false;++selectionVisits;++transitions;
                auto key=auth.TakeLoginKey();game.Start(gameEndpoint,username,key,10000);sodium_memzero(&key,sizeof(key));
                lastGame=game.GetState();gameMessage=game.Message();GameReport();
            }
            if(!auth.Busy()){
                Erase(pendingSavedPassword);
                if(usingSavedLogin&&(auth.Code()=="WRONGPWD"||auth.Code()=="NOID"))ForgetSavedLogin();
                usingSavedLogin=false;
            }
            __android_log_print(ANDROID_LOG_INFO,"M2Auth","state=%s secure=%d",m2::net::AuthClient::StateName(lastAuth),auth.Secure()?1:0);
            AuthReport();changed=true;
        }
        game.Poll();
        SyncDamageFeedback();
        SyncTargetDefeatFeedback();
        if(chatOpen&&!WorldToolbarAvailable())CloseChat();
        if(SyncParty())changed=true;
        if(SyncPrivate())changed=true;
        if(SyncSocial())changed=true;
        SyncCommerce(changed);
        SyncField(changed);
        if(SyncChat())changed=true;
        if(settingsOpen&&(page!=4||game.GetState()!=m2::net::GameState::World||WorldActionModal()||NpcModal()))
            CloseSettings();
        if(WorldMenuOpen()){
            const int remaining=WorldMenuSeconds();
            if(!remaining||!game.Connected()){LeaveSelection();return;}
            if(remaining!=reportedMenuSeconds){reportedMenuSeconds=remaining;changed=true;}
        }
        const auto& transfer=game.WorldTransfer();
        if(page==4 && transfer.pending && !transfer.fromSelection && handledWorldTransfer!=transfer.sequence){
            handledWorldTransfer=transfer.sequence;
            const auto reader=TerrainReader();
            const bool supported=m2::world::MapTerrain::SupportsPosition(reader,transfer.x,transfer.y);
            const auto& travel=game.QuestRoute();
            const bool resumeQuest=questTravel&&travel.phase==m2::net::QuestRoutePhase::Resuming&&
                IsShinsooQuestPortal(travel.map,travel.goalMap)&&
                m2::world::MapTerrain::SupportsPosition(reader,transfer.x,transfer.y,travel.goalMap);
            const bool upperTower=terrainScene.Ready()&&terrainScene.Center().mapName=="metin2_map_deviltower1"
                &&m2::net::TowerLanding(transfer.x,transfer.y);
            ResetWorld(resumeQuest,supported);
            towerTransfer=upperTower;
            if(!resumeQuest)game.StopQuestRoute();
            if(supported){
                qaTerrainControls=m2::input::TestInputEnabled();
                game.ContinueWorldTransfer();
            }else game.DeclineWorldTransfer();
            WorldReport();
            Report();
        }
        SyncPlayerHud();
        SyncPinnedQuest();
        SyncTargetView();
        if(lastGame!=game.GetState()) {
            lastGame=game.GetState();gameMessage=game.Message();
            if(recoveringRequiredActors&&lastGame!=m2::net::GameState::World&&
               lastGame!=m2::net::GameState::Loading&&lastGame!=m2::net::GameState::Entering){
                recoveringRequiredActors=false;
                if(actorDecodeJob)actorDecodeJob->cancelled->store(true,std::memory_order_relaxed);
                pendingActorUpload.reset();
            }
            if(lastGame==m2::net::GameState::Roster) {
                rosterSeen=true;selectedSlot=0;
                for(std::size_t i=0;i<game.Characters().size();++i)if(game.Characters()[i].id){selectedSlot=static_cast<int>(i);break;}
                PrepareRosterLayout();selectionStarted=selectionChanged=PresentationClock::now();previousPreviewSlot=-1;
            }
            __android_log_print(ANDROID_LOG_INFO,"M2Game","state=%s secure=%d",m2::net::GameClient::StateName(lastGame),game.Secure()?1:0);
            GameReport();WorldReport();changed=true;
        }
        SyncCharacterCreation();
        if(lastGamePings!=game.PingsAnswered()){lastGamePings=game.PingsAnswered();GameReport();WorldReport();}
        UpdateSkills();
        UpdateDarkAuraAim();
        if(journalOpen&&(DeathModal()||NpcModal()))CloseJournal(false);
        if(characterOpen&&(DeathModal()||NpcModal()))CloseCharacter();
        UpdateMovement();
        if(!terrainRecoveryPending){
            UpdateQuestTravel();
            UpdateOffensive();
        }
        UpdateClassProjectileTargets();
        UpdateClassSkillFlights();
        UpdateSwordShotEffects();
        UpdateRemoteSwordShots();
        SyncLocalWeapon();
        SyncLocalArmor();
        if(!terrainRecoveryPending)UpdateCombat();
        UpdateBowLocomotion();
        UpdateFlameSpiritEffects();
        UpdateDarkProtectionEffects();
        PruneFearEffects();
        PruneDispelAuras();
        UpdateGameAudio();
        if(!terrainRecoveryPending)UpdateNpcApproach();
        SyncNpcUi();SyncInventoryUi();
        if(!terrainRecoveryPending)UpdateWorldActions();
        if(observedWorldPackets!=game.World().packetsReceived){
            observedWorldPackets=game.World().packetsReceived;
            worldPacketReportPending=true;
        }
        if(fieldOpen&&fieldTab==4){
            const int room=TowerFloor();
            if(room!=reportedTowerRoom){
                reportedTowerRoom=room;fieldConfirm.clear();fieldNotice.clear();changed=true;
            }
        }else reportedTowerRoom=-1;
        if(changed)Report();
    }

    void Stage(const char* name, PackReader& reader) {
        const std::string assetPath=std::string("packs/")+name;
        AAsset* asset=AAssetManager_open(activity->assetManager,assetPath.c_str(),AASSET_MODE_STREAMING);
        if(!asset) throw std::runtime_error("Falta el paquete original "+assetPath);
        const auto length=AAsset_getLength64(asset);
        if(length<40 || length>64*1024*1024) { AAsset_close(asset);throw std::runtime_error("Tamano de paquete no permitido"); }
        const std::string path=directory+"/"+name, temporary=path+".tmp";
        FILE* file=std::fopen(temporary.c_str(),"wb");
        if(!file) { AAsset_close(asset);throw std::runtime_error("No se pudo preparar el paquete"); }
        crypto_hash_sha256_state state;crypto_hash_sha256_init(&state);
        std::array<unsigned char,64*1024> buffer{};
        std::int64_t copied=0;bool ok=true;
        for(;;) {
            const int count=AAsset_read(asset,buffer.data(),buffer.size());
            if(count<0){ok=false;break;}if(!count)break;
            if(std::fwrite(buffer.data(),1,count,file)!=static_cast<std::size_t>(count)){ok=false;break;}
            crypto_hash_sha256_update(&state,buffer.data(),count);copied+=count;
        }
        if(std::fclose(file)!=0)ok=false;
        AAsset_close(asset);
        if(!ok || copied!=length || std::rename(temporary.c_str(),path.c_str())!=0) {
            std::remove(temporary.c_str());throw std::runtime_error("Copia incompleta del paquete");
        }
        unsigned char digest[crypto_hash_sha256_BYTES];char hex[65];
        crypto_hash_sha256_final(&state,digest);sodium_bin2hex(hex,sizeof(hex),digest,sizeof(digest));
        packs[name]="{\"name\":"+Quote(name)+",\"bytes\":"+std::to_string(copied)+",\"sha256\":"+Quote(hex)+"}";
        if(!reader.OpenFile(path,&error))throw std::runtime_error(error);
    }

    PackReader& Reader(const std::string& name) { return name.rfind("icon/",0)==0?icons:name.rfind("locale/",0)==0?locale:etc; }
    std::string PackName(const std::string& name) { return name.rfind("icon/",0)==0?"icon.pck":name.rfind("locale/",0)==0?"locale.pck":"ETC.pck"; }
    std::vector<unsigned char> Read(const std::string& name) {
        std::vector<unsigned char> bytes;
        if(!Reader(name).Read(name,bytes,&error))throw std::runtime_error(name+": "+error);
        records[name]="{\"entry\":"+Quote(name)+",\"pack\":"+Quote(PackName(name))+
            ",\"resource_bytes\":"+std::to_string(bytes.size())+",\"resource_sha256\":"+Quote(Hash(bytes.data(),bytes.size()))+"}";
        return bytes;
    }
    Texture Upload(d3dlite::Device& dev,const DecodedTexture& decoded) {
        if(decoded.rgba.size()!=std::uint64_t(decoded.width)*decoded.height*4)
            throw std::runtime_error("Textura RGBA incompleta");
        Texture out{dev.CreateTextureRGBA(decoded.width,decoded.height,decoded.rgba.data()),decoded.width,decoded.height};
        if(!out.id)throw std::runtime_error("No se pudo subir la textura a GLES");
        return out;
    }
    Texture LoadTexture(d3dlite::Device& dev,const std::string& name) {
        auto found=textures.find(name);if(found!=textures.end())return found->second;
        auto bytes=Read(name);DecodedTexture decoded;
        if(!DecodeTexture(bytes.data(),bytes.size(),decoded,error))throw std::runtime_error(name+": "+error);
        records[name].pop_back();
        records[name]+=",\"width\":"+std::to_string(decoded.width)+",\"height\":"+std::to_string(decoded.height)+
            ",\"rgba_sha256\":"+Quote(Hash(decoded.rgba.data(),decoded.rgba.size()))+"}";
        return textures[name]=Upload(dev,decoded);
    }
    Sprite LoadSprite(d3dlite::Device& dev,const std::string& name) {
        if(name.size()>4 && name.substr(name.size()-4)==".sub") {
            auto bytes=Read(name);SubImageDescriptor descriptor;
            if(!ParseSubImage(bytes.data(),bytes.size(),descriptor,error))throw std::runtime_error(name+": "+error);
            std::string image=name.substr(0,name.find_last_of('/')+1)+descriptor.image;
            // Version 1 atlases use the original UI search root; version 2
            // local images use the descriptor's folder. Prefer an actual match.
            std::vector<unsigned char> probe;
            if(!Reader(image).Read(image,probe))image=std::string(Ui)+descriptor.image;
            Texture texture=LoadTexture(dev,image);
            if(!ValidateSubImageBounds(descriptor,texture.w,texture.h,error))throw std::runtime_error(name+": "+error);
            return {texture,float(descriptor.left)/texture.w,float(descriptor.top)/texture.h,
                    float(descriptor.right)/texture.w,float(descriptor.bottom)/texture.h};
        }
        return {LoadTexture(dev,name),0,0,1,1};
    }
    void Font(d3dlite::Device& dev) {
        FT_Library library=nullptr;FT_Face face=nullptr;
        if(FT_Init_FreeType(&library))throw std::runtime_error("No se pudo iniciar FreeType");
        const char* candidates[]={"/system/fonts/Roboto-Regular.ttf","/system/fonts/NotoSans-Regular.ttf","/system/fonts/Roboto-VF.ttf"};
        for(const auto* path:candidates)if(!FT_New_Face(library,path,0,&face))break;
        if(!face){FT_Done_FreeType(library);throw std::runtime_error("No se encontro una fuente del sistema");}
        FT_Set_Pixel_Sizes(face,0,24);
        DecodedTexture atlas;atlas.width=1024;atlas.height=256;atlas.rgba.assign(1024*256*4,0);
        int x=1,y=1,row=0;
        for(unsigned c=32;c<256;++c) {
            if(c>=127 && c<160)continue;
            if(FT_Load_Char(face,c,FT_LOAD_RENDER))continue;
            const auto& bitmap=face->glyph->bitmap;
            if(x+static_cast<int>(bitmap.width)+1>=1024){x=1;y+=row+1;row=0;}
            if(y+bitmap.rows>=256){FT_Done_Face(face);FT_Done_FreeType(library);throw std::runtime_error("Atlas de fuente lleno");}
            Glyph& g=glyphs[c];g={x,y,int(bitmap.width),int(bitmap.rows),face->glyph->bitmap_left,face->glyph->bitmap_top,int(face->glyph->advance.x>>6)};
            for(unsigned yy=0;yy<bitmap.rows;++yy)for(unsigned xx=0;xx<bitmap.width;++xx) {
                auto* p=atlas.rgba.data()+((y+yy)*1024+x+xx)*4;
                p[0]=p[1]=p[2]=255;
                p[3]=bitmap.buffer[yy*bitmap.pitch+xx];
            }
            x+=bitmap.width+2;row=std::max(row,int(bitmap.rows));
        }
        FT_Done_Face(face);FT_Done_FreeType(library);font=Upload(dev,atlas);
    }
    // A batch only spans adjacent quads of one texture. Keep the original
    // triangle-strip diagonal and draw order (in particular, text shadows).
    struct QuadBatch {
        const Impl& ui;
        d3dlite::Device& dev;
        unsigned texture;
        Vertex vertices[6*32];
        unsigned count=0;
        QuadBatch(const Impl& owner,d3dlite::Device& device,const Texture& image)
            :ui(owner),dev(device),texture(image.id){}
        void Flush(){
            if(!count)return;
            dev.SetTexture(0,texture);
            dev.DrawPrimitiveUP(d3dlite::D3DPT_TRIANGLELIST,count/3,vertices,sizeof(Vertex));
            count=0;
        }
        void Add(const Sprite& sprite,Rect dest,std::uint32_t color=0xffffffff){
            if(count==std::size(vertices))Flush();
            if(ui.uiOpacity<1.f)color=(color&0x00ffffff)|(std::uint32_t(float(color>>24)*ui.uiOpacity)<<24);
            const float x=ui.originX+dest.x*ui.scale,y=ui.originY+dest.y*ui.scale;
            const float w=dest.w*ui.scale,h=dest.h*ui.scale;
            auto* v=vertices+count;
            v[0]={x,y,0,1,color,sprite.l,sprite.t};v[1]={x+w,y,0,1,color,sprite.r,sprite.t};
            v[2]={x,y+h,0,1,color,sprite.l,sprite.b};v[3]=v[2];v[4]=v[1];
            v[5]={x+w,y+h,0,1,color,sprite.r,sprite.b};count+=6;
        }
    };
    void Blit(d3dlite::Device& dev,const Sprite& sprite,Rect dest,std::uint32_t color=0xffffffff) const {
        if(uiOpacity<1.f)color=(color&0x00ffffff)|(std::uint32_t(float(color>>24)*uiOpacity)<<24);
        const float x=originX+dest.x*scale,y=originY+dest.y*scale,w=dest.w*scale,h=dest.h*scale;
        const Vertex quad[]={{x,y,0,1,color,sprite.l,sprite.t},{x+w,y,0,1,color,sprite.r,sprite.t},
                             {x,y+h,0,1,color,sprite.l,sprite.b},{x+w,y+h,0,1,color,sprite.r,sprite.b}};
        dev.SetTexture(0,sprite.texture.id);dev.DrawPrimitiveUP(d3dlite::D3DPT_TRIANGLESTRIP,2,quad,sizeof(Vertex));
    }
    #include "JadeUi.inc"
    // A missing sprite is logged once and skipped instead of aborting the game.
    const Sprite* FindSprite(const std::string& key)const{
        const auto found=sprites.find(key);
        if(found!=sprites.end())return &found->second;
        if(missingSprites.insert(key).second)__android_log_print(ANDROID_LOG_ERROR,"M2Assets","missing UI sprite: %s",key.c_str());
        return nullptr;
    }
    void DrawSprite(d3dlite::Device& dev,const std::string& key,Rect r,std::uint32_t color=0xffffffff) const { if(key=="button"||key=="button_over"||key=="button_down"){
        EnamelBar(dev,r,key=="button"?Enamel::Bronze:key=="button_over"?Enamel::Active:Enamel::Red,color);
        return;
    }
    if(const auto* s=FindSprite(key))Blit(dev,*s,r,color); }
    void Background(d3dlite::Device& dev,const std::string& key) const {
        const auto& image=sprites.at(key);
        const float w=static_cast<float>(width),h=static_cast<float>(height);
        const Vertex vertices[]={{0,0,0,1,0xffffffff,image.l,image.t},{w,0,0,1,0xffffffff,image.r,image.t},
                                 {0,h,0,1,0xffffffff,image.l,image.b},{w,h,0,1,0xffffffff,image.r,image.b}};
        dev.SetTexture(0,image.texture.id);dev.DrawPrimitiveUP(d3dlite::D3DPT_TRIANGLESTRIP,2,vertices,sizeof(Vertex));
    }
    void Tile(d3dlite::Device& dev,const std::string& key,Rect r,float tileW,float tileH) const {
        const auto* found=FindSprite(key);if(!found)return;
        const auto& original=*found;
        QuadBatch tiles(*this,dev,original.texture);
        for(float y=0;y<r.h;y+=tileH)for(float x=0;x<r.w;x+=tileW) {
            const float w=std::min(tileW,r.w-x),h=std::min(tileH,r.h-y);
            Sprite piece=original;
            piece.r=piece.l+(original.r-original.l)*w/tileW;
            piece.b=piece.t+(original.b-original.t)*h/tileH;
            tiles.Add(piece,{r.x+x,r.y+y,w,h});
        }
        tiles.Flush();
    }
    float TextWidth(const std::string& text,float fontScale=1) const {
        float width=0;for(unsigned c:Codepoints(text))width+=glyphs[c].advance*fontScale;return width;
    }
    void Text(d3dlite::Device& dev,const std::string& text,float center,float baseline,float fontScale=1,std::uint32_t color=0xffffe9bc) const {
        const auto codes=Codepoints(text);
        float textWidth=0;
        for(unsigned c:codes)textWidth+=glyphs[c].advance*fontScale;
        QuadBatch letters(*this,dev,font);
        float x=center-textWidth/2;
        for(unsigned c:codes) {
            const auto& g=glyphs[c];
            if(g.w && g.h) {
                Sprite glyph{font,float(g.x)/font.w,float(g.y)/font.h,float(g.x+g.w)/font.w,float(g.y+g.h)/font.h};
                const Rect r{x+g.left*fontScale,baseline-g.top*fontScale,g.w*fontScale,g.h*fontScale};
                letters.Add(glyph,{r.x+1,r.y+1,r.w,r.h},color&0xff000000);letters.Add(glyph,r,color);
            }
            x+=g.advance*fontScale;
        }
        letters.Flush();
    }
    static Rect LoginTransform(Rect r) {return {512+(r.x-512)*2,400+(r.y-411.5f)*2,r.w*2,r.h*2};}
    void LoginNode(d3dlite::Device& dev,const PythonUiNode& node,Rect parent) {
        Rect r{parent.x+node.x,parent.y+node.y,node.width,node.height};
        std::string sprite,down;
        const auto image=node.image.empty()?node.defaultImage:node.image;
        if(!image.empty()) {
            sprite="python:"+image;sprites[sprite]=LoadSprite(dev,image);
            const auto& visual=sprites.at(sprite);
            if(!r.w)r.w=(visual.r-visual.l)*visual.texture.w*node.xScale;
            if(!r.h)r.h=(visual.b-visual.t)*visual.texture.h*node.yScale;
        }
        if(!node.downImage.empty()){down="python:"+node.downImage;sprites[down]=LoadSprite(dev,node.downImage);}
        if(node.horizontalAlign=="center" || node.allAlign=="center")r.x+=(parent.w-r.w)/2;
        else if(node.horizontalAlign=="right")r.x=parent.x+parent.w-node.x;
        if(node.verticalAlign=="center" || node.allAlign=="center")r.y+=(parent.h-r.h)/2;
        else if(node.verticalAlign=="bottom")r.y=parent.y+parent.h-node.y;
        float textCenter=r.x+TextWidth(node.text,.55f)/2,baseline=r.y+13;
        if(node.type=="button") {textCenter=r.x+r.w/2;baseline=r.y+r.h/2+4.5f;}
        else {
            if(node.textHorizontalAlign=="center" || node.allAlign=="center")textCenter=r.x;
            if(node.textVerticalAlign=="center" || node.allAlign=="center")baseline=r.y+4.5f;
        }
        const auto textPosition=LoginTransform({textCenter,baseline,0,0});
        PythonElement element{node.name,node.type,node.text,sprite,down,LoginTransform(r),textPosition.x,textPosition.y};
        if(node.name=="LoginExitButton")loginExit=element.rect;
        if(node.name=="LoginButton")loginConnect=element.rect;
        if(node.name=="ID_EditLine")userField=element.rect;
        if(node.name=="Password_EditLine")passwordField=element.rect;
        login.push_back(std::move(element));
        for(const auto& child:node.children)LoginNode(dev,child,r);
    }
    void PrepareLogin(d3dlite::Device& dev) {
        const auto* python=PythonRuntime::Active();
        if(!python || !python->Ready())throw std::runtime_error(python?python->Error():"Python runtime is unavailable");
        login.clear();loginExit={};
        const auto& layout=python->LoginLayout();bool found=false;
        for(const auto& node:layout.children) {
            if(node.name=="bg1")sprites["python_background"]=LoadSprite(dev,node.image);
            if(node.name=="LoginBoard"){LoginNode(dev,node,{0,0,layout.width,layout.height});found=true;}
        }
        if(!found || loginExit.w<=0)throw std::runtime_error("Original Python login controls missing");
    }
    void DrawLogin(d3dlite::Device& dev) const {
        const auto offset=LoginOffset();
        const auto board=LoginRect(login.front().rect);
        JadePanel(dev,{board.x-10,board.y-13,board.w+20,board.h+18});
        Blit(dev,Jade(0,440,440,100),{board.x+board.w/2-162,board.y-50,324,74});
        for(const auto& node:login) {
            const bool isConnect=node.name=="LoginButton";
            const bool button=isConnect||node.name=="LoginExitButton";
            if(button){
                const bool pressed=isConnect?connectPressed:exitPressed;
                EnamelBar(dev,LoginRect(node.rect),pressed?Enamel::Red:isConnect?Enamel::Active:Enamel::Bronze,
                          isConnect&&!CanConnect()?0xffa5a5a5:0xffffffff);
            }
            if(!node.text.empty())Text(dev,node.text,node.textCenter,node.baseline+offset,button?1.02f:.94f,
                                       isConnect&&!CanConnect()?0xffbdb9aa:button?0xfffff0ca:0xfff6d69c);
            if(node.type=="editline") {
                const bool active=(node.name=="ID_EditLine"&&editing==m2::input::Field::Username)||
                                  (node.name=="Password_EditLine"&&editing==m2::input::Field::Password);
                const Rect field=LoginRect(node.rect);
                EnamelBar(dev,{field.x-6,field.y-1,field.w+12,field.h+2},active?Enamel::Focus:Enamel::Field);
                std::string value=node.name=="ID_EditLine"?username:std::string(Codepoints(password).size(),'*');
                const auto rect=LoginRect(node.rect);const float available=rect.w-8;
                while(!value.empty() && TextWidth(value,1.05f)>available){std::size_t end=1;while(end<value.size() && (static_cast<unsigned char>(value[end])&0xc0)==0x80)++end;value.erase(0,end);}
                const float textWidth=TextWidth(value,1.05f);
                Text(dev,value,rect.x+6+textWidth/2,rect.y+rect.h/2+8,1.05f,0xffeeeeee);
                const bool focused=(node.name=="ID_EditLine" && editing==m2::input::Field::Username) || (node.name=="Password_EditLine" && editing==m2::input::Field::Password);
                if(focused)Text(dev,"|",rect.x+8+textWidth,rect.y+rect.h/2+8,1.05f);
            }
        }
        if(!imeVisible) {
            DrawQuickLogin(dev);
            const auto& message=authMessage.empty()?savedLoginStatus:authMessage;
            if(!message.empty())Text(dev,message,512,638,.67f,auth.GetState()==m2::net::AuthClient::State::Authenticated?0xff9fe29a:0xffe5c6a0);
        }
    }
    void PrepareSelection(d3dlite::Device& dev) {
        const auto* python=PythonRuntime::Active();
        if(!python||!python->Ready())throw std::runtime_error("Falta el fondo de selección");
        for(const auto& node:python->SelectLayout().children)
            if(node.name=="BackGround")sprites["selection_background"]=LoadSprite(dev,node.image);
        if(!sprites.count("selection_background"))throw std::runtime_error("Falta el fondo de selección");
    }
    void ChooseSlot(int value) {
        if(game.GetState()!=m2::net::GameState::Roster||EntryBusy()||value<0||value>=4||value==selectedSlot)return;
        previousPreviewSlot=selectedSlot;selectionChanged=PresentationClock::now();
        selectedSlot=value;focus=selectedSlot;GameReport();Report();
    }
    void StepSelection(int direction){
        ChooseSlot((selectedSlot+direction+4)%4);
    }
    void LeaveSelection() {
        CancelEntry(false);page=2;acceptEdits=true;focus=0;++transitions;GameReport();WorldReport();Report();
    }
    const m2::net::GameCharacter* SelectedCharacter()const {
        if(game.GetState()!=m2::net::GameState::Roster || selectedSlot<0 || selectedSlot>=4)return nullptr;
        const auto& character=game.Characters()[selectedSlot];return character.id?&character:nullptr;
    }
    // Original select/create layout (uiscript selectcharacterwindow.py and
    // createcharacterwindow.py): class name art over a thin board on the left,
    // one character on the courtyard and the dragon swords to browse slots.
    struct SelectLayout {float s=1.45f,left=0,top=0,width=1024,height=768;Rect board,name;float modelX=0,modelBase=600;};
    SelectLayout LayoutSelection(float boardHeight=323){
        SelectLayout l;
        if(scale>0){
            const auto safe=HudSafeArea();
            l.left=(safe[0]-originX)/scale;l.top=(safe[1]-originY)/scale;
            l.width=(safe[2]-safe[0])/scale;l.height=(safe[3]-safe[1])/scale;
        }
        const float bx=l.left+l.width*65.f/800.f,by=l.top+172;
        l.board={bx,by,208*l.s,boardHeight*l.s};
        l.name={bx-24,by-160,282,161};
        l.modelX=l.left+l.width*.66f;l.modelBase=l.top+612;
        const float ay=l.top+l.height*505.f/600.f;
        selectLeft={l.left+l.width*(450.f-66.f)/800.f,ay,192,43};
        selectRight={l.left+l.width*(580.f-22.f)/800.f,ay,192,43};
        slotButtons={};
        return l;
    }
    static const char* ClassKey(unsigned job){
        constexpr std::array<const char*,4> keys{{"class_name_warrior","class_name_assassin","class_name_sura","class_name_shaman"}};
        return keys[job%4];
    }
    void OriginalButton(d3dlite::Device& dev,const char* size,Rect r,const std::string& label,bool pressed,bool enabled=true)const{
        (void)size;
        PillButton(dev,r,label,false,pressed,enabled);
    }
    void ParamSlot(d3dlite::Device& dev,const char*,Rect r,const std::string& value)const{
        UiField(dev,r,false);
        float size=.62f;const float w=TextWidth(value,size);if(w>r.w-8)size*=(r.w-8)/w;
        Text(dev,value,r.x+r.w/2,r.y+r.h/2+8.5f*size,size,0xfff3e6cc);
    }
    void OriginalGauge(d3dlite::Device& dev,Rect r,float fill,const char* color)const{
        DrawSprite(dev,"gauge_slot_left",{r.x,r.y,16,r.h});
        Tile(dev,"gauge_slot_center",{r.x+16,r.y,r.w-32,r.h},16,r.h);
        DrawSprite(dev,"gauge_slot_right",{r.x+r.w-16,r.y,16,r.h});
        const float inner=(r.w-24)*std::clamp(fill,0.f,1.f);
        if(inner>0)Tile(dev,color,{r.x+12,r.y,inner,r.h},16,r.h);
    }
    void DrawSelection(d3dlite::Device& dev){
        const bool roster=game.GetState()==m2::net::GameState::Roster;
        if(creationOpen){DrawCharacterCreation(dev);return;}
        const auto l=LayoutSelection();
        const float s=l.s;
        const auto at=[&](float x,float y,float w,float h){return Rect{l.board.x+x*s,l.board.y+y*s,w*s,h*s};};
        const auto label=[&](const std::string& text,float x,float y){
            Text(dev,text,l.board.x+x*s+TextWidth(text,.62f)/2,l.board.y+y*s+12*s,.62f,0xffe5cb9b);
        };
        const auto* character=SelectedCharacter();
        if(character){
            if(const auto* art=FindSprite(ClassKey(character->job)))Blit(dev,*art,l.name);
            const auto [item,inserted]=rosterPreviews.try_emplace(character->id);
            auto& preview=item->second;
            if(inserted&&character->job<8&&!LoadRosterPreview(preview,*character))
                __android_log_print(ANDROID_LOG_WARN,"M2Assets","Character selection preview unavailable for race %u",unsigned(character->job));
            DrawRosterModel(dev,preview,l.modelX,l.modelBase,420,420,Ease(Seconds(selectionChanged)/.3f),Seconds(selectionStarted));
        }
        ThinBoard(dev,l.board);
        const unsigned empire=game.Empire();
        constexpr std::array<const char*,3> empires{{"Shinsoo","Chunjo","Jinno"}};
        constexpr std::array<const char*,3> flags{{"empire_flag_a","empire_flag_b","empire_flag_c"}};
        if(empire>=1&&empire<=3)DrawSprite(dev,flags[empire-1],at(21,12,64,40));
        ParamSlot(dev,"03",at(100,12,90,18),empire>=1&&empire<=3?empires[empire-1]:"-");
        ParamSlot(dev,"03",at(100,33,90,18),character&&!character->guildName.empty()?character->guildName:"Sin gremio");
        label("Nombre",17,63);ParamSlot(dev,"04",at(60,61,130,18),character?character->name:"Espacio libre");
        label("Nivel",17,89);ParamSlot(dev,"04",at(60,87,130,18),character?std::to_string(character->level):"-");
        const std::string played=character?std::to_string(character->playMinutes/60)+" h "+std::to_string(character->playMinutes%60)+" min":"-";
        label("Tiempo",17,115);ParamSlot(dev,"03",at(100,113,90,18),played);
        const std::array<std::pair<const char*,const char*>,4> rows{{{"Vit","gauge_red"},{"Int","gauge_blue"},{"Fue","gauge_pink"},{"Des","gauge_purple"}}};
        const std::array<unsigned,4> values{{character?character->vitality:0u,character?character->intelligence:0u,
                                             character?character->strength:0u,character?character->dexterity:0u}};
        for(unsigned i=0;i<4;++i){
            const float y=141+26.f*i;
            label(rows[i].first,17,y);
            OriginalGauge(dev,at(47,y+4,100,7),values[i]/90.f,rows[i].second);
            ParamSlot(dev,"00",at(151,y-2,39,18),character?std::to_string(values[i]):"-");
        }
        selectStart=at(14,249,180,25);
        selectExit=at(105,284,88,21);
        const bool canCreate=roster&&FreeCreationSlot()>=0;
        if(character)PillButton(dev,selectStart,"Entrar",selectStartPressed,true,roster);
        else PillButton(dev,selectStart,canCreate?"Crear personaje":"Sin espacio",selectStartPressed,false,canCreate);
        OriginalButton(dev,"large",selectExit,"Salir",selectExitPressed);
        if(roster){
            DrawSprite(dev,selectArrowPressed==-1?"select_prev_down":"select_prev",selectLeft);
            DrawSprite(dev,selectArrowPressed==1?"select_next_down":"select_next",selectRight);
            Text(dev,"Espacio "+std::to_string(selectedSlot+1)+" / 4",(selectLeft.x+selectRight.x+selectRight.w)/2,selectLeft.y-12,.6f,0xfff3e6cc);
        }else Text(dev,gameMessage.empty()?"Conectando al canal...":gameMessage,l.modelX,l.top+360,.82f);
        if(!selectionError.empty())Text(dev,selectionError,l.board.x+l.board.w/2,l.board.y+l.board.h+26,.62f,0xffffbd8d);
    }
    bool WorldTransferView()const{
        return game.WorldTransfer().pending||game.Code().rfind("WORLD_TRANSFER_",0)==0;
    }
    // QA-only wall times on the render thread. No GPU fences or player data.
    using FrameClock=std::chrono::steady_clock;
    FrameClock::time_point frameStart{},previousFrameStart{};
    void DrawWorld(d3dlite::Device& dev) {
        const bool profile=qaTerrainControls&&game.GetState()==m2::net::GameState::World;
        auto mark=frameStart;
        const auto stage=[&]()->long long{
            if(!profile)return 0;
            const auto now=FrameClock::now();
            const auto us=std::chrono::duration_cast<std::chrono::microseconds>(now-mark).count();
            mark=now;
            return us;
        };
        const auto updateUs=stage();
        questMarkerVisible=lootMarkerVisible=false;
        if(WorldTransferView()){
            ResetFlameStrikeCamera();
            Background(dev,"python_background");
            DrawLoadingSpinner(dev,512,236);
            Board(dev,{222,282,580,144});
            Text(dev,game.WorldTransfer().pending?(game.WorldTransfer().fromSelection?"Entrando al mundo":"Cambiando de mapa"):"Traslado interrumpido",512,329,.88f);
            const auto& message=game.Message();
            Text(dev,message,512,376,std::min(.68f,540.f/std::max(1.f,TextWidth(message))));
            NpcButton(dev,worldBack,"Volver",worldBackPressed);
            DrawQuestTravel(dev);
            return;
        }
        terrainView.SetFog(fogEnvironment);actorView.SetFog(fogEnvironment);darkSummonView.SetFog(fogEnvironment);playerView.SetFog(fogEnvironment);remoteGearView.SetFog(fogEnvironment);groundView.SetFog(fogEnvironment);
        FrameFlagBase();
        const auto cameraNow=std::chrono::steady_clock::now();
        const float cameraDelta=cameraFrame.time_since_epoch().count()?std::clamp(std::chrono::duration<float>(cameraNow-cameraFrame).count(),0.f,.1f):0.f;
        cameraFrame=cameraNow;
        auto eye=camera.EyeOffset();
        terrainCameraLift=m2::input::GroundClearance(std::hypot(eye[0],eye[1]),eye[2],terrainCameraLift,cameraDelta,
            [&](float t,float& relative){
                if(!terrainScene.Height(localPosition.x+eye[0]*t,localPosition.y-eye[1]*t,relative))return false;
                relative-=localHeight;
                return true;
            });
        eye[2]+=terrainCameraLift;
        float eyeGround=0;
        if(WorldHeight(localPosition.x+eye[0],localPosition.y-eye[1],eyeGround))
            eye[2]=std::max(eye[2],eyeGround-localHeight+40.f);
        const m2::world::CollisionVec focus{localPosition.x,-localPosition.y,localHeight+80};
        m2::world::CollisionVec desired{focus[0]+eye[0],focus[1]+eye[1],focus[2]+eye[2]};m2::world::CollisionHit cameraHit;
        cameraCollisionFraction=1;cameraCollisionProperty=0;
        cameraUnobstructedDistance=std::sqrt(eye[0]*eye[0]+eye[1]*eye[1]+eye[2]*eye[2]);
        bool cameraBlocked=worldCollision.Sweep(focus,desired,50,cameraHit);m2::world::CollisionHit treeHit;
        if(treeCollision.Sweep(focus,desired,50,treeHit)&&(!cameraBlocked||treeHit.fraction<cameraHit.fraction)){cameraHit=treeHit;cameraBlocked=true;}
        if(cameraBlocked){
            cameraCollisionFraction=cameraHit.fraction;cameraCollisionProperty=cameraHit.property;++cameraCollisionFrames;
        }
        const float cameraScale=camera.ResolveObstruction(cameraCollisionFraction,cameraDelta);
        for(auto& offset:eye)offset*=cameraScale;
        cameraEffectiveDistance=std::sqrt(eye[0]*eye[0]+eye[1]*eye[1]+eye[2]*eye[2]);
        terrainView.SetEyeOffset(eye);
        frameActorTime=m2::net::GameClient::ActorTimeMs();frameActorSeconds=visualSeconds;remoteBowStepBudget=4;
        auto renderFocus=ActorPosition();
        if(game.GetState()==m2::net::GameState::World&&terrainScene.Ready()){
            const auto wave=SampleFlameStrikeCamera(frameActorTime);
            for(unsigned i=0;i<renderFocus.size();++i)renderFocus[i]+=wave[i];
        }else ResetFlameStrikeCamera();
        terrainView.SetFocusPosition(renderFocus);
        const m2::world::CollisionVec cameraPosition{
            renderFocus[0]+eye[0],renderFocus[1]+eye[1],renderFocus[2]+80.f+eye[2]};
        terrainView.PrepareCamera(width,height);
        const auto cameraUs=stage();
        BeginActorFrame();
        const auto ground=CollectGroundItems();
        const auto collectUs=stage();
        // Uploads and scene passes share a single known EGL entry state.
        std::optional<m2fxgl::State> worldEntry(std::in_place,width,height);
        const auto setupUs=stage();
        UpdateStreamedModels(ground,*worldEntry);
        const auto streamUs=stage();
        characterView.SetTransitionClock(BowRootClock(std::chrono::steady_clock::now()));
        UpdateBowLocomotion();
        auto renderPose=LocalCastRenderPose(LocalAttackRenderPose(),frameActorTime);
        const double quickAttackElapsed=modelSeconds-(classSkillMotionEnds-1.5);
        const bool hidden=skillAnimating&&characterView.CurrentAnimation()=="gungsin"&&
            quickAttackElapsed>=.061538&&quickAttackElapsed<.457692;
        auto localAnimation=hidden?std::nullopt:characterView.PreparePose(LocalPoseTime());
        const auto mountKey=MountedKey();
        std::optional<CharacterView::PreparedPose> horsePose;
        rideClip.clear();
        if(localAnimation&&!mountKey.empty()&&actorView.HasModel(mountKey)){
            const std::string gait=moving?(runMode?"run":"walk"):"idle";
            const auto& tracks=actorAssets.at(mountKey).saddles;
            const auto track=tracks.find(gait);
            m2::model::FrameSample sample;
            m2::model::Matrix4 seat;
            if(track!=tracks.end()&&SampleRemoteHandFrame(track->second,frameActorSeconds,true,sample)&&
               m2::model::SampleAttachment(track->second,sample,0,seat)){
                const bool swinging=strike.Active()&&m2::input::MountedStyle(strikeStyle)&&
                    characterView.CurrentAnimation()==AttackClip(strikeStyle,strike.Step());
                auto rider=swinging?localAnimation:characterView.PrepareAnimation("ride_"+gait,frameActorSeconds,true,nullptr);
                if(rider)horsePose=actorView.PrepareAnimation(mountKey,gait,frameActorSeconds,true,nullptr);
                if(horsePose){localAnimation=std::move(rider);renderPose.tilt=seat;rideClip=swinging?characterView.CurrentAnimation():gait;}
            }
        }
        const auto localWeapon=localAnimation?SampleLocalWeaponFrame(renderPose,*localAnimation,rideClip.rfind("attack_",0)==0?std::string{}:rideClip):LocalWeaponFrame{};
        const auto poseUs=stage();
        const auto prepareUs=cameraUs+collectUs+streamUs+poseUs;
        long long shadowUs=0,terrainUs=0,objectsUs=0,treesUs=0,actorsUs=0,playerUs=0,waterUs=0;
        long long skyUs=0,groundUs=0,charactersUs=0;
        {
            // Each subpass restores the same bindings before the next begins.
            const auto& entry=*worldEntry;
            const m2::world::CollisionVec origin{localPosition.x,-localPosition.y,localHeight};
            const bool canReuse=shadowReusable && origin==lastShadowOrigin && !moving && !skillAnimating &&
                !strike.Active() && !touchControls.StickHeld() && !touchControls.AttackHeld() &&
                mountKey.empty() && dynamicShadow.Ready() && dynamicShadow.Texture()!=0;
            const auto interval=previousFrameStart==FrameClock::time_point{}?0:
                std::chrono::duration_cast<std::chrono::microseconds>(frameStart-previousFrameStart).count();
            if(!shadowCadence.Step(interval,canReuse)){
                DrawDynamicShadows(renderPose,localAnimation,localWeapon,&entry,mountKey,horsePose);
                lastShadowOrigin=origin;
            }
            shadowUs=stage();
            if(terrainView.Ready()){
                const bool towerDeck=objectView.Ready()&&objectView.Stats().placements>0&&
                    terrainScene.Center().mapName=="metin2_map_deviltower1"&&objectsMap==terrainScene.Center().mapName;
                terrainView.Draw(width,height,&entry,towerDeck);
                terrainUs=stage();
                objectView.Draw(terrainView.WorldToClip(),terrainScene.Cells(),width,height,fogEnvironment,false,&entry);
                objectsUs=stage();
                treeView.Draw(terrainView.WorldToClip(),terrainScene.Cells(),width,height,fogEnvironment,cameraPosition,float(frameActorSeconds),&entry);
                treesUs=stage();
                skyView.Draw(terrainView.WorldToClip(),width,height,std::chrono::duration<double>(std::chrono::steady_clock::now()-skyStarted).count(),&entry);
            }
            skyUs=stage();
            DrawGroundItems(ground,entry);
            groundUs=stage();
            if(game.GetState()==m2::net::GameState::World&&!actorAssets.empty())DrawActors(entry);else pickCandidates.clear();
            charactersUs=stage();
            actorsUs=skyUs+groundUs+charactersUs;
            if(characterView.Ready()) {
                const auto previousBodyDraws=characterView.Stats().draws,previousWeaponDraws=weaponDraws;
                characterView.SetFog(fogEnvironment);
                actorShadowLocalTint=ActorTint(localPosition.x,localPosition.y);
                if(localAnimation){
                    CharacterView::DrawPass pass(width,height,&entry);
                    const bool horseDrawn=horsePose&&actorView.DrawPrepared(mountKey,*horsePose,terrainView.WorldToClip(),
                        renderPose.position,renderPose.heading,width,height,actorShadowLocalTint,nullptr,&pass);
                    if(horseDrawn)++horseDraws;
                    characterView.DrawPrepared(*localAnimation,terrainView.WorldToClip(),renderPose.position,renderPose.heading,
                                               width,height,actorShadowLocalTint,renderPose.tilt?&*renderPose.tilt:nullptr,&pass);
                    if(characterView.Stats().draws>previousBodyDraws)CountActorTint(actorShadowLocalTint);
                    if(horseDrawn&&characterView.Stats().draws>previousBodyDraws)++riderDraws;
                    const auto gearBefore=weaponDraws;
                    DrawWeapon(renderPose,localWeapon,pass);
                    if(horseDrawn&&weaponDraws>gearBefore)++mountedGearDraws;
                }
                if(characterView.CurrentAnimation().rfind("attack",0)==0)++strikeDraws;
                {
                    m2fxgl::EffectPass preparation(&entry);
                    DrawLocalDarkStrikePrep(renderPose);DrawLocalSpiritStrikePrep(renderPose);
                    DrawLocalDarkOrbPrep(renderPose);DrawLocalDispelPrep(renderPose);DrawLocalFlyingTalismanPrep();
                    DrawLocalLightningShotPrep(renderPose);DrawLocalLightningClawPrep(renderPose);
                }
                DrawLocalFireArrowPrep(renderPose);DrawLocalAmbushEffects(renderPose);DrawLocalFlameStrikeEffects(renderPose);
                DrawLocalFlameSpiritSummon(renderPose);
                if(localFlameSpirit)DrawFlameSpiritOrbit(*localFlameSpirit,renderPose);
                DrawDarkProtection(localDarkProtection,renderPose);
                DrawLocalDarkSummonCast(renderPose);
                DrawLocalFear(renderPose);
                DrawLocalDispelAura(renderPose);
                DrawSpinEffects();DrawPulseEffects();DrawStrikeEffects();DrawStompEffects();DrawSwordShotEffects();
                const auto* skill=m2::net::OffensiveSkillRule(game.OffensiveSkill().id);
                // Match the motion actually selected by StartOffensiveAnimation.
                // Non-warrior projectiles use class clips instead of rule.clip.
                const char* offensiveClip=skill?OriginalClassSkillMotion(skill->id):nullptr;
                if(!offensiveClip&&skill)offensiveClip=skill->clip;
                if(offensiveClip&&skillAnimating&&skillAnimation==offensiveClip&&
                   characterView.CurrentAnimation()==offensiveClip&&characterView.Stats().draws>previousBodyDraws){
                    ++offensiveDraws;
                    if(weaponDraws>previousWeaponDraws&&weaponFrame==characterView.Stats().sampledFrame)
                        ++offensiveSyncedDraws;
                }
                if(strike.Active()&&characterView.CurrentAnimation()==AttackClip(strikeStyle,strike.Step())&&characterView.Stats().draws>previousBodyDraws){
                    comboRenderMask|=1u<<strike.Step();
                    if(weaponDraws>previousWeaponDraws&&weaponFrame==characterView.Stats().sampledFrame)comboSyncMask|=1u<<strike.Step();
                }
            }
            DrawLocalBodyWarriorEffect();
            DrawQuickAttackEffects();
            DrawRollingDaggerEffects();
            {
                m2fxgl::EffectPass poison(&entry);
                DrawPoisonCloudEffects();
            }
            DrawDragonShots();
            DrawDragonRoars();
            DrawLightningCalls();
            DrawGuildFlags();
            DrawRemoteWarriorEffects();
            DrawDragonSwirls(renderPose);
            DrawDarkAuras();
            DrawDarkAuraAim();
            playerUs=stage();
            const auto waterPose=waterAnimation.Update(std::uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()));
            waterView.Draw(terrainView.WorldToClip(),cameraPosition,width,height,fogEnvironment,waterFogSplit,waterPose,&entry);
            objectView.Draw(terrainView.WorldToClip(),terrainScene.Cells(),width,height,fogEnvironment,true,&entry);
            portalGlow.Draw(skyMap,terrainView.WorldToClip(),localPosition.x,localPosition.y,visualSeconds,width,height,&entry);
            worldEntry.reset();
            waterUs=stage();
        }
        // Check time-sensitive melee events between the 3D scene and HUD.
        UpdateRenderedStrike("after_scene");
        const auto strikeUs=stage();
        frameCameraEye=cameraPosition;
        dev.BeginUiPass();
        DrawWalkMarker(dev,frameCameraEye);
        DrawQuestWaypointMarker(dev,frameCameraEye);
        DrawLootApproachMarker(dev,frameCameraEye);
        DrawCombatTargetMarker(dev,frameCameraEye);
        dev.EndUiPass();
        const auto markersUs=stage();
        // Route probes are only for automated movement tests. An arrival can
        // start an attack in this frame. Leave both searches pending until idle.
        if(!camera.Active()&&!strike.Active()&&!bowAttack.Active()&&!touchControls.AttackHeld()){
            FindWalkTest();
            FindSeamTest();
        }
        const auto routesUs=stage();
        FindTargetTest();
        const auto targetUs=stage();
        const auto probesUs=strikeUs+markersUs+routesUs+targetUs;
        float px=0,py=0;
        if(!characterView.Ready() && terrainView.ProjectSpawn(px,py) && scale>0 && px>=0 && px<=1 && py>=0 && py<=1)
            DrawSprite(dev,"world_position",{(px*width-originX)/scale-12,(py*height-originY)/scale-12,24,24});
        DrawTargetedBasicSlash(dev,renderPose);DrawBasicBowFlight(dev,cameraPosition);DrawClassOffensiveEffect(dev,cameraPosition);DrawRemoteClassProjectiles(dev,cameraPosition);DrawRemoteBasicSwings(dev,cameraPosition);DrawRemoteMeleeSkills(dev);DrawBuffCue(dev);DrawRemoteSkillAuras(dev,cameraPosition);DrawFingerStrikeEffects();PruneAmbushEffects();DrawOriginalClassFlights(cameraPosition);DrawFlameSpiritProjectiles(renderPose);
        const auto skillsUs=stage();
        DrawExperienceFlights(dev);
        const auto experienceUs=stage();
        // Marker and effect work can span the start of a contact window.
        // Recheck before opening the exclusive HUD pass, still on the game thread.
        UpdateRenderedStrike("before_hud");
        const auto beforeHudUs=stage();
        const auto effectsUs=skillsUs+experienceUs+beforeHudUs;
        dev.BeginUiPass(true);
        DrawDamagePopups(dev);DrawPlayerHud(dev);DrawCompass(dev);
        visiblePlayers.clear();
        frameActors.clear();
        frameActorRenders.clear();
        DrawTarget(dev);
        DrawCombatNotice(dev);
        const auto indicatorsUs=stage();
        if(!terrainError.empty()) {
            Board(dev,{242,294,540,130});Text(dev,"No se pudo cargar este mapa",512,342,.85f);
            Text(dev,"Prueba con otra ubicación del personaje",512,385,.61f);
        }
        if(!modelError.empty()){Board(dev,{242,294,540,130});Text(dev,"No se pudo cargar el personaje",512,342,.85f);Text(dev,"Revisa el diagnóstico del modelo",512,385,.61f);}
        else if(RecoveringLocalBody()){DrawLoadingSpinner(dev,512,312);Text(dev,"Recuperando personaje...",512,365,.76f);}
        if(!actorError.empty()){Board(dev,{242,294,540,130});Text(dev,"No se pudieron cargar los habitantes",512,342,.85f);Text(dev,"Revisa el diagnóstico de actores",512,385,.61f);}
        if(WorldMenuButtonsVisible()){
            MenuIconButton(dev,SettingsButtonRect(),"menu_system","Ajustes",settingsButtonPressed);
            MenuIconButton(dev,InventoryButtonRect(),"menu_inventory","Inventario",inventoryPressed==1);
            MenuIconButton(dev,LootButtonRect(),"menu_loot",LootButtonLabel(),lootButtonPressed,pendingLoot!=0);
        }
        DrawMobileControls(dev);DrawSkillButtons(dev);
        DrawNpc(dev);
        DrawInventory(dev);
        DrawWorldActions(dev);DrawSkills(dev);DrawQuestTravel(dev);DrawCharacter(dev);DrawJournal(dev);
        DrawChat(dev);
        if(CanRecenterCamera())NpcButton(dev,CameraCenterButton(),"Centrar cámara",cameraCenterPressed);
        DrawQuickPotions(dev);DrawDirectRoute(dev);DrawPinnedQuest(dev);
        if(settingsOpen)DrawSettings(dev);
        dev.EndUiPass();
        if(profile){
            const auto controlsUs=stage();
            const auto uiUs=effectsUs+indicatorsUs+controlsUs;
            const long long frameUs=std::chrono::duration_cast<std::chrono::microseconds>(frameStart-previousFrameStart).count();
            __android_log_print(ANDROID_LOG_INFO,"M2Frame",
                "frame=%lld update=%lld prepare=%lld setup=%lld shadows=%lld terrain=%lld objects=%lld trees=%lld actors=%lld player=%lld water=%lld probes=%lld ui=%lld effects=%lld indicators=%lld controls=%lld sky=%lld ground_items=%lld characters=%lld"
                " after_scene=%lld markers=%lld routes=%lld target_test=%lld skills=%lld experience=%lld before_hud=%lld camera=%lld collect=%lld stream=%lld pose=%lld hud_calls=%u hud_batches=%u visual_us=%lld",
                frameUs,updateUs,prepareUs,setupUs,shadowUs,terrainUs,objectsUs,treesUs,actorsUs,playerUs,waterUs,probesUs,uiUs,effectsUs,indicatorsUs,controlsUs,skyUs,groundUs,charactersUs,
                strikeUs,markersUs,routesUs,targetUs,skillsUs,experienceUs,beforeHudUs,cameraUs,collectUs,streamUs,poseUs,dev.UiSubmissions(),dev.UiBatches(),static_cast<long long>(visualClock.DeltaUs()));
        }
    }
    void ThinBoard(d3dlite::Device& dev,Rect r)const{
        JadePanel(dev,r,true);
    }
    static const char* CameraDirectionLabel(m2::input::CameraDirection direction){
        switch(direction){
        case m2::input::CameraDirection::Left:return "Izquierda";
        case m2::input::CameraDirection::Right:return "Derecha";
        case m2::input::CameraDirection::Behind:return "Detrás";
        case m2::input::CameraDirection::Ahead:return "Al frente";
        }
        return "";
    }
    std::string TargetLocation(const m2::net::GameActor& actor)const{
        const auto& map=terrainScene.Center();
        const auto pose=m2::net::GameClient::SampleActorAt(actor,frameActorTime);
        const float x=pose.x-map.baseX,y=pose.y-map.baseY;
        const float dx=x-localPosition.x,dy=y-localPosition.y;
        const double distance=std::hypot(double(dx),double(dy));
        auto label=FormatRouteDistance(distance);
        float ground=pose.z,sx=0,sy=0;
        const bool groundKnown=WorldHeight(x,y,ground);
        if(!m2::world::ProjectTerrain(terrainView.WorldToClip(),x,-y,ground+82,sx,sy))
            return label+" · "+CameraDirectionLabel(camera.DirectionTo(dx,dy));
        if(m2::net::IsAttackableMeleeTarget(actor,game.Target())&&BasicAttackWeaponEquipped()){
            if(distance>BasicAttackReach())return label+" · Acércate";
            if(groundKnown){
                label+=CombatTargetLineBlocked(x,y,ground)?" · Obstáculo":" · Al alcance";
            }
        }
        return label;
    }
    struct TargetHealthTrail {
        std::uint32_t vid=0,generation=0,started=0;
        unsigned hp=0;
        float startHp=0;

        float VisibleHp(std::uint32_t now)const {
            constexpr float durationMs=320.f;
            const float remaining=std::max(0.f,1.f-std::uint32_t(now-started)/durationMs);
            return hp+(startHp-hp)*remaining*remaining;
        }

        float Update(const m2::net::GameActor& actor,unsigned confirmedHp,std::uint32_t now){
            if(vid!=actor.vid||generation!=actor.generation||confirmedHp>hp){
                *this={actor.vid,actor.generation,now,confirmedHp,float(confirmedHp)};
            }else if(confirmedHp<hp){
                const float previous=VisibleHp(now);
                startHp=previous;
                hp=confirmedHp;
                started=now;
            }
            return VisibleHp(now);
        }
    } targetHealthTrail;

    void DrawTarget(d3dlite::Device& dev) {
        const auto* actor=SelectedActor();
        if(!actor||!TargetBoardVisible()){targetHealthTrail={};return;}
        const auto r=TargetRect();ThinBoard(dev,r);
        const bool showHp=m2::net::IsCombatTargetType(actor->type)&&game.Target().hpKnown;
        if(!showHp)targetHealthTrail={};
        std::string name=targetName.empty()?"Objetivo":targetName;
        if((m2::net::IsCombatTargetType(actor->type)||m2::net::IsPlayerActor(*actor))&&targetLevel)name="Lv. "+std::to_string(targetLevel)+" "+name;
        const float nameX=showHp?r.x+104:r.x+180;
        const float available=showHp?176.f:310.f;
        float fontScale=.70f;
        const float nameWidth=TextWidth(name,fontScale);
        if(nameWidth>available)fontScale*=available/nameWidth;
        Text(dev,name,nameX,r.y+30,fontScale);
        if(terrainScene.Ready()&&characterView.Ready()){
            const auto location=TargetLocation(*actor);
            float locationScale=.59f;
            const float locationWidth=TextWidth(location,locationScale);
            if(locationWidth>available)locationScale*=available/locationWidth;
            Text(dev,location,showHp?nameX:r.x+r.w/2,r.y+53,locationScale,0xffe5cb9b);
        }
        const auto close=TargetCloseRect();DrawSprite(dev,targetClosePressed?"target_close_down":"target_close",{close.x+10,close.y+10,20,20});
        if(actor->type==1)NpcButton(dev,TalkRect(),pendingNpc?"Acercándose...":"Hablar",talkPressed);
        if(game.World().arenaMode==m2::net::ArenaMode::None&&m2::net::IsPlayerActor(*actor)&&actor->empire==game.World().empire)
        {
            const auto box=TargetDuelRect();
            const bool active=actor->pvpFightWithLocal;
            if(active||actor->duel==m2::net::DuelState::Requested||game.Target().vid!=actor->vid){
                const auto status=game.Target().vid!=actor->vid?"Seleccionando...":TargetDuelLabel();
                Text(dev,status,box.x+box.w/2,box.y+25,.70f,active?0xffffad80:0xffeed39d);
            }else NpcButton(dev,box,TargetDuelLabel(),targetDuelPressed);
        }
        if(m2::net::IsCombatTargetType(actor->type)){
            NpcButton(dev,TargetNextRect(),"Siguiente",targetNextPressed);
            NpcButton(dev,TargetLookRect(),"Mirar",targetLookPressed);
            if(CanApproachTarget()){
                const bool stopping=targetApproach.vid!=0;
                NpcButton(dev,TargetApproachRect(),stopping?"Detener":"Acercarse",
                          targetApproachPressed&&stopTargetApproachOnPress==stopping);
            }
        }
        if(showHp){
            const Rect gauge{r.x+202,r.y+23,130,7};
            DrawSprite(dev,"gauge_slot_left",{gauge.x,gauge.y,16,7});
            Tile(dev,"gauge_slot_center",{gauge.x+16,gauge.y,gauge.w-32,7},16,7);
            DrawSprite(dev,"gauge_slot_right",{gauge.x+gauge.w-16,gauge.y,16,7});
            const auto hpPercent=std::min(unsigned(game.Target().hpPercent),100u);
            const float pixelsPerPercent=(gauge.w-24)/100.f;
            const float fill=pixelsPerPercent*hpPercent;
            if(fill>0)Tile(dev,"gauge_red",{gauge.x+12,gauge.y,fill,7},16,7);
            const float trailHp=targetHealthTrail.Update(*actor,hpPercent,frameActorTime);
            if(trailHp>hpPercent){
                const Sprite solid{{0,1,1},0,0,1,1};
                const float trailWidth=pixelsPerPercent*(trailHp-hpPercent);
                Blit(dev,solid,{gauge.x+12+fill,gauge.y,trailWidth,7},0xffdfa34a);
            }
            Text(dev,std::to_string(hpPercent)+"%",gauge.x+gauge.w/2,r.y+53,.68f);
        }
    }
    void Board(d3dlite::Device& dev,Rect r)const{
        JadePanel(dev,r,false);
    }
#include "NpcUi.inc"
#include "InventoryUi.inc"
#include "InventoryComparisonUi.inc"
#include "InventoryFilterUi.inc"
#include "QuickPotionsUi.inc"
#include "WalkingMarkerUi.inc"
#include "WeaponView.inc"
#include "GroundItemsView.inc"
    bool DeferModelUpload(ModelUpload kind){
        if(!modelUploadUsed)return false;
        ++modelUploadStats[static_cast<std::size_t>(kind)].deferred;
        return true;
    }
    std::chrono::steady_clock::time_point BeginModelUpload(ModelUpload kind){
        modelUploadUsed=true;
        nextModelUpload=(static_cast<std::size_t>(kind)+1)%ModelUploadCount;
        return std::chrono::steady_clock::now();
    }
    void FinishModelUpload(ModelUpload kind,std::chrono::steady_clock::time_point started){
        const auto elapsed=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now()-started).count());
        auto& stats=modelUploadStats[static_cast<std::size_t>(kind)];
        ++stats.attempts;
        stats.totalUs+=elapsed;
        stats.peakUs=std::max(stats.peakUs,elapsed);
    }
    bool UploadStreamedModel(ModelUpload kind,ActorView& view,const std::string& key,ActorView::PreparedModel&& model,
                             std::string& error,const std::set<std::string>& keep,bool* retryable,
                             const std::vector<bool>& cutouts={}){
        const auto started=BeginModelUpload(kind);
        const bool uploaded=view.AddPreparedModel(key,std::move(model),error,keep,retryable,cutouts);
        FinishModelUpload(kind,started);
        return uploaded;
    }
    std::unique_ptr<ActorView::PendingUpload> BeginStreamedModel(ModelUpload kind,ActorView& view,const std::string& key,
        ActorView::PreparedModel&& model,std::string& error,const std::set<std::string>& keep,bool* retryable,
        const std::vector<bool>& cutouts={}){
        const auto started=BeginModelUpload(kind);
        auto pending=view.BeginPreparedUpload(key,std::move(model),keep,error,retryable,cutouts);
        FinishModelUpload(kind,started);
        return pending;
    }
    ActorView::UploadProgress StepStreamedModel(ModelUpload kind,ActorView& view,ActorView::PendingUpload& model,std::string& error,const m2fxgl::State* entry=nullptr){
        const auto started=BeginModelUpload(kind);
        const auto progress=view.StepPreparedUpload(model,StreamedTransferBytesPerTurn,error,entry);
        FinishModelUpload(kind,started);
        return progress;
    }
    void UpdateStreamedModels(const std::vector<GroundCandidate>& ground,const m2fxgl::State& entry){
        modelUploadUsed=false;
        if(streamingPaused.load(std::memory_order_relaxed)||game.GetState()!=m2::net::GameState::World||!terrainScene.Ready())return;
        const auto first=nextModelUpload;
        for(std::size_t offset=0;offset<ModelUploadCount;++offset){
            switch(static_cast<ModelUpload>((first+offset)%ModelUploadCount)){
                case ModelUpload::Actor:
                    if(recoveringRequiredActors)AdvanceRequiredActorRecovery();
                    else UpdateActorResidency();
                    break;
                case ModelUpload::Player: LoadVisiblePlayerModel(); break;
                case ModelUpload::Equipment: LoadVisiblePlayerEquipment(); break;
                case ModelUpload::Ground: UpdateGroundLoads(ground,entry); break;
                case ModelUpload::Summon: UpdateDarkSummonModels(); break;
                case ModelUpload::LocalWeapon: UpdateLocalWeaponModel(); break;
                case ModelUpload::LocalBody: UpdateLocalBody(); break;
                case ModelUpload::Neighbor: AdvanceNeighborUpload(entry); break;
                case ModelUpload::Count: break;
            }
        }
        StartRequestedModelPreparations();
    }
    void RequestModelPreparation(ModelUpload kind,std::function<void()> start){
        // Admission happens after all categories have polled their current uploads.
        modelPreparationRequests[static_cast<std::size_t>(kind)]=std::move(start);
    }
    void CancelUnneededPreparation(ModelUpload kind,std::atomic_bool& cancelled){
        if(!cancelled.exchange(true,std::memory_order_relaxed))
            ++modelUploadStats[static_cast<std::size_t>(kind)].preparationCancelled;
    }
    WorldMemoryPolicy memoryPolicy;
    std::uint64_t idleEvictions=0,pressureTrims=0;
    void MaintainModelCaches(){
        const bool pressure=modelTrimRequested.load(std::memory_order_relaxed);
        if(!pressure && page!=4)return;
        const bool busy=!ready || terrainEntryJob || terrainEntryUpload || terrainRecoveryPending ||
                        recoveringRequiredActors || OutstandingModelPreparations()!=0;
        if(!memoryPolicy.Due(frameStart,busy,pressure))return;
        if(pressure){
            modelTrimRequested.exchange(false,std::memory_order_relaxed);
            ++pressureTrims;
            EvictUnusedModels();
            diagnosticWriter.ReleasePages();
            return;
        }
        auto released=streamActorModels?actorView.TrimColdModel():0;
        if(!released){
            released=remoteGearView.TrimColdModel();
            if(released)PruneRemoteArmorAssets();
        }
        if(!released)released=groundView.TrimColdModel();
        if(released){
            ++idleEvictions;
            modelTrimEvictedBytes+=released;
        }
    }
    void TrimModelCaches(){
        CancelTerrainEntry();
        CancelNeighborLoad();
        CancelLocalWeaponLoad();
        CancelLocalBodyLoad();
        if(actorDecodeJob)actorDecodeJob->cancelled->store(true,std::memory_order_relaxed);
        if(remotePlayerJob)remotePlayerJob->cancelled->store(true,std::memory_order_relaxed);
        if(remoteEquipmentJob)remoteEquipmentJob->cancelled->store(true,std::memory_order_relaxed);
        if(groundLoadJob)groundLoadJob->cancelled->store(true,std::memory_order_relaxed);
        if(darkSummonModelJob)darkSummonModelJob->cancelled->store(true,std::memory_order_relaxed);
        pendingActorUpload.reset();
        remotePlayerUpload.reset();
        remoteEquipmentUpload.reset();
        groundUpload.reset();
        darkSummonModelUpload.reset();
        EvictUnusedModels();
    }
    void EvictUnusedModels(){
        ++modelCacheTrims;
        if(eglGetCurrentContext()==EGL_NO_CONTEXT)return;
        if(streamActorModels)modelTrimEvictedBytes+=actorView.TrimUnusedModels();
        modelTrimEvictedBytes+=remoteGearView.TrimUnusedModels();
        modelTrimEvictedBytes+=groundView.TrimUnusedModels();
        PruneRemoteArmorAssets();
    }
    unsigned OutstandingModelPreparations()const{
        return unsigned(bool(actorDecodeJob||pendingActorUpload))+
               unsigned(bool(remotePlayerJob||remotePlayerUpload))+
               unsigned(bool(remoteEquipmentJob||remoteEquipmentUpload))+
               unsigned(bool(groundLoadJob||groundUpload))+
               unsigned(bool(darkSummonModelJob||darkSummonModelUpload))+
               unsigned(bool(localWeaponJob||localWeaponUpload))+
               unsigned(bool(localBodyJob||localBodyUpload))+
               unsigned(bool(neighborJob));
    }
    void StartRequestedModelPreparations(){
        const auto first=nextModelPreparation;
        for(std::size_t offset=0;offset<ModelUploadCount;++offset){
            const auto index=(first+offset)%ModelUploadCount;
            auto start=std::exchange(modelPreparationRequests[index],{});
            if(!start)continue;
            const auto kind=static_cast<ModelUpload>(index);
            const bool remoteBusy=(kind==ModelUpload::Player&&remoteEquipmentJob)||
                                  (kind==ModelUpload::Equipment&&remotePlayerJob);
            if(remoteBusy||OutstandingModelPreparations()>=MaxOutstandingModelPreparations){
                ++modelUploadStats[index].preparationDeferred;
                continue;
            }
            nextModelPreparation=(index+1)%ModelUploadCount;
            start();
            peakModelPreparations=std::max(peakModelPreparations,OutstandingModelPreparations());
        }
    }
    std::string ModelUploadReport()const{
        constexpr std::array<const char*,ModelUploadCount> names{"actors","players","equipment","ground","summons","local_weapon","local_armor","terrain_neighbor"};
        const std::array<const ActorView*,ModelUploadCount> views{
            &actorView,&playerView,&remoteGearView,&groundView,&darkSummonView,&weaponView,nullptr,nullptr};
        std::ostringstream out;
        out<<",\"streamed_model_preparation_limit\":"<<MaxOutstandingModelPreparations
           <<",\"streamed_model_cache_trims\":"<<modelCacheTrims
           <<",\"streamed_model_idle_evictions\":"<<idleEvictions
           <<",\"streamed_model_pressure_trims\":"<<pressureTrims
           <<",\"streamed_model_trim_evicted_bytes\":"<<modelTrimEvictedBytes
           <<",\"streamed_model_preparations\":"<<OutstandingModelPreparations()
           <<",\"streamed_model_preparations_peak\":"<<peakModelPreparations
           <<",\"streamed_model_uploads\":{";
        for(std::size_t i=0;i<names.size();++i){
            if(i)out<<',';
            const auto& stats=modelUploadStats[i];
            out<<Quote(names[i])<<":{\"attempts\":"<<stats.attempts<<",\"total_us\":"<<stats.totalUs
               <<",\"peak_us\":"<<stats.peakUs<<",\"deferred_frames\":"<<stats.deferred
               <<",\"preparation_deferred_frames\":"<<stats.preparationDeferred
               <<",\"preparation_cancelled\":"<<stats.preparationCancelled;
            if(views[i]){
                const auto memory=views[i]->Memory();
                out<<",\"gpu_budget_bytes\":"<<memory.budgetBytes
                   <<",\"gpu_resident_bytes\":"<<memory.residentBytes
                   <<",\"gpu_reserved_bytes\":"<<memory.reservedBytes
                   <<",\"transfer_remaining_bytes\":"<<memory.transferRemainingBytes;
            }
            out<<'}';
        }
        out<<'}';
        return out.str();
    }
#include "ArmorView.inc"
#include "BattleUi.inc"
#include "WorldActionsUi.inc"
#include "MobileControlsUi.inc"
#include "PlayerHudUi.inc"
#include "FieldUi.inc"
#include "ChatUi.inc"
#include "PartyUi.inc"
#include "WhisperUi.inc"
#include "SocialUi.inc"
#include "CommerceUi.inc"
#include "MarketUi.inc"
#include "MarketDraw.inc"
#include "DamageUi.inc"
#include "CharacterUi.inc"
#include "QuestJournalUi.inc"
#include "QuestTravelUi.inc"
#include "SkillUi.inc"
#include "OffensiveUi.inc"
#include "BodyWarriorEffects.inc"
#include "QuickAttackEffects.inc"
#include "RollingDaggerEffects.inc"
#include "PoisonCloudEffects.inc"
#include "EffectUi.inc"
#include "GuildFlagUi.inc"
#include "FingerStrikeEffects.inc"
#include "DragonShotEffects.inc"
#include "DragonRoarEffects.inc"
#include "LightningCallEffects.inc"
#include "AmbushEffects.inc"
#include "DarkStrikeEffects.inc"
#include "NinjaBowUi.inc"
#include "SpiritStrikeEffects.inc"
#include "DarkOrbEffects.inc"
#include "DispelEffects.inc"
#include "FlyingTalismanEffects.inc"
#include "LightningShotEffects.inc"
#include "LightningClawEffects.inc"
#include "FireArrowEffects.inc"
#include "DragonSwirl.inc"
#include "FlameStrikeEffects.inc"
#include "FlameSpiritEffects.inc"
#include "DarkProtectionEffects.inc"
#include "DarkSummon.inc"
#include "FearEffects.inc"
#include "DarkAura.inc"
#include "GameAudioUi.inc"
#include "SwordShotUi.inc"
};

GameResources::GameResources():impl_(new Impl){}
GameResources::~GameResources(){
    impl_->JoinNeighborLoad();
    impl_->JoinTerrainEntry();
    impl_->JoinLocalBodyLoad();
    impl_->JoinLocalWeaponLoad();
    impl_->JoinDarkSummonLoad();
    impl_->JoinGroundLoad();
    impl_->JoinRemotePlayer();
    impl_->JoinRemoteEquipment();
    impl_->JoinActorDecoding();
}
bool GameResources::Init(d3dlite::Device& dev,ANativeActivity* activity) {
    auto& a=*impl_;
    a.JoinNeighborLoad();
    a.JoinTerrainEntry();
    a.JoinLocalBodyLoad();
    a.JoinLocalWeaponLoad();
    a.JoinDarkSummonLoad();
    a.JoinGroundLoad();
    a.JoinRemotePlayer();
    a.JoinRemoteEquipment();
    a.JoinActorDecoding();
    a.ResetActorDecoding();
    a.recoveringRequiredActors=false;
    a.terrainRecoveryPending=false;
    a.activity=activity;a.directory=activity->internalDataPath?activity->internalDataPath:"";
    a.error.clear();a.ready=false;a.textures.clear();a.sprites.clear();a.records.clear();a.packs.clear();a.exitPressed=false;
    ++a.initializations;
    a.Report();
    try {
        if(a.directory.empty())throw std::runtime_error("Falta el directorio privado de Android");
        a.LoadConnection();m2::input::ConfigureTestInput(activity);
        a.Font(dev);a.LoadSettings();a.PrepareExperienceOrb(dev);a.PrepareDamageDigits(dev);a.LoadJade(dev);a.PrepareHudArt(dev);a.PrepareClickArt(dev);
        a.Stage("ETC.pck",a.etc);a.Stage("icon.pck",a.icons);a.Stage("root.pck",a.root);
        a.Stage("uiscript.pck",a.scripts);a.Stage("locale.pck",a.locale);
        a.Stage("OutdoorA1.pck",a.outdoorA);a.Stage("OutdoorB1.pck",a.outdoorB);a.Stage("OutdoorC1.pck",a.outdoorC);a.Stage("OutdoorA3.pck",a.outdoorA3);
        a.Stage("OutdoorB3.pck",a.outdoorB3);a.Stage("OutdoorC3.pck",a.outdoorC3);
        a.Stage("PC.pck",a.playerPc);a.Stage("pc2.pck",a.playerPc2);
        a.Stage("NPC.pck",a.npcPack);a.Stage("Monster.pck",a.monsterPack);
        a.shopAtlas={};a.shopAtlasRevision=~0u;a.shopIcons.clear();a.inventoryAtlas={};a.inventoryIconIds.clear();a.inventoryIcons.clear();a.LoadItemLabels();
        if(!a.LoadWeaponCatalog())throw std::runtime_error("Catálogo de armas incompatible");a.weaponVnum=~0u;
        if(!a.LoadArmorCatalog())throw std::runtime_error("Catálogo de armaduras incompatible");
        if(!a.LoadBattleCatalog())throw std::runtime_error("Catálogo de combate incompatible");
        if(!a.LoadAnimationSounds())__android_log_print(ANDROID_LOG_WARN,"M2Audio","Animation audio catalog unavailable");
        if(!a.LoadSpinEffects())throw std::runtime_error("Efectos originales de Giro incompatibles");
        if(!a.LoadDarkStrikeEffects())throw std::runtime_error("Preparacion de Golpe oscuro incompatible: "+a.darkStrikeError);
        if(!a.LoadSpiritStrikeEffects())throw std::runtime_error("Efectos de Golpe espiritual incompatibles: "+a.spiritStrikeError);
        if(!a.LoadDarkOrbEffects())throw std::runtime_error("Efectos de Orbe oscuro incompatibles: "+a.darkOrbError);
        if(!a.LoadDispelEffects())throw std::runtime_error("Efectos de Anular magia incompatibles: "+a.dispelError);
        if(!a.LoadFlyingTalismanEffects()||!a.LoadFlyingTalismanFlight())throw std::runtime_error("Preparacion de Talisman volador incompatible: "+a.flyingTalismanError);
        if(!a.LoadLightningShotEffects())throw std::runtime_error("Efectos de Tiro relampago incompatibles: "+a.lightningShotError);
        if(!a.LoadNinjaBow())throw std::runtime_error("Arco original incompatible: "+a.ninjaBowError);
        if(!a.LoadFireArrowEffects())throw std::runtime_error("Preparacion de Flecha de fuego incompatible: "+a.fireArrowError);
        if(!a.LoadFlameStrikeEffects())throw std::runtime_error("Efectos de Golpe de Llama incompatibles: "+a.flameStrikeError);
        if(!a.LoadDragonSwirlEffects())throw std::runtime_error("Efectos de Remolino de Dragón incompatibles: "+a.dragonSwirlError);
        if(!a.LoadFlameSpiritEffects())throw std::runtime_error("Efectos de Espiritu de la llama incompatibles: "+a.flameSpiritError);
        if(!a.LoadDarkProtectionEffects())throw std::runtime_error("Efectos de Protección oscura incompatibles: "+a.darkProtectionError);
        if(!a.LoadFearEffects())throw std::runtime_error("Efectos de Miedo incompatibles: "+a.fearError);
        if(!a.LoadDarkAuraEffects())throw std::runtime_error("Efectos de Aura oscura incompatibles: "+a.darkAuraError);
        if(!a.LoadFingerStrikeEffects())throw std::runtime_error("Efectos de Golpe de dedo incompatibles: "+a.fingerStrikeError);
        if(!a.LoadAmbushEffects())throw std::runtime_error("Efectos de Emboscada incompatibles: "+a.ambushEffectError);
        if(!a.LoadPulseEffects())throw std::runtime_error("Efectos originales de Pulso incompatibles: "+a.pulseEffectError);
        if(!a.LoadLightningClaw(a.error))throw std::runtime_error("Garra del relámpago incompatible: "+a.error);
        if(!a.LoadLightningCall(a.error))throw std::runtime_error("Llamada del relámpago incompatible: "+a.error);
        if(!a.LoadDragonRoar(a.error))throw std::runtime_error("Rugido del Dragón incompatible: "+a.error);
        if(!a.LoadDragonShot(a.error))throw std::runtime_error("Disparo del Dragón incompatible: "+a.error);
        if(!a.LoadPoisonCloudEffects(a.error))throw std::runtime_error("Efectos de Nube tóxica incompatibles: "+a.error);
        if(!a.LoadRollingDaggerEffects(a.error))throw std::runtime_error("Efectos de Daga rodante incompatibles: "+a.error);
        if(!a.LoadQuickAttackEffects(a.error))throw std::runtime_error("Efectos de Ataque rápido incompatibles: "+a.error);
        if(!a.LoadBodyWarriorEffects(a.error))throw std::runtime_error("Efectos de Guerrero corporal incompatibles: "+a.error);
        if(!a.LoadStrikeEffects())throw std::runtime_error("Efectos originales de Golpe incompatibles: "+a.strikeEffectError);
        if(!a.LoadStompEffects())throw std::runtime_error("Efectos originales de Tocón incompatibles: "+a.stompEffectError);
        if(!a.LoadSwordShotEffects())throw std::runtime_error("Efectos originales de Golpe de espada incompatibles: "+a.swordShotEffectError);
        std::vector<unsigned char> script;
        if(!a.root.Read("game.py",script,&a.error))throw std::runtime_error(a.error);
        a.records["game.py"]="{\"entry\":\"game.py\",\"pack\":\"root.pck\",\"resource_bytes\":"+std::to_string(script.size())+
            ",\"resource_sha256\":"+Quote(Hash(script.data(),script.size()))+"}";
        auto sprite=[&](const std::string& key,const std::string& path){a.sprites[key]=a.LoadSprite(dev,path);};
        sprite("quick_check",std::string(Ui)+"public/check_image.sub");
        sprite("button",std::string(Ui)+"public/large_button_01.sub");
        sprite("button_down",std::string(Ui)+"public/large_button_03.sub");
        sprite("button_over",std::string(Ui)+"public/large_button_02.sub");
        sprite("equipment",std::string(Ui)+"game/windows/equipment_base.sub");
        sprite("slot",std::string(Ui)+"public/slot_base.sub");
        sprite("world_position",std::string(Ui)+"minimap/playermark.sub");
        sprite("stick_ring",std::string(Ui)+"game/taskbar/gauge.sub");
        sprite("hud_board",std::string(Ui)+"game/taskbar/gauge.sub");
        sprite("hud_exp_board",std::string(Ui)+"game/taskbar/exp_gauge.sub");
        sprite("hud_exp_point",std::string(Ui)+"game/taskbar/exp_gauge_point.sub");
        for(unsigned i=1;i<=7;++i)for(const auto* role:{"hp","sp","st"})
            sprite(std::string("hud_")+role+"_"+std::to_string(i),std::string(Ui)+"pattern/"+role+"gauge/0"+std::to_string(i)+".tga");
        a.PreparePlayerHud();
        // The original gauge begins with the empty metallic orb (54x47).
        auto& stick=a.sprites.at("stick_ring");stick.r=stick.l+(stick.r-stick.l)*54.f/158.f;
        const auto gradedIcon=[&](const char* job,unsigned id,const char* name){
            const auto key="skill_"+std::to_string(id);
            const auto path=std::string(Ui)+"skill/"+job+"/"+name+"_0";
            for(unsigned i=1;i<=3;++i)
                sprite(i==1?key:key+"_g"+std::to_string(i),path+std::to_string(i)+".sub");
        };
        for(const auto& rule:m2::net::SelfSkillRules)
            if(!rule.job&&rule.clip)gradedIcon("warrior",rule.id,rule.clip);
        for(const auto& rule:m2::net::OffensiveRules)
            if(!rule.job&&rule.clip)gradedIcon("warrior",rule.id,rule.clip);
        const auto loadSkillIcons=[&](const char* job,const auto& skills){
            for(const auto& [id,icon]:skills)
                sprite("skill_"+std::to_string(id),std::string(Ui)+"skill/"+job+"/"+icon+"_01.sub");
        };
        for(const auto& [id,name]:Impl::NinjaSkillIcons)gradedIcon("assassin",id,name);
        loadSkillIcons("sura",Impl::SuraSkillIcons);
        for(const auto& [id,name]:std::array<std::pair<unsigned,const char*>,2>{{
            {m2::net::DarkSummonSkillId,"invocar_01.tga"},{m2::net::DarkAuraSkillId,"aura_01.tga"}}}){
            std::vector<std::uint8_t> bytes;
            DecodedTexture image;
            if(!a.AssetBytes(std::string("sura-skills/")+name,bytes,a.error,64*1024)||
               !DecodeTexture(bytes.data(),bytes.size(),image,a.error,64*1024))
                throw std::runtime_error(a.error);
            a.sprites["skill_"+std::to_string(id)]={a.Upload(dev,image),0,0,1,1};
        }
        loadSkillIcons("shaman",Impl::ShamanSkillIcons);
        sprite("touch_attack",std::string(Ui)+"game/taskbar/mouse_button_attack_01.sub");
        sprite("touch_attack_down",std::string(Ui)+"game/taskbar/mouse_button_attack_03.sub");
        sprite("touch_target",std::string(Ui)+"game/taskbar/mouse_button_auto_attack_01.sub");
        sprite("touch_target_down",std::string(Ui)+"game/taskbar/mouse_button_auto_attack_03.sub");
        // Original taskbar art for the round world menu buttons.
        sprite("menu_character",std::string(Ui)+"game/taskbar/character_button_01.sub");
        sprite("menu_inventory",std::string(Ui)+"game/taskbar/inventory_button_01.sub");
        sprite("menu_skills",std::string(Ui)+"game/taskbar/mouse_button_skill_01.sub");
        sprite("menu_system",std::string(Ui)+"game/taskbar/system_button_01.sub");
        sprite("menu_loot","icon/item/money.tga");
        for(const auto& part:std::vector<std::pair<std::string,std::string>>{
            {"corner_lefttop","Corner_LeftTop"},{"corner_leftbottom","Corner_LeftBottom"},
            {"corner_righttop","Corner_RightTop"},{"corner_rightbottom","Corner_RightBottom"},
            {"line_left","Line_Left"},{"line_right","Line_Right"},{"line_top","Line_Top"},{"line_bottom","Line_Bottom"}})
            sprite("target_"+part.first,std::string(Ui)+"pattern/ThinBoard_"+part.second+".tga");
        sprite("target_close",std::string(Ui)+"public/close_button_01.sub");
        sprite("target_close_down",std::string(Ui)+"public/close_button_03.sub");
        sprite("character_value",std::string(Ui)+"public/Parameter_Slot_03.sub");
        constexpr std::array<const char*,8> portraits{
            "warrior_m","assassin_w","sura_m","shaman_w","warrior_w","assassin_m","sura_w","shaman_m"};
        for(unsigned race=0;race<portraits.size();++race)
            sprite("face"+std::to_string(race),std::string("icon/face/")+portraits[race]+".tga");
        const std::string characterArt=std::string(Ui)+"game/windows/";
        sprite("character_portrait_frame",characterArt+"box_face.sub");
        sprite("character_plus",characterArt+"btn_plus_up.sub");
        sprite("character_plus_over",characterArt+"btn_plus_over.sub");
        sprite("character_plus_down",characterArt+"btn_plus_down.sub");
        sprite("character_plus_disabled",characterArt+"btn_plus_dis.sub");
        sprite("quest_slot",std::string(Ui)+"game/quest/slot_base.sub");
        sprite("quest_letter",std::string(Ui)+"game/quest/slot_button_02.sub");
        for(const auto* part:{"board_base","board_line_top","board_line_bottom","board_line_left","board_line_right",
                             "board_corner_lefttop","board_corner_righttop","board_corner_leftbottom","board_corner_rightbottom"})
            sprite(part,std::string(Ui)+"pattern/"+part+".tga");
        // Target life gauge (pattern/gauge_*.tga); missing before 1.0.42 and crashed on skill hits.
        for(const auto* part:{"gauge_red","gauge_slot_left","gauge_slot_center","gauge_slot_right"})
            sprite(part,std::string(Ui)+"pattern/"+part+".tga");
        // Optional original art: a missing file is logged and never blocks the game.
        auto optional=[&](const std::string& key,const std::string& path){
            try{a.sprites[key]=a.LoadSprite(dev,path);}
            catch(const std::exception& failure){__android_log_print(ANDROID_LOG_WARN,"M2Assets","optional sprite %s: %s",key.c_str(),failure.what());}
        };
        for(unsigned i=0;i<24;++i){
            const std::string frame=(i<10?"0":"")+std::to_string(i);
            optional("loading_"+frame,std::string(Ui)+"intro/loading/"+frame+".sub");
        }
        for(const auto* job:{"warrior","assassin","sura","shaman"})
            optional(std::string("class_name_")+job,std::string("locale/es/ui/select/name_")+job+".sub");
        for(const auto* flag:{"a","b","c"})optional(std::string("empire_flag_")+flag,std::string(Ui)+"intro/empire/empireflag_"+flag+".sub");
        for(const auto* size:{"large","middle","small"})for(const auto* state:{"01","02","03"})
            optional(std::string(size)+"_button_"+state,std::string(Ui)+"public/"+size+"_button_"+state+".sub");
        for(const auto* slot:{"00","03","04"})optional(std::string("param_slot_")+slot,std::string(Ui)+"public/parameter_slot_"+slot+".sub");
        for(const auto* color:{"gauge_blue","gauge_pink","gauge_purple"})optional(color,std::string(Ui)+"pattern/"+color+".tga");
        // Original window art for the touch windows (buttons, tabs, values, plus, close).
        sprite("stone_button",std::string(Ui)+"public/xlarge_button_01.sub");
        sprite("stone_button_over",std::string(Ui)+"public/xlarge_button_02.sub");
        sprite("stone_button_down",std::string(Ui)+"public/xlarge_button_03.sub");
        sprite("window_tab",std::string(Ui)+"game/windows/tab_button_large_01.sub");
        sprite("window_tab_over",std::string(Ui)+"game/windows/tab_button_large_02.sub");
        sprite("window_tab_active",std::string(Ui)+"game/windows/tab_button_large_03.sub");
        sprite("bigplus",std::string(Ui)+"game/windows/btn_bigplus_up.sub");
        sprite("bigplus_over",std::string(Ui)+"game/windows/btn_bigplus_over.sub");
        sprite("bigplus_down",std::string(Ui)+"game/windows/btn_bigplus_down.sub");
        sprite("value_slot",std::string(Ui)+"public/parameter_slot_05.sub");
        sprite("money_icon",std::string(Ui)+"game/windows/money_icon.sub");
        sprite("target_close_over",std::string(Ui)+"public/close_button_02.sub");
        sprite("logo_metin",std::string(Ui)+"intro/login/metin2_logo_1.sub");
        sprite("logo_two",std::string(Ui)+"intro/login/metin2_logo_2.sub");
        sprite("select_prev",std::string(Ui)+"intro/select/dragon_left_button_01.sub");
        sprite("select_prev_down",std::string(Ui)+"intro/select/dragon_left_button_03.sub");
        sprite("select_next",std::string(Ui)+"intro/select/dragon_right_button_01.sub");
        sprite("select_next_down",std::string(Ui)+"intro/select/dragon_right_button_03.sub");
        sprite("title_left",std::string(Ui)+"pattern/titlebar_left.tga");
        sprite("title_center",std::string(Ui)+"pattern/titlebar_center.tga");
        sprite("title_right",std::string(Ui)+"pattern/titlebar_right.tga");
        a.PrepareLogin(dev);a.PrepareSelection(dev);
        a.terrainRecoveryPending=a.page==4&&a.terrainScene.Ready();
        if(a.terrainRecoveryPending){
            a.terrainError.clear();
            a.actorError.clear();
        }
        if(a.page==4&&a.characterModel.vertexCount){
            a.localBodyMode=a.armorKey.empty()?Impl::LocalBodyMode::RecoverBase:Impl::LocalBodyMode::RecoverArmor;
            a.modelError.clear();
        }
        // Recreating the EGL context rebuilds the same large staging buffers.
        ReleaseLoadingPages();
        a.ready=true;
        if(a.introStarted==Impl::PresentationClock::time_point{})a.introStarted=Impl::PresentationClock::now();
        __android_log_print(ANDROID_LOG_INFO,"M2Assets","original resources: PASS; packs=%zu resources=%zu; context=%d",a.packs.size(),a.records.size(),a.initializations);
    } catch(const std::exception& error) {
        a.error=error.what();__android_log_print(ANDROID_LOG_ERROR,"M2Assets","original resources: FAIL; %s",a.error.c_str());
    }
    a.Report();a.GameReport();a.WorldReport();return a.ready;
}
void GameResources::Term() {
    auto& a=*impl_;
    a.JoinNeighborLoad();
    a.JoinTerrainEntry();
    a.JoinLocalBodyLoad();
    a.JoinLocalWeaponLoad();
    a.JoinDarkSummonLoad();
    a.JoinGroundLoad();
    a.ResetGroundModels();
    a.ResetActorDecoding();
    a.recoveringRequiredActors=false;
    a.JoinActorDecoding();
    a.JoinRemotePlayer();
    a.JoinRemoteEquipment();
    a.camera.CancelGesture();a.groundPressed=a.worldBackPressed=a.settingsButtonPressed=a.targetClosePressed=a.targetNextPressed=a.targetLookPressed=a.targetDuelPressed=a.targetApproachPressed=false;a.spinEffects.Destroy();a.pulseEffects.Destroy();a.fingerStrikeEffects.Destroy();a.ambushEffects.Destroy();a.ResetAmbushEffects();a.darkStrikeEffects.Destroy();a.spiritStrikeView.Destroy();a.darkOrbView.Destroy();a.dispelView.Destroy();a.ResetDispelAuras();a.darkStrikeFlightView.Destroy();a.darkStrikeParticleView.Destroy();a.flyingTalismanEffects.Destroy();a.flyingTalismanFlightView.Destroy();a.flyingTalismanImpactView.Destroy();a.lightningShotEffects.Destroy();a.lightningShotImpactView.Destroy();a.fireArrowEffects.Destroy();a.ninjaArrowView.Destroy();a.arrowImpactView.Destroy();a.repeatedFlightView.Destroy();a.ResetNinjaBow();a.flameStrikeEffects.Destroy();a.dragonSwirlView.Destroy();a.ResetDragonSwirls();a.flameSpiritEffects.Destroy();a.flameSpiritImpactEffects.Destroy();a.flameSpiritSummonEffects.Destroy();a.darkProtectionView.Destroy();a.fearView.Destroy();a.ResetFearEffects();a.darkAuraView.Destroy();a.darkAuraSmoke={};a.darkAuraSurfaces.clear();a.CancelDarkAuraAim();a.poisonBeamView.Destroy();for(auto& view:a.lightningClawViews)view.Destroy();a.lightningJumpVisuals.clear();a.lightningCallView.Destroy();a.lightningCalls.clear();a.dragonRoarView.Destroy();a.localDragonRoar.reset();a.dragonShotView.Destroy();a.localDragonShot.reset();a.dragonDefenders.clear();a.poisonCloudView.Destroy();a.poisonArrowView.Destroy();a.localPoisonCloud.reset();a.remotePoisonClouds.clear();a.rollView.Destroy();a.localRollTrail.reset();a.remoteRollTrails.clear();a.quickAttackView.Destroy();a.quickAttackEffect.reset();a.remoteQuickAttackEffects.clear();a.bodySkillView.Destroy();a.bodySkillStarted.reset();a.ResetGuildFlags();a.strikeEffects.Destroy();a.stompEffects.Destroy();a.swordShotView.Destroy();a.swordShotParticles.Destroy();a.spinEffectPlaying=false;a.rosterPreviews.clear();a.creationPreview.view.Destroy();a.creationPreviewRace=8;a.actorView.Destroy();a.darkSummonView.Destroy();a.ResetPlayerModels();a.weaponView.Destroy();a.characterView.Destroy();a.dynamicShadow.Destroy();a.actorShadowCells.clear();a.actorShadowSha.clear();a.actorShadowMap.clear();a.actorShadowLocalTint={1,1,1};a.actorShadowTintedDraws=0;a.waterView.Destroy();a.treeView.Destroy();a.objectView.Destroy();a.skyView.Destroy();a.terrainView.Destroy();a.ready=false;a.textures.clear();a.sprites.clear();a.font={};a.etc.Close();a.icons.Close();a.root.Close();a.locale.Close();a.scripts.Close();a.outdoorA.Close();a.outdoorB.Close();a.outdoorC.Close();a.outdoorA3.Close();a.outdoorB3.Close();a.outdoorC3.Close();a.playerPc.Close();a.playerPc2.Close();a.npcPack.Close();a.monsterPack.Close();
    // Full allocator scan only while the surface is gone. Never on a live frame.
    if(android_get_device_api_level()>=34)mallopt(M_PURGE_ALL,0);
    else ReleaseLoadingPages();
}
void GameResources::Resize(int width,int height,const ARect& content) {
    auto& a=*impl_;if(width<=0 || height<=0)return;
    int l=std::clamp(content.left,0,width),t=std::clamp(content.top,0,height);
    int r=std::clamp(content.right,l,width),b=std::clamp(content.bottom,t,height);
    if(r<=l || b<=t){l=t=0;r=width;b=height;}
    if(a.width==width && a.height==height && (a.imeVisible || b-t<height*.7f) && a.safeContent.bottom>a.safeContent.top) {
        l=a.safeContent.left;t=a.safeContent.top;r=a.safeContent.right;b=a.safeContent.bottom;
    } else a.safeContent={l,t,r,b};
    const float scale=std::min((r-l)/CanvasWidth,(b-t)/CanvasHeight);
    const float x=l+((r-l)-CanvasWidth*scale)/2,y=t+((b-t)-CanvasHeight*scale)/2;
    if(a.width==width && a.height==height && a.scale==scale && a.originX==x && a.originY==y)return;
    a.CancelChatGesture();
    a.CancelMobileControls();a.camera.CancelGesture();a.groundPressed=a.worldBackPressed=a.settingsButtonPressed=a.targetClosePressed=a.targetNextPressed=a.targetLookPressed=a.targetDuelPressed=a.targetApproachPressed=false;
    a.worldMenuPressed=a.quickLoginPressed=0;
    a.width=width;a.height=height;a.scale=scale;a.originX=x;a.originY=y;a.worldWalkTest={};a.worldSeamTest={};a.seamSearchAttempted=a.walkSearchAttempted=false;a.Report();a.GameReport();
}
void GameResources::Draw(d3dlite::Device& dev) {
    auto& a=*impl_;
    a.previousFrameStart=a.frameStart;
    a.frameStart=Impl::FrameClock::now();
    a.Pump();
    a.MaintainModelCaches();
    a.ReapCancelledActorDecode();
    a.ReapCancelledPlayerModel();
    a.ReapCancelledEquipment();
    a.ReapCancelledGroundLoad();
    a.ReapCancelledDarkSummonLoad();
    a.ReapCancelledLocalWeapon();
    a.ReapCancelledLocalBody();
    using namespace d3dlite;
    dev.SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    dev.SetRenderState(D3DRS_ZENABLE,0);dev.SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    dev.SetRenderState(D3DRS_ALPHABLENDENABLE,1);dev.SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);dev.SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
    if(!a.ready) {
        if(a.font.id){
            const bool mapFailed=a.page==4&&a.terrainScene.Ready()&&(!a.terrainError.empty()||!a.actorError.empty());
            a.Text(dev,mapFailed?"No se pudo recuperar el mapa":"No se pudieron cargar los recursos",512,368);
            a.Text(dev,"Revisa el registro de desarrollo",512,408,.8f);
        }
        a.FlushPeriodicWorldReport();
        return;
    }
    const bool recoveringTerrain=a.terrainRecoveryPending;
    a.AdvanceTerrainEntry();
    if(recoveringTerrain){
        a.Background(dev,"python_background");
        if(a.ready){
            a.DrawLoadingSpinner(dev,512,312);
            a.Text(dev,"Recuperando mapa...",512,365,.76f);
        }else a.Text(dev,"No se pudo recuperar el mapa",512,368);
        a.FlushPeriodicWorldReport();
        dev.SetTexture(0,0);
        return;
    }
    const auto gameState=a.game.GetState();
    if(a.recoveringRequiredActors&&(gameState==m2::net::GameState::Loading||gameState==m2::net::GameState::Entering)){
        a.modelUploadUsed=false;
        a.AdvanceRequiredActorRecovery();
    }else a.AdvanceWorldBody();
    a.UpdateStartPresentation();
    a.AdvanceNeighborLoad();
    if(a.page==0)a.DrawIntro(dev);
    else if(a.page==2){
        const float loginTime=float(Impl::Seconds(a.introStarted));
        const float shiftY=std::max(a.LoginOffset()*a.scale,-float(a.imeBottom));
        a.BackgroundZoom(dev,"python_background",1.02f+.02f*std::sin(loginTime*.12f),shiftY);
        a.Vignette(dev,.8f);
        a.DrawEmbers(dev,loginTime,1.f,18);
        a.DrawLogin(dev);
    }else if(a.page==3){
        a.Background(dev,"selection_background");
        a.DrawSelection(dev);
    }else if(a.page==4&&a.entryPhase!=Impl::EntryPhase::Loading){
        if(!a.terrainView.Ready())a.Background(dev,"python_background");
        a.DrawWorld(dev);
        if(a.WorldMenuOpen())a.DrawWorldMenu(dev);
    }
    a.DrawEntryTransition(dev);
    a.FlushPeriodicWorldReport();
    dev.SetTexture(0,0);
}
void GameResources::Motion(m2::input::TouchAction action,int changedId,const std::vector<m2::input::TouchPoint>& touches,std::int64_t eventNs) {
    auto& a=*impl_;if(!a.ready||a.scale<=0)return;
    const bool wasMenuOpen=a.WorldMenuOpen();
    a.Pump();if((wasMenuOpen&&!a.WorldMenuOpen())||a.EntryBusy()||a.terrainRecoveryPending)return;
    const auto point=touches.empty()?m2::input::TouchPoint{}:touches.front();
    int legacy=AMOTION_EVENT_ACTION_CANCEL;
    if(action==m2::input::TouchAction::Down)legacy=AMOTION_EVENT_ACTION_DOWN;
    else if(action==m2::input::TouchAction::Up)legacy=AMOTION_EVENT_ACTION_UP;
    else if(action==m2::input::TouchAction::Move)legacy=AMOTION_EVENT_ACTION_MOVE;
    if(a.page!=4){a.camera.CancelGesture();Input(touches.size()==1?legacy:AMOTION_EVENT_ACTION_CANCEL,point.x,point.y);return;}
    if(a.WorldMenuOpen()){Input(touches.size()==1?legacy:AMOTION_EVENT_ACTION_CANCEL,point.x,point.y);return;}
    if(a.DarkAuraTouch(action,changedId,touches))return;
    if(action==m2::input::TouchAction::Cancel){a.CancelChatGesture();a.settingsPressed=-1;a.CancelMobileControls();a.WorldReport();a.Report();return;}
    if(a.WorldTransferView()||a.journalOpen||a.characterOpen||a.WorldActionModal()||!a.ShowMobileControls()){a.CancelMobileControls(false);Input(touches.size()==1?legacy:AMOTION_EVENT_ACTION_CANCEL,point.x,point.y);return;}
    auto layout=a.MobileLayout();
    if(action==m2::input::TouchAction::Down||action==m2::input::TouchAction::PointerDown){
        // A press on a world button never becomes the floating joystick.
        const auto pressed=std::find_if(touches.begin(),touches.end(),[&](const auto& p){return p.id==changedId;});
        if(pressed!=touches.end()){
            const float lx=(pressed->x-a.originX)/a.scale,ly=(pressed->y-a.originY)/a.scale;
            if(a.WorldUiHit(lx,ly)&&!a.MobileUiHit(lx,ly))layout.stickZone={};
        }
    }
    const auto routed=a.touchControls.Touch(action,changedId,touches,layout);
    if(!a.touchControls.AttackHeld())a.strike.ReleaseHold();
    if(routed.stickStarted)a.BeginStickInput();
    if(routed.stickReleased)a.SuspendManualMovement();
    if(routed.cameraEvent){
        bool allowed=true;for(const auto& p:routed.cameraPoints)if(a.WorldUiHit((p.x-a.originX)/a.scale,(p.y-a.originY)/a.scale))allowed=false;
        const auto result=a.camera.Touch(routed.cameraAction,routed.cameraChanged,routed.cameraPoints,a.width,a.height,7*a.scale,allowed);
        if(result.cancelSingle)a.CancelWorldPresses();
        if(result.forwardSingle&&!routed.cameraPoints.empty()){
            const auto finger=std::find_if(routed.cameraPoints.begin(),routed.cameraPoints.end(),[&](const auto& p){return p.id==routed.cameraChanged;});
            const auto p=finger==routed.cameraPoints.end()?routed.cameraPoints.front():*finger;
            int single=routed.cameraAction==m2::input::TouchAction::Down?AMOTION_EVENT_ACTION_DOWN:routed.cameraAction==m2::input::TouchAction::Up?AMOTION_EVENT_ACTION_UP:AMOTION_EVENT_ACTION_MOVE;
            Input(single,p.x,p.y);
        }
        if(result.changed){a.worldWalkTest={};a.worldSeamTest={};}
        if(result.finished){a.walkSearchAttempted=a.seamSearchAttempted=false;}
    }
    if(routed.target)a.CycleEnemy();
    if(routed.attackStarted)a.StartTouchAttack(eventNs);
    if(routed.skill>=0)a.UseSkillSlot(unsigned(routed.skill));
    if(action!=m2::input::TouchAction::Move){a.WorldReport();a.Report();}
}
void GameResources::Input(int action,float x,float y) {
    auto& a=*impl_;if(!a.ready || a.scale<=0)return;
    const bool wasMenuOpen=a.WorldMenuOpen();
    a.Pump();if((wasMenuOpen&&!a.WorldMenuOpen())||a.EntryBusy()||a.terrainRecoveryPending)return;
    const float screenX=x,screenY=y;
    x=(x-a.originX)/a.scale;y=(y-a.originY)/a.scale;
    if(a.page==4) {
        if(a.WorldMenuOpen()){a.WorldMenuInput(action,x,y);return;}
        if(a.settingsOpen){a.SettingsInput(action,x,y);return;}
        if(a.chatOpen||a.chatPressed||(action==AMOTION_EVENT_ACTION_DOWN&&a.WorldToolbarAvailable()&&(Inside(a.ChatButton(),x,y)||Inside(a.PartyButton(),x,y)||Inside(a.FieldButton(),x,y)))){
            a.ChatInput(action,x,y);return;
        }
        if(a.WorldTransferView()){
            const bool stop=a.questTravel&&Inside(a.QuestTravelStopRect(),x,y);
            const bool back=Inside(a.worldBack,x,y);
            if(action==AMOTION_EVENT_ACTION_DOWN){
                a.questStopPressed=stop;
                a.worldBackPressed=back;
            }else if(action==AMOTION_EVENT_ACTION_MOVE){
                a.questStopPressed&=stop;
                a.worldBackPressed&=back;
            }else{
                if(action==AMOTION_EVENT_ACTION_UP){
                    if(stop&&a.questStopPressed)a.CancelQuestTravel("Recorrido detenido.");
                    else if(back&&a.worldBackPressed)a.LeaveSelection();
                }
                a.questStopPressed=a.worldBackPressed=false;
            }
            return;
        }
        if(a.journalOpen){a.JournalInput(action,x,y);return;}
        if(a.characterOpen){a.CharacterInput(action,x,y);return;}
        if(a.skillsOpen){a.SkillInput(action,x,y);return;}
        if(a.WorldActionModal()){
            if(action==AMOTION_EVENT_ACTION_DOWN){++a.taps;a.actionPressed=a.WorldActionControl(x,y);a.lootPressedVid=a.LootVid(a.actionPressed);}
            else if(action==AMOTION_EVENT_ACTION_MOVE){if(a.WorldActionControl(x,y)!=a.actionPressed){a.actionPressed=0;a.lootPressedVid=0;}}
            else if(action==AMOTION_EVENT_ACTION_UP){const auto control=a.actionPressed;const auto vid=a.lootPressedVid;a.actionPressed=0;a.lootPressedVid=0;if(control&&a.WorldActionControl(x,y)==control)a.ActivateWorldAction(control,vid);}
            else {a.actionPressed=0;a.lootPressedVid=0;}
            a.groundPressed=a.worldBackPressed=a.settingsButtonPressed=a.targetClosePressed=a.targetNextPressed=a.targetLookPressed=a.targetDuelPressed=a.targetApproachPressed=a.talkPressed=a.attackPressed=a.lootButtonPressed=false;a.inventoryPressed=0;return;
        }
        if(a.ItemOverlay()){
            a.InventoryTouch(action,x,y);
            a.groundPressed=a.worldBackPressed=a.settingsButtonPressed=a.targetClosePressed=a.targetNextPressed=a.targetLookPressed=a.targetDuelPressed=a.targetApproachPressed=a.talkPressed=false;return;
        }
        if(a.NpcModal()){
            if(action==AMOTION_EVENT_ACTION_DOWN){++a.taps;a.npcPressed=a.NpcControl(x,y);}
            else if(action==AMOTION_EVENT_ACTION_MOVE){if(a.NpcControl(x,y)!=a.npcPressed)a.npcPressed=0;}
            else if(action==AMOTION_EVENT_ACTION_UP){const int chosen=a.npcPressed;a.npcPressed=0;if(chosen&&a.NpcControl(x,y)==chosen)a.ActivateNpc(chosen);}
            else a.npcPressed=0;
            a.groundPressed=a.worldBackPressed=a.settingsButtonPressed=a.targetClosePressed=a.targetNextPressed=a.targetLookPressed=a.targetDuelPressed=a.targetApproachPressed=a.talkPressed=false;return;
        }
        if(action==AMOTION_EVENT_ACTION_DOWN){
            ++a.taps;a.skillMenuPressed=Inside(a.SkillsButtonRect(),x,y);a.settingsButtonPressed=Inside(a.SettingsButtonRect(),x,y);
            a.duelNoticePressed=0;
            if(const auto* notice=a.HitDuelNotice(x,y)){
                a.duelNoticePressed=notice->vid;a.duelNoticeGeneration=notice->generation;a.duelNoticeState=notice->duel;
            }
            a.cameraCenterPressed=a.CanRecenterCamera()&&Inside(a.CameraCenterButton(),x,y);
            a.directRouteStopPressed=a.HitDirectRoute(x,y);
            a.quickPotionPressed=a.HitQuickPotion(x,y);
            a.characterMenuPressed=Inside(a.CharacterButtonRect(),x,y);
            a.pinnedQuestPressed=a.HitPinnedQuestShortcut(x,y);
            a.questStopPressed=a.questTravel&&Inside(a.QuestTravelStopRect(),x,y);
            a.targetClosePressed=a.TargetBoardVisible()&&Inside(a.TargetCloseRect(),x,y);
            a.targetNextPressed=a.HitTargetNext(x,y);
            a.targetLookPressed=a.HitTargetLook(x,y);
            a.targetApproachPressed=a.HitTargetApproach(x,y);
            a.targetDuelPressed=a.HitTargetDuel(x,y);
            if(a.targetDuelPressed){
                const auto* actor=a.SelectedActor();
                a.duelPressedVid=actor->vid;a.duelPressedGeneration=actor->generation;a.duelPressedState=actor->duel;
            }
            a.stopTargetApproachOnPress=a.targetApproachPressed&&a.targetApproach.vid!=0;
            a.talkPressed=a.TargetBoardVisible()&&a.SelectedActor()->type==1&&Inside(a.TalkRect(),x,y);
            a.attackPressed=a.AttackHit(x,y);
            a.inventoryPressed=Inside(a.InventoryButtonRect(),x,y)?1:0;
            a.lootButtonPressed=Inside(a.LootButtonRect(),x,y);
            a.lootButtonApproach=a.lootButtonPressed?a.pendingLoot:0;
            a.groundPressed=!a.WorldUiHit(x,y);
            a.groundDownX=screenX;a.groundDownY=screenY;
        } else if(action==AMOTION_EVENT_ACTION_MOVE){
            if(!Inside(a.QuestTravelStopRect(),x,y))a.questStopPressed=false;
            if(!Inside(a.CharacterButtonRect(),x,y))a.characterMenuPressed=false;
            if(a.pinnedQuestPressed&&!a.HitPinnedQuestShortcut(x,y))a.pinnedQuestPressed=false;
            if(!Inside(a.SkillsButtonRect(),x,y))a.skillMenuPressed=false;
            if(!Inside(a.SettingsButtonRect(),x,y))a.settingsButtonPressed=false;
            if(a.duelNoticePressed&&!a.HitDuelNotice(x,y))a.duelNoticePressed=0;
            if(!Inside(a.CameraCenterButton(),x,y))a.cameraCenterPressed=false;
            if(!a.HitDirectRoute(x,y))a.directRouteStopPressed=false;
            if(a.HitQuickPotion(x,y)!=a.quickPotionPressed)a.quickPotionPressed=-1;
            if(!Inside(a.TargetCloseRect(),x,y))a.targetClosePressed=false;
            if(a.targetNextPressed&&!a.HitTargetNext(x,y))a.targetNextPressed=false;
            if(a.targetLookPressed&&!a.HitTargetLook(x,y))a.targetLookPressed=false;
            if(a.targetApproachPressed&&!a.HitTargetApproach(x,y))a.targetApproachPressed=false;
            if(a.targetDuelPressed&&!a.HitTargetDuel(x,y))a.targetDuelPressed=false;
            if(!Inside(a.TalkRect(),x,y))a.talkPressed=false;
            if(!a.AttackHit(x,y))a.attackPressed=false;
            if(!Inside(a.InventoryButtonRect(),x,y))a.inventoryPressed=0;
            if(!Inside(a.LootButtonRect(),x,y))a.lootButtonPressed=false;
            if(std::hypot(screenX-a.groundDownX,screenY-a.groundDownY)>24*a.scale)a.groundPressed=false;
        } else if(action==AMOTION_EVENT_ACTION_UP){
            if(a.questStopPressed&&Inside(a.QuestTravelStopRect(),x,y))a.CancelQuestTravel("Recorrido detenido.");
            else if(a.pinnedQuestPressed&&a.HitPinnedQuestShortcut(x,y))a.OpenPinnedQuestObjectives();
            else if(a.characterMenuPressed&&Inside(a.CharacterButtonRect(),x,y))a.OpenCharacter();
            else if(a.skillMenuPressed&&Inside(a.SkillsButtonRect(),x,y)){a.skillMenuPressed=false;a.OpenSkills();}
            else if(a.lootButtonPressed&&Inside(a.LootButtonRect(),x,y))a.ActivateLootButton(a.lootButtonApproach);
            else if(a.inventoryPressed&&Inside(a.InventoryButtonRect(),x,y))a.OpenInventory();
            else if(a.settingsButtonPressed&&Inside(a.SettingsButtonRect(),x,y))a.OpenSettings();
            else if(a.duelNoticePressed)a.SelectDuelNotice(x,y);
            else if(a.cameraCenterPressed&&a.CanRecenterCamera()&&Inside(a.CameraCenterButton(),x,y))a.RecenterCamera();
            else if(a.directRouteStopPressed&&a.HitDirectRoute(x,y))a.CancelDirectRoute();
            else if(a.quickPotionPressed>=0&&a.quickPotionPressed==a.HitQuickPotion(x,y))a.UseQuickPotion(unsigned(a.quickPotionPressed));
            else if(a.targetClosePressed&&a.TargetBoardVisible()&&Inside(a.TargetCloseRect(),x,y))a.ClearTarget();
            else if(a.targetNextPressed&&a.HitTargetNext(x,y))a.CycleEnemy(true);
            else if(a.targetLookPressed&&a.HitTargetLook(x,y))a.LookAtTarget();
            else if(a.targetDuelPressed&&a.HitTargetDuel(x,y))a.ActivateTargetDuel();
            else if(a.targetApproachPressed&&a.HitTargetApproach(x,y))
                a.ActivateTargetApproach(a.stopTargetApproachOnPress);
            else if(a.talkPressed&&a.TargetBoardVisible()&&Inside(a.TalkRect(),x,y))a.TalkToNpc();
            else if(a.attackPressed&&a.AttackHit(x,y))a.RequestAttack();
            else if(a.groundPressed&&!a.WorldUiHit(x,y))a.GroundTap(screenX,screenY);
            a.CancelWorldPresses();
        } else a.CancelWorldPresses();
        return;
    }
    if(a.page==3) {
        if(a.creationOpen){a.CharacterCreationTouch(action,x,y);return;}
        if(action==AMOTION_EVENT_ACTION_DOWN) {
            ++a.taps;a.slotPressed=-1;a.selectArrowPressed=0;a.selectExitPressed=Inside(a.selectExit,x,y);
            a.selectStartPressed=(a.SelectedCharacter()||a.FreeCreationSlot()>=0)&&Inside(a.selectStart,x,y);
            a.createRosterPressed=a.game.GetState()==m2::net::GameState::Roster&&a.FreeCreationSlot()>=0&&Inside(a.createRosterButton,x,y);
            if(a.game.GetState()==m2::net::GameState::Roster) {
                for(unsigned i=0;i<a.slotButtons.size();++i)if(Inside(a.slotButtons[i],x,y))a.slotPressed=static_cast<int>(i);
                if(Inside(a.selectLeft,x,y))a.selectArrowPressed=-1;
                else if(Inside(a.selectRight,x,y))a.selectArrowPressed=1;
            }
        } else if(action==AMOTION_EVENT_ACTION_MOVE) {
            if(a.slotPressed>=0 && !Inside(a.slotButtons[a.slotPressed],x,y))a.slotPressed=-1;
            if(a.selectArrowPressed && !Inside(a.selectArrowPressed<0?a.selectLeft:a.selectRight,x,y))a.selectArrowPressed=0;
            if(!Inside(a.selectExit,x,y))a.selectExitPressed=false;
            if(!Inside(a.selectStart,x,y))a.selectStartPressed=false;
            if(!Inside(a.createRosterButton,x,y))a.createRosterPressed=false;
        } else if(action==AMOTION_EVENT_ACTION_UP) {
            if(a.selectExitPressed && Inside(a.selectExit,x,y))a.LeaveSelection();
            else if(a.selectStartPressed && Inside(a.selectStart,x,y)){if(a.SelectedCharacter())a.StartWorld();else a.OpenCharacterCreation();}
            else if(a.createRosterPressed&&Inside(a.createRosterButton,x,y))a.OpenCharacterCreation();
            else if(a.slotPressed>=0 && Inside(a.slotButtons[a.slotPressed],x,y))a.ChooseSlot(a.slotPressed);
            else if(a.selectArrowPressed && Inside(a.selectArrowPressed<0?a.selectLeft:a.selectRight,x,y))a.StepSelection(a.selectArrowPressed);
            a.slotPressed=-1;a.selectArrowPressed=0;a.selectExitPressed=a.selectStartPressed=a.createRosterPressed=false;a.Report();
        } else if(action==AMOTION_EVENT_ACTION_CANCEL || action==AMOTION_EVENT_ACTION_POINTER_DOWN || action==AMOTION_EVENT_ACTION_POINTER_UP) {
            a.slotPressed=-1;a.selectArrowPressed=0;a.selectExitPressed=a.selectStartPressed=a.createRosterPressed=false;
        }
        return;
    }
    if(a.page==0){
        if(action==AMOTION_EVENT_ACTION_UP)a.ShowLogin();
        return;
    }
    if(a.page!=2)return;
    if(action==AMOTION_EVENT_ACTION_DOWN){
        ++a.taps;a.exitPressed=Inside(a.LoginRect(a.loginExit),x,y);
        a.connectPressed=a.CanConnect()&&Inside(a.LoginRect(a.loginConnect),x,y);
        a.quickLoginPressed=a.QuickLoginControl(x,y);
    }else if(action==AMOTION_EVENT_ACTION_MOVE){
        if(!Inside(a.LoginRect(a.loginExit),x,y))a.exitPressed=false;
        if(!Inside(a.LoginRect(a.loginConnect),x,y))a.connectPressed=false;
        if(a.QuickLoginControl(x,y)!=a.quickLoginPressed)a.quickLoginPressed=0;
    }else if(action==AMOTION_EVENT_ACTION_UP){
        if(a.quickLoginPressed&&a.QuickLoginControl(x,y)==a.quickLoginPressed)a.ActivateQuickLogin(a.quickLoginPressed);
        else if(a.exitPressed&&Inside(a.LoginRect(a.loginExit),x,y)){
            a.CancelEntry(false);
            if(a.activity)ANativeActivity_finish(a.activity);
        }else if(a.connectPressed&&Inside(a.LoginRect(a.loginConnect),x,y)){
            if(a.imeVisible)m2::input::Commit(a.activity);else a.StartAuth();
        }else if(Inside(a.LoginRect(a.userField),x,y))a.BeginEdit(m2::input::Field::Username);
        else if(Inside(a.LoginRect(a.passwordField),x,y))a.BeginEdit(m2::input::Field::Password);
        a.exitPressed=a.connectPressed=false;a.quickLoginPressed=0;a.Report();
    }else{
        a.exitPressed=a.connectPressed=false;a.quickLoginPressed=0;
    }
}
bool GameResources::Key(int key) {
    auto& a=*impl_;
    if(a.terrainRecoveryPending){
        if(key==AKEYCODE_BACK)a.LeaveSelection();
        return true;
    }
    if(a.EntryBusy()){
        if(key==AKEYCODE_BACK&&(a.entryPhase==Impl::EntryPhase::Cover||a.entryPhase==Impl::EntryPhase::Loading))a.LeaveSelection();
        return true;
    }
    if(a.WorldMenuOpen()){
        if(key==AKEYCODE_BACK||key==AKEYCODE_BUTTON_B)a.ActivateWorldMenu(1);
        else if(key==AKEYCODE_DPAD_LEFT||key==AKEYCODE_DPAD_RIGHT||key==AKEYCODE_TAB)a.worldMenuFocus=a.secondChannel?
            1+(a.worldMenuFocus+(key==AKEYCODE_DPAD_LEFT?1:0))%3:3-a.worldMenuFocus;
        else if(key==AKEYCODE_ENTER||key==AKEYCODE_DPAD_CENTER||key==AKEYCODE_BUTTON_A)a.ActivateWorldMenu(a.worldMenuFocus);
        return true;
    }
    if(a.settingsOpen){
        a.SettingsKey(key);
        return true;
    }
    if(a.darkAuraAiming&&(key==AKEYCODE_BACK||key==AKEYCODE_ESCAPE||key==AKEYCODE_BUTTON_B)){
        a.CancelDarkAuraAim();a.WorldReport();a.Report();return true;
    }
    if(key==AKEYCODE_BACK) {
        if(a.chatOpen){if(a.EditingPrivate()||a.editing==m2::input::Field::Chat)m2::input::Hide(a.activity);else a.CloseChat();return true;}
        if(a.EditingQuest()){a.FinishQuestEdit();return true;}
        if(a.EditingInventorySearch()){m2::input::Hide(a.activity);return true;}
        if(a.imeVisible || m2::input::KeyboardVisible()){m2::input::Hide(a.activity);a.editing=m2::input::Field::None;return true;}
        if(a.page==4&&a.journalOpen){if(a.journalObjectives)a.BackFromObjectives();else a.CloseJournal(true);return true;}
        if(a.page==4&&a.characterOpen){a.CloseCharacter();return true;}
        if(a.page==4&&a.skillsOpen){a.CloseSkills();return true;}
        if(a.page==4&&a.lootOpen&&!a.DeathModal()){
            if(a.lootHistoryOpen)a.ToggleLootHistory();else a.CloseLoot();
            return true;
        }
        if(a.page==4&&a.DeathModal()){a.OpenWorldMenu();return true;}
        if(a.page==4&&a.pendingLoot){a.StopLootApproach();return true;}
        if(a.page==4&&a.ItemOverlay()){a.CloseInventoryOverlay();return true;}
        if(a.page==4&&(a.NpcModal()||a.pendingNpc)){a.DismissNpc();return true;}
        if(a.page==4&&a.questTravel){a.CancelQuestTravel("Recorrido detenido.");return true;}
        if(a.page==4){a.OpenWorldMenu();return true;}
        if(a.page==3){
            if(a.creationOpen){if(!a.creationPending)a.ResetCharacterCreation();}
            else a.LeaveSelection();
            return true;
        }
        if(a.page==2)a.CancelEntry(false);
        if(a.activity)ANativeActivity_finish(a.activity);
        return true;
    }
    if(a.EditingInventorySearch()&&key==AKEYCODE_ENTER){m2::input::Commit(a.activity);return true;}
    if(a.imeVisible || m2::input::KeyboardVisible())return false;
    if(a.page==3) {
        if(a.creationOpen){a.CharacterCreationKey(key);return true;}
        if(key==AKEYCODE_N){a.OpenCharacterCreation();return true;}
        if(key==AKEYCODE_DPAD_LEFT || key==AKEYCODE_DPAD_UP){a.StepSelection(-1);return true;}
        if(key==AKEYCODE_DPAD_RIGHT || key==AKEYCODE_DPAD_DOWN || key==AKEYCODE_TAB){a.StepSelection(1);return true;}
        if(key==AKEYCODE_ENTER || key==AKEYCODE_DPAD_CENTER || key==AKEYCODE_BUTTON_A){
            if(a.SelectedCharacter())a.StartWorld();else a.OpenCharacterCreation();
            return true;
        }
    }
    if(a.page==4){
        if(a.chatOpen){
            if(a.partyOpen)return true;
            if(a.privateOpen){if(key==AKEYCODE_ENTER)a.PrivateAction(a.privatePeer.empty()?21:22);return true;}
            if(key==AKEYCODE_ENTER)a.EditChat();
            else if(a.editing!=m2::input::Field::Chat){
                if(key==AKEYCODE_H||key==AKEYCODE_BUTTON_Y){a.chatShowTime=!a.chatShowTime;a.Report();}
                if(key==AKEYCODE_M||key==AKEYCODE_BUTTON_X){a.ToggleChatSize();a.Report();}
                if(key==AKEYCODE_PAGE_UP||key==AKEYCODE_PAGE_DOWN||key==AKEYCODE_DPAD_UP||key==AKEYCODE_DPAD_DOWN){
                    a.PageChat(key==AKEYCODE_PAGE_UP||key==AKEYCODE_DPAD_UP);
                    a.Report();
                }
            }
            return true;
        }
        if(key==AKEYCODE_T&&a.WorldToolbarAvailable()){a.OpenChat();return true;}
        if(key==AKEYCODE_F6&&a.CanApproachTarget()){a.ActivateTargetApproach(a.targetApproach.vid!=0);return true;}
        if(key==AKEYCODE_F7&&a.CanLookAtTarget()){a.LookAtTarget();return true;}
        if(key==AKEYCODE_F8&&a.CanRecenterCamera()){a.RecenterCamera();return true;}
        if(a.WorldTransferView())return true;
        if(a.journalOpen){a.JournalKey(key);return true;}
        if(key==AKEYCODE_F9){a.OpenJournal(a.characterOpen);return true;}
        if((key==AKEYCODE_F10||key==AKEYCODE_BUTTON_SELECT)&&a.PinnedQuestShortcutAvailable()){a.OpenPinnedQuestObjectives();return true;}
        if(a.characterOpen){a.CharacterKey(key);return true;}
        if(a.skillsOpen){
            const int actions=int(a.SkillRows()*2);
            if(key==AKEYCODE_TAB||key==AKEYCODE_DPAD_DOWN)a.MoveSkillFocus(1);
            else if(key==AKEYCODE_DPAD_UP)a.MoveSkillFocus(-1);
            else if(key==AKEYCODE_ENTER||key==AKEYCODE_DPAD_CENTER)
                a.ActivateSkillControl(a.CanVisitTeacher()?(a.skillFocus==2?1:30+a.skillFocus):a.skillFocus==actions?1:a.skillFocus%2?20+a.skillFocus/2:10+a.skillFocus/2);
            return true;
        }
        if(a.WorldActionModal()){a.WorldActionKey(key);return true;}
        if(a.ItemOverlay()){a.InventoryKey(key);return true;}
        if(key==AKEYCODE_C){a.OpenCharacter();return true;}
        if(key==AKEYCODE_K){a.OpenSkills();return true;}
        if(key==AKEYCODE_1||key==AKEYCODE_BUTTON_L1){a.UseSkillSlot(0);return true;}
        if(key==AKEYCODE_2||key==AKEYCODE_BUTTON_R1){a.UseSkillSlot(1);return true;}
        if(key==AKEYCODE_3||key==AKEYCODE_BUTTON_L2){a.UseSkillSlot(2);return true;}
        if(key==AKEYCODE_4||key==AKEYCODE_BUTTON_R2){a.UseSkillSlot(3);return true;}
        if(key==AKEYCODE_5){a.UseSkillSlot(4);return true;}
        if(key==AKEYCODE_6){a.UseSkillSlot(5);return true;}
        if(key==AKEYCODE_Z){a.ActivateLootButton(a.pendingLoot);return true;}
        if(key==AKEYCODE_I){a.OpenInventory();return true;}
        if(a.NpcModal()){
            if(a.game.NpcInteraction().shop.open){
                if(key==AKEYCODE_TAB){const auto count=a.game.NpcInteraction().shop.tabs.size();a.ActivateNpc(400+(a.shopTab+1)%count);return true;}
                int step=0;
                if(key==AKEYCODE_DPAD_LEFT)step=-1;else if(key==AKEYCODE_DPAD_RIGHT)step=1;
                else if(key==AKEYCODE_DPAD_UP)step=-5;else if(key==AKEYCODE_DPAD_DOWN)step=5;
                if(step){
                    int cell=a.shopSelected;
                    for(int i=0;i<40;++i){cell=cell<0?0:(cell+step+40)%40;const auto item=a.ShopItemAt(cell);
                        if(item>=0&&item!=a.shopSelected){a.ActivateNpc(300+item);break;}}
                }
                return true;
            }
            const auto& d=a.game.NpcInteraction().dialogue;
            if(d.prompt!=m2::net::QuestPrompt::None&&a.npcPage+1>=a.DialoguePages()){
                if(d.prompt==m2::net::QuestPrompt::Text&&key==AKEYCODE_DPAD_CENTER)a.ActivateNpc(105);
                return true;
            }
            if(key==AKEYCODE_DPAD_DOWN||key==AKEYCODE_TAB){if(!d.choices.empty()){a.npcFocus=(a.npcFocus+1)%d.choices.size();a.npcPage=a.npcFocus/6;}return true;}
            if(key==AKEYCODE_DPAD_UP){if(!d.choices.empty()){a.npcFocus=(a.npcFocus+int(d.choices.size())-1)%d.choices.size();a.npcPage=a.npcFocus/6;}return true;}
            if(key==AKEYCODE_ENTER||key==AKEYCODE_DPAD_CENTER){a.ActivateNpc(d.choices.empty()?102:200+a.npcFocus);return true;}
            return true;
        }
        if((key==AKEYCODE_ENTER||key==AKEYCODE_DPAD_CENTER)&&a.SelectedActor()&&a.SelectedActor()->type==1){a.TalkToNpc();return true;}
        if(key==AKEYCODE_BUTTON_Y||key==AKEYCODE_TAB){a.CycleEnemy();return true;}
        if(key==AKEYCODE_SPACE||key==AKEYCODE_BUTTON_A||key==AKEYCODE_ENTER||key==AKEYCODE_DPAD_CENTER){a.RequestAttack();return true;}
        return false;
    }
    if(a.page==2){
        if(a.auth.Busy())return true;
        if(a.secondChannel&&!a.imeVisible&&(key==AKEYCODE_DPAD_LEFT||key==AKEYCODE_DPAD_RIGHT)){
            a.SwitchChannel();return true;
        }
        const int controls=a.savedLogin.empty()?2:4;
        if(key==AKEYCODE_TAB||key==AKEYCODE_DPAD_DOWN||key==AKEYCODE_DPAD_UP){
            a.quickLoginFocus=(a.quickLoginFocus+(key==AKEYCODE_DPAD_UP?controls-1:1))%controls;return true;
        }
        if(key==AKEYCODE_ENTER||key==AKEYCODE_DPAD_CENTER||key==AKEYCODE_BUTTON_A){
            if(a.quickLoginFocus)a.ActivateQuickLogin(a.quickLoginFocus);
            else if(a.CanConnect())a.StartAuth();
            else if(a.username.empty()&&!a.savedLogin.empty())a.ActivateQuickLogin(2);
            else a.BeginEdit(a.username.empty()?m2::input::Field::Username:m2::input::Field::Password);
            return true;
        }
    }
    if(a.page==0&&(key==AKEYCODE_ENTER||key==AKEYCODE_DPAD_CENTER)){a.ShowLogin();return true;}
    return false;
}
void GameResources::Pause(){
    modelTrimRequested.exchange(false,std::memory_order_relaxed);
    impl_->TrimModelCaches();
    impl_->CancelEntry(true);
}
bool GameResources::PollingNeeded()const{return impl_->auth.Busy() || impl_->game.Busy() || impl_->game.Connected();}
