#pragma once

// A partner on the field (RTTI wld::fld::party::Party, a character; constructor 0x7100423090).
// Only what the natives use is mapped.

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
#include "wld/res/res.h"

namespace wld {
namespace chr {
class SlitModelCtrl;
}  // namespace chr
namespace fld {
namespace party {

// A timed state effect on a partner (the object at 0x2448; the class is not mapped).
class Affect {
public:
    // No effect, with every motion empty (0x71005018ac; Party's constructor).
    Affect();
    // Starts effect `type` on `owner` for `frames` frames, or for good when it is -1 (0x710050196c).
    void start(chr::Chr* owner, s32 type, s32 frames);
    // Counts a timed effect down and goes back to the base motion when it runs out (0x7100501a58;
    // Party::updateVisibility).
    void update(chr::Chr* owner);
    // Goes back to the base motion from an effect without a time limit (0x7100501b54).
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

// A point of the path a partner follows (an element of Party::m_FollowPoints, 0x40 bytes; the
// class is not mapped): where the followed character was, and how.
struct FollowPoint {
    u8 pad_0[0x8];
    nn::util::IntrusiveListNode link;  // 0x08
    u8 pad_18[0x20 - 0x18];
    math::Vec3 pos;  // 0x20
    // 0 when the partner was drawn there, 1 when not drawn, 2 when culled.
    s32 mode;  // 0x30
    u8 pad_34[0x40 - 0x34];
};
typedef nn::util::IntrusiveList<FollowPoint,
                                nn::util::IntrusiveListMemberNodeTraits<FollowPoint, &FollowPoint::link>>
    FollowPointList;
const s32 FOLLOW_POINT_COUNT = 64;

// The character a partner targets: one of two (the object at 0x1300; the class is not mapped).
struct Target {
    chr::Chr* get() const { return isSecond ? second : first; }

    bool isSecond;
    chr::Chr* first;   // 0x08
    chr::Chr* second;  // 0x10
};

// What a partner floats on (the object at 0x12f0; the class is not mapped).
struct FloatState {
    const char* modelId;   // 0x00: "P_LUG" for Luigi (Party::setup)
    const char* dataName;  // 0x08: the partner's record (data::FindPartyData)
    const char* texture;  // 0x10: the model's texture variant, or null
    bool fixedPera;  // 0x18: the partner keeps the plain pera type
    u8 pad_19[0x24 - 0x19];
    bool floating;  // 0x24 (IsFloating)
    u8 pad_25[0x28 - 0x25];
    // The partner's action script, null for a partner without one, and the namespace of its
    // functions ("void <namespace>::force_cancel_action(void)").
    const char* actionScript;     // 0x28
    const char* actionNamespace;  // 0x30
    // The partner acts on its own (the party manager skips it when it looks for the partner
    // following Mario, and asks less of it before an ability starts).
    bool independent;  // 0x38
    u8 pad_39[0x68 - 0x39];
    void* keyControl;  // 0x68: what Party::getKeyControl returns
};

class Party;
class Manager;
// What party::Manager's create passes (the class name is not known).
struct EntryParam {
    const char* name;            // 0x00: the partner's id
    const data::PartyData* data;  // 0x08: its record (data::FindPartyData)
    bool first;                  // 0x10: set for the partner the pouch has out
    bool follower;               // 0x11: set for the pouch's follower
    u8 pad_12[0x20 - 0x12];
    // Where the partner is placed; all zero to place it with Mario.
    f32 pos[3];                  // 0x20
};

// A flag of the partner that scripts request (three bytes; the class name is not known). While the
// value changes (m_Prev and m_Current differ) the new value counts, else the request.
struct Flag {
    bool get() const { return m_Prev ? (m_Current && m_Request) : (m_Current || m_Request); }

    bool m_Prev;
    bool m_Current;
    bool m_Request;
};

// Partner states (RTTI wld::fld::party::PartyStateId): the ids the PartyStateManager constructor
// stores each state at.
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
// A state of the partner's state machine (RTTI wld::base::State<wld::fld::party::Party>).
typedef base::State<Party> State;

// The partner's state machine (RTTI wld::fld::party::PartyStateManager, the object at 0xf20).
class PartyStateManager : public base::StateManager<Party, PartyStateId> {
public:
    explicit PartyStateManager(Party* party);  // 0x71005769b8
    ~PartyStateManager() override;

