#pragma once

// A player character (RTTI wld::fld::player::Player, derived from wld::chr::Chr; constructor
// 0x710052373c). Only the members the script natives use are mapped; offsets in comments are
// from the player.

#include <stddef.h>
#include <deque>
#include <functional>
#include <list>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "eft/handle.h"
#include "math/rounded_nonuniform_spline.h"
#include "math/vector.h"
#include "snd/handle_ptr.h"
#include "types.h"
#include "wld/base/state.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/chr/key_control.h"
#include "wld/chr/slit_model_ctrl.h"
#include "wld/fld/player/hammer.h"
#include "wld/res/res.h"

namespace gfx {
namespace lct {
class Locator;
}
}  // namespace gfx

namespace wld {
namespace fld {
namespace party {
class Party;
}
namespace player {

class Manager;
class Player;
}  // namespace player
}  // namespace fld

namespace chr {
// Player's node inlines Chr's guard and node in its cold path (Check_Door::check,
// Check_Bero::check).
// FAKE: Player's node is inlined there (see InlinesChrNode in wld/chr/chr.h).
template <>
struct InlinesChrNode<fld::player::Player> {
    static constexpr bool value = true;
};
}  // namespace chr

namespace fld {
namespace player {

// Player states (PlayerStateManager's current state id; RTTI wld::fld::player::PlayerStateId).
// The ids are the indices the PlayerStateManager constructor (0x710053b324) stores each
// wld::fld::player::state::* object at; the names follow those classes. The natives test these.
enum PlayerStateId {
    STATE_IDLE = 0,
    STATE_INIT = 1,
    STATE_STAY = 2,
    STATE_WALK = 3,
    STATE_RUN = 4,
    STATE_JUMP = 5,
    STATE_FALL = 6,
    STATE_AIR_UP = 7,
    STATE_AIR_DOWN = 8,
    STATE_HAMMER = 9,
    STATE_DAMAGE = 0xa,
    STATE_STOP = 0xb,
    STATE_OTOTO = 0xc,
    STATE_KNOCK_BACK = 0xd,
    STATE_PLANE_MODE = 0xe,
    STATE_STYLE_CHANGE = 0xf,
    STATE_HIP_ATTACK = 0x10,
    STATE_PARTY_ABILITY = 0x11,
    STATE_KAITEN_HAMMER_START = 0x12,  // state::HammerKaiten
    STATE_YOSHI_FLYING = 0x13,
    STATE_KOOPA_BREATH = 0x14,
    STATE_JABARA_JUMP = 0x15,
    STATE_JABARA_HIT_FALL = 0x16,
    STATE_JABARA_GRAB = 0x17,
    STATE_SHIP_MODE_START = 0x18,  // state::BeginShipMode
    STATE_SHIP_MODE_END = 0x19,
    STATE_SLIT_MODE_START = 0x1a,
    STATE_SLIT_MODE_END = 0x1b,
    STATE_ROLL_MODE_START = 0x1c,
    STATE_ROLL_MODE_END = 0x1d,
    STATE_WATER_UP = 0x1e,
    STATE_WATER_DOWN = 0x1f,
    STATE_KAITEN_HAMMER_SWING = 0x20,  // state::HammerKaitenSwing
    STATE_NUM = 0x21,
};

// What Player::m_LectureMask lets the player do in each lecture (SetLectureModeFor*).
const u32 LECTURE_PLANE_MODE = 0x1ffdf5;
const u32 LECTURE_PLANE_MODE_2 = 0x1fffe5;
const u32 LECTURE_PLANE_MODE_3 = 0x17ffe5;
const u32 LECTURE_SLIT_MODE = 0x1ffbff;
const u32 LECTURE_HIP_ATTACK = 0x1bfffe;
const u32 LECTURE_KAITEN_HAMMER = 0x1fffeb;
const u32 LECTURE_ROLL_MODE = 0x1ffbef;
const u32 LECTURE_ROLL_MODE_2 = 0x1fffee;
const u32 LECTURE_JABARA_JUMP = 0x17ffee;
const u32 LECTURE_SHIP_MODE = 0x1ff7f5;
const u32 LECTURE_SHIP_MODE_2 = 0x1ff7e5;
const u32 LECTURE_PARTY_ABILITY = 0x17ff7f;
const u32 LECTURE_PARTY_ABILITY_KEEP = 0x15ff7f;
const u32 LECTURE_PARTY_ABILITY_KEEP_AND_MOVE = 0x15ff6f;
const u32 LECTURE_YOSHI = 0x1fffee;
const u32 LECTURE_STOP = 0x1fffef;

// What Player::m_ModeMask restricts in minigames, requests and lockers.
const u32 MINIGAME_PLANE_MODE = 0x17fdaf;
const u32 MINIGAME_SLIT_MODE = 0x1ffbae;
const u32 MINIGAME_ROLL_MODE = 0x17ffae;
const u32 MINIGAME_SHIP_MODE = 0x1fffaf;
const u32 IRAI_HAMMER_ONLY = 0x1ffffb;
const u32 LOCKER_OPEN_ONLY = 0x17ffe5;

// The groups of the player's "." hit shape (collision::hit::ShapeObj::group, collideMask): its own, and
// while it hides in Vivian's shadow (beginVivianHide).
const u32 PLAYER_GROUP = 1;
const u32 PLAYER_COLLIDE_MASK = 0x8d5a;
const u32 VIVIAN_HIDE_GROUP = 4;
const u32 VIVIAN_HIDE_COLLIDE_MASK = 0x108;

// SystemCtrl::type values.
const s32 SYSTEM_CTRL_NONE = 0;
const s32 SYSTEM_CTRL_ENCOUNT = 1;  // set by Manager::encountStop
const s32 SYSTEM_CTRL_DAMAGE = 6;
const s32 SYSTEM_CTRL_MAP_ENTRY = 7;  // set while the player enters the map by a link

// Player::m_BlinkMode values.
const s32 BLINK_MODE_END = 1;     // EndBlink
const s32 BLINK_MODE_SCRIPT = 3;  // StartBlink

// Bits of StopWait::flags.
const u32 STOP_WAIT_LANDING = 0x1;
const u32 STOP_WAIT_NO_INTERRUPT = 0x200;  // Player::isLowPriorityStop fails while set
const u32 STOP_WAIT_STATE = 0x80;        // waits until no mode change or ability state runs
const u32 STOP_WAIT_NO_MOVE = 0x2;       // requestStop's noMove
const u32 STOP_WAIT_NO_HIT = 0x100;      // requestStop's noHit (also status bit 0x10000)
const u32 STOP_WAIT_AIR = 0x400;         // set as the stop's end first finds the player off the ground
const u32 STOP_WAIT_DEFER = 0x8000;      // the request waits

// Bits of Player::m_Buttons (and m_DisabledButtons) that the actions test.
const u32 BUTTON_JUMP = 0x1;
const u32 BUTTON_HAMMER = 0x4;
const u32 BUTTON_STATUS = 0x10000;  // shows the status bar (Player::isEnableStatusShow)
const u32 BUTTON_HIP_ATTACK = 0x40000;

// Bits of StopWait::keepFlags.
const u32 STOP_KEEP_HAMMER = 0x400;  // player::HammerKeep
const u32 STOP_KEEP_FALL = 0x1;  // set by player::Fall until Mario lands
const u32 STOP_KEEP_HAMMER_SWING = 0x40;  // set by player::Hammer, which waits until it is cleared

// StopRestart::mode once player::AutoRestart names the stop.
const s32 STOP_RESTART_AUTO = 1;

// Bits of Player::m_PartyAbilityButtons.
const u8 PARTY_ABILITY_BUTTON_KEEP = 0x2;

// Bits of Flags::event.
const u32 EVENT_PARTY_CHANGE = 0x8000000;  // set while the party change runs (WaitPartyChange)
const u32 EVENT_NO_JUMP = 0x10000;  // PlayerStateManager::isStartJump fails while set

// Bits of Flags::action.
// Player::m_Buttons bits the shortcut tests ignore: the button must be the only other one held.
const u32 BUTTONS_SHORTCUT_MASK = 0xfbe8;
const u32 ACTION_NO_PARTY_ABILITY = 0x4000;  // Player::isEnablePartyAbility with the menu closed
const u32 ACTION_NO_ACT = 0x200;  // Player::canAct fails while set
const u32 EVENT_LECTURE_ONLY = 0x10;  // Player::canAct fails while set, except in a lecture
const u32 ACTION_MOVE = 0x1;  // cleared when the stop state starts
const u32 ACTION_STOP = 0x80;  // cleared when the stop state ends
const u32 EVENT_STOP = 0x2000;  // set while the stop state runs
const u32 EVENT_STOP_WAIT = 0x1000;  // cleared when the stop state ends
const u32 ACTION_OTOTO = 0x4;  // set while the Ototo state runs
const u32 ACTION_HIP_ATTACK = 0x10;  // set as the hip attack lands, cleared by its exit

// Bits of Flags::event (the script's EVENT_* constants).
const u32 EVENT_DAMAGE_PARAM = 0x100000;          // EVENT_SET_DAMAGE_PARAM
const u32 EVENT_DAMAGE_PARAM_REQUEST = 0x200000;  // EVENT_SET_DAMAGE_PARAM_REQUEST
const u32 ACTION_YOSHI_RIDE_FALL = 0x10000;  // Player::isYoshiRideFall
const u32 ACTION_PARTY_NO_CALL = 0x800;  // party::Party::canBeCalled fails while set
const u32 EVENT_FLAG_CAMERA_NO_SHIFT = 0x800;  // EVENT_CAMERA_NO_SHIFT

// Bits of Flags::outside.
const u32 OUTSIDE_NO_ENCOUNT = 0x80;
const u32 OUTSIDE_NO_TOUCH_ITEM = 0x100;

// Constants of the player's actions (0x7100ed3ad0, 0x50 bytes of read-only data that the states
// and the state manager read; only the members used are named).
struct ActionParam {
    u8 pad_0[0x4];
    // The shapes "hammer_impact" and "hammer_shake" of the hammer's hit (Player::updateHammerHit).
    f32 hammerImpactHeight;  // 0x4
    f32 hammerShakeHeight;   // 0x8
    f32 hammerImpactRadius;  // 0xc
    f32 hammerShakeRadius;   // 0x10
    u8 pad_14[0x18 - 0x14];
    u32 hammerEndFrames;  // 0x18
    // 0x1c (1.5f): from where the hammer's swing meets walls when nothing is near (HitHammerMesh; name invented).
    f32 hammerReachFrame;
    f32 stopTime;  // 0x20: SystemCtrl::stopTime while the stick is held out
    u32 ototoCount;  // 0x24: frames on an edge (SystemCtrl::edgeCount) before the Ototo state
    u32 ototoWait;        // 0x28: frames in Ototo before returning to Stay
    f32 ototoStickAngle;  // 0x2c (100.0f)
    f32 ototoOffset;      // 0x30 (0.75f)
    u32 pad_34;
    f32 ototoSideDepth;   // 0x38 (4.0f)
    f32 ototoRotX;        // 0x3c
    f32 ototoRotY;        // 0x40
    u8 pad_44[0x50 - 0x44];
};
static_assert(sizeof(ActionParam) == 0x50, "ActionParam layout");
static_assert(offsetof(ActionParam, ototoCount) == 0x24, "ActionParam layout");
static_assert(offsetof(ActionParam, ototoRotY) == 0x40, "ActionParam layout");
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) const ActionParam g_ActionParam;

// Values the characters' and the player's movement reads and counts (0x7100ee5180; writable, and
// reached through the GOT from every unit; only the members used are named).
struct MoveWork {
    MoveWork() {}

