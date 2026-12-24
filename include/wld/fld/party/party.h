#pragma once

// A partner on the field (RTTI wld::fld::party::Party, a character).

#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "as/handle.h"
#include "math/vector.h"
#include "nn/util/util_IntrusiveList.h"
#include "pouch/pouch.h"
#include "types.h"
#include "wld/base/state.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/chr/script_func.h"
#include "wld/fld/data.h"
#include "wld/fld/handles.h"
#include "wld/handle.h"
#include "wld/fld/party/trace.h"
#include "wld/res/res.h"

namespace wld {
namespace chr {
class SlitModelCtrl;
}  // namespace chr
namespace fld {
namespace party {

/** A timed state effect on a partner (the object at 0x2448). */
class Affect {
public:
    /** No effect, with every motion empty (Party's constructor). */
    Affect();
    /** Starts effect `type` on `owner` for `frames` frames, or for good when it is -1. */
    void start(chr::Chr* owner, s32 type, s32 frames);
    /**
     * Counts a timed effect down and goes back to the base motion when it runs out (Party::update).
     */
    void update(chr::Chr* owner);
    /** Goes back to the base motion from an effect without a time limit. */
    void stop(chr::Chr* owner);

    s32 m_Type;      // 0x0: the effect whose motion the partner has
    s32 m_BaseType;  // 0x4: the effect it goes back to
    bool m_Disabled;  // 0x8
    s32 m_Frames;    // 0xc: frames left, -1 for an effect without a limit
    u8 m_Work[0x60 - 0x10];  // 0x10: cleared by the constructor; not traced
    // The motion of each effect type ("" for none).
    std::string m_Motions[10];  // 0x60
};
static_assert(sizeof(Affect) == 0x150, "Affect size");

/** The character a partner targets: one of two (the object at 0x1300). */
struct Target {
    chr::Chr* get() const { return isSecond ? second : first; }

    bool isSecond = false;
    chr::Chr* first = nullptr;   // 0x08
    chr::Chr* second = nullptr;  // 0x10
};
static_assert(sizeof(Target) == 0x18, "Target layout");
static_assert(offsetof(Target, second) == 0x10, "Target layout");

class Party;
class Manager;
/** What party::Manager's create passes (the class name is not known). */
struct EntryParam {
    const char* name;            // 0x00: the partner's id
    const data::PartyData* data;  // 0x08: its record (data::FindPartyData)
    bool first;                  // 0x10: set for the partner the pouch has out
    bool follower;               // 0x11: set for the pouch's follower
    // Where the partner is placed; all zero to place it with Mario.
    math::Vec3 pos;              // 0x20
};
static_assert(offsetof(EntryParam, pos) == 0x20 && sizeof(EntryParam) == 0x30, "EntryParam layout");

/**
 * A flag of the partner that scripts request (three bytes). While the value changes (m_Prev and m_Current
 * differ) the new value counts, else the request.
 */
struct Flag {
    bool get() const { return m_Prev ? (m_Current && m_Request) : (m_Current || m_Request); }

    bool m_Prev;
    bool m_Current;
    bool m_Request;
};

/**
 * Partner states (RTTI wld::fld::party::PartyStateId): the ids the PartyStateManager constructor
 * stores each state at.
 */
enum PartyStateId {
    STATE_INIT = 0,
    STATE_STAY = 1,
    STATE_WALK = 2,
    STATE_DASH = 3,
    STATE_JUMP = 4,
    STATE_JUMP_DIR = 5,
    STATE_FALL = 6,
    STATE_FALL_DIR = 7,
    STATE_LANDING = 8,
    STATE_RETURN = 9,
    STATE_STOP = 10,
    STATE_COMMAND = 11,
    STATE_COMMAND_HINT = 12,
    STATE_BEGIN_SLIT_MODE = 13,
    STATE_END_SLIT_MODE = 14,
    STATE_NUM = 15,
};
/** The actions of the partner's action script (Party::startAction); m_ActionDecls has their functions. */
enum Action {
    ACTION_RETURN_HOME = 0,
    ACTION_HAMMER_HIT = 1,
    ACTION_RESET_FOLLOW = 2,  // the partner comes back to its target
};

/** Party::m_LostLevel: how the partner finds its target again. */
enum LostLevel {
    LOST_LEVEL_NONE = 0,   // not lost
    LOST_LEVEL_TRACE = 1,  // it goes along the points of m_Trace, where the target passed
    LOST_LEVEL_LOST = 2,   // it did not get nearer for 50 frames
};

// The attribute of the faces that Koops's shell passes through while it is out.
const u64 ATTRIBUTE_KOURA_THROUGH = 1ull << 27;

// A state of the partner's state machine (RTTI wld::base::State<wld::fld::party::Party>).
typedef base::State<Party> State;

/** The partner's state machine (RTTI wld::fld::party::PartyStateManager, the object at 0xf20). */
class PartyStateManager : public base::StateManager<Party, PartyStateId> {
public:
    explicit PartyStateManager(Party* party);
    ~PartyStateManager() override;