    Party* m_Party;  // 0x40
};

class Party : public chr::Chr {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Party, chr::Chr>(); }

    // Declared first so that it stays the key function: the vtable is not emitted until the
    // destructor is written.
    ~Party() override;  // 0x71004236fc
    explicit Party(Manager* manager);  // 0x7100423090
    // Sets the partner up from its entry (party::Manager's create; 0x7100423e90).
    void init(const EntryParam& param);
    // Once, after the partner joins the manager's list: its jump data ("party", "party_moon" on
    // the moon, "luigi" for Luigi) and its collision objects (0x710042627c).
    void setup();
    // Changes to the state `id`; `force` enters it again when it is the current one
    // (0x71004261c8).
    void changeState(PartyStateId id, bool force);
    // Slot 86: m_StateReady (0x7100426414).
    virtual bool isStateReady();
    void updateVisibility() override;  // 0x710042641c
    void updateBefore() override;      // 0x7100429dac
    void updateMove() override;        // 0x7100429f68
    void updateHit() override;         // 0x710042ba18
    // A badge colour change replays the slit model's animations (0x710042cc14).
    void onEvent(const chr::ChrEvent& event) override;
    void notifyEvent(const std::function<void(chr::ModelCtrl&)>& func) override;  // 0x710042cd90
    // Pushes the partner out of `chr`'s hit width times `range`, at `rate` of the way (all of it
    // when not above 0 or while m_StrongStopResolve); `keepCount` keeps m_SeparateTime
    // (0x710042b5c0).
    void separateFrom(f32 range, f32 rate, chr::Chr* chr, bool keepCount);
    // Runs the action `action` of the partner's action script (m_ActionDecls with the partner's
    // name); `wait` steps it at once (0x710042ce3c).
    as::ContextHandle startAction(s32 action, bool wait, bool flag);
    // Starts the action that warps the partner to its target when it has a follow reset (the native
    // WarpFollow).
    void startWarpFollow();
    // 0x710042b4ec: neither of the partner's scripts runs and Mario's action flags let it be
    // called. Not decompiled.
    bool canBeCalled();
    void onUpdateBegin() override;   // 0x710042cc10: empty
    void updateChildren() override;  // 0x7100429f58
    void show() override;            // 0x710042cc3c
    void hide() override;            // 0x710042cce4
    void updateDispModel(bool on) override;  // 0x710042cd7c
    void setCheckToHitMap(bool enable) override;       // 0x71004368a4
    void setCheckToHitMapUpper(bool enable) override;  // 0x71004368f8
    void setCheckToHitMapLower(bool enable) override;  // 0x7100436908
    void setCheckToHitMapSide(bool enable) override;   // 0x7100436918
    bool isCheckToHitMapUpper() override;  // 0x7100436928
    bool isCheckToHitMapLower() override;  // 0x7100436934
    bool isCheckToHitMapSide() override;   // 0x7100436940
    bool isBeginSlitMode() override;  // 0x710043694c
    bool isEndSlitMode() override;    // 0x7100436970
    bool isSlitMode() override;       // 0x7100436994
    bool isModeDirLeft() override;    // 0x71004369e8
    // Changes to the state `id`, keeping the one left.
    void changeState(PartyStateId id) {
        m_PrevStateId = m_StateManager->m_Current->m_Id;
        m_StateManager->change(id);
    }

    // In the init and stay states always; else the base's answer (0x710042d098).
    bool isDrawn() override;
    math::Vec3 getPos() override;     // 0x710042d0c4: Mario's
    void* getKeyControl() override;   // 0x710042f6c4
    void* getDefaultParam() override;  // 0x7100437460: the type node (GetStaticType)
    // The collision kinds the partner's segment tests use: the field's, less what Koops's shell
    // or Flurrie pass through, and the slit mode's (slot 45;
    // 0x7100430c10).
    u64 getCollisionMask() override;
    // Reacts to the animation event `event` (0x7100436a50): 0 sets the direction mode and the
    // model's "Export" bone, 3 and 8 the hit size and direction mode.
    void onAnimeEvent(s32 event) override;
    // In the slit mode these play on the slit model (0x7100436fb0, 0x7100437030, 0x71004370b0,
    // 0x71004370dc, 0x710043716c).
    void startTalk(const char* name) override;
    void startTalkLoop(const char* name) override;
    bool hasTalkAnime(const char* name) override;  // slot 83 (chr.h: stopAnime)
    f32 getModelAlpha() override;
    f32 getModelFrame() override;
    // Slot 87: a null 16-byte object (0x7100430db8); slot 88: empty (0x710043720c).
    virtual std::shared_ptr<void> getExtension();
    virtual void updateAbility();