    f32 moveLimitXZ = 1.2f;  // 0x0: player_cpp +0x0 (1.2f)
    // A partner's Fall state turns its jump animation to the fall one once the jump's first word
    // has fallen under this.
    f32 jumpFallSpeed = -0.1f;  // 0x4
    f32 shellTime = 20.0f;      // 0x8: PlayerParam::m_ShellTime as a stop restarts (StopWait::restart)
    // 0xc: the Y access's balloon moves away from the player by this part of the way between the
    // two. Zero or less leaves the balloon alone (PlayerParam::update; provisional name).
    f32 accessBalloonRate = 0.5f;
    f32 jumpPower = 1.0f;       // 0x10
    f32 jumpPowerSub = 0.07f;       // 0x14
    f32 jumpPowerSubYoshi = 0.1f;   // 0x18
    f32 jabaraSpinMin = 0.5f;       // 0x1c
    f32 jabaraSpinDefault = 0.3f;   // 0x20
    f32 hipAttackLandWait = 300.0f; // 0x24: the frames the hip attack waits after landing
    // 0x28: on Yoshi, a turn of the stick keeps his full speed (updateStickMove; provisional name).
    bool yoshiTurnKeepsSpeed = true;
    f32 unk_2c = 0.7f;          // 0x2c
    f32 moonSpeedScale = 0.6f;     // 0x30: the style's speeds are scaled by it on the moon (Player::getWalkSpeed)
    f32 hipAttackSpeedMax = 0.6f;  // 0x34: the hip attack starts while the jump speed lies between these
    f32 hipAttackSpeedMin = -0.25f; // 0x38
    bool unk_3c = true;            // 0x3c: m_Koopa2D check in player.cpp
    // The camera blend targets of the spring jump's charge levels 1 to 3 (state::JabaraJump::update),
    // and their step as a part of the target. Provisional names. The step the jump's end sets
    // (negated; a tenth of it when the jump did not start) is the word at 0x50,
    // kaitenCameraBlend[0] below (FIXME: named for the spin hammer, which does not read it).
    f32 jabaraCameraBlend[3] = {0.1f, 0.2f, 0.3f};  // 0x40
    f32 jabaraCameraRate = 0.08f;                   // 0x4c
    // The camera blend targets of the spin hammer's charge: its start, then levels 1 and 2
    // (state::HammerKaiten::update), their step as a part of the target, and the step the end
    // sets.
    f32 kaitenCameraBlend[4] = {0.2f, 0.1f, 0.2f, 0.3f};  // 0x50: [0] is not read by the spin hammer
    f32 kaitenCameraRate = 0.08f;                         // 0x60
    f32 kaitenCameraEndStep = 0.08f;                      // 0x64
    // The spin hammer's swing (state::HammerKaitenSwing::update; names invented): its length in
    // milliseconds and its turns at charge levels 1 to 3, then the waits after it, at levels 1
    // and 2 and at level 3.
    f32 kaitenSwingTime[3] = {700.0f, 500.0f, 1000.0f};   // 0x68
    f32 kaitenSwingTurns[3] = {1.0f, 1.0f, 5.0f};         // 0x74
    f32 kaitenEndWait = 150.0f;                           // 0x80
    f32 kaitenLv3EndWait = 500.0f;                        // 0x84
    f32 unk_88 = 0.01f;                                   // 0x88
    u32 hammerLevel = 0;  // 0x8c: the hammer's level when set; 0 takes it from the pouch
    bool hammerStop25 = true;  // 0x90: the hammer's stop has a step between 2 and 3, "停止25" (name invented)
    f32 unk_94 = 127.0f / 3.0f;    // 0x94
    bool unk_98 = false;           // 0x98
    f32 breathLen = 0.3f;     // 0x9c
    f32 breathHeight = 0.3f;  // 0xa0
    f32 breathTime = 500.0f;  // 0xa4
    bool rollFlagA8 = true;   // 0xa8: GetRollSpeedParams
    bool rollFlagA9 = true;   // 0xa9: GetRollSpeedParams
    f32 rollFloatAC = 0.035f; // 0xac: GetRollSpeedParams
    f32 rollFloatB0 = 0.7f;   // 0xb0: GetRollSpeedParams
    // 0xb4: the frame of the slit mode's start after which it cannot be turned back on a lack of
    // room (state::BeginSlitMode::update; provisional name).
    f32 slitBeginCancelFrame = 12.0f;
    f32 jumpPowerNow = 0.0f;   // 0xb8: jumpPower as the rising state took it
    math::Vec3 fallStartPos = math::Vec3(0.0f, 0.0f, 0.0f);  // 0xc0
    f32 waterBaseY = 0.0f;     // 0xd0
    f32 waterRange = 0.0f;     // 0xd4: cleared when the rising state ends
    f32 unk_d8 = 0.02f;        // 0xd8
    f32 unk_dc = 1.0f;         // 0xdc
    f32 unk_e0 = 8.0f;         // 0xe0
    f32 unk_e4 = 250.0f;       // 0xe4: silhouette fade duration?
    f32 unk_e8 = 0.3f;         // 0xe8
    f32 unk_ec = 0.04f;        // 0xec
    f32 unk_f0 = 0.3f;         // 0xf0
    // 0xf4: a move given to the player from outside; while it is set the walk does not lean the
    // model toward the camera (PlayerStateManager::updateMoveSpeed).
    f32 outerMoveX = 0.0f;
    f32 outerMoveZ = 0.0f;     // 0xf8
    s32 unk_fc = 0;            // 0xfc
    s32 unk_100 = 0;           // 0x100
    s32 unk_104 = 0;           // 0x104
    s32 slitDepth = 0;      // 0x108: -4 to 4, how far into a gap the slit mode is (Player::setSlitEnterAnime)
    bool unk_10c = true;    // 0x10c
    bool unk_10d = false;   // 0x10d
    bool unk_10e = true;    // 0x10e
    bool unk_10f = false;   // 0x10f
    f32 heightDamping = 0.0f;  // 0x110: slows the height's move to the ground (PlayerStateManager::updateHeight)
    bool collideSilhouette = false;  // 0x114: adds a group to the player's collide mask (Player::getCollisionMask)
    s32 unk_118 = 0;           // 0x118: checked against 1 in updateVisibility
    f32 silhouetteFade = 0.0f; // 0x11c: while above 0 a group leaves the collide mask
    f32 unk_120 = 0.0f;        // 0x120
    f32 unk_124 = 0.0f;        // 0x124
    // 0x128: scales the move speed of the ground move (PlayerStateManager::updateGroundMove;
    // provisional name).
    f32 groundMoveScale = 0.0f;
    f32 unk_12c = 0.8f;        // 0x12c
    f32 unk_130 = 200.0f;      // 0x130
    s32 unk_134 = 0;           // 0x134
    s32 unk_138 = 0;           // 0x138
    // 0x13c: the slit mode's button toggles it (slitToggleOn) instead of being held
    // (PlayerStateManager::canBeginSlitMode).
    bool slitToggle = false;
    bool slitToggleOn = false;   // 0x13d
    s32 slitStopCount = 0;   // 0x140: stops after which the slit mode is kept in the open
    bool fixedSlitMode = false;  // 0x144 (player::SetFixedSlitMode)
    // 0x145: B starts the roll mode from the slit mode at once (checkModeChange; a debug switch).
    bool rollByButton = false;
    bool unk_146 = false;      // 0x146
    s32 unk_148 = 0;           // 0x148
    f32 unk_14c = 0.8f;        // 0x14c
    s32 unk_150 = 0;           // 0x150
    s32 unk_154 = 0;           // 0x154
    s32 unk_158 = 0;           // 0x158
    bool unk_15c = false;      // 0x15c
    f32 koopaWaterCheckScale = 1.2f;  // 0x160: how high above Bowser's feet the water is looked for
    bool moonGravity = false;   // 0x164: the moon's gravity outside the moo_* maps too (isMoonGravity)
    // The squashes a partner's Stay state gives it after walking and after dashing
    // (Chr::m_Bounce*).
    bool walkBounceLoop = true;    // 0x165
    f32 walkBounceScaleX = 13.0f;  // 0x168
    f32 walkBounceScaleY = 20.0f;  // 0x16c
    f32 walkBounceSpeed = 1.5f;    // 0x170
    bool dashBounceLoop = true;    // 0x174
    f32 dashBounceScaleX = 23.0f;  // 0x178
    f32 dashBounceScaleY = 20.0f;  // 0x17c
    f32 dashBounceSpeed = 2.5f;    // 0x180
    // The landing squash a partner's Landing state gives it (Chr::m_Bounce*).
    bool landBounceLoop = true;    // 0x184
    f32 landBounceScaleX = 23.0f;  // 0x188
    f32 landBounceScaleY = 30.0f;  // 0x18c
    f32 landBounceSpeed = 2.5f;    // 0x190
    bool unk_194 = true;           // 0x194
    f32 unk_198 = 23.0f;           // 0x198
    f32 unk_19c = 30.0f;           // 0x19c
    f32 unk_1a0 = 12.0f;           // 0x1a0
    f32 unk_1a4 = 8.0f;            // 0x1a4
    bool unk_1a8 = true;           // 0x1a8
    f32 unk_1ac = 23.0f;           // 0x1ac
    f32 unk_1b0 = 30.0f;           // 0x1b0
    f32 unk_1b4 = 12.0f;           // 0x1b4
    f32 unk_1b8 = 2.5f;            // 0x1b8
    f32 rollStickBias = 4.0f;      // 0x1bc: set to 4.0f in RollWork::updateSpeed (InitMoveWork sets 4.0f; provisional name)
    bool unk_1c0 = false;          // 0x1c0
    s32 unk_1c4[8] = {};           // 0x1c4..0x1e3
    // 0x1e4: the sinking state does not put the player back after 180 frames far under the map
    // (a debug switch; name invented).
    bool noWaterDownReset = false;
    // The rising state's times (milliseconds; it sets them to 200 and 500 every frame): it may end
    // after the first and turns its animation after the second (names invented).
    f32 waterUpEndTime = 200.0f;    // 0x1e8
    f32 waterUpAnimeTime = 500.0f;  // 0x1ec
    // The spin hammer's swing changes the collision object's size, and its end restores the
    // style's (state::HammerKaitenSwing; name invented).
    bool kaitenResizesHit = false;  // 0x1f0
    bool unk_1f1 = false;           // 0x1f1
    s32 fallCount = 0;  // 0x1f4: falls off an edge in the plain style (state::Stay::postCollision)
    // The ground move's speed scale and, below 1, the share of the run speed its move is held
    // to (PlayerStateManager::updateGroundMove; provisional names).
    f32 groundSpeedScale = 1.0f;  // 0x1f8
    // The edge probes of Player::updateVisibility's $_0 (provisional names): the side probes'
    // angle off the facing, how far ahead the probes start (ahead, sideways), how far out they
    // look down (near and far, ahead and sideways), the drop that makes an edge and the rate
    // whose inverse sets the edge wait.
    f32 edgeSideAngle = 30.0f;       // 0x1fc
    f32 edgeFrontOffset = -0.2f;     // 0x200
    f32 edgeSideOffset = 0.2f;       // 0x204
    f32 edgeFrontNear = 1.0f;        // 0x208
    f32 edgeFrontFar = 0.5f;         // 0x20c
    f32 edgeSideNear = 0.5f;         // 0x210
    f32 edgeSideFar = 0.5f;          // 0x214
    f32 edgeDropHeight = -1.0f;      // 0x218
    f32 edgeWaitRate = 0.3f;         // 0x21c
    s32 unk_220 = 20;                // 0x220
    s32 unk_224 = 2;                 // 0x224
    s32 edgeWait = 0;                // 0x228: frames, set as a far probe finds an edge
    f32 groundMoveLimit = 0.0f;      // 0x22c
    s32 unk_230 = 0;                 // 0x230
};
static_assert(offsetof(MoveWork, jumpPower) == 0x10);
static_assert(offsetof(MoveWork, moonSpeedScale) == 0x30);
static_assert(offsetof(MoveWork, hammerLevel) == 0x8c);
static_assert(offsetof(MoveWork, fallStartPos) == 0xc0);
static_assert(offsetof(MoveWork, slitDepth) == 0x108);
static_assert(offsetof(MoveWork, groundMoveScale) == 0x128);
static_assert(offsetof(MoveWork, rollStickBias) == 0x1bc);
static_assert(offsetof(MoveWork, fallCount) == 0x1f4);
static_assert(offsetof(MoveWork, groundMoveLimit) == 0x22c);
static_assert(sizeof(MoveWork) == 0x240);
extern MoveWork g_MoveWork;
// Puts back g_MoveWork's defaults (0x710086d810; wld::fld::Manager::disposMap).
void InitMoveWork();

// The models that follow the player's animations in the slit mode (the object at 0x1340; its
// class is chr::SlitModelCtrl, in wld/chr/slit_model_ctrl.h).
typedef chr::SlitModelCtrl SubModel;

// The player's blinking (the object at 0x1088; the class is not mapped).
struct Blink {
    s32 mode = BLINK_MODE_END;  // BLINK_MODE_*
    s32 timer = 0;
    bool enabled = false;  // player::IsBlink
    s32 frame = 0;
    s32 interval = 0;  // frames shown or hidden
    s32 period = 0;    // twice the interval
};

// A stop that restarts when its script ends (an element of StopWait::restarts, 0x38 bytes).
struct StopRestart {
    StopRestart() = default;
    StopRestart(const StopRestart&) = default;
    StopRestart(StopRestart&&) = default;
    StopRestart& operator=(const StopRestart&) = default;
    StopRestart& operator=(StopRestart&&) = default;