    Party* m_Party;  // 0x40
};
static_assert(offsetof(PartyStateManager, m_Party) == 0x40, "PartyStateManager layout");

/** A partner in the field. */
class Party : public chr::Chr {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Party, chr::Chr>(); }

    ~Party() override;
    explicit Party(Manager* manager);
    /** Sets the partner up from its entry (party::Manager's create). */
    void init(const EntryParam& param);
    /**
     * Once, after the partner joins the manager's list: its jump data ("party", "party_moon" on the moon,
     * "luigi" for Luigi) and its collision objects.
     */
    void setup();
    /** Changes to the state `id`; `force` enters it again when it is the current one. */
    void changeState(PartyStateId id, bool force);
    /** Whether the states run already (m_StateReady). */
    virtual bool isStateReady();
    void update() override;
    void updateBefore() override;
    void updateMove() override;
    void updateHit() override;
    /** A badge colour change replays the slit model's animations. */
    void onEvent(const chr::ChrEvent& event) override;
    void forEachModelLoads(const std::function<void(chr::ModelCtrl&)>& func) override;
    /**
     * Keeps the partner apart from `chr` by the sum of their hit widths times `range`. With `rate` above 0, `chr`
     * moves that part of the way and the partner the rest (`chr` all of it while m_StrongStopResolve). Otherwise the
     * partner moves alone; with `keepCount` only a fifth of the way in each of the first 30 frames (m_SeparateTime).
     */
    void separateFrom(f32 range, f32 rate, chr::Chr* chr, bool keepCount);
    /**
     * Runs the action `action` (ACTION_*) of the partner's action script (m_ActionDecls with the partner's name); `wait`
     * steps it at once.
     */
    as::ContextHandle startAction(s32 action, bool wait, bool flag);
    /**
     * Starts the action that warps the partner to its target when it has a follow reset (the native
     * WarpFollow).
     */
    void startWarpFollow();
    /** Neither of the partner's scripts runs and Mario's action flags let it be called. */
    bool canBeCalled();
    void onUpdateBegin() override;   // empty
    void updateModel() override;
    void show() override;
    void hide() override;
    void playLanding(bool checkGround) override;
    void setCheckToHitMap(bool enable) override;
    void setCheckToHitMapUpper(bool enable) override;
    void setCheckToHitMapLower(bool enable) override;
    void setCheckToHitMapSide(bool enable) override;
    bool isCheckToHitMapUpper() override;
    bool isCheckToHitMapLower() override;
    bool isCheckToHitMapSide() override;
    bool isBeginSlitMode() override;
    bool isEndSlitMode() override;
    bool isSlitMode() override;
    bool isModeDirLeft() override;
    /** Changes to the state `id`, keeping the one left. */
    void changeState(PartyStateId id) {
        m_PrevStateId = m_StateManager->m_Current->m_Id;
        m_StateManager->change(id);
    }

    /** In the init and stay states always; else the base's answer. */
    bool isGrounded() override;
    math::Vec3 getPos() override;     // Mario's
    void* getKeyControl() override;
    void* getChrType() override;  // The type node (GetStaticType)
    /**
     * The attributes of the map's faces that the partner passes through: every partner's, and more for Koops's
     * shell, for Flurrie and in the slit mode.
     */
    u64 getCollisionMask() override;
    /**
     * Sets the partner up for its new form: 0 the plain one (direction mode and the model's "Export" bone),
     * PERA_SLIT the thin one (hit size and direction mode), PERA_DOT the 8-bit one (motion and direction mode).
     */
    void onAnimeEvent(s32 event) override;
    /** In the slit mode these play on the slit model. */
    void startTalk(const char* name) override;
    void startTalkLoop(const char* name) override;
    bool hasTalkAnime(const char* name) override;
    f32 getMainAnimeEndFrame() override;
    f32 getMainAnimeLooped() override;
    /** Null. Unknown: what a partner would return here. */
    virtual std::shared_ptr<void> getExtension();
    /** Empty. */
    virtual void updateAbility();