    // Whether the partner must jump to keep following (0x710042dd1c): it is free to move, and the
    // segment tests toward the follow destination find a step up it can reach; then m_FollowDest is
    // the oldest follow point.
    bool checkFollowJump();
    // Not drawn while it follows, on the ground and culled (0x710042e24c).
    bool isHiddenFollowing();
    // All four corners of the hit box project off the screen (0x710042e2a8).
    bool isOutOfScreen();
    // Farther from its target than both their hit widths and 10 (0x710042e550).
    bool isFarFromTarget();
    // Sets the reset of the follow path; when set, the path restarts at the partner's position
    // (0x710042ed8c; party::AddParty, AddExParty, fld::EndBattle).
    void resetFollow(bool reset);
    // Runs the return action and moves the follow destination to the target, unless stopped
    // (0x710042f6d0; the Fall states after a long fall).
    void returnToTarget();

    // Runs the script function `funcName` as the partner's action (0x710042f4b4).
    void switchAction(std::string funcName);
    void stopActionScript();  // 0x710042f5cc
    // Runs the function `decl` of the partner's script as its action, named "<partner>_action",
    // after stopping the action in progress (0x710042ef08). The function is looked up in the
    // partner's script, the script resource it was created from, then the map's.
    as::ContextHandle runAction(const char* decl);
    // Stops the partner for the stop called `stopName` (party::Stop, StopWait). 0x710042e5dc.
    void stop(bool waitGround, bool noMove, std::string stopName);
    // Ends the stop called `stopName` (party::Restart; "#no_name" for an unnamed one). 0x710042e7dc.
    void restart(std::string stopName);
    // Ends the partner's action; `forceResetFollow` also resets its following (party::StopWait's
    // force_reset_follow; party::CancelDamage passes false). 0x710042fbb8.
    void resetAction(bool forceResetFollow);

    // Runs the action's "call_party" after ending the action in progress (0x710042f7bc).
    void callParty();
    // Stops the partner's command and runs its action's "cancel_action", unless a cancel is
    // already running (0x710042ff2c); the forced form stops that one first (0x71004303a4).
    void cancelAction();
    void forceCancelAction();
    // Starts the action's "stay_event" unless it is running (0x7100430828).
    void startStayEvent();

    // The damage reactions of the party::Damage* natives.
    void damageKnockBack(f32 dir);                                  // 0x7100432574
    void damageYoko();                                              // 0x710043307c
    void damageToge();                                              // 0x7100430fdc
    void damageToge(const math::Vec3& returnPos);                   // 0x7100433b48
    void damageElectric();                                          // 0x71004346a8
    void damageElectric(const math::Vec3& returnPos0, const math::Vec3& returnPos1);  // 0x71004351ac
    void damageWaterDeep();                                         // 0x7100431aa8
    void damageFire();                                              // 0x7100435dd8