    std::string name;           // the stop's name
    as::ContextHandle context;  // 0x18: the script whose end restarts it (player::AutoRestart)
    s32 mode;                   // 0x30: STOP_RESTART_* (zeroed by the value-initialisation)
    bool restart = false;              // 0x34: StopWait::restart named it; the next update restarts it
};
static_assert(sizeof(StopRestart) == 0x38, "StopRestart layout");
static_assert(offsetof(StopRestart, restart) == 0x34, "StopRestart layout");

class Player;

// The stop-and-wait request of scripts (the object at 0x1028; the class is not mapped).
struct StopWait {
    // Stopped, and not restarting (player::IsStop).
    bool isStop() const { return stopped && !restarting; }
    // Queues the stop `name` of `player` for the script thread `context` (0x7100542788); the
    // options are those of the script's player::CustomStop, in its order.
    bool requestStop(Player* player, std::string_view name, const as::ContextHandle& context,
                     bool waitGround, bool noMove, s32 priority, bool waitState, bool noHit,
                     bool autoFall, bool rideOff);

    // Restarts the stop `name` (player::Restart).
    // Whether the stop was running (and is now restarting).
    bool restart(Player* player, std::string_view name, bool returnStatus);  // 0x7100542f34

    std::vector<StopRestart> restarts;  // 0x0
    std::string name;  // 0x18: the stop's name (GetStopName, GetStopRequestName)
    s32 priority = 0;  // 0x30: requestStop's priority
    // 0x7100543128: one frame of the stop: restarts the stops whose script ended.
    void update(Player* player);
    u32 flags = 0;  // STOP_WAIT_*
    u32 keepFlags = 0;  // 0x38: STOP_KEEP_*
    bool request = false;
    bool stopped = false;
    // 0x3e: also keeps the stop state from counting its stay time (player::state::Stop).
    bool restarting = false;
    // 0x3f: cleared by player::EndPartyAbilityStop while the player is in the stop state.
    bool partyAbilityStop = false;
    bool nextNoWaitAccess = false;
    u8 pad_41[0x48 - 0x41];
    bool silhouette = false;  // player::EnableSilhouette, DisableSilhouette
    bool keepStar = false;
    u8 pad_4a[0x4c - 0x4a];
    s32 stopFrames = 0;  // 0x4c: cleared as a stop is taken (requestStop)
};
static_assert(sizeof(StopWait) == 0x50, "StopWait layout");
static_assert(offsetof(StopWait, stopFrames) == 0x4c, "StopWait layout");

// The stick levels of the player's moves (the object at 0x1010; the class is not mapped; only the
// members used are named).
struct StickParam {
    f32 walkLevel;  // the stick's length from which the player walks
    f32 runLevel;   // and runs (PlayerStateManager::getStickLevel)
};

// What the player is made to do by the system (the object at 0x1008; the class is not mapped).
struct SystemCtrl {
    bool stickOnPrev = false;  // 0x0: stickOn last frame
    u8 pad_1[0x4 - 0x1];
    f32 stickAnglePrev = 0.0f;  // 0x4: stickAngle last frame
    bool stickOn = false;  // 0x8: the stick is out of its dead zone (PlayerStateManager::updateStick)
    u8 pad_9[0xc - 0x9];
    f32 stickAngle = 0.0f;  // 0xc
    math::Vec3 lastStick;  // 0x10: the stick as it was last held out (read as a vector, like stick)
    math::Vec3 stick;  // 0x20: the stick now (PlayerStateManager::updateStickDir)
    math::Vec3 rawStick;  // 0x30: the stick as read last frame, before updateStickDir smoothed it
    f32 stopTime = 0.0f;  // 0x40: cleared when the stop state starts
    u8 reserved_44[0x4c - 0x44] = {};
    f32 fallLimitY = __builtin_inff();  // 0x4c: +infinity once the falling state ends
    // 0x50: a move of the player that Bowser's breath clears as it starts (provisional name).
    math::Vec3 moveVec;
    bool staying = false;  // 0x60: cleared when the stay state ends
    // 0x61: a jump asked for while staying, started the next frame (checkModeChange).
    bool jumpQueued = false;
    bool shipModeEnded = false;  // 0x62: set when the ship mode's end state is left
    // 0x63: set while player::ToNormalModeImmediateEx ends the plane mode at once (provisional
    // name).
    bool immediateEnd = false;
    u32 hammerHitAttribute = 0;  // 0x64: the attribute of the mesh the hammer hit
    std::string hammerHitModel;  // 0x68: the model the hammer hit (Player::playHammerHitEffect)
    s32 type = 0;  // SYSTEM_CTRL_*
    u8 pad_84[0x90 - 0x84];
    u8 reserved_90[0xc0 - 0x90] = {};
    // 0xc4: the speed of the rise; a rise at or below 0 turns into a fall (KoopaBreath::update;
    // provisional name).
    union {
        math::Vec3 moveDiff;  // 0xc0
        struct {
            u8 pad_c0[4];
            f32 riseSpeed;    // 0xc4
        };
    };
    SystemCtrl() : moveDiff() {}
    // A push added to the stick move while pushSpeed is above 0: its direction (degrees) and
    // speed (PlayerStateManager::updateStickMove; provisional names).
    f32 pushDir = 0.0f;    // 0xd0
    f32 pushSpeed = 0.0f;  // 0xd4
    // While non-zero the stick move may reach twice the speed, or the speed plus twice the push
    // (updateStickMove); set from the attribute of the map object stood on (provisional name).
    f32 pushBoost = 0.0f;  // 0xd8
    u8 pad_dc[0xe0 - 0xdc];
    math::Vec3 dispOffsetPos;  // 0xe0: chr::SetDispOffsetPos for Mario
    math::Vec3 dispOffsetMove;  // 0xf0: cleared with dispOffsetPos (Manager::encountStop)
    f32 dispOffsetTime = 0.0f;  // 0x100: cleared with it
    f32 moveDir = 0.0f;         // 0x104
    f32 hammerDir = 0.0f;       // 0x108
    // 0x10c: the side of the camera the stick points to: -1, 0 (towards or away) or 1
    // (PlayerStateManager::updateMoveSpeed).
    s32 stickSide = 0;
    math::Vec3 hammerHeadPos;  // 0x110: where the head of the hammer is
    u8 reserved_120[0x145 - 0x120] = {};
    u8 pad_145[0x148 - 0x145];
    u32 blinkCount = 0;  // 0x148 (StartBlink; cleared by EndBlink)
    bool blinkBusy = false;  // 0x14c: StartBlink leaves the blink state alone while set; EndBlink clears it
    u8 pad_14d[0x150 - 0x14d];
    u8 reserved_150[0x158 - 0x150] = {};
    u8 pad_158[0x160 - 0x158];
    u8 reserved_160[0x170 - 0x160] = {};
    u32 edgeCount = 0;  // 0x170: frames spent on an edge (the Ototo state starts at ActionParam::ototoCount)
    union {
        f32 edgeSpeed = 0.0f;  // 0x174
        s32 edgeFrame;  // 0x174
    };
    u8 reserved_178[0x180 - 0x178] = {};
    bool reserved_180 = false;
    u8 pad_181[0x190 - 0x181];
    math::Vec3 pos;        // 0x190: the player's position (getPosX, ...)
    math::Vec3 prevPos;    // 0x1a0
    math::Vec3 centerPos;  // 0x1b0: one unit above the position
    bool stopHold = false;         // 0x1c0: cleared as the stop ends (StopWait::update)
    bool reserved_1c1 = false;
    u8 pad_1c2[0x1c4 - 0x1c2];
    f32 setPosY;           // 0x1c4: the height last set from outside
    u8 pad_1c8[0x1d0 - 0x1c8];
    u8 reserved_1d0[0x1d4 - 0x1d0] = {};
    f32 setPosOffsetY = 0.0f;     // 0x1d4: added to the height when the player is put back (the partner's ability)
    u8 reserved_1d8[0x1e0 - 0x1d8] = {};
    s32 setPosCounter;     // 0x1e0: reset when the position is set
    u8 reserved_1e4[0x1e6 - 0x1e4] = {};
    u8 pad_1e6[0x1e8 - 0x1e6];
    u8 reserved_1e8[0x1fc - 0x1e8] = {};
    f32 dokanFrame = 0.0f;        // 0x1fc: frames pushing into a side pipe
    // While set updateStickMove does not hold the move to the speed (provisional name).
    bool moveHeld = false;         // 0x200
    u8 pad_201[0x204 - 0x201];
    u8 reserved_204[0x20c - 0x204] = {};
    bool reserved_20c = true;
    bool hammerPrevStick = false;  // 0x20d
    u8 pad_20e[0x210 - 0x20e];
    // The down pipe the player stands over (PlayerStateManager::checkArea; provisional names):
    // its locate name, empty when none.
    std::string downDokanName;  // 0x210
    bool onDownDokan = false;           // 0x228
    bool downDokanEntered = false;      // 0x229: set as the pipe is found, cleared once the player moves
    u8 pad_22a[0x22c - 0x22a];
    // Two uses of one word: the jumps' count, and the wait of a found pipe. checkArea sets the wait to
    // DebugFlag::m_DownDokanFoundWait as a pipe is found and clears it as it is left, and
    // updateGroundMove holds the player while it is above 0.
    union {
        s32 jumpCount = 0;        // 0x22c: cleared when the rising state starts
        f32 downDokanWait;    // 0x22c
    };
    math::Vec3 downDokanPos;  // 0x230: the centre of the pipe's area box
};
static_assert(sizeof(SystemCtrl) == 0x240, "SystemCtrl layout");
static_assert(offsetof(SystemCtrl, staying) == 0x60, "SystemCtrl layout");
static_assert(offsetof(SystemCtrl, riseSpeed) == 0xc4, "SystemCtrl layout");
static_assert(offsetof(SystemCtrl, blinkCount) == 0x148, "SystemCtrl layout");
static_assert(offsetof(SystemCtrl, stopHold) == 0x1c0, "SystemCtrl layout");
static_assert(offsetof(SystemCtrl, downDokanPos) == 0x230, "SystemCtrl layout");

// Event and outside flags (the object at 0x1018; the class is not mapped).
struct Flags {
    u32 action = 0;   // the script's player::ACTION_* (ActionFlgCheck, SetActionFlg)
    u32 event = 0;    // EventOn, EventOff, EventFlgCheck
    u32 outside = 0;  // OUTSIDE_*
    u8 pad_c[0x10 - 0xc];  // main allocates 0x10 bytes (Player::Player)
};

// The player's current style (the object at 0x1000; the class is not mapped).
struct PlayerStyle {
    const char* m_Name;  // "MarioYoshiRide", "MarioBarrelLift"
    // 0x08: zeroed by the constructor with a non-char store (Player::Player loads mem::g_Manager
    // for the next allocation before it); use not known.
    u64 m_Unk08 = 0;
    const char* m_JumpDataName = nullptr;  // 0x10: the style's entry of wld::chr::s_jumpData
    f32 m_HitOffsetY = 0.0f;  // 0x18: the HitObj's offsetY
    f32 m_GroundRingRadius = 0.0f;  // 0x1c
    math::Vec3 m_HitSize;  // 0x20: the HitObj's size; x is its radius
    math::Vec3 m_SubSize;  // 0x30: copied with the style (use not known)
    f32 m_WalkSpeed = 0.0f;  // 0x40 (Player::getWalkSpeed)
    f32 m_RunSpeed = 0.0f;   // 0x44 (Player::getRunSpeed)
    f32 m_SpeedMax = 0.0f;   // 0x48 (Player::getMoveSpeedMax)
    f32 m_StickSpeedScale = 0.0f;  // 0x4c: scales the stick's target speed (updateStickMove; provisional name)
    // 0x50: the frames the move speed takes to change, walking, running and stopping
    // (PlayerStateManager::updateMoveSpeed).
    u32 m_SpeedFrames[3] = {};
    u32 m_KeyMask = 0;  // 0x5c: keys the style ignores (PlayerKey::update)
};
static_assert(sizeof(PlayerStyle) == 0x60, "PlayerStyle layout");
static_assert(offsetof(PlayerStyle, m_WalkSpeed) == 0x40, "PlayerStyle layout");
static_assert(offsetof(PlayerStyle, m_KeyMask) == 0x5c, "PlayerStyle layout");

// A state of the player's state machine (RTTI wld::base::State<wld::fld::player::Player>).
typedef base::State<Player> State;

// The stick's turning (0x710053e274 updates it from the stick and returns the turns made).
struct StickSpin {
    f32 angle = 0.0f;     // 0x00: the stick's angle last frame
    f32 turned = 0.0f;    // 0x04: the degrees turned
    bool active = false;  // 0x08: the stick is out of its dead zone
    f32 frames = 0.0f;    // 0x0c: the frames it has been out
    bool done = false;    // 0x10: set once the frames pass 5