    /**
     * Whether the partner must jump to keep following: it is free to move, and the segment tests toward the
     * follow destination find a step up it can reach. When the way is clear and steep, m_FollowDest becomes
     * the newest point of the path.
     */
    bool checkFollowJump();
    /** Whether the partner falls while it follows its target; a floating one never does. */
    bool isFallingWhileFollowing();
    /** All four corners of the hit box project off the screen. */
    bool isOutOfScreen();
    /** Farther from its target than half of both hit widths and 0.5 (at least 2.5), and 10 more. */
    bool isFarFromTarget();
    /**
     * Sets the reset of the follow path; when set, the path restarts at the partner's position
     * (party::AddParty, AddExParty, fld::EndBattle).
     */
    void resetFollow(bool reset);
    /**
     * Runs the return action and moves the follow destination to the target, unless stopped (the Fall states
     * after a long fall).
     */
    void returnToTarget();

    /** Runs the script function `funcName` as the partner's action. */
    void switchAction(std::string funcName);
    void stopActionScript();
    /**
     * Runs the function `decl` of the partner's script as its action, named "<partner>_action", after
     * stopping the action in progress. The function is looked up in the partner's script, the script resource
     * it was created from, then the map's.
     */
    as::ContextHandle runAction(const char* decl);
    /** Stops the partner for the stop called `stopName` (party::Stop, StopWait). */
    void stop(bool waitGround, bool noMove, std::string stopName);
    /** Ends the stop called `stopName` (party::Restart; "#no_name" for an unnamed one). */
    void restart(std::string stopName);
    /**
     * Stops the partner's damage event and shows its model whole again; does nothing when no damage event runs.
     * `forceResetFollow` also runs the script's "force_reset_follow" and ends the partner's action
     * (party::StopWait's force_reset_follow; party::CancelDamage passes false).
     */
    void resetAction(bool forceResetFollow);

    /** Runs the partner's "call_party" as its command, after stopping a damage event (resetAction). */
    void callParty();
    /**
     * Stops the partner's command and runs its action's "cancel_action", unless a cancel is already running;
     * the forced form stops that one first.
     */
    void cancelAction();
    void forceCancelAction();
    /** Starts the action's "stay_event" unless it is running. */
    void startStayEvent();

    /** The damage reactions of the party::Damage* natives. */
    void damageKnockBack(f32 dir);
    void damageYoko();
    void damageToge();
    void damageToge(const math::Vec3& returnPos);
    void damageElectric();
    void damageElectric(const math::Vec3& returnPos0, const math::Vec3& returnPos1);
    void damageWaterDeep();
    void damageFire();

    /**
     * What the Dash, Walk, Stay, Landing, Return and EndSlitMode states do after the collision: changes to
     * the falling states when the partner has left the ground.
     */
    void postCollisionCommon();
    /**
     * What the moving states test each update: a step ahead that the partner hops onto (sets m_StepJump and
     * changes to Jump), and Mario's slit mode, which the partner enters too (BeginSlitMode).
     */
    void checkStep();
    void checkSlitMode();

    void setNearFollow(bool near) { m_NearFollow = near; }
    void setStepEffectWhileStop(bool enable) { m_StepEffectWhileStop = enable; }