    // What the Dash, Walk, Stay, Landing, Return and EndSlitMode states do after the collision:
    // changes to the falling states when the partner has left the ground (0x7100577f90).
    void postCollisionCommon();
    // What the moving states test each update: a step ahead that the partner hops onto (sets
    // m_StepJump and changes to Jump; 0x7100577390), and Mario's slit mode, which the partner
    // enters too (BeginSlitMode; 0x7100578120).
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
    u8 pad_10b0[0x10c8 - 0x10b0];
    // The partner's own "InitializeParty"; the action scripts' functions run on with the three
    // after it (m_CommandFunc, m_CancelFunc, m_StayFunc).
    chr::ScriptFunc m_InitFunc;     // 0x10c8
    // The script functions of the partner's action: "call_party", "cancel_action" and
    // "force_cancel_action", "stay_event" (only their scripts are read here).
    chr::ScriptFunc m_CommandFunc;  // 0x1138
    chr::ScriptFunc m_CancelFunc;   // 0x11a8
    chr::ScriptFunc m_StayFunc;     // 0x1218
    // The contexts running them.
    as::ContextHandle m_Command;      // 0x1288: "call_party"
    as::ContextHandle m_SubCommand;   // 0x12a0 (SetSubCommand)
    as::ContextHandle m_CancelAction;  // 0x12b8: "cancel_action" or "force_cancel_action"
    as::ContextHandle m_StayEvent;    // 0x12d0: "stay_event"
    // Set as the Stay state starts when the partner is low on HP (it stays tired), cleared while
    // the menu is open or a map exit runs.
    bool m_Tired;                 // 0x12e8
    u8 pad_12e9[0x12f0 - 0x12e9];
    FloatState* m_FloatState;     // 0x12f0
    u8 pad_12f8[0x1300 - 0x12f8];
    Target m_Target;              // 0x1300 (GetTargetChr)
    u8 pad_1318[0x1320 - 0x1318];
    // The target's position as last seen drawn (updateVisibility; a floating partner follows its height).
    math::Vec3 m_TargetGroundPos;  // 0x1320
    // The partner that follows this one (party::Manager::add), null for the last.
    Party* m_NextFollower;        // 0x1330
    // How far the partner is from its target (the Dash, Walk and Stay states compare it with
    // the hit widths).
    f32 m_TargetDistance;         // 0x1338
    u8 pad_133c[0x1340 - 0x133c];
    // Where the partner heads: its target's position, or the follow point it jumps to.
    math::Vec3 m_FollowDest;      // 0x1340
    // The last safe place beside the target (or under the partner) updateVisibility found.
    math::Vec3 m_HomePosCandidate;  // 0x1350
    math::Vec3 m_ValidHomePos;    // 0x1360 (CalcHomePos, GetValidHomePos, SetValidHomePos)
    f32 m_PrevMoveDir;            // 0x1370: the follow move's direction last frame
    f32 m_GroundY;                // 0x1374: the height the partner was last drawn at
    f32 m_StepDistance;           // 0x1378: how far the partner moved (or is from its target)
    f32 m_FollowHeight;           // 0x137c: half the hit height plus 1 (Party::init)
    f32 m_NowDir;                 // 0x1380 (Update_m_nowDir)
    u8 pad_1384[0x1390 - 0x1384];
    math::Vec3 m_FollowOffsetPosition;  // 0x1390 (SetFollowOffsetPosition)
    // Copied each frame from the character the partner follows (0x710042ba18); while set,
    // leaving the Fall and FallDir states does not show the model again.
    bool m_KeepHidden;            // 0x13a0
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
    FollowPointList m_FollowFree;     // 0x13f0
    FollowPointList m_FollowPath;     // 0x1400
    FollowPoint m_FollowPoints[FOLLOW_POINT_COUNT];  // 0x1410
    s32 m_FollowPointCount;       // 0x2410
    u8 pad_2414[0x2418 - 0x2414];
    bool m_FollowPathFull;        // 0x2418
    u8 pad_2419[0x2420 - 0x2419];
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
    // Counted down by updateVisibility while the partner may jump; the BeginSlitMode state only
    // falls once it is 0 (provisional name).
    s32 m_JumpWait;               // 0x2438
    s32 m_StepCount;              // 0x243c
    bool m_StepCheckRecursive;    // 0x2440
    u8 pad_2441[0x2448 - 0x2441];
    Affect m_Affect;              // 0x2448 (SetAffect)
    as::ContextHandle m_ActionContext;  // 0x2598: the action script (IsActioinBusy)
    s32 m_ActionId;               // 0x25b0: the action startAction ran, -1 for none
    bool m_ActionRunning;         // 0x25b4: m_ActionContext ran last frame
    u8 pad_25b5[0x25b8 - 0x25b5];
    // The declarations of the action scripts' functions: "void <name>(string)" for each action
    // (switchAction; party::ResetAction sets "void hammer_hit(string)" in the second).
    std::string m_ActionDecls[3]; // 0x25b8
    u8 pad_2600[0x2610 - 0x2600];
    s32 m_PartyMemberType;        // 0x2610 (GetPartyMemberType)
    u8 pad_2614[0x2615 - 0x2614];
    bool m_Returned;              // 0x2615: set as the Return state is left, cleared as it starts
    u8 pad_2616[0x2617 - 0x2616];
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
    bool m_Following;             // 0x2628: the partner follows its target (isHiddenFollowing)
    // The partner is to jump after its target (the Dash and Walk states change to Jump).
    bool m_FollowJump;            // 0x2629
    u8 pad_262a[0x2630 - 0x262a];
    s32 m_LostLevel;              // 0x2630 (ResetLostLevel)
    bool m_StepEffectWhileStop;   // 0x2634 (EnableStepEffectWhileStop)
    u8 pad_2635[0x2636 - 0x2635];
    bool m_NoStuckAction;         // 0x2636: a stuck partner does not start the return action
    u8 pad_2637[0x2638 - 0x2637];
    bool m_StopFall;              // 0x2638
    bool m_StopResolve;           // 0x2639
    bool m_StrongStopResolve;     // 0x263a
    bool m_NearFollow;            // 0x263b
    // (ResetLostLevel.) FIXME: was s32; the moving states compare it with m_TargetDistance as a
    // float, and checkStep clears it.
    f32 m_LostTime;               // 0x263c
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
    s32 m_AirTime;                // 0x2670: cleared as the jump, fall, stop and moving states start
    u8 pad_2674[0x2678 - 0x2674];
    // The names of the stops in force ("#no_name" for an unnamed one).
    std::vector<std::string> m_StopNames;  // 0x2678
    s32 m_StopTime;               // 0x2690: reset by the first stop
    s32 m_FollowWait;             // 0x2694: frames before a lost partner counts as lost again
    s32 m_LostCount;              // 0x2698: frames the lost partner stayed away from its target
    // Debug draws (nothing in the game sets them): one with no draw left, the follow path, the follow rays.
    bool m_DebugDraw;             // 0x269c
    bool m_DebugDrawFollowPath;   // 0x269d
    bool m_IsFollower;            // 0x269e: EntryParam::follower
    bool m_DebugDrawFollowRays;   // 0x269f
    u8 pad_26a0[0x26b0 - 0x26a0];
    // Where the Return state heads: m_ValidHomePos as it started.
    math::Vec3 m_ReturnPos;       // 0x26b0
    s32 m_StayTime;               // 0x26c0: cleared as the Stay state starts
    s32 m_ReturnCount;           // 0x26c4: advanced by the Return state's update; cleared by its enter and by Stay's exit
    s32 m_ReturnLimit;            // 0x26c8: the updates the Return state steps toward m_ReturnPos
    u8 pad_26cc[0x2730 - 0x26cc];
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
static_assert(offsetof(Party, m_FollowHistory) == 0x13c0 && offsetof(Party, m_FollowFree) == 0x13f0 &&
                  offsetof(Party, m_ReturnPos) == 0x26b0 && offsetof(Party, m_MoveSound) == 0x2748,
              "Party layout");

// The script type party::Handle: wld/fld/handles.h. Its constructors:
inline PartyHandle::PartyHandle(Party* party) : Handle<Party>(party) {}
inline PartyHandle::PartyHandle(Party* party, typename util::Handle<Party>::DeferredTag tag)
    : Handle<Party>(party, tag) {}
inline PartyHandle::PartyHandle(const PartyHandle& h) : Handle<Party>(h.get()) {}
inline PartyHandle::PartyHandle(const chr::ChrHandle& h) : Handle<Party>(chr::DynamicCast<Party>(h.get())) {}

// The partner called `name` (0x71003f7ff0), among those of `owner`'s script.
PartyHandle GetHandle(const char* name, PartyHandle owner);

// The partners' debug names, by party id ("なし", "クリスチーヌ", ...; 0x7100ebe850), and the
// extra partners', from EXPARTY_NONE (8) on (0x7100ebe8d0). Every unit reaches them directly.
const s32 EX_PARTY_NAME_COUNT = 13;
extern __attribute__((visibility("hidden"))) const char* const g_PartyNames[pouch::PARTY_COUNT];
extern __attribute__((visibility("hidden"))) const char* const g_ExPartyNames[EX_PARTY_NAME_COUNT];

}  // namespace party
}  // namespace fld
}  // namespace wld

// FAKE: see wld::chr::StaticChrType.
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::party::Party, wld::chr::Chr>();