    // 0x710053e274: one frame of the stick (x, y); returns the turns made.
    f32 update(f32 x, f32 y);
};
static_assert(sizeof(StickSpin) == 0x14, "StickSpin layout");
static_assert(offsetof(StickSpin, done) == 0x10, "StickSpin layout");

// The roll mode's turning (the object at PlayerStateManager + 0x5c; the class name is not known).
struct RollWork {
    // 0x71008e41b0: takes the player's direction (flipping the side when it turned by more than a
    // quarter) and works the roll's angles out again, `offset` added to the roll angle.
    // Out of line (src/wld/fld/player/states.cpp): the state manager's constructor inlines it only
    // at link time, after its own stores were merged.
    RollWork();
    void setDir(Player* player, f32 offset);
    // 0x71008e3fd8: the roll's angles from the player's direction, the speeds cleared.
    void reset(Player* player);
    // 0x71008e4384: one frame of the roll: the speed (updateSpeed), the move along the roll's
    // direction, the joints, the rolling sound and dust (name invented).
    void move(Player* player);
    // 0x71008e44bc: the roll's speed and angles from the stick (name invented).
    void updateSpeed(Player* player);
    // 0x71008e6d64: the angles from the player's move while the roll is stopped
    // (Player::updateBefore; name invented).
    void follow(Player* player);
    // 0x71008e7574: ends the roll mode's turning (PlayerStateManager::endRollModeImmediate).
    void finish(Player* player);
    // 0x71008e6c04: lctAngleX and lctAngleZ from the "Roll_Lct" joint (name invented).
    void updateLct(Player* player);
    // 0x71008e72b8: the roll faces left (the end of the roll mode turns the player to 270
    // degrees from the camera; name invented).
    bool isLeft(Player* player);
    // 0x71008e73d4: one frame of the roll mode's end (name invented).
    void updateEnd(Player* player);
    void stop() {
        speed = 0.0f;
        accel = 0.0f;
        turn = 0.0f;
    }

    f32 speed;     // 0x00
    f32 accel;     // 0x04
    f32 lctAngleX;  // 0x08: the "Roll_Lct" joint's x rotation, negated (0x71008e6c04)
    f32 lctAngleZ;  // 0x0c: its z rotation, negated
    f32 turn;      // 0x10
    f32 baseAngle;  // 0x14: 180 - the direction
    f32 rollAngle;  // 0x18
    f32 viewAngle;  // 0x1c
    f32 sideAngle;  // 0x20
    f32 baseAnglePrev;  // 0x24
    bool dirLeft;  // 0x28: the roll mode faces left (Player::isModeDirLeft)
    u8 pad_29[0x2c - 0x29];
    f32 unused2c;  // 0x2c: cleared by the constructor and 0x71008e3fd8, read nowhere
    f32 unused30;  // 0x30
    f32 unused34;  // 0x34
    f32 dir;       // 0x38: the direction the angles were made for
    bool unused3c = false;  // 0x3c: set in updateSpeed on group 9 air hit
};
static_assert(offsetof(RollWork, sideAngle) == 0x20, "RollWork layout");
static_assert(offsetof(RollWork, unused3c) == 0x3c, "RollWork layout");

// The player's state machine (RTTI wld::fld::player::PlayerStateManager, the object at 0xff8).
class PlayerStateManager : public base::StateManager<Player, PlayerStateId> {
public:
    explicit PlayerStateManager(Player* player);  // 0x710053b324
    ~PlayerStateManager() override;  // 0x710053c58c

    Player* m_Player;  // 0x40
    // 0x48: the stick's turns that start the roll mode from the slit mode (checkModeChange); its
    // `turned` is the roll's charge, 360 per level (GetRollModeChargeLevel).
    StickSpin m_RollSpin;