    PartyStateManager* m_StateManager;  // 0xf20
    // Where the partner's event functions are looked up: its own script, then the script
    // module it was created from, then the field's.
    as::ScriptHandle m_Script;    // 0xf28
    res::ResHandle m_ScriptRes;   // 0xf40
    // The functions of the partners' shared "party_action" script: "party_return",
    // "party_hammer", "party_resetFollow".
    chr::ScriptFunc m_ActionFuncs[3];  // 0xf60
    as::ScriptHandle m_ActionScript;   // 0x10b0: the shared "party_action" script
    // The functions of the partner's own script: "InitializeParty", "call_party",
    // "cancel_action" and "force_cancel_action", "stay_event".
    chr::ScriptFunc m_EventFuncs[4];  // 0x10c8
    // The contexts running them.
    as::ContextHandle m_Command;      // 0x1288: "call_party"
    as::ContextHandle m_SubCommand;   // 0x12a0 (SetSubCommand)
    as::ContextHandle m_CancelAction;  // 0x12b8: "cancel_action" or "force_cancel_action"
    as::ContextHandle m_StayEvent;    // 0x12d0: "stay_event"
    // Set as the Stay state starts when the partner is low on HP (it stays tired), cleared while
    // the menu is open or a map exit runs.
    bool m_Tired;                 // 0x12e8
    u8 pad_12e9[0x12f0 - 0x12e9];
    const data::PartyData* m_Data;  // 0x12f0: the partner's record
    u8 pad_12f8[0x1300 - 0x12f8];
    Target m_Target;              // 0x1300 (GetTargetChr)
    u8 pad_1318[0x1320 - 0x1318];
    // The target's position as last seen on the ground (Party::update; a floating partner follows its height).
    math::Vec3 m_TargetGroundPos;  // 0x1320
    // The partner that follows this one (party::Manager::add), null for the last.
    Party* m_NextFollower;        // 0x1330
    // How far the partner is from its target (the Dash, Walk and Stay states compare it with
    // the hit widths).
    f32 m_TargetDistance;         // 0x1338
    u8 pad_133c[0x1340 - 0x133c];
    // Where the partner heads: its target's position, or the follow point it jumps to.
    math::Vec3 m_FollowDest;      // 0x1340
    // The last safe place beside the target (or under the partner) that Party::update found.
    math::Vec3 m_HomePosCandidate;  // 0x1350
    math::Vec3 m_ValidHomePos;    // 0x1360 (CalcHomePos, GetValidHomePos, SetValidHomePos)
    f32 m_PrevMoveDir;            // 0x1370: the follow move's direction last frame
    f32 m_GroundY;                // 0x1374: the height the partner last stood at
    f32 m_StepDistance;           // 0x1378: how far the partner moved (or is from its target)
    f32 m_FollowHeight;           // 0x137c: half the hit height plus 1 (Party::init)
    f32 m_NowDir;                 // 0x1380 (Update_m_nowDir)
    u8 pad_1384[0x1390 - 0x1384];
    math::Vec3 m_FollowOffsetPosition;  // 0x1390 (SetFollowOffsetPosition)
    // The partner goes straight for its target instead of along the path (m_Trace, which stays empty): the target is
    // Mario in a "Party" area, one in its damage event, or a partner for which this is set. While set, the Fall and
    // FallDir states end without a landing.
    bool m_DirectFollow;          // 0x13a0
    bool m_JumpDisabled;          // 0x13a1 (party::DisableJump)
    // The follow point reached was a jump point (FollowPoint::mode 1): the partner jumps there.
    bool m_FollowPointJump;       // 0x13a2
    u8 pad_13a3[0x13a8 - 0x13a3];
    snd::VoiceHandle m_JumpVoice;  // 0x13a8: Vivian's or Flurrie's jump sound
    f32 m_SlimTimer;              // 0x13b8: Flurrie stays slim this long after leaving BB_PartSlim
    u8 pad_13bc[0x13c0 - 0x13bc];
    // The partner's last positions while it walks or dashes (the stuck test averages them).
    std::deque<math::Vec3> m_FollowHistory;  // 0x13c0
    // The path the partner follows: the free points and the points in use, oldest first.
    Trace m_Trace;                // 0x13f0
    s32 m_PrevStateId;            // 0x2420: the state left by the last changeState
    // Frames in the current state (a jump only follows after 7) and the follow jumps made
    // in a row (checkFollowJump gives up after 4).
    s32 m_StateTime;              // 0x2424
    s32 m_FollowJumpCount;        // 0x2428
    s32 m_StayCount;              // 0x242c: IsStay once above 2
    // Set by checkStep when a step ahead makes the moving partner hop (the state Jump follows);
    // both cleared as the moving states start.
    bool m_StepJump;              // 0x2430
    bool m_StepJumpUp;            // 0x2431
    u8 pad_2432[0x2434 - 0x2432];
    // The speed the moving state set (checkStep restores m_MoveSpeed from it).
    f32 m_BaseSpeed;              // 0x2434
    // Counted down by Party::update while the partner may jump; the BeginSlitMode state only falls once it
    // is 0.
    u32 m_JumpWait;               // 0x2438
    s32 m_StepCount;              // 0x243c
    bool m_StepCheckRecursive;    // 0x2440
    u8 pad_2441[0x2448 - 0x2441];
    Affect m_Affect;              // 0x2448 (SetAffect)
    as::ContextHandle m_ActionContext;  // 0x2598: the action script (IsActioinBusy)
    s32 m_ActionId;               // 0x25b0: the action startAction ran (ACTION_*), -1 for none
    bool m_ActionRunning;         // 0x25b4: m_ActionContext ran last frame
    u8 pad_25b5[0x25b8 - 0x25b5];
    // The declarations of the action scripts' functions: "void <name>(string)" for each action
    // (switchAction; party::ResetAction sets "void hammer_hit(string)" in the second).
    std::string m_ActionDecls[3]; // 0x25b8
    u64 reserved_2600[2];
    s32 m_PartyMemberType;        // 0x2610 (GetPartyMemberType)
    bool reserved_2614;
    bool m_Returned;              // 0x2615: set as the Return state is left, cleared as it starts
    bool reserved_2616;
    // The reset of the follow path: m_Current set by resetFollow; while it holds, the restart of
    // the last stop sends the path back to the free points.
    Flag m_FollowReset;           // 0x2617
    // The stop of scripts (party::Stop, StopWait, Restart): requested by the first stop and cleared
    // by the restart of the last one, with the stop's options.
    Flag m_StopRequest;           // 0x261a (IsStopRequest)
    Flag m_StopWaitGround;        // 0x261d: wait_ground
    // The action script: m_Current set by runAction, cleared by resetAction and stopActionScript.
    Flag m_Action;                // 0x2620
    Flag m_ActionWait;            // 0x2623: m_Current cleared by stopActionScript
    bool m_StopNoMove;            // 0x2626: no_move
    bool m_NoFollowMove;          // 0x2627: the partner neither jumps nor returns to its target
    bool m_Following;             // 0x2628: the partner follows its target
    // The partner is to jump after its target (the Dash and Walk states change to Jump).
    bool m_FollowJump;            // 0x2629
    u8 pad_262a[0x262c - 0x262a];
    s32 reserved_262c;
    s32 m_LostLevel;              // 0x2630: LOST_LEVEL_* (ResetLostLevel)
    bool m_StepEffectWhileStop;   // 0x2634 (EnableStepEffectWhileStop)
    bool reserved_2635;
    bool m_NoStuckAction;         // 0x2636: a stuck partner does not start the return action
    bool reserved_2637;
    bool m_StopFall;              // 0x2638
    bool m_StopResolve;           // 0x2639
    bool m_StrongStopResolve;     // 0x263a
    bool m_NearFollow;            // 0x263b
    // The partner stands until its target is farther away than this: checkStep sets it when a wall is ahead, and Stay
    // lets it shrink while nothing lies between the two.
    f32 m_FollowMinDistance;      // 0x263c
    bool m_FollowTakingPlayer;    // 0x2640 (EnableFollowTakingPlayer)
    // Which sides of the map the partner collides with (setCheckToHitMapUpper, ...).
    bool m_CheckToHitMapUpper;    // 0x2641
    bool m_CheckToHitMapLower;    // 0x2642
    bool m_CheckToHitMapSide;     // 0x2643
    s32 m_SeparateTime;           // 0x2644
    f32 m_SeparateDistance;       // 0x2648
    bool m_Separating;            // 0x264c
    u8 pad_264d[0x2650 - 0x264d];
    s32 m_StuckCount;             // 0x2650: frames the partner was found stuck in a row
    u8 pad_2654[0x2660 - 0x2654];
    math::Vec3 m_StuckTargetPos;  // 0x2660: the target's position at the last stuck test
    f32 m_AirTime;                // 0x2670: cleared as the jump, fall, stop and moving states start
    u8 pad_2674[0x2678 - 0x2674];
    // The names of the stops in force ("#no_name" for an unnamed one).
    std::vector<std::string> m_StopNames;  // 0x2678
    f32 m_StopTime;               // 0x2690: reset by the first stop
    s32 m_FollowWait;             // 0x2694: frames before a lost partner counts as lost again
    s32 m_LostCount;              // 0x2698: frames the lost partner stayed away from its target
    // Debug draws (nothing in the game sets them): one with no draw left, the follow path, the follow rays.
    bool m_DebugDraw;             // 0x269c
    bool m_DebugDrawFollowPath;   // 0x269d
    bool m_IsFollower;            // 0x269e: EntryParam::follower
    bool m_DebugDrawFollowRays;   // 0x269f
    s32 reserved_26a0;
    u8 pad_26a4[0x26b0 - 0x26a4];
    // Where the Return state heads: m_ValidHomePos as it started.
    math::Vec3 m_ReturnPos;       // 0x26b0
    s32 m_StayTime;               // 0x26c0: cleared as the Stay state starts
    s32 m_ReturnCount;           // 0x26c4: advanced by the Return state's update; cleared by its enter and by Stay's exit
    s32 m_ReturnLimit;            // 0x26c8: the updates the Return state steps toward m_ReturnPos
    u8 pad_26cc[0x26d0 - 0x26cc];
    math::Vec3 reserved_26d0[5];
    u8 pad_2720[0x2730 - 0x2720];
    // Vivian's and Flurrie's move loop, its pitch phase and fade-out time.
    snd::VoiceHandle m_MoveVoice;  // 0x2730
    f32 m_MoveVoicePhase;         // 0x2740
    f32 m_MoveVoiceFadeTime;      // 0x2744
    bool m_MoveSound;             // 0x2748 (EnableMoveSound)
    u8 pad_2749[0x2750 - 0x2749];
    // The model shown in the slit mode (party::ChangeSlitAnime).
    chr::SlitModelCtrl* m_SlitModel;  // 0x2750
    chr::ChrHandle m_KouraHitChr;  // 0x2758 (GetKouraHitChr, ResetKouraHitChr)
    bool m_ReleaseAbilityKeep;    // 0x2778
};
static_assert(offsetof(Party, m_ActionContext) == 0x2598 && offsetof(Party, m_LostLevel) == 0x2630, "Party layout");
static_assert(offsetof(Party, m_FollowHistory) == 0x13c0 && offsetof(Party, m_Trace) == 0x13f0 &&
                  offsetof(Party, m_ReturnPos) == 0x26b0 && offsetof(Party, m_MoveSound) == 0x2748,
              "Party layout");

/** The script type party::Handle: wld/fld/handles.h. Its constructors: */
inline PartyHandle::PartyHandle(Party* party) : Handle<Party>(party) {}
inline PartyHandle::PartyHandle(Party* party, typename util::Handle<Party>::DeferredTag tag)
    : Handle<Party>(party, tag) {}
inline PartyHandle::PartyHandle(const PartyHandle& h) : Handle<Party>(h.get()) {}
inline PartyHandle::PartyHandle(const chr::ChrHandle& h) : Handle<Party>(chr::DynamicCast<Party>(h.get())) {}

/** The partner called `name`, among those of `owner`'s script. */
PartyHandle GetHandle(const char* name, PartyHandle owner);

// The guests who follow Mario for a while (script constants party::EXPARTY_*), numbered on after the partners.
const s32 EXPARTY_NONE = 8;
const s32 EXPARTY_EGG = 9;
const s32 EXPARTY_MARCO = 10;
const s32 EXPARTY_GUIDE = 11;
const s32 EXPARTY_FRANKLI = 12;
const s32 EXPARTY_TOUZOKUDAN_KOBUN = 13;
const s32 EXPARTY_CHRISTINE = 14;
const s32 EXPARTY_NOKOTARO = 15;
const s32 EXPARTY_BARREL = 16;
const s32 EXPARTY_YOSHI = 17;
const s32 EXPARTY_CLOUD = 18;
const s32 EXPARTY_VIVIAN = 19;
const s32 EXPARTY_CHUCHULINA = 20;
const s32 EXPARTY_MAX = 21;

// The partners' debug names, by party id ("なし", "クリスチーヌ", ...), and the extra partners', from EXPARTY_NONE
// on.
const s32 EX_PARTY_NAME_COUNT = EXPARTY_MAX - EXPARTY_NONE;
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) const char* const g_PartyNames[pouch::PARTY_COUNT];
extern __attribute__((visibility("hidden"))) const char* const g_ExPartyNames[EX_PARTY_NAME_COUNT];

}  // namespace party
}  // namespace fld
}  // namespace wld

// Kept (possibly original): the node is instantiated in one file only (see wld::chr::StaticChrType).
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::party::Party, wld::chr::Chr>();