    // 0x710053f42c: on the ground: starts the Ototo state after long enough on an edge, and ends
    // the ship mode once the ship has landed.
    void checkGroundChange();
    // 0x710053f714: the jump button was pressed and the player may jump now (not named in
    // data/functions.csv; the name is invented). Not decompiled.
    bool isJumpTrigger();
    // 0x7100542410: the end of every state's postCollision. Not decompiled.
    void postCollisionCommon();
    // 0x71005407ec: moves the player's height towards the ground or the water. Not decompiled.
    u8 updateHeight();
    // 0x71005408f4: moves the player by the stick. Not decompiled.
    void updateStickMove();
    // 0x710053dfb0: the boots level and the stick's direction in the air. Not decompiled.
    void updateAirStick();
    // 0x710054042c: whether there is room to end the roll mode (player::IsRollNarrowArea). Not
    // decompiled.
    bool canEndRollMode();

    // 0x710053c7a8: the move speed from the stick level (walk or run) and the ground.
    void updateMoveSpeed();
    // 0x710053ccc0: the stick level of (x, y): 0 none, 1 walk, 2 run.
    s32 getStickLevel(f32 x, f32 y);
    // 0x710053cf24: the stick's direction, with the disabled axes and the stick limit.
    void updateStickDir(bool keep);
    // 0x710053f5a8: reads the stick (the axes `noX`, `noY` held at 0) and returns its level.
    s32 updateStick(bool noX, bool noY);
    // 0x710053d3a8: the hammer's hit plays its effect (not in pik_02's 2D, nor deep in gra_05).
    bool canHammerHitEffect();
    // 0x710053d4a0: sets the style change up: the style, its in and out animations, and the
    // function run once it is done.
    void setStyleChange(std::string_view style, std::string_view in, std::string_view out,
                        std::function<void()> callback);
    // The ends without their animation (party::ToNormalModeImmediateEx; 0x710053d5a0-0x710053de68).
    void endJabaraGrabImmediate();
    void endSlitModeImmediate();
    void endRollModeImmediate();
    void endPlaneModeImmediate();
    void endShipModeImmediate();
    void endJabaraJumpImmediate();
    void endHammerKaitenImmediate();
    // The slit mode starts or ends, the spin hammer runs, the spring jump runs. Not inline: main reads the
    // state's id again at each of these tests in player::ToNormalModeImmediateEx (inlined at the link only;
    // no copies in main, the names are invented).
    bool isSlitModeChange() const;
    bool isHammerKaiten() const;
    bool isJabaraJump() const;
    // 0x710053e4dc: Bowser's swim jump of his level (`swim`), or the style's jump again.
    void setSwimJumpData(bool swim);
    // 0x710053e708: the jump of the style, the moon or the roll mode.
    void updateJumpData();
    // 0x710053ee70: starts the plane, roll or slit mode when its key item and room allow.
    void checkModeChange();
    // 0x710053f29c: the walk or run animation from the move speed.
    void updateMoveLevel();
    // 0x710053f714, 0x710053f854, 0x710053f96c: the jump, hammer and hip attack buttons start
    // their action now.
    bool isStartJump();
    bool isStartHammer();
    bool isStartHipAttack();
    // 0x710053fa60, 0x71005400ec: there is room to begin and to end the slit mode.
    bool canBeginSlitMode();
    bool canEndSlitMode();
    // 0x71005417c8: the move of the ground under the player (conveyors).
    void updateGroundMove();
    // 0x7100541e28: the areas of the map the player is in.
    void checkArea(Player* player);

    RollWork m_Roll;  // 0x5c
    StickSpin m_StickSpin;    // 0x9c: the stick's turning (the bellows in Stay, the spring jump)
};
static_assert(sizeof(PlayerStateManager) == 0xb0, "PlayerStateManager layout");
static_assert(offsetof(PlayerStateManager, m_Player) == 0x40, "PlayerStateManager layout");
static_assert(offsetof(PlayerStateManager, m_StickSpin) == 0x9c, "PlayerStateManager layout");

// The state of the style change (state 0xf), which knows the state it leads to.
class StyleChangeState : public State {
public:
    StyleChangeState(const char* name, s32 id) : State(name, id) {}
    // By reference: the read is then aligned as an s32 and not as a member of the state, which
    // keeps it apart from the read of a state's id where both are compared.
    const s32& getNextId() const { return m_NextId; }

    s32 m_NextId;  // 0x50
};
static_assert(sizeof(StyleChangeState) == 0x58, "StyleChangeState layout");
static_assert(offsetof(StyleChangeState, m_NextId) == 0x50, "StyleChangeState layout");

// The player's keys (the object at Player + 0xfa8; the class name is not known). FIXME: Player
// still maps some of its words on its own (m_PartyAbilityButtons, m_Buttons, m_HintFlags,
// m_ModeMask, m_DisabledButtons); they are keys.hold, keys.trigger, keys.mask, modeMask and
// disabled here.
struct PlayerKey {
    // 0x7100521304: masks the keys by what `player` may do now, reads them, and works out which
    // actions are turned off (`disabled`).
    void update(Player* player);

    chr::KeyControl* control;  // 0x00: the field's keys (a shared chr::KeyField)
    chr::KeyState keys;        // 0x08
    u32 modeMask;              // 0x38: keys a minigame or lecture leaves (Player::m_ModeMask)
    u32 disabled;              // 0x3c: the actions turned off this frame
    s32 forceTimer;            // 0x40: frames forceMask is still added to disabled
    u32 forceMask;             // 0x44
};
static_assert(offsetof(PlayerKey, forceMask) == 0x44, "PlayerKey layout");

// Bits of PlayerKey::keys and PlayerKey::disabled (named after the player's switches that turn
// them off).
const u32 KEY_JUMP = 0x1;
const u32 KEY_ACCESS = 0xa;
const u32 KEY_HAMMER = 0x4;
const u32 KEY_WALK = 0x10;

// The shared field keys at Player + 0xfa8 (the first word of the PlayerKey): the player takes
// them from chr::g_KeyFieldHolder, and its destructor deletes the keys and the holder.
struct SharedKeys {
    chr::KeyControl* control = nullptr;

    ~SharedKeys() {
        if (chr::g_KeyFieldHolder != nullptr) {
            if (*chr::g_KeyFieldHolder != nullptr) {
                delete *chr::g_KeyFieldHolder;
                *chr::g_KeyFieldHolder = nullptr;
            }
            delete chr::g_KeyFieldHolder;
            chr::g_KeyFieldHolder = nullptr;
        }
    }
};

// The handle of the player's damage event: the destructor stops the event if it still runs.
class DamageEventHandle : public as::ContextHandle {
public:
    DamageEventHandle() {}
    ~DamageEventHandle() {
        if (get() != nullptr) {
            as::g_Manager->stopContext(*this, true);
        }
    }
    DamageEventHandle& operator=(const as::ContextHandle& handle) {
        as::ContextHandle::operator=(handle);
        return *this;
    }
};

class Player : public chr::Chr {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Player, chr::Chr>(); }

    // Declared first so that it stays the key function: the vtable is not emitted until the
    // destructor is written.
    ~Player() override;  // 0x7100523e34
    // 0x710052373c: the members' first values; the state machine, the style and the system's
    // objects are made here. Manager::create's pool holds the player.
    explicit Player(Manager* manager);
    // 0x71005246b8: takes the style of the game mode (s_playerData's "NormalMario", "Peach" or
    // "Koopa") and its jump data.
    void setupStyle();
    // 0x710052ec20: sets the player `id` up with the model `model` ("P_MAR", "P_PCH", "P_KPA"):
    // its scripts, its hit shapes and its effects.
    void init(const char* id, const char* model);
    void updateVisibility() override;  // 0x7100524b9c: the frame's input and actions
    void updateBefore() override;      // 0x7100527c70
    void updateMove() override;        // 0x710052824c
    void updateHit() override;         // 0x7100528984
    void updateChildren() override;    // 0x7100528038
    // A badge colour change replays the sub model's animations (0x710052ebf8).
    void onEvent(const chr::ChrEvent& event) override;
    // Slot 42 (0x710053026c): the base's, then the sub model's four models.
    void notifyEvent(const std::function<void(chr::ModelCtrl&)>& func) override;
    // 0x710052af00: the hits of Bowser's 2D stages (blocks, coins and enemies from below and
    // above).
    void updateKoopa2DHit();
    // 0x7100531780: free to act: no stop, no damage event or system control script, alive, and
    // no party change (not named in data/functions.csv; the name is invented). Not decompiled.
    bool isFree();
    void* getDefaultParam() override;  // 0x710053a67c: the type node (GetStaticType)
    void onUpdateBegin() override;  // 0x710052ebf4: empty
    f32 getPosX() override;     // 0x7100536054
    f32 getPosY() override;     // 0x7100536060
    f32 getPosZ() override;     // 0x710053606c
    f32 getCenterX() override;  // 0x7100536078
    f32 getCenterY() override;  // 0x7100536084
    f32 getCenterZ() override;  // 0x71005360a0
    void onPosSet() override;   // 0x71005360ac
    f32 getHitOffsetY() override;  // 0x7100536130
    f32 getHitOffsetZ() override;  // 0x7100536150
    bool isWalkSpeed() override;  // 0x7100535ec4
    void setCheckToHitMap(bool enable) override;       // 0x7100532984
    void setCheckToHitMapUpper(bool enable) override;  // 0x71005329d8
    void setCheckToHitMapLower(bool enable) override;  // 0x71005329f4
    void setCheckToHitMapSide(bool enable) override;   // 0x7100532a10
    bool isBeginSlitMode() override;  // 0x7100536d70
    bool isEndSlitMode() override;    // 0x7100536da4
    bool isSlitMode() override;       // 0x7100536ddc
    bool isRollMode() override;       // 0x7100536e1c
    bool isModeDirLeft() override;    // 0x7100536e30
    bool isCheckToHitMapUpper() override;  // 0x7100532a2c
    bool isCheckToHitMapLower() override;  // 0x7100532ab8
    bool isCheckToHitMapSide() override;   // 0x7100532b44
    math::Vec3 getPos() override;          // 0x710053970c
    f32 getFaceAngle() override;           // 0x7100531448
    void updateModelSrt() override;        // 0x7100536170
    void updateModelAnime() override;      // 0x7100536334
    void updateDispModel(bool on) override;  // 0x710053669c: also the landing's sound and smoke
    void playInSE() override;              // 0x7100536bf8: Bowser's splash in the 2D stages too
    void playOutSE() override;             // 0x7100536cb4
    u64 getCollisionMask() override;       // 0x7100539ef8
    void onAnimeEvent(s32 event) override;  // 0x7100536ec0
    bool isDrawn() override;               // 0x7100539698
    bool isFalling() override;              // 0x71005396dc

    // 0x7100530a48: the hammer's hit sound and effect at `mtx` (the second label when `alt`).
    void playHammerHitEffect(const math::Mtx43& mtx, bool alt);
    // 0x7100531504: an NPC may react to the player (stand off, find him): not stopped, free, and
    // not in an event, a lecture's lock, the jabara grab or the encount-free outside.
    bool isEnableEncount();
    // 0x710053170c: stopped (or in the stop state) by a stop below priority 200.
    bool isLowPriorityStop();
    // FIXME: 0x7100531780 was declared twice (isFree above, isFreeMove here); this name stays for
    // the NPCs' EventWait and Talking states and forwards to isFree.
    bool isFreeMove() { return isFree(); }
    // 0x7100532580: the status bar can be shown now (BUTTON_STATUS).
    bool isEnableStatusShow();
    // The falls into water, an abyss and lava (0x7100534d7c, 0x71005350f8, 0x71005353fc): as
    // startTogeFall, with "damage::water", "damage::abyss" and "damage::lava".
    void startWaterFall();
    void startAbyssFall();
    void startLavaFall();
    // 0x7100539044: the animation of the approach to a gap (MoveWork::slitDepth).
    void setSlitEnterAnime();
    // 0x710051d870: whether the player stands at an edge: 1 at one, 2 while leaving it, 0 when
    // not (the walk state counts SystemCtrl::edgeCount by it). Not decompiled.
    s32 checkEdge();
    // 0x710051d620: the ground below the edge ahead of the player, in `pos`; whether there is some.
    bool checkEdgeGround(math::Vec3* pos);
    // 0x710051dc20: at an edge, or leaving one after ActionParam::ototoCount frames on it.
    bool isOtotoEdge();
    // 0x7100518f80: turns the player for the swing (Hammer::enter and update); `angle` gets the
    // direction, `start` for the first frame.
    void updateHammerDir(f32* angle, bool start);
    // 0x710051c040: the direction of the move stick (or of the stick limit), in degrees; with
    // `raw` the stick's own.
    f32 getMoveStickAngle(bool raw);
    // 0x7100539360: the style's third speed (PlayerStyle::m_SpeedMax), scaled as the walk speed
    // (Bowser's swim rate in the 2D water, the moon).
    f32 getMoveSpeedMax();
    // 0x710053971c: records the frame's position and run in the histories.
    void updatePosHistory(f32 speed, const math::Vec3& move);

    // The state machine, as the player's own manager.
    PlayerStateManager* getStateManager() const {
        return static_cast<PlayerStateManager*>(m_StateManager.get());
    }

    // Whether the state machine is in the state `id`.
    bool isState(PlayerStateId id) const {
        State* state = m_StateManager->m_Current;
        return state != nullptr && state->m_Id == id;
    }

    // Whether the state machine's previous state is `id`.
    bool isPrevState(PlayerStateId id) const {
        State* state = m_StateManager->m_Prev;
        return state != nullptr && state->m_Id == id;
    }
    // The paper mode is `type` (chr::PERA_*).
    bool isPeraType(s32 type) const { return m_Pera->m_Type == type; }
    // The outside power (0x1150); none in the slit mode while it is for the paper mode game.
    math::Vec3 getMovePower() const;
    // The paper mode is the slit mode (Party::checkSlitMode; no copy in main, the name is invented).
    bool isPeraSlit() const;
    // The roll mode with its start and end; the plane mode (player::ToNormalModeImmediateEx; no copies in
    // main, the names are invented).
    bool isRollModeAll() const;
    bool isPlaneMode() const;
    // The state machine's state, -1 when it has none.
    s32 getStateId() const {
        State* state = m_StateManager->m_Current;
        return state != nullptr ? state->m_Id : -1;
    }
    // The style or the paper mode is changing.
    bool isModeChange() const {
        State* state = m_StateManager->m_Current;
        if (state != nullptr) {
            switch (state->m_Id) {
            case STATE_STYLE_CHANGE:
            case STATE_SHIP_MODE_START:
            case STATE_SHIP_MODE_END:
            case STATE_SLIT_MODE_START:
            case STATE_SLIT_MODE_END:
            case STATE_ROLL_MODE_START:
            case STATE_ROLL_MODE_END:
                return true;
            default:
                break;
            }
        }
        return false;
    }

    // 0x710052e568: the player can start an action: not stopped, not under the system's control,
    // alive, no mode change running, not in a battle and no party change.
    bool canAct();
    // 0x7100531b94: the partner's ability can start now: the player is free and on the ground and
    // every partner is (or Mario rides Yoshi). With the menu closed only the partner of type 5
    // may, and not while ACTION_NO_PARTY_ABILITY is set.
    bool isEnablePartyAbility();
    // 0x710052fc90: puts the player in the form the map is entered in (the pouch's entry mode:
    // paper, roll or boat). Not decompiled yet.
    void applyEntryMode();
    // 0x7100532edc: hurts the player by `damage` and starts the damage event of `type`: the
    // script function `func` ("player_damage_event" when null or empty) of `script` (the
    // player's own when null), with the type, the influence, the damage, `pos`, the recover
    // height and the knock-back direction in its local work. The partner reacts by its type.
    // Returns the HP left. `direct` ends a running event first.
    s32 damage(s32 damage, s32 type, s32 frame, f32 influence, const chr::ChrHandle& chr, const char* func,
               const as::ScriptHandle* script, bool direct, bool hpLimit1, const math::Vec3& pos,
               f32 recoverHeight, f32 knockBackDir);
    // Ends the damage event (player::ExitDamageEvent).
    void exitDamageEvent();  // 0x7100534788 (player::ExitDamageEvent)
    // Blinks for `frame` frames, invincible meanwhile (player::StartBlink).
    void startBlink(u32 frame) {
        m_StatusFlags |= chr::STATUS_MUTEKI;
        m_SystemCtrl->blinkCount = frame;
        if (!m_SystemCtrl->blinkBusy) {
            Blink& blink = m_Blink;
            s32 interval = frame > 60 ? 3 : 1;
            s32 period = interval * 2;
            blink.mode = BLINK_MODE_SCRIPT;
            blink.frame = 0;
            blink.period = period;
            blink.interval = interval;
            blink.enabled = true;
            blink.timer = 0;
        }
    }
    // Ends the blinking (player::EndBlink).
    void endBlink() {
        m_ModelLoads.m_Model->m_Visible = true;
        m_StatusFlags &= ~chr::STATUS_MUTEKI;
        m_SystemCtrl->blinkCount = 0;
        if (m_Blink.mode == BLINK_MODE_SCRIPT) {
            m_StyleFlags &= ~chr::STYLE_BLINK;
            m_HouseOut = true;
            m_Blink.mode = BLINK_MODE_END;
            m_Blink.timer = 0;
            m_Blink.enabled = false;
            m_Blink.frame = 0;
            m_Blink.interval = 0;
            m_Blink.period = 0;
        }
        m_SystemCtrl->blinkBusy = false;
    }
    // Start the scripts "player_stay" (0x7100535854), "party::system_party_hello" (0x71005359fc),
    // "party::system_party_hello_immediate" (0x71005348e0),
    // "party::system_party_bye" (0x7100535b94) and "party::system_party_bye_immediate" (0x7100535d2c).
    void startStayEvent();
    void startPartyHello();
    void startPartyHelloImmediate();
    // Starts the system control's damage with the spike damage's fall script (0x7100534a78).
    void startTogeFall();
    void startPartyBye();
    void startPartyByeImmediate();
    // 0x7100531a58: the partner's ability starts: it can (isEnablePartyAbility, and for the
    // partners of type 1 and 7 isEnableCallPartyHint), the partner's script does not run, and
    // button 0x80 is pressed alone (button 0x80000 while Mario rides Yoshi).
    bool isStartPartyAbility();
    // 0x7100531f10, 0x71005320ac, 0x7100532248, 0x71005323e4: the shortcut of button 0x1000,
    // 0x2000, 0x4000, 0x8000 can open now (isEnableShortcut with its switch and button).
    bool isEnableShortcut1();
    bool isEnableShortcut2();
    bool isEnableShortcut3();
    bool isEnableShortcut4();
    // 0x7100531d10: the same for the menu (button 0x40), which Bowser's 2D stages open in the air.
    bool isEnableMenu();
    // 0x71005325ec: the same for button 0x100, which m_DisableShortcut closes too.
    bool isEnableQuickMenu();
    bool isEnableShortcut(bool force, u32 button, bool withKoopa2D, bool quick);
    // The script behind `handle` runs.
    static bool isRunning(const as::ContextHandle& handle) {
        as::Context* context = handle.get();
        return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
    }
    // The damage event runs: the flag or its script, and with `withSystemCtrl` the system
    // control's script too (0x7100531644).
    bool isDamageEvent(bool withSystemCtrl);
    // A handle to the damage event's script (0x71005357c8).
    as::ContextHandle getDamageEvent();
    // In the jabara grab state, changing style towards it, or stopped out of it (0x7100531eb8).
    bool isJabaraGrabAll();
    s32 damageOnlyHP(s32 damage, bool hpLimit1);   // 0x7100535700: returns the HP left
    // The moon's gravity holds (MoveWork::moonGravity or a moo_* map); does not read the player.
    bool isMoonGravity();                          // 0x71005390d8
    f32 getWalkSpeed();                            // 0x7100535eec
    f32 getRunSpeed();                             // 0x71005391f8
    void playStampSE();                            // 0x7100530318
    bool isPlaneModeAll();                         // 0x7100538b64
    bool isSlitNarrowArea();                       // 0x7100538c34 (player::IsSlitNarrowArea)
    bool isJabaraJumpAll();                        // 0x7100538fa8
    void toPlaneMode(f32 dir);                     // 0x71005395c0
    void toRollModeImmediate();                    // 0x710053014c
    // 0x7100519ca0: the hammer's hits while it swings (the hammer and stop states'
    // postCollision).
    void updateHammerHit();
    // 0x7100532cfc: where the hammer's head is `frame` frames into the swing (up to 6): the
    // swing's curve scaled and turned with the player, from the player's position. Always true.
    bool getHammerHeadPos(f32 frame, math::Vec3* pos);
    // 0x7100532798: sets the collision object up from the style and the jump data, at the
    // player's position.
    void setupHitObj() override;
    // 0x710051bcc0: puts the hammer away (turns its hit shapes off).
    void endHammer();
    void beginVivianHide();                        // 0x7100532bd0
    void endVivianHide();                          // 0x7100532c68
    bool isEnableCallPartyHint();                  // 0x71005318c4
    void setKoopa2DMode(s32 mode);                 // 0x7100538020
    s32 getKoopa2DLevel();                         // 0x7100536ae4
    void setPeachSizeNormal();                     // 0x7100538498
    void setPeachSizeBig();                        // 0x7100538654
    void setPeachSizeSmall();                      // 0x7100538810
    void applyYoshiColor();                        // 0x710053a090
    math::Vec3 getRecoverPos();                    // 0x710052e66c
    void setDisableJump(bool disable);
    bool isDisableJump() const;
    bool isDisableAccess() const;
    bool isDisableWalk() const;
    bool isDisableHammer() const;
    bool isDisableMoveStickX() const;
    bool isDisableMoveStickY() const;
    bool isStar() const;
    // Mario rides Yoshi (style "MarioYoshiRide"; player::IsYoshiRide). src/wld/fld/player/style.cpp.
    bool isYoshiRide() const;
    // Mario carries Bobbery's barrel (style "MarioBarrelLift"; player::IsBarrelLift). The same file.
    bool isBarrelLift() const;
    // The fall off Yoshi (the script's ACTION_YOSHI_RIDE_FALL). The same file.
    bool isYoshiRideFall() const;
    void setDisableMenu(bool disable, bool withShortcut);
    void setDisableMoveX(bool negative, bool positive);
    void setDisableMoveStickX(bool disable);
    void setDisableMoveStickY(bool disable);
    void setDisableAccess(bool disable);
    void setDisableWalk(bool disable);
    void setDisableHammer(bool disable);
    void setDisableMenuForParty(bool disable);
    void setForceEnableHelp(bool enabled);
    void setMenuStopSE(bool enabled);
    void setShortcutStopSE(bool enabled);
    void setDisableCallParty(bool disable);
    void setDisableSysAnime(bool disable);
    void setUsePushAnime(bool pushanime);
    // Not in the background and not Bowser in a 2D stage.
    // Out of line in src/wld/fld/player/player.cpp: other units inline it only at the link (Stay::enter).
    bool isPlainStage() const;
    // The model has animations and plays `name` now.
    bool isAnime(const char* name) const {
        return m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0] != nullptr &&
               m_ModelLoads.m_AnimeNames[0] == name;
    }
    // The jump in use is the jabara jump ("mario_jabarajump"). src/wld/fld/player/style.cpp.
    bool isJabaraJumpData() const;
    // The jump data is "mario_jumpstand" (src/wld/fld/player/style.cpp).
    bool isJumpStandData() const;
    // FAKE: the foot flags are read as a whole (a volatile read).
    u64 getHitFootFlag() const {
        const volatile u64& flag = m_HitFootFlag;
        return flag;
    }
    // 0x710053908c: plays `name` on the sub model in its plain mode.
    void setSubModelAnime(std::string_view name, bool restart);
    // 0x71005389cc: a fall off an edge counts (plain style, no paper mode, no ride).
    bool isCountedFall();
    // Bit 7 of the byte at 0x214 (chr::Chr::m_DrawFlags): the player stands on something.
    bool isOnGround() const { return (m_DrawFlags & 0x80) != 0; }
    // Stops the slide (the knock-back and stop states and the hammer hit do it twice).
    void setSlideVec(const math::Vec3& vec) {
        m_SlideVecPrev = vec.XZ();
        m_SlideVec = vec.XZ();
    }
    // The same, the paper direction no longer fixed.
    void setSlideVecFree(math::Vec3 vec) {
        m_Direction.m_Flags &= ~chr::DIRECTION_FIX_PERA_DIR;
        setSlideVec(vec);
    }
    // Starts the roll mode's turning again from the player's direction.
    void resetRoll() {
        getStateManager()->m_Roll.stop();
        getStateManager()->m_Roll.setDir(getStateManager()->m_Player, 0.0f);
    }

    struct {
    // FAKE: the array clears them in one piece, apart from the switches after them.
    union {
        bool m_ActionSwitches[0xb] = {};  // 0xf20
        struct {
            bool m_SucceededHipAttack;     // 0xf20
            bool m_SucceededHipAttackNow;  // 0xf21
            bool m_FailedHipAttack;        // 0xf22
            bool m_SucceededKaitenHammer;  // 0xf23
            bool m_SucceededJabaraJump;    // 0xf24
            bool m_SucceededPartyAbility;  // 0xf25
            bool m_LectureMode;            // 0xf26
            bool m_MinigameRollMode;       // 0xf27
            bool m_MinigameSlitMode;       // 0xf28
            bool m_MinigameMode;           // 0xf29
            bool m_DisablePinchAnim;       // 0xf2a
        };
    };
    u8 pad_f2b;
    u32 m_LectureMask = 0;              // 0xf2c (LECTURE_*)
    bool m_DisableJump = false;             // 0xf30
    bool m_DisableAccess = false;           // 0xf31
    bool m_DisableWalk = false;             // 0xf32
    bool m_DisableHammer = false;           // 0xf33
    bool m_SpareSwitchF34[3] = {};  // 0xf34: false from construction; no reader found
    bool m_ForcePartyAbility = false;       // 0xf37: isStartPartyAbility succeeds at once
    bool m_ForceMenu = false;               // 0xf38: isEnableMenu succeeds at once
    bool m_ForceShortcut[4] = {};        // 0xf39: isEnableShortcut1 ... 4 succeed at once
    bool m_ForceQuickMenu = false;          // 0xf3d: isEnableQuickMenu succeeds at once
    bool m_SpareSwitchF3E[2] = {};  // 0xf3e: [1] is read by StateFieldMain::update before canAct
    bool m_DisableMenu = false;             // 0xf40
    bool m_DisableMenuBy[2] = {};        // 0xf41: two more switches that close the shortcuts
    bool m_DisableMenuForParty = false;     // 0xf43
    bool m_DisableShortcut = false;         // 0xf44
    bool m_DisableShortcutBy = false;       // 0xf45: one more switch that closes the quick menu
    bool m_ForceEnableHelp = false;         // 0xf46
    bool m_MenuStopSE = false;              // 0xf47
    bool m_ShortcutStopSE = false;          // 0xf48
    bool m_DisableCallParty = false;        // 0xf49
    bool m_DisableCallPartyHint = false;    // 0xf4a
    bool m_ForceCallPartyHint = false;      // 0xf4b: isEnableCallPartyHint succeeds (the hint is not shut)
    bool m_DisableMoveStickX = false;       // 0xf4c
    bool m_DisableMoveStickY = false;       // 0xf4d
    bool m_DisableMoveStickXSys = false;    // 0xf4e
    bool m_DisableMoveStickYSys = false;    // 0xf4f
    bool m_LockHammerDir = false;           // 0xf50
    u8 pad_f51[0xf54 - 0xf51];
    };
    f32 m_HammerDir = 0.0f;                // 0xf54
    bool m_LockConfettiDir = false;         // 0xf58
    u8 pad_f59[0xf5c - 0xf59];
    f32 m_ConfettiDir = 0.0f;              // 0xf5c
    f32 m_LockHammerDirValue = 0.0f;       // 0xf60
    bool m_DisableSysAnime = false;         // 0xf64
    u8 pad_f65[0xf68 - 0xf65];
    res::ResHandle m_ScriptRes;     // 0xf68: the player's script file (the damage event runs in it)
    // 0xf88: "party_api.bin", which init loads beside the player's script (FIXME: by the file
    // names init loads; the order of the two handles is not checked).
    res::ResHandle m_PartyScriptRes;
    // 0xfa8: the start of the PlayerKey (FIXME: see PlayerKey).
    SharedKeys m_KeyControl;
    // FIXME: the keys are reached as a PlayerKey from here until the members above are merged.
    PlayerKey& getKey() { return *reinterpret_cast<PlayerKey*>(&m_KeyControl); }
    u8 pad_fb0[0xfb2 - 0xfb0] = {};
    u8 m_PartyAbilityButtons = 0;   // 0xfb2 (PARTY_ABILITY_BUTTON_*)
    u8 pad_fb3 = 0;
    u32 m_Buttons = 0;              // 0xfb4: the buttons the player's actions read
    u8 pad_fb8[0xfc0 - 0xfb8] = {};
    u32 m_HintFlags = 0;            // 0xfc0: bit 5 shuts the hint of the partner's call
    u8 pad_fc4[0xfcc - 0xfc4] = {};
    f32 m_HitOffsetY = 0.0f;        // 0xfcc (getHitOffsetY)
    f32 m_HitOffsetZ = 0.0f;        // 0xfd0 (getHitOffsetZ)
    bool m_StickLimit = false;      // 0xfd4 (SetStickLimit)
    u8 pad_fd5[0xfd8 - 0xfd5] = {};
    math::Vec2 m_StickLimitDir;     // 0xfd8: the stick direction the limit allows
    u32 m_ModeMask = 0;             // 0xfe0 (MINIGAME_*, IRAI_*, LOCKER_*)
    u32 m_DisabledButtons = 0;      // 0xfe4: the buttons whose action is turned off
    // 0xfe8: PlayerKey::forceTimer and forceMask, then a flag the constructor clears.
    s32 m_KeyForceTimer = 0;        // 0xfe8
    u32 m_KeyForceMask = 0;         // 0xfec
    bool m_KeyWork = false;         // 0xff0
    u8 pad_ff1[0xff8 - 0xff1];
    std::unique_ptr<base::StateManager<Player, PlayerStateId>> m_StateManager;  // 0xff8: a PlayerStateManager
    std::unique_ptr<PlayerStyle> m_Style;  // 0x1000
    std::unique_ptr<SystemCtrl> m_SystemCtrl;  // 0x1008
    std::unique_ptr<StickParam> m_StickParam;  // 0x1010
    std::unique_ptr<Flags> m_Flags;  // 0x1018
    std::unique_ptr<Hammer> m_Hammer;  // 0x1020
    std::unique_ptr<StopWait> m_StopWait;  // 0x1028
    bool m_InDamageEvent = false;   // 0x1030: cleared by ExitDamageEvent
    u8 pad_1031[0x1034 - 0x1031];
    s32 m_DamageType = 0;           // 0x1034
    DamageEventHandle m_DamageEvent;  // 0x1038: the script player::Damage runs ("player_damage_event")
    chr::ChrHandle m_DamageChr;     // 0x1050 (GetDamageChr)
    union {
        struct {
            u32 m_OtotoStep;                // 0x1070
            u8 pad_1074[0x1078 - 0x1074];
            f32 m_OtotoFrame;               // 0x1078
            bool m_OtotoMove;               // 0x107c
            u8 pad_107d[0x1080 - 0x107d];
        };
        struct {
            f32 m_OtotoPos[3];              // 0x1070: cleared by Ototo::enter
            bool m_OtotoSide;               // 0x107c: set by Ototo::enter when |m_HitOffsetZ| > |m_HitOffsetY|
        };
    };
    bool m_Star = false;            // 0x1080
    bool m_StarRequest = false;     // 0x1081
    bool m_StarEnding = false;      // 0x1082: cleared by the constructor; no reader found
    u8 pad_1083;
    s32 m_StarTimer = 0;            // 0x1084: cleared by player::StarCancel
    // The blink lives in a buffer of words.
    Blink m_Blink;                  // 0x1088
    Blink& getBlink() { return m_Blink; }
    party::Party* m_Party = nullptr;  // 0x10a0: the partner with the player, null when none
    bool m_PartySpare = false;      // 0x10a8: cleared by the constructor; no reader found
    u8 pad_10a9[0x10b0 - 0x10a9];
    math::Vec3 m_FollowPos = math::Vec3::Zero();  // 0x10b0 (getPos)
    math::Vec3 m_PartyNoFollowAreaMin;  // 0x10c0 (provisional)
    math::Vec3 m_PartyNoFollowAreaMax;  // 0x10d0
    bool m_PartyNoFollowAreaSet = false;  // 0x10e0
    bool m_PartyNoFollowArea = false;  // 0x10e1
    u8 pad_10e2[0x10f0 - 0x10e2];
    math::Vec3 m_PartyNoFollowWarpPos;  // 0x10f0
    bool m_PartyForceRecoverArea = false;  // 0x1100
    u8 pad_1101[0x1110 - 0x1101];
    math::Vec3 m_PartyForceRecoverWarpPos;  // 0x1110
    bool m_GameOver = false;        // 0x1120
    bool m_DisableGameOver = false;  // 0x1121
    u8 pad_1122[0x1128 - 0x1122];
    std::string m_GameOverFunc = "void player_gameover()";  // 0x1128: the declaration of the game over's function (SetGameOverFunc)
    bool m_JumpDataOnce = false;    // 0x1140: m_Jump.data was set for the next jump only (ChangeJumpParamOnce)
    bool m_JumpDataKeep = false;    // 0x1141: cleared by the constructor; no reader found
    u8 pad_1142[0x1144 - 0x1142];
    f32 m_JumpScale = 1.0f;         // 0x1144: 1.0 from construction; no reader found
    bool m_DisableFollowItem = false;  // 0x1148
    bool m_FallFromWalk = false;    // 0x1149: the fall started in the walk or run state
    u8 pad_114a[0x1150 - 0x114a];
    math::Vec3 m_MovePower;         // 0x1150 (SetMovePower: x, 0, z)
    f32 m_MovePowerY = 0.0f;        // 0x1160
    bool m_MovePowerForPaperModeGame = false;  // 0x1164
    u8 pad_1165[0x1168 - 0x1165];
    f32 m_StickMoveScale = 1.0f;    // 0x1168
    // 0x116c: negative, positive.
    // FAKE: the union has them cleared one by one.
    union {
        bool m_DisableMoveX[2];
        struct {
            bool m_DisableMoveNegative = false;
            bool m_DisableMovePositive = false;
        };
    };
    u8 pad_116e[0x1170 - 0x116e];
    f32 m_NoStickUpAngle = 0.0f;    // 0x1170
    bool m_StickSpare = false;      // 0x1174: cleared by the constructor, set by the function that places the player (name provisional)
    u8 pad_1175[0x1180 - 0x1175];
    math::Vec3 m_RecoverPos;        // 0x1180 (SetRecoverPos)
    bool m_RecoverSpare = false;    // 0x1190: cleared by the constructor; no reader found
    u8 pad_1191[0x1198 - 0x1191];
    std::deque<bool> m_RunHistory;  // 0x1198: whether the player ran, by frame (CheckRun)
    std::deque<math::Vec3> m_PosHistory;  // 0x11c8: the positions of the last frames (GetFallPower)
    u8 pad_11f8[0x1200 - 0x11f8];
    math::Vec3 m_SlideVec;          // 0x1200
    math::Vec3 m_SlideVecPrev;      // 0x1210
    // 0x1220: the move of each of the last frames on the ground (updatePosHistory; at most
    // collision::dbg::DebugFlag::m_MoveHistoryMax).
    std::deque<math::Vec3> m_MoveHistory;
    bool m_NoLandSlide = false;     // 0x1250: the hip attack's landing keeps no slide on ice
    u8 pad_1251[0x1258 - 0x1251];
    // 0x1258: a deque of unknown element type that the constructor leaves empty (provisional).
    std::deque<math::Vec3> m_SlideHistory;
    // 0x1288: the slide's friction is taken with the stick held too (postCollisionCommon).
    bool m_SlideWithStick = false;
    u8 pad_1289[0x1290 - 0x1289];
    as::ContextHandle m_StayEvent;  // 0x1290: "player_stay"
    as::ContextHandle m_SystemCtrlEvent;  // 0x12a8: the script of a SYSTEM_CTRL_DAMAGE ("<name>_fall")
    as::ContextHandle m_PartyEvent;  // 0x12c0: "system_party_hello"; stopped when a partner's damage reaction starts
    as::ContextHandle m_PartyByeEvent;  // 0x12d8: "system_party_bye"
    bool m_JabaraJumping = false;   // 0x12f0: set when the jump is the "mario_jabarajump"
    bool m_DisablePartyAbility = false;  // 0x12f1: the partner's ability cannot start
    u8 pad_12f2[0x12f4 - 0x12f2];
    f32 m_DisablePartyAbilityDir = 0.0f;  // 0x12f4
    bool m_Koopa2D = false;         // 0x12f8: Bowser's 2D stages (setKoopa2DMode)
    u8 pad_12f9[0x12fc - 0x12f9];
    // 0x12fc: the height the fall started at (five above the position from the ground); Bowser's
    // big landings in the 2D stages are those from 4.8 higher (updateDispModel).
    f32 m_FallStartY = 0.0f;
    f32 m_FallStartYWork = 0.0f;    // 0x1300: cleared by the constructor; no reader found
    bool m_UsePushAnime = false;    // 0x1304
    u8 pad_1305[0x1308 - 0x1305];
    snd::Handle m_ShipSe;           // 0x1308: the ship mode's loop sound (updateDispModel)
    bool m_InWaterSe = false;       // 0x1318: the water sound was played (updateDispModel)
    u8 pad_1319[0x131c - 0x1319];
    f32 m_LastShipY = 0.0f;         // 0x131c: the height while out of the water (updateDispModel)
    eft::Handle m_ShipEffect;       // 0x1320: killed by player::EraseEffectForShipModeGame
    bool m_ShipEffectShown = false;  // 0x1338: cleared with it
    bool m_EraseEffectForPlaceShip = false;  // 0x1339
    bool m_StopShipModeLoopSound = false;    // 0x133a
    bool m_ShipSpare = false;        // 0x133b: cleared by the constructor; no reader found
    u8 pad_133c[0x1340 - 0x133c];
    std::unique_ptr<SubModel> m_SubModel;  // 0x1340
    bool m_DisablePaperModeBgmControl = false;  // 0x1348
    u8 pad_1349[0x1350 - 0x1349];
    std::unique_ptr<fs::ResFile, std::function<void(fs::ResFile*)>> m_YoshiColorFile;  // 0x1350
    // 0x1390-0x1480: set up by the constructor; most of it is not traced (names invented).
    bool m_AutoDisposFlag0 = false;  // 0x1390
    bool m_AutoDisposFlag1 = false;  // 0x1391
    u8 pad_1392[0x1398 - 0x1392];
    u64 reserved_1398 = 0;
    u64 reserved_13a0 = 0;
    bool reserved_13a8 = false;
    bool reserved_13a9 = false;
    u8 pad_13aa[0x13b0 - 0x13aa];
    // A list of unknown element type that the constructor leaves empty, and an iterator at its end.
    std::list<void*> m_AutoDisposList;  // 0x13b0
    std::list<void*>::iterator m_AutoDisposEnd = m_AutoDisposList.end();  // 0x13c8
    // A position, a value and a path through nodes that the constructor makes empty (not traced).
    math::Vec3 m_AutoDisposPos = math::Vec3(nn::util::Vector3f::ConstantZero);  // 0x13d0
    f32 m_AutoDisposTime = 0.0f;                                                // 0x13e0
    u8 pad_13e4[0x13e8 - 0x13e4];
    math::RoundedNonuniformSpline m_AutoDisposPath;                             // 0x13e8
    // The spot the player's auto-disposed items are put at (the string is built by the constructor).
    std::string m_AutoDisposSpot = "__AutoDisposItem__Spot";  // 0x1400
    // A sound handle and a character handle the constructor leaves empty (not traced).
    snd::Handle m_ExtraSe;           // 0x1418
    chr::ChrHandle m_ExtraChr;       // 0x1428
    u8 pad_1448[0x1450 - 0x1448];
    // 0x1450: six words the constructor zeroes and the destructor leaves alone (not traced).
    u64 reserved_1450[6] = {};
    // 0x1480: set to 10 as the flight on Yoshi ends. FIXME: what reads it is not traced.
    f32 m_YoshiFlyEndValue = 0.0f;
};
static_assert(offsetof(Player, m_AutoDisposList) == 0x13b0, "Player layout");
static_assert(offsetof(Player, m_YoshiFlyEndValue) == 0x1480, "Player layout");

// FAKE: false, from another unit (style.cpp): inlined at link time only, it keeps the constructor's
// clears of the switches in pieces until then (Player::Player).
bool SwitchOff();

// 0x71008e763c: the roll's top speed and acceleration now (RollWork::updateSpeed; name invented).
void GetRollSpeedParams(Player* player, f32* speed, f32* accel);
// 0x7100530cc4: plays one of the sounds of the equipped Attack FX badges (ITEM_BADGE_PIKKYORO_*)
// at `pos`, picked at random. `player` is not read (the hammer spin passes its player).
void PlayAttackFxSE(Player* player, const math::Vec3& pos);
// 0x710053a510: the locator `name` of the character's model, made the first time; null when the
// skeleton has no bone of that name.
gfx::lct::Locator* FindLocator(chr::Chr* chr, const char* name);

// Yoshi's model file names (body, back, dot) for each color. One table, shared by Player::init,
// Player::applyYoshiColor and Npc::entry (all three address 0x7100ed6518 directly); its entries are
// not const, so applyYoshiColor reads names[0] again after the deleter's calls, as main does.
extern __attribute__((visibility("hidden"))) const char* g_YoshiModels[7][3];

}  // namespace player
}  // namespace fld
}  // namespace wld

// Kept (possibly original): the node is instantiated in one file only (see wld::chr::StaticChrType).
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::player::Player, wld::chr::Chr>();
