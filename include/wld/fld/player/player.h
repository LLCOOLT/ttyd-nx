#pragma once

// A player character (RTTI wld::fld::player::Player, derived from wld::chr::Chr).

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
#include "wld/fld/constants.h"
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
// FAKE: the player's type node is reached without a call (see InlinesChrNode in wld/chr/chr.h).
template <>
struct InlinesChrNode<fld::player::Player> {
    static constexpr bool value = true;
};
}  // namespace chr

namespace fld {
namespace player {

/**
 * Player states (PlayerStateManager's current state id; RTTI wld::fld::player::PlayerStateId). The ids are
 * the indices the PlayerStateManager constructor stores each wld::fld::player::state::* object at; the names
 * follow those classes. The natives test these.
 */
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

// The bits of the player's keys (PlayerKey: what he presses, and the masks of the actions turned off), with the
// button each stands for (chr::KeyField::update).
const u32 KEY_JUMP = 0x1;                 // A
const u32 KEY_ACCESS = 0xa;               // A: talks, opens, enters
const u32 KEY_ACCESS_NO_JUMP = 0x8;       // the part of KEY_ACCESS that counts while an access takes the jump's button
const u32 KEY_HAMMER = 0x4;               // B
const u32 KEY_WALK = 0x10;                // the stick out of its centre (chr::KEY_STICK)
const u32 KEY_PARTY_HINT = 0x20;          // ZL: asks the partner for a hint
const u32 KEY_MENU = 0x40;                // + or -
const u32 KEY_PARTY_ABILITY = 0x80;       // X
const u32 KEY_QUICK_MENU = 0x100;         // L: the ring of the partners
const u32 KEY_PLANE_MODE = 0x200;         // Y
const u32 KEY_SLIT_MODE = 0x400;          // ZR
const u32 KEY_SHIP_MODE = 0x800;          // Y
const u32 KEY_SHORTCUT_1 = 0x1000;        // left: the partner menu
const u32 KEY_SHORTCUT_2 = 0x2000;        // up: the item menu
const u32 KEY_SHORTCUT_3 = 0x4000;        // right: the badge menu
const u32 KEY_SHORTCUT_4 = 0x8000;        // down: the journal
const u32 KEY_STATUS = 0x10000;           // R: shows the status bar (Player::isEnableStatusShow)
const u32 KEY_PARTY_ABILITY_HOLD = 0x20000;  // X held: the partner's ability goes on
const u32 KEY_HIP_ATTACK = 0x40000;       // A in the air
const u32 KEY_MODE_END = 0x80000;         // B: ends the plane and the roll mode, lets go of a bar, gets off Yoshi
const u32 KEY_KOOPA_BREATH = 0x100000;    // B held: Bowser breathes fire
const u32 KEY_ALL = 0x1fffff;

// The keys that open a menu, ask for a hint or start the partner's ability.
const u32 KEYS_SHORTCUT = KEY_SHORTCUT_1 | KEY_SHORTCUT_2 | KEY_SHORTCUT_3 | KEY_SHORTCUT_4;
const u32 KEYS_MENU = KEYS_SHORTCUT | KEY_QUICK_MENU | KEY_PARTY_ABILITY | KEY_MENU | KEY_PARTY_HINT;
// Of these keys only one may be pressed at a time for a menu to open.
const u32 KEYS_MENU_ALONE = KEYS_MENU | KEY_SHIP_MODE | KEY_PLANE_MODE | KEY_ACCESS_NO_JUMP;

// Player::m_LectureMask in the lessons of a paper mode, a move or an ability (SetLectureModeFor*): every key is
// off but the ones the lesson is about.
const u32 LECTURE_PLANE_MODE = KEY_ALL & ~(KEY_PLANE_MODE | KEY_ACCESS);
const u32 LECTURE_PLANE_MODE_2 = KEY_ALL & ~(KEY_WALK | KEY_ACCESS);
const u32 LECTURE_PLANE_MODE_3 = KEY_ALL & ~(KEY_MODE_END | KEY_WALK | KEY_ACCESS);
const u32 LECTURE_SLIT_MODE = KEY_ALL & ~KEY_SLIT_MODE;
const u32 LECTURE_HIP_ATTACK = KEY_ALL & ~(KEY_HIP_ATTACK | KEY_JUMP);
const u32 LECTURE_KAITEN_HAMMER = KEY_ALL & ~(KEY_WALK | KEY_HAMMER);
const u32 LECTURE_ROLL_MODE = KEY_ALL & ~(KEY_SLIT_MODE | KEY_WALK);
const u32 LECTURE_ROLL_MODE_2 = KEY_ALL & ~(KEY_WALK | KEY_JUMP);
const u32 LECTURE_JABARA_JUMP = KEY_ALL & ~(KEY_MODE_END | KEY_WALK | KEY_JUMP);
const u32 LECTURE_SHIP_MODE = KEY_ALL & ~(KEY_SHIP_MODE | KEY_ACCESS);
const u32 LECTURE_SHIP_MODE_2 = KEY_ALL & ~(KEY_SHIP_MODE | KEY_WALK | KEY_ACCESS);
const u32 LECTURE_PARTY_ABILITY = KEY_ALL & ~(KEY_MODE_END | KEY_PARTY_ABILITY);
const u32 LECTURE_PARTY_ABILITY_KEEP = KEY_ALL & ~(KEY_MODE_END | KEY_PARTY_ABILITY_HOLD | KEY_PARTY_ABILITY);
const u32 LECTURE_PARTY_ABILITY_KEEP_AND_MOVE =
    KEY_ALL & ~(KEY_MODE_END | KEY_PARTY_ABILITY_HOLD | KEY_PARTY_ABILITY | KEY_WALK);
const u32 LECTURE_YOSHI = KEY_ALL & ~(KEY_WALK | KEY_JUMP);
const u32 LECTURE_STOP = KEY_ALL & ~KEY_WALK;

// PlayerKey::modeMask in the minigames, the hammer request and at the lockers: every key is off but these.
const u32 MINIGAME_PLANE_MODE = KEY_ALL & ~(KEY_MODE_END | KEY_PLANE_MODE | KEY_MENU | KEY_WALK);
const u32 MINIGAME_SLIT_MODE = KEY_ALL & ~(KEY_SLIT_MODE | KEY_MENU | KEY_WALK | KEY_JUMP);
const u32 MINIGAME_ROLL_MODE = KEY_ALL & ~(KEY_MODE_END | KEY_MENU | KEY_WALK | KEY_JUMP);
const u32 MINIGAME_SHIP_MODE = KEY_ALL & ~(KEY_MENU | KEY_WALK);
const u32 IRAI_HAMMER_ONLY = KEY_ALL & ~KEY_HAMMER;
const u32 LOCKER_OPEN_ONLY = KEY_ALL & ~(KEY_MODE_END | KEY_WALK | KEY_ACCESS);

// Bits of the player's Chr::m_StatusFlags beside chr::STATUS_*: set with STATUS_JUMP as a jump, or a stroke of the
// swimming Bowser, starts. It is cleared with the others of the air; nothing reads it.
const u32 STATUS_JUMP_STARTED = 0x100;
// What the states clear once the player is on the ground or changes his shape.
const u32 STATUS_IN_AIR_MASK =
    chr::STATUS_JUMP | chr::STATUS_FALL | chr::STATUS_AIRBORNE | STATUS_JUMP_STARTED;
// The attribute of the bars the spring jump grabs (AirUp::postCollision, Player::getCollisionMask).
const u64 ATTRIBUTE_JABARA_GRAB_SOLID = 1ull << 52;
// What a stop sets and its end clears (Player::updateStop). Nothing in the field sets bit 0x10000000.
const u32 STATUS_STOP_MASK = 0x10000000 | chr::STATUS_NO_CTRL | chr::STATUS_NO_HIT_MAP | chr::STATUS_NO_TOUCH |
                             chr::STATUS_CHECK_MOBJ;

// The group of the player's "." hit shape and the groups it meets (m_Group, m_CollideMask): Mario's own, and those
// while he hides in Vivian's shadow (Player::beginVivianHide).
const u32 PLAYER_GROUP = collision::hit::SHAPE_GROUP_PLAYER;
const u32 PLAYER_COLLIDE_MASK =
    collision::hit::SHAPE_GROUP_NPC | collision::hit::SHAPE_GROUP_MOBJ_MESH | collision::hit::SHAPE_GROUP_ITEM |
    collision::hit::SHAPE_GROUP_PARTY | collision::hit::SHAPE_GROUP_MAP | collision::hit::SHAPE_GROUP_EX_PARTY |
    collision::hit::SHAPE_GROUP_MOBJ | collision::hit::SHAPE_GROUP_NPC_BODY;
const u32 VIVIAN_HIDE_GROUP = 1 << 2;
const u32 VIVIAN_HIDE_COLLIDE_MASK = collision::hit::SHAPE_GROUP_MOBJ_MESH | collision::hit::SHAPE_GROUP_MAP;

// Player::damage: what hurts Mario (player::DamageType_*).
const s32 DAMAGE_TYPE_YOKO = 1;             // a blow from the side
const s32 DAMAGE_TYPE_ENEMY_TOGE = 2;       // an enemy's spikes
const s32 DAMAGE_TYPE_ENEMY_YOKO_TOGE = 3;  // the same from the side
const s32 DAMAGE_TYPE_TOGE = 4;             // spikes on the map
const s32 DAMAGE_TYPE_YOKO_TOGE = 5;        // the same from the side
const s32 DAMAGE_TYPE_FIRE = 6;
const s32 DAMAGE_TYPE_WATER = 7;  // takes no HP
const s32 DAMAGE_TYPE_FALL = 8;   // takes no HP
const s32 DAMAGE_TYPE_ELECTRIC = 9;
const s32 DAMAGE_TYPE_ENEMY_FIRE = 10;

// SystemCtrl::type values.
const s32 SYSTEM_CTRL_NONE = 0;
const s32 SYSTEM_CTRL_ENCOUNT = 1;  // set by Manager::encountStop
const s32 SYSTEM_CTRL_DAMAGE = 6;
const s32 SYSTEM_CTRL_MAP_ENTRY = 7;  // set while the player enters the map by a link

// Player::m_Blink.mode values.
const s32 BLINK_MODE_END = 1;     // EndBlink
const s32 BLINK_MODE_SCRIPT = 3;  // StartBlink

// Bits of StopWait::flags.
const u32 STOP_WAIT_LANDING = 0x1;
const u32 STOP_WAIT_NO_INTERRUPT = 0x200;  // Player::isLowPriorityStop fails while set
const u32 STOP_WAIT_STATE = 0x80;        // waits until no mode change or ability state runs
const u32 STOP_WAIT_NO_MOVE = 0x2;       // requestStop's noMove
const u32 STOP_WAIT_NO_HIT = 0x100;      // requestStop's noHit (also chr::STATUS_NO_TOUCH)
const u32 STOP_WAIT_AIR = 0x400;         // set as the stop's end first finds the player off the ground
const u32 STOP_WAIT_DEFER = 0x8000;      // the request waits

// Bits of StopWait::keepFlags.
const u32 STOP_KEEP_HAMMER = 0x400;  // player::HammerKeep
const u32 STOP_KEEP_FALL = 0x1;  // set by player::Fall until Mario lands
const u32 STOP_KEEP_HAMMER_SWING = 0x40;  // set by player::Hammer, which waits until it is cleared

// StopRestart::mode: what restarts the stop. The names are invented.
const s32 STOP_RESTART_DONE = 0;          // it was restarted
const s32 STOP_RESTART_AUTO = 1;          // the end of its script (player::AutoRestart)
const s32 STOP_RESTART_BY_SCRIPT = 2;     // its script, which still runs
const s32 STOP_RESTART_SCRIPT_ENDED = 3;  // nothing: its script ended without restarting it

// Bits of Flags::action: what the player is doing (the script's ACTION_* constants, unless noted).
const u32 ACTION_JUMP = 0x1;
const u32 ACTION_HAMMER = 0x2;
const u32 ACTION_OTOTO = 0x4;       // staggers at an edge
const u32 ACTION_AWAWA = 0x8;
const u32 ACTION_HIP_ATTACK = 0x10;     // no script name: set as the hip attack lands, cleared by its exit
const u32 ACTION_JABARA_CHARGE = 0x20;  // no script name: the bellows charge for the spring jump
const u32 ACTION_MODE_CHANGE = 0x40;    // no script name: the slit mode starts or ends, or a jump follows a fall
const u32 ACTION_MENU = 0x80;           // Player::canAct fails while set
const u32 ACTION_FIRST_ATTACK = 0x100;
const u32 ACTION_VIVIAN_HIDE = 0x200;   // hides in Vivian's shadow; Player::canAct fails while set
const u32 ACTION_KOURA_ATTACK = 0x800;  // Koops's shell attack; the partner cannot be called while set
const u32 ACTION_KOURA_ATTACK_HOLD = 0x1000;
const u32 ACTION_KOURA_ATTACK_RET = 0x2000;
const u32 ACTION_CLOUDA_WIND = 0x4000;  // Flurrie's wind; no partner ability while set
const u32 ACTION_BARREL_MOVE = 0x8000;
const u32 ACTION_YOSHI_RIDE_FALL = 0x10000;  // Player::isYoshiRideFall

// Bits of Flags::event: the event the player is in (the script's EVENT_* constants).
const u32 EVENT_ENTER = 0x2;
const u32 EVENT_EXIT = 0x4;
const u32 EVENT_TALK = 0x8;
const u32 EVENT_EVENT = 0x10;  // Player::canAct fails while set, except in a lecture
const u32 EVENT_ITEMGET = 0x80;
const u32 EVENT_NO_CINEMA = 0x100;
const u32 EVENT_CAMERA_NO_FOLLOW = 0x200;
const u32 EVENT_BATTLE = 0x400;
const u32 EVENT_CAMERA_NO_SHIFT = 0x800;
const u32 EVENT_STEALTH = 0x1000;     // cleared when the stop state ends
const u32 EVENT_FIELD_STOP = 0x2000;  // set while the stop state runs
const u32 EVENT_NO_JUMP = 0x10000;    // PlayerStateManager::isStartJump fails while set
const u32 EVENT_SET_DAMAGE_PARAM = 0x100000;
const u32 EVENT_SET_DAMAGE_PARAM_REQUEST = 0x200000;
const u32 EVENT_NG_FALL_JUMP = 0x400000;      // no jump out of a fall
const u32 EVENT_BATTLE_NO_MUTEKI = 0x800000;  // no invincibility after the battle
const u32 EVENT_FORCE_CINEMA = 0x2000000;
const u32 EVENT_PARTY_COMMAND = 0x4000000;
const u32 EVENT_PARTY_CHANGE = 0x8000000;  // set while the party change runs (WaitPartyChange)

// Bits of Chr::m_HitPlaceFlags the player's states test: the hit places touched this frame.
const u32 TOUCH_FRONT = collision::hit::HIT_PLACE_FLAG_FRONT;
const u32 TOUCH_GROUND = collision::hit::HIT_PLACE_FLAG_ONGROUND;
const u32 TOUCH_WALL = collision::hit::HIT_PLACE_FLAG_ONWALL;

// Bits of Flags::outside.
const u32 OUTSIDE_CAMERA_KEEP_Y = 0x20;  // the camera does not follow the height (the name is invented)
const u32 OUTSIDE_NO_ENCOUNT = 0x80;
const u32 OUTSIDE_NO_TOUCH_ITEM = 0x100;

/**
 * Constants of the player's actions (0x50 bytes of read-only data that the states and the state manager read;
 * only the members used are named).
 */
struct ActionParam {
    u8 pad_0[0x4];
    // The shapes "hammer_impact" and "hammer_shake" of the hammer's hit (Player::updateHammerHit).
    f32 hammerImpactHeight;  // 0x4
    f32 hammerShakeHeight;   // 0x8
    f32 hammerImpactRadius;  // 0xc
    f32 hammerShakeRadius;   // 0x10
    u8 pad_14[0x18 - 0x14];
    u32 hammerEndFrames;  // 0x18
    // 0x1c (1.5f): from where the hammer's swing meets walls when nothing is near (HitHammerMesh).
    f32 hammerReachFrame;
    f32 stopTime;  // 0x20: SystemCtrl::stopTime while the stick is held out
    u32 ototoCount;  // 0x24: frames on an edge (SystemCtrl::edgeCount) before the Ototo state
    u32 ototoWait;        // 0x28: frames in Ototo before returning to Stay
    f32 ototoStickAngle;  // 0x2c (100.0f)
    f32 ototoOffset;      // 0x30 (0.75f)
    u8 pad_34[0x38 - 0x34];
    f32 ototoSideDepth;   // 0x38 (4.0f)
    f32 ototoRotX;        // 0x3c
    f32 ototoRotY;        // 0x40
    u8 pad_44[0x50 - 0x44];
};
static_assert(sizeof(ActionParam) == 0x50, "ActionParam layout");
static_assert(offsetof(ActionParam, ototoCount) == 0x24, "ActionParam layout");
static_assert(offsetof(ActionParam, ototoRotY) == 0x40, "ActionParam layout");
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) const ActionParam g_ActionParam;

/**
 * Settings and counters of the player's movement, which partners and other characters read too.
 * The settings look like tuning values; most are never changed.
 */
struct MoveWork {
    MoveWork() {}

    f32 moveLimitXZ = 1.2f;  // 0x0
    // A partner's Fall state turns its jump animation to the fall one once the jump's first word
    // has fallen under this.
    f32 jumpFallSpeed = -0.1f;  // 0x4
    f32 shellTime = 20.0f;      // 0x8: PlayerParam::m_ShellTime as a stop restarts (StopWait::restart)
    // 0xc: the Y access's balloon moves away from the player by this part of the way between the
    // two. Zero or less leaves the balloon alone (PlayerParam::update).
    f32 accessBalloonRate = 0.5f;
    f32 jumpPower = 1.0f;       // 0x10
    f32 jumpPowerSub = 0.07f;       // 0x14
    f32 jumpPowerSubYoshi = 0.1f;   // 0x18
    f32 jabaraSpinMin = 0.5f;       // 0x1c
    f32 jabaraSpinDefault = 0.3f;   // 0x20
    f32 hipAttackLandWait = 300.0f; // 0x24: the frames the hip attack waits after landing
    // 0x28: on Yoshi, a turn of the stick keeps his full speed (updateStickMove).
    bool yoshiTurnKeepsSpeed = true;
    f32 reserved_2c = 0.7f;
    f32 moonSpeedScale = 0.6f;     // 0x30: the style's speeds are scaled by it on the moon (Player::getWalkSpeed)
    f32 hipAttackSpeedMax = 0.6f;  // 0x34: the hip attack starts while the jump speed lies between these
    f32 hipAttackSpeedMin = -0.25f; // 0x38
    bool koopa2DHits = true;  // 0x3c: Bowser hits blocks, coins and enemies in his 2D stages (updateKoopa2DHit)
    // The camera blend targets of the spring jump's charge levels 1 to 3 (state::JabaraJump::update),
    // and their step as a part of the target.
    f32 jabaraCameraBlend[3] = {0.1f, 0.2f, 0.3f};  // 0x40
    f32 jabaraCameraRate = 0.08f;                   // 0x4c
    // The step the spring jump's end sets, negated; a tenth of it when the jump did not start.
    f32 jabaraCameraEndStep = 0.2f;  // 0x50
    // The camera blend targets of the spin hammer's charge: its start, then levels 1 and 2
    // (state::HammerKaiten::update), their step as a part of the target, and the step the end
    // sets.
    f32 kaitenCameraBlend[3] = {0.1f, 0.2f, 0.3f};        // 0x54
    f32 kaitenCameraRate = 0.08f;                         // 0x60
    f32 kaitenCameraEndStep = 0.08f;                      // 0x64
    // The spin hammer's swing (state::HammerKaitenSwing::update): its length in
    // milliseconds and its turns at charge levels 1 to 3, then the wait after it (none after level
    // 3) and the one after a hit that stopped it.
    f32 kaitenSwingTime[3] = {700.0f, 500.0f, 1000.0f};   // 0x68
    f32 kaitenSwingTurns[3] = {1.0f, 1.0f, 5.0f};         // 0x74
    f32 kaitenEndWait = 150.0f;                           // 0x80
    f32 kaitenHitWait = 500.0f;                        // 0x84
    f32 reserved_88 = 0.01f;
    u32 hammerLevel = 0;  // 0x8c: the hammer's level when set; 0 takes it from the pouch
    bool hammerStop25 = true;  // 0x90: the hammer's stop has a step between 2 and 3, "停止25"
    f32 reserved_94 = 127.0f / 3.0f;
    bool reserved_98 = false;
    f32 breathLen = 0.3f;     // 0x9c
    f32 breathHeight = 0.3f;  // 0xa0
    f32 breathTime = 500.0f;  // 0xa4
    // The roll mode's speed (RollWork::updateSpeed, GetRollSpeedParams): the roll slows down
    // whenever no slope pushes it, whatever the stick; the stick and the slope add nothing past
    // the top speed; how much of the push is added a frame (0.025 without rollSlowsAlways); and
    // the push's scale while the stick points the way the roll already goes (against it the scale is 2).
    bool rollSlowsAlways = true;   // 0xa8
    bool rollLimitsAccel = true;   // 0xa9
    f32 rollAccelRate = 0.035f;    // 0xac
    f32 rollForwardScale = 0.7f;   // 0xb0
    // 0xb4: the frame of the slit mode's start after which it cannot be turned back on a lack of
    // room (state::BeginSlitMode::update).
    f32 slitBeginCancelFrame = 12.0f;
    f32 jumpPowerNow = 0.0f;   // 0xb8: jumpPower as the rising state took it
    math::Vec3 fallStartPos = math::Vec3(0.0f, 0.0f, 0.0f);  // 0xc0
    f32 waterBaseY = 0.0f;     // 0xd0
    f32 waterRange = 0.0f;     // 0xd4: cleared when the rising state ends
    // The slit mode in a gap (Player::update). Going in, the ground move slows down to
    // slitInMoveScale at full depth. Coming out, it is scaled by slitOutRate * slitOutMoveScale and
    // falls back to 1 within slitOutDuration milliseconds.
    f32 slitInMoveScale = 0.02f;   // 0xd8
    f32 reserved_dc = 1.0f;
    f32 slitOutMoveScale = 8.0f;   // 0xe0
    f32 slitOutDuration = 250.0f;  // 0xe4
    // The camera's character blend while the player goes into a gap, and its steps as a part of it:
    // in and back out, and out on the far side.
    f32 slitCameraBlend = 0.3f;    // 0xe8
    f32 slitCameraRate = 0.04f;    // 0xec
    f32 slitCameraOutRate = 0.3f;  // 0xf0
    // How far the player came out of the walls in front and behind since the last frame: below 0
    // while going in, -2 in the middle of the gap. The walk does not lean the model toward the
    // camera unless both are 0 (PlayerStateManager::updateMoveSpeed).
    f32 slitFrontMove = 0.0f;      // 0xf4
    f32 slitBackMove = 0.0f;       // 0xf8
    // How deep the player is in the walls in front and behind, 0 to 1.
    f32 slitFrontDepth = 0.0f;     // 0xfc
    f32 slitBackDepth = 0.0f;      // 0x100
    s32 reserved_104 = 0;
    // 0x108: the way through the gap: 0 outside; 1 at the wall behind, 2 deep in it, 3 between the
    // walls, 4 coming out of the one in front; -1 to -4 the same from the front.
    s32 slitDepth = 0;
    bool reserved_10c = true;
    bool reserved_10d = false;
    bool reserved_10e = true;
    bool enemyTouchCounts = false;  // 0x10f: an enemy that reacts to a contact also keeps its kind (Chr::checkHit)
    f32 heightDamping = 0.0f;  // 0x110: slows the height's move to the ground (PlayerStateManager::updateHeight)
    // 0x114: Guess: a debug switch against falling off the map. While set the player also collides
    // with the meshes of attribute bit 40, no edge stops him (Player::getCollisionMask,
    // Player::update), and he is not put back from far under the map.
    bool fallProof = false;
    s32 slitCameraOn = 0;      // 0x118: 1 while the camera blend of the slit mode is on
    // 0x11c: milliseconds left of the push out of a gap. Until it is 0 the player passes through the
    // meshes of attribute bit 39 and moves at walking speed at least.
    f32 slitOutTime = 0.0f;
    f32 slitOutRate = 0.0f;    // 0x120: how strong that push is, from how deep the player was
    f32 reserved_124 = 0.0f;   // the depth in the deeper wall
    // 0x128: scales the move speed of the ground move (PlayerStateManager::updateGroundMove).
    f32 groundMoveScale = 0.0f;
    f32 slitDeepDepth = 0.8f;    // 0x12c: from this depth in a wall slitDepth is 2 or -2
    f32 reserved_130 = 200.0f;
    // Milliseconds in the wall in front and in the one behind.
    f32 slitFrontTime = 0.0f;    // 0x134
    f32 slitBackTime = 0.0f;     // 0x138
    // 0x13c: the slit mode's button toggles it (slitToggleOn) instead of being held
    // (PlayerStateManager::canBeginSlitMode).
    bool slitToggle = false;
    bool slitToggleOn = false;   // 0x13d
    s32 slitStopCount = 0;   // 0x140: stops after which the slit mode is kept in the open
    bool fixedSlitMode = false;  // 0x144 (player::SetFixedSlitMode)
    // 0x145: B starts the roll mode from the slit mode at once (checkModeChange; a debug switch).
    bool rollByButton = false;
    bool reserved_146 = false;
    s32 reserved_148 = 0;
    f32 reserved_14c = 0.8f;
    s32 reserved_150 = 0;
    s32 reserved_154 = 0;
    s32 reserved_158 = 0;
    bool reserved_15c = false;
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
    // The squash as a character's paper turn ends (Chr::m_Bounce*, Chr::updateBefore); the second
    // set is for the player as Bowser.
    bool turnBounceLoop = true;          // 0x194
    f32 turnBounceScaleX = 23.0f;        // 0x198
    f32 turnBounceScaleY = 30.0f;        // 0x19c
    f32 turnBounceFrame = 12.0f;         // 0x1a0
    f32 turnBounceSpeed = 8.0f;          // 0x1a4
    bool koopaTurnBounceLoop = true;     // 0x1a8
    f32 koopaTurnBounceScaleX = 23.0f;   // 0x1ac
    f32 koopaTurnBounceScaleY = 30.0f;   // 0x1b0
    f32 koopaTurnBounceFrame = 12.0f;    // 0x1b4
    f32 koopaTurnBounceSpeed = 2.5f;     // 0x1b8
    // 0x1bc: stretches the longer axis of the stick in the roll mode, so that the roll keeps to the
    // axes (RollWork::updateSpeed).
    f32 rollStickBias = 4.0f;
    bool reserved_1c0 = false;
    s32 reserved_1c4[8] = {};
    // 0x1e4: the sinking state does not put the player back after 180 frames far under the map
    // (a debug switch).
    bool noWaterDownReset = false;
    // The rising state's times (milliseconds; it sets them to 200 and 500 every frame): it may end
    // after the first and turns its animation after the second.
    f32 waterUpEndTime = 200.0f;    // 0x1e8
    f32 waterUpAnimeTime = 500.0f;  // 0x1ec
    // The spin hammer's swing changes the collision object's size, and its end restores the
    // style's (state::HammerKaitenSwing).
    bool kaitenResizesHit = false;  // 0x1f0
    bool reserved_1f1 = false;
    s32 fallCount = 0;  // 0x1f4: falls off an edge in the plain style (state::Stay::postCollision)
    // The ground move's speed scale and, below 1, the share of the run speed its move is held
    // to (PlayerStateManager::updateGroundMove).
    f32 groundSpeedScale = 1.0f;  // 0x1f8
    // The edge probes of Player::update: the side probes'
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
    // The player staggers while edgeCount is above edgeStaggerStart, and gets over the edge once it
    // reaches edgeStaggerEnd.
    s32 edgeStaggerEnd = 20;         // 0x220
    s32 edgeStaggerStart = 2;        // 0x224
    s32 edgeWait = 0;                // 0x228: frames, set as a far probe finds an edge
    f32 groundMoveLimit = 0.0f;      // 0x22c
    s32 edgeCount = 0;               // 0x230: frames the player is pushed or runs at an edge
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
/** Puts back g_MoveWork's defaults (wld::fld::Manager::disposMap). */
void InitMoveWork();

// The models that follow the player's animations in the slit mode (the object at 0x1340; its
// class is chr::SlitModelCtrl, in wld/chr/slit_model_ctrl.h).
typedef chr::SlitModelCtrl SubModel;

/** The player's blinking (the object at 0x1088). */
struct Blink {
    s32 mode = BLINK_MODE_END;  // BLINK_MODE_*
    s32 timer = 0;
    bool enabled = false;  // player::IsBlink
    s32 frame = 0;
    s32 interval = 0;  // frames shown or hidden
    s32 period = 0;    // twice the interval
};

/** A stop that restarts when its script ends (an element of StopWait::restarts, 0x38 bytes). */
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

/** The stop-and-wait request of scripts (the object at 0x1028). */
struct StopWait {
    /** Stopped, and not restarting (player::IsStop). */
    bool isStop() const { return stopped && !restarting; }
    /**
     * Queues the stop `name` of `player` for the script thread `context`; the options are those of the
     * script's player::CustomStop, in its order.
     */
    bool requestStop(Player* player, std::string_view name, const as::ContextHandle& context,
                     bool waitGround, bool noMove, s32 priority, bool waitState, bool noHit,
                     bool autoFall, bool rideOff);

    /**
     * Restarts the stop `name` (player::Restart).
     * Whether the stop was running (and is now restarting).
     */
    bool restart(Player* player, std::string_view name, bool returnStatus);

    std::vector<StopRestart> restarts;  // 0x0
    std::string name;  // 0x18: the stop's name (GetStopName, GetStopRequestName)
    s32 priority = 0;  // 0x30: requestStop's priority
    /** One frame of the stop: restarts the stops whose script ended. */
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
    f32 stopFrames = 0.0f;  // 0x4c: how long the player has been stopped, without the time a message waits for a key
};
static_assert(sizeof(StopWait) == 0x50, "StopWait layout");
static_assert(offsetof(StopWait, stopFrames) == 0x4c, "StopWait layout");

/**
 * The stick levels of the player's moves (the object at 0x1010).
 */
struct StickParam {
    f32 walkLevel;  // the stick's length from which the player walks
    f32 runLevel;   // and runs (PlayerStateManager::getStickLevel)
};

/** The direction of a hammer swing (Player::updateHammerDir). */
struct HammerDir {
    f32 angle;       // the direction the player turns to, in degrees
    bool changed;    // the stick (or the script's lock) gave the direction
    f32 stickPower;  // SystemCtrl::stopTime of the swing
    f32 stickAngle;  // SystemCtrl::stickAngle of the swing
};

/** What the player is made to do by the system (the object at 0x1008). */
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
    // 0x44: when not 0, the speed the next rise starts with, in half units a frame at 60 frames a
    // second (state::AirUp::enter takes it and clears it).
    f32 nextJumpSpeed = 0.0f;
    f32 reserved_48 = 0.0f;
    f32 fallLimitY = __builtin_inff();  // 0x4c: +infinity once the falling state ends
    // 0x50: a move of the player that Bowser's breath clears as it starts.
    math::Vec3 moveVec;
    bool staying = false;  // 0x60: cleared when the stay state ends
    // 0x61: a jump asked for while staying, started the next frame (checkModeChange).
    bool jumpQueued = false;
    // 0x62: the partner, sent away for a paper mode, a jump or an ability, comes back the next time the player
    // stands (state::Stay::enter).
    bool partyHelloPending = false;
    // 0x63: set while player::ToNormalModeImmediateEx ends the plane mode at once.
    bool immediateEnd = false;
    u32 hammerHitMaterial = 0;  // 0x64: the material of the face the hammer hit (COL_MATERIAL_*)
    std::string hammerHitModel;  // 0x68: the model the hammer hit (Player::playHammerHitEffect)
    s32 type = 0;  // SYSTEM_CTRL_*
    u8 pad_84[0x90 - 0x84];
    u8 reserved_90[0xc0 - 0x90] = {};
    /** 0xc4: the speed of the rise; a rise at or below 0 turns into a fall (KoopaBreath::update). */
    union {
        math::Vec3 moveDiff;  // 0xc0
        struct {
            u8 pad_c0[4];
            f32 riseSpeed;    // 0xc4
        };
    };
    SystemCtrl() : moveDiff() {}
    // A push added to the stick move while pushSpeed is above 0: its direction (degrees) and speed
    // (PlayerStateManager::updateStickMove).
    f32 pushDir = 0.0f;    // 0xd0
    f32 pushSpeed = 0.0f;  // 0xd4
    // While non-zero the stick move may reach twice the speed, or the speed plus twice the push
    // (updateStickMove); set from the attribute of the map object stood on.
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
    // `pos` follows by a fifth of the way each frame instead of at once. Nothing sets it.
    bool followSlowly = false;
    u8 pad_1c2[0x1c4 - 0x1c2];
    f32 setPosY;           // 0x1c4: the height last set from outside
    u8 pad_1c8[0x1d0 - 0x1c8];
    // 0x1d0: from the player to the middle of the highest floors under it (Player::updateHit).
    // The partner's ability adds its height when it puts the player back.
    math::Vec3 floorOffset;
    // 0x1e0: how much farther than MoveWork::moveLimitXZ the camera's point may be from the player; 0 when the
    // position is set.
    f32 cameraSlack;
    u8 reserved_1e4[0x1e6 - 0x1e4] = {};
    u8 pad_1e6[0x1e8 - 0x1e6];
    u8 reserved_1e8[0x1fc - 0x1e8] = {};
    f32 dokanFrame = 0.0f;        // 0x1fc: frames pushing into a side pipe
    // While set updateStickMove does not hold the move to the speed.
    bool moveHeld = false;         // 0x200
    u8 pad_201[0x204 - 0x201];
    u8 reserved_204[0x20c - 0x204] = {};
    bool reserved_20c = true;
    bool hammerPrevStick = false;  // 0x20d
    u8 pad_20e[0x210 - 0x20e];
    // The down pipe the player stands over (PlayerStateManager::checkArea):
    // its locate name, empty when none.
    std::string downDokanName;  // 0x210
    bool onDownDokan = false;           // 0x228
    bool downDokanEntered = false;      // 0x229: set as the pipe is found, cleared once the player moves
    u8 pad_22a[0x22c - 0x22a];
    // 0x22c: while above 0 the pipe holds the player (updateGroundMove): checkArea sets it to
    // DebugFlag::m_DownDokanWait as a pipe is found and clears it as it is left; a jump
    // clears it too.
    f32 downDokanWait = 0.0f;
    math::Vec3 downDokanPos;  // 0x230: the centre of the pipe's area box
};
static_assert(sizeof(SystemCtrl) == 0x240, "SystemCtrl layout");
static_assert(offsetof(SystemCtrl, staying) == 0x60, "SystemCtrl layout");
static_assert(offsetof(SystemCtrl, riseSpeed) == 0xc4, "SystemCtrl layout");
static_assert(offsetof(SystemCtrl, blinkCount) == 0x148, "SystemCtrl layout");
static_assert(offsetof(SystemCtrl, stopHold) == 0x1c0, "SystemCtrl layout");
static_assert(offsetof(SystemCtrl, downDokanPos) == 0x230, "SystemCtrl layout");

/** Event and outside flags (the object at 0x1018). */
struct Flags {
    u32 action = 0;   // the script's player::ACTION_* (ActionFlgCheck, SetActionFlg)
    u32 event = 0;    // EventOn, EventOff, EventFlgCheck
    u32 outside = 0;  // OUTSIDE_*
    u8 pad_c[0x10 - 0xc];  // the object is allocated with 0x10 bytes
};

/** The player's current style (the object at 0x1000). */
struct PlayerStyle {
    const char* m_Name;  // "MarioYoshiRide", "MarioBarrelLift"
    u64 reserved_8 = 0;
    const char* m_JumpDataName = nullptr;  // 0x10: the style's entry of wld::chr::s_jumpData
    f32 m_HitOffsetY = 0.0f;  // 0x18: the HitObj's offsetY
    f32 m_GroundRingRadius = 0.0f;  // 0x1c
    math::Vec3 m_HitSize;  // 0x20: the HitObj's size; x is its radius
    math::Vec3 reserved_30;  // from the style table like the size
    f32 m_WalkSpeed = 0.0f;  // 0x40 (Player::getWalkSpeed)
    f32 m_RunSpeed = 0.0f;   // 0x44 (Player::getRunSpeed)
    f32 m_SpeedMax = 0.0f;   // 0x48 (Player::getMoveSpeedMax)
    f32 m_StickSpeedScale = 0.0f;  // 0x4c: scales the stick's target speed (updateStickMove)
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

/** The stick's turning (PlayerStateManager updates it from the stick). */
struct StickSpin {
    f32 angle = 0.0f;     // 0x00: the stick's angle last frame
    f32 turned = 0.0f;    // 0x04: the degrees turned
    bool active = false;  // 0x08: the stick is out of its dead zone
    f32 frames = 0.0f;    // 0x0c: the frames it has been out
    bool done = false;    // 0x10: set once the frames pass 5

    /** One frame of the stick (x, y); returns the turns made. */
    f32 update(f32 x, f32 y);
};
static_assert(sizeof(StickSpin) == 0x14, "StickSpin layout");
static_assert(offsetof(StickSpin, done) == 0x10, "StickSpin layout");

/** The roll mode's turning (the object at PlayerStateManager + 0x5c). */
struct RollWork {
    /**
     * Takes the player's direction (flipping the side when it turned by more than a quarter) and works the
     * roll's angles out again, `offset` added to the roll angle.
     */
    RollWork();
    void setDir(Player* player, f32 offset);
    /** The roll's angles from the player's direction, the speeds cleared. */
    void reset(Player* player);
    /**
     * One frame of the roll: the speed (updateSpeed), the move along the roll's direction, the joints, the
     * rolling sound and dust.
     */
    void move(Player* player);
    /** The roll's speed and angles from the stick. */
    void updateSpeed(Player* player);
    /** The angles from the player's move while the roll is stopped (Player::updateBefore). */
    void follow(Player* player);
    /** Ends the roll mode's turning (PlayerStateManager::endRollModeImmediate). */
    void finish(Player* player);
    /** lctAngleX and lctAngleZ from the "Roll_Lct" joint. */
    void updateLct(Player* player);
    /** The roll faces left (the end of the roll mode turns the player to 270 degrees from the camera). */
    bool isLeft(Player* player);
    /** One frame of the roll mode's end. */
    void updateEnd(Player* player);
    void stop() {
        speed = 0.0f;
        accel = 0.0f;
        turn = 0.0f;
    }

    f32 speed;     // 0x00
    f32 accel;     // 0x04
    f32 lctAngleX;  // 0x08: the "Roll_Lct" joint's x rotation, negated
    f32 lctAngleZ;  // 0x0c: its z rotation, negated
    f32 turn;      // 0x10
    f32 baseAngle;  // 0x14: 180 - the direction
    f32 rollAngle;  // 0x18
    f32 viewAngle;  // 0x1c
    f32 sideAngle;  // 0x20
    f32 baseAnglePrev;  // 0x24
    bool dirLeft;  // 0x28: the roll mode faces left (Player::isModeDirLeft)
    u8 pad_29[0x2c - 0x29];
    f32 soundTurn;  // 0x2c: the degrees rolled since the last rolling sound (one every 90)
    f32 dustTurn;   // 0x30: and since the last dust (one every 360)
    f32 lastStep;   // 0x34: the degrees rolled last frame; in the air the roll keeps most of it
    f32 dir;       // 0x38: the direction the angles were made for
    bool reserved_3c = false;  // set as the roll hits a mesh with contact kind 9 in the air
};
static_assert(offsetof(RollWork, sideAngle) == 0x20, "RollWork layout");
static_assert(offsetof(RollWork, reserved_3c) == 0x3c, "RollWork layout");

/** The player's state machine (RTTI wld::fld::player::PlayerStateManager, the object at 0xff8). */
class PlayerStateManager : public base::StateManager<Player, PlayerStateId> {
public:
    explicit PlayerStateManager(Player* player);
    ~PlayerStateManager() override;

    Player* m_Player;  // 0x40
    // 0x48: the stick's turns that start the roll mode from the slit mode (checkModeChange); its
    // `turned` is the roll's charge, 360 per level (GetRollModeChargeLevel).
    StickSpin m_RollSpin;

    /**
     * On the ground: starts the Ototo state after long enough on an edge, and ends the ship mode once the
     * ship has landed.
     */
    void checkGroundChange();
    /** The jump button was pressed and the player may jump now. */
    bool isJumpTrigger();
    /** The end of every state's postCollision. */
    void postCollisionCommon();
    /** Moves the player's height towards the ground or the water. */
    u8 updateHeight();
    /** Moves the player by the stick. */
    void updateStickMove();
    /** With the third boots: counts the stick's turns in the air, for the spring jump. */
    void updateAirStick();
    /** Whether there is room to end the roll mode (player::IsRollNarrowArea). */
    bool canEndRollMode();

    /** The move speed from the stick level (walk or run) and the ground. */
    void updateMoveSpeed();
    /** The stick level of (x, y): 0 none, 1 walk, 2 run. */
    s32 getStickLevel(f32 x, f32 y);
    /** The stick's direction, with the disabled axes and the stick limit. */
    void updateStickDir(bool keep);
    /** Reads the stick (the axes `noX`, `noY` held at 0) and returns its level. */
    s32 updateStick(bool noX, bool noY);
    /** The hammer's hit plays its effect (not in pik_02's 2D, nor deep in gra_05). */
    bool canHammerHitEffect();
    /** Sets the style change up: the style, its in and out animations, and the function run once it is done. */
    void setStyleChange(std::string_view style, std::string_view in, std::string_view out,
                        std::function<void()> callback);
    /** The ends without their animation (party::ToNormalModeImmediateEx). */
    void endJabaraGrabImmediate();
    void endSlitModeImmediate();
    void endRollModeImmediate();
    void endPlaneModeImmediate();
    void endShipModeImmediate();
    void endJabaraJumpImmediate();
    void endHammerKaitenImmediate();
    /** The slit mode starts or ends, the spin hammer runs, the spring jump runs. */
    bool isSlitModeChange() const;
    bool isHammerKaiten() const;
    bool isJabaraJump() const;
    /** Bowser's swim jump of his level (`swim`), or the style's jump again. */
    void setSwimJumpData(bool swim);
    /** The jump of the style, the moon or the roll mode. */
    void updateJumpData();
    /**
     * Starts what the buttons ask for: a jump, the hammer, Bowser's breath, or the plane, roll or slit mode when its
     * key item and room allow.
     */
    void checkModeChange();
    /** Changes to the Stay, Walk or Run state by the move speed and the stick. */
    void updateMoveLevel();
    /** The jump, hammer and hip attack buttons start their action now. */
    bool isStartJump();
    bool isStartHammer();
    bool isStartHipAttack();
    /** There is room to begin and to end the slit mode. */
    bool canBeginSlitMode();
    bool canEndSlitMode();
    /** Moves the player along the ground: by the move speed or the slide on ice, and by outside powers. */
    void updateGroundMove();
    /** Looks for the down pipe the player stands over. */
    void checkArea(Player* player);

    RollWork m_Roll;  // 0x5c
    StickSpin m_StickSpin;    // 0x9c: the stick's turning (the bellows in Stay, the spring jump)
};
static_assert(sizeof(PlayerStateManager) == 0xb0, "PlayerStateManager layout");
static_assert(offsetof(PlayerStateManager, m_Player) == 0x40, "PlayerStateManager layout");
static_assert(offsetof(PlayerStateManager, m_StickSpin) == 0x9c, "PlayerStateManager layout");

/**
 * What the states of the player derive from (RTTI wld::fld::player::PlayerState; it has no vtable of its own).
 */
class PlayerState : public State {
public:
    PlayerState(const char* name, s32 id) : State(name, id) {}
};

/**
 * The field keys every player shares. The first player's constructor makes them (chr::g_KeyFieldHolder);
 * the destructor deletes the keys and the holder.
 */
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

/** The player's keys (Player::m_Key): what he presses, and which actions are turned off now. */
struct PlayerKey {
    /**
     * Masks the keys by what `player` may do now, reads them, and works out which actions are
     * turned off (`disabled`).
     */
    void update(Player* player);

    SharedKeys shared;    // 0x00
    chr::KeyState keys;   // 0x08
    u32 modeMask = 0;     // 0x38: actions a minigame, a request or a locker turns off (MINIGAME_*, IRAI_*, LOCKER_*)
    u32 disabled = 0;     // 0x3c: the actions turned off this frame
    s32 forceTimer = 0;   // 0x40: frames forceMask is still added to disabled
    u32 forceMask = 0;    // 0x44
};
static_assert(offsetof(PlayerKey, forceMask) == 0x44, "PlayerKey layout");

/** The handle of the player's damage event: the destructor stops the event if it still runs. */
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

/** The player: Mario, or whom the player controls in his place. */
class Player : public chr::Chr {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Player, chr::Chr>(); }

    ~Player() override;
    /**
     * The members' first values; the state machine, the style and the system's objects are made here.
     * Manager::create's pool holds the player.
     */
    explicit Player(Manager* manager);
    /**
     * Takes the style of the game mode (s_playerData's "NormalMario", "Peach" or "Koopa") and its jump data.
     */
    void setupStyle();
    /**
     * Sets the player `id` up with the model `model` ("P_MAR", "P_PCH", "P_KPA"): its scripts, its hit shapes
     * and its effects.
     */
    void init(const char* id, const char* model);
    void update() override;  // The frame's input and actions
    void updateBefore() override;
    void updateMove() override;
    void updateHit() override;
    void updateModel() override;
    /** A badge colour change replays the sub model's animations. */
    void onEvent(const chr::ChrEvent& event) override;
    /** The base's, then the sub model's four models. */
    void forEachModelLoads(const std::function<void(chr::ModelCtrl&)>& func) override;
    /** The hits of Bowser's 2D stages (blocks, coins and enemies from below and above). */
    void updateKoopa2DHit();
    /**
     * Free to act: no stop, no damage event or system control script, alive, no party change, no window opening, no
     * event, and not leaving by a map link.
     */
    bool isFree();
    void* getChrType() override;  // The type node (GetStaticType)
    void onUpdateBegin() override;  // empty
    f32 getPosX() override;
    f32 getPosY() override;
    f32 getPosZ() override;
    f32 getCenterX() override;
    f32 getCenterY() override;
    f32 getCenterZ() override;
    void onPosSet() override;
    f32 getHitOffsetY() override;
    f32 getHitOffsetZ() override;
    bool isWalkSpeed() override;
    void setCheckToHitMap(bool enable) override;
    void setCheckToHitMapUpper(bool enable) override;
    void setCheckToHitMapLower(bool enable) override;
    void setCheckToHitMapSide(bool enable) override;
    bool isBeginSlitMode() override;
    bool isEndSlitMode() override;
    bool isSlitMode() override;
    bool isRollMode() override;
    bool isModeDirLeft() override;
    bool isCheckToHitMapUpper() override;
    bool isCheckToHitMapLower() override;
    bool isCheckToHitMapSide() override;
    math::Vec3 getPos() override;
    f32 getFaceAngle() override;
    void updateFootstepSE() override;
    void updateSignalEffect() override;
    void playLanding(bool checkGround) override;  // Bowser's own in the 2D stages
    void playInSE() override;              // Bowser's splash in the 2D stages too
    void playOutSE() override;
    u64 getCollisionMask() override;
    void onAnimeEvent(s32 event) override;
    bool isGrounded() override;
    bool isFalling() override;

    /** The hammer's hit sound and effect at `mtx` (the second label when `alt`). */
    void playHammerHitEffect(const math::Mtx43& mtx, bool alt);
    /**
     * An NPC may react to the player (stand off, find him): not stopped, free, and not in an event, a
     * lecture's lock, the jabara grab or the encount-free outside.
     */
    bool isEnableEncount();
    /**
     * Stopped (or in the stop state) by a stop that may be interrupted: not the damage's, not one with
     * STOP_WAIT_NO_INTERRUPT nor of priority 200; below 200 while a system control runs.
     */
    bool isLowPriorityStop();
    /** isFree under the name the NPCs' EventWait and Talking states use. */
    bool isFreeMove() { return isFree(); }
    /** The status bar can be shown now (KEY_STATUS). */
    bool isEnableStatusShow();
    /**
     * The falls into water, an abyss and lava: as startTogeFall, with "damage::water", "damage::abyss" and
     * "damage::lava".
     */
    void startWaterFall();
    void startAbyssFall();
    void startLavaFall();
    /** The animation of the approach to a gap (MoveWork::slitDepth). */
    void setSlitEnterAnime();
    /**
     * 1 when the player stands at an edge and the stick leads over it, 2 when not, 0 when edges are not looked for (no
     * control, a stop, not in the plain form, or KEY_WALK not held). The walk and run states count
     * SystemCtrl::edgeCount by it.
     */
    s32 checkEdge();
    /** Whether the player touches an edge's wall, or teeters with one in front; `normal` gets its (mean) normal. */
    bool checkEdgeGround(math::Vec3* normal);
    /** At an edge, or leaving one after ActionParam::ototoCount frames on it. */
    bool isOtotoEdge();
    /**
     * Turns the player for the swing (Hammer::enter and update); `out` gets the direction, `start` for the
     * first frame.
     */
    void updateHammerDir(HammerDir* out, bool start);
    /** The direction of the move stick (or of the stick limit), in degrees; with `raw` the stick's own. */
    f32 getMoveStickAngle(bool raw);
    /**
     * The style's third speed (PlayerStyle::m_SpeedMax), scaled as the walk speed (Bowser's swim rate in the
     * 2D water, the moon).
     */
    f32 getMoveSpeedMax();
    /** Works out the slide (m_SlideVec, m_SlideVecPrev) from the frame's move and adds that to m_MoveHistory. */
    void updatePosHistory(f32 speed, const math::Vec3& move);

    /** The state machine, as the player's own manager. */
    PlayerStateManager* getStateManager() const {
        return static_cast<PlayerStateManager*>(m_StateManager.get());
    }

    /** Whether the state machine is in the state `id`. */
    bool isState(PlayerStateId id) const {
        State* state = m_StateManager->m_Current;
        return state != nullptr && state->m_Id == id;
    }

    /** Whether the state machine's previous state is `id`. */
    bool isPrevState(PlayerStateId id) const {
        State* state = m_StateManager->m_Prev;
        return state != nullptr && state->m_Id == id;
    }
    /** The paper mode is `type` (chr::PERA_*). */
    bool isPeraType(s32 type) const { return m_Pera->m_Type == type; }
    /** The outside power (0x1150); none in the slit mode while it is for the paper mode game. */
    math::Vec3 getMovePower() const;
    /** The paper mode is the slit mode (Party::checkSlitMode). */
    bool isPeraSlit() const;
    /** The roll mode with its start and end; the plane mode (player::ToNormalModeImmediateEx). */
    bool isRollModeAll() const;
    bool isPlaneMode() const;
    /** The state machine's state, -1 when it has none. */
    s32 getStateId() const {
        State* state = m_StateManager->m_Current;
        return state != nullptr ? state->m_Id : -1;
    }
    /** The style or the paper mode is changing. */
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

    /**
     * The player can start an action: not stopped, not under the system's control, alive, no mode change
     * running, not in a battle and no party change.
     */
    bool canAct();
    /**
     * The partner's ability can start now: the player is free and on the ground and every partner is (or
     * Mario rides Yoshi). With the menu closed only Flurrie's may, and not while
     * ACTION_CLOUDA_WIND is set.
     */
    bool isEnablePartyAbility();
    /** Puts the player in the form the map is entered in (the pouch's entry mode: paper, roll, boat or on Yoshi). */
    void applyEntryMode();
    /**
     * Hurts the player by `damage` and starts the damage event of `type`: the script function `func`
     * ("player_damage_event" when null or empty) of `script` (the player's own when null), with the type, the
     * influence, the damage, `pos`, the recover height and the knock-back direction in its local work. The
     * partner reacts by its type. Returns the HP left. `direct` ends a running event first.
     */
    s32 damage(s32 damage, s32 type, s32 frame, f32 influence, const chr::ChrHandle& chr, const char* func,
               const as::ScriptHandle* script, bool direct, bool hpLimit1, const math::Vec3& pos,
               f32 recoverHeight, f32 knockBackDir);
    /** Ends the damage event (player::ExitDamageEvent). */
    void exitDamageEvent();
    /** Blinks for `frame` frames, invincible meanwhile (player::StartBlink). */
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
    /** Ends the blinking (player::EndBlink). */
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
    /**
     * Start the scripts "player_stay", "party::system_party_hello", "party::system_party_hello_immediate",
     * "party::system_party_bye" and "party::system_party_bye_immediate".
     */
    void startStayEvent();
    void startPartyHello();
    void startPartyHelloImmediate();
    /** Starts the system control's damage with the spike damage's fall script. */
    void startTogeFall();
    void startPartyBye();
    void startPartyByeImmediate();
    /**
     * The partner's ability starts: it can (isEnablePartyAbility, and for Goombella and Ms. Mowz
     * isEnableCallPartyHint), the partner's script does not run, and KEY_PARTY_ABILITY is pressed alone
     * (KEY_MODE_END while Mario rides Yoshi).
     */
    bool isStartPartyAbility();
    /**
     * The shortcut of KEY_SHORTCUT_1 to KEY_SHORTCUT_4 can open now (isEnableShortcut with its switch and
     * button).
     */
    bool isEnableShortcut1();
    bool isEnableShortcut2();
    bool isEnableShortcut3();
    bool isEnableShortcut4();
    /** The same for the menu (its button is KEY_MENU), which Bowser's 2D stages open in the air. */
    bool isEnableMenu();
    /** The same for the quick menu, which m_DisableShortcut closes too. */
    bool isEnableQuickMenu();
    bool isEnableShortcut(bool force, u32 button, bool withKoopa2D, bool quick);
    /** The script behind `handle` runs. */
    static bool isRunning(const as::ContextHandle& handle) {
        as::Context* context = handle.get();
        return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
    }
    /**
     * The damage event runs: the flag or its script, and with `withSystemCtrl` the system control's script
     * too.
     */
    bool isDamageEvent(bool withSystemCtrl);
    /** A handle to the damage event's script. */
    as::ContextHandle getDamageEvent();
    /** In the jabara grab state, changing style towards it, or stopped out of it. */
    bool isJabaraGrabAll();
    s32 damageOnlyHP(s32 damage, bool hpLimit1);   // Returns the HP left; `hpLimit1` is not read
    /** The moon's gravity holds (MoveWork::moonGravity or a moo_* map); does not read the player. */
    bool isMoonGravity();
    f32 getWalkSpeed();
    f32 getRunSpeed();
    void playStampSE();
    bool isPlaneModeAll();
    bool isSlitNarrowArea();                       // player::IsSlitNarrowArea
    bool isJabaraJumpAll();
    void toPlaneMode(f32 dir);
    void toRollModeImmediate();
    /** The hammer's hits while it swings (the hammer and stop states' postCollision). */
    void updateHammerHit();
    /**
     * Where the hammer's head is `frame` frames into the swing (up to 6): the swing's curve scaled and turned
     * with the player, from the player's position. Always true.
     */
    bool getHammerHeadPos(f32 frame, math::Vec3* pos);
    /** Sets the collision object up from the style and the jump data, at the player's position. */
    void setupHitObj() override;
    /** Puts the hammer away (turns its hit shapes off). */
    void endHammer();
    void beginVivianHide();
    void endVivianHide();
    bool isEnableCallPartyHint();
    void setKoopa2DMode(s32 mode);
    s32 getKoopa2DLevel();
    void setPeachSizeNormal();
    void setPeachSizeBig();
    void setPeachSizeSmall();
    void applyYoshiColor();
    math::Vec3 getRecoverPos();
    void setDisableJump(bool disable);
    bool isDisableJump() const;
    bool isDisableAccess() const;
    bool isDisableWalk() const;
    bool isDisableHammer() const;
    bool isDisableMoveStickX() const;
    bool isDisableMoveStickY() const;
    bool isStar() const;
    /** Mario rides Yoshi (style "MarioYoshiRide"; player::IsYoshiRide). src/wld/fld/player/style.cpp. */
    bool isYoshiRide() const;
    /** Mario carries Bobbery's barrel (style "MarioBarrelLift"; player::IsBarrelLift). The same file. */
    bool isBarrelLift() const;
    /** The fall off Yoshi (the script's ACTION_YOSHI_RIDE_FALL). The same file. */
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
    /** Not in the background and not Bowser in a 2D stage. */
    bool isPlainStage() const;
    /** The model has animations and plays `name` now. */
    bool isAnime(const char* name) const {
        return m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0] != nullptr &&
               m_ModelLoads.m_AnimeNames[0] == name;
    }
    /** The jump in use is the jabara jump ("mario_jabarajump"). src/wld/fld/player/style.cpp. */
    bool isJabaraJumpData() const;
    /** The jump data is "mario_jumpstand" (src/wld/fld/player/style.cpp). */
    bool isJumpStandData() const;
    // FAKE: the foot flags are read as a whole (a volatile read).
    u64 getHitFootFlag() const {
        const volatile u64& flag = m_HitFootFlag;
        return flag;
    }
    /** Plays `name` on the sub model in its plain mode. */
    void setSubModelAnime(std::string_view name, bool restart);
    /** A fall off an edge counts (plain style, no paper mode, no ride). */
    bool isCountedFall();
    /** The player stands on something. */
    bool isOnGround() const { return (m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) != 0; }
    /** Stops the slide (the knock-back and stop states and the hammer hit do it twice). */
    void setSlideVec(const math::Vec3& vec) {
        m_SlideVecPrev = vec.XZ();
        m_SlideVec = vec.XZ();
    }
    /** The same, the paper direction no longer fixed. */
    void setSlideVecFree(math::Vec3 vec) {
        m_Direction.m_Flags &= ~chr::DIRECTION_FIX_PERA_DIR;
        setSlideVec(vec);
    }
    /** Starts the roll mode's turning again from the player's direction. */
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
        u32 m_LectureMask = 0;              // 0xf2c: the keys off in a lesson (LECTURE_*)
        bool m_DisableJump = false;             // 0xf30
        bool m_DisableAccess = false;           // 0xf31
        bool m_DisableWalk = false;             // 0xf32
        bool m_DisableHammer = false;           // 0xf33
        bool reserved_f34[2] = {};
        bool m_ForcePartyHint = false;          // 0xf36: StateFieldMain::update starts the hint command at once
        bool m_ForcePartyAbility = false;       // 0xf37: isStartPartyAbility succeeds at once
        bool m_ForceMenu = false;               // 0xf38: isEnableMenu succeeds at once
        bool m_ForceShortcut[4] = {};        // 0xf39: isEnableShortcut1 ... 4 succeed at once
        bool m_ForceQuickMenu = false;          // 0xf3d: isEnableQuickMenu succeeds at once
        bool reserved_f3e = false;
        bool m_NoActCheck = false;              // 0xf3f: StateFieldMain::update ends without its canAct call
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
    // 0xf88: "party_api.bin", which init loads beside the player's script.
    res::ResHandle m_PartyScriptRes;
    PlayerKey m_Key;                // 0xfa8
    PlayerKey& getKey() { return m_Key; }
    bool reserved_ff0 = false;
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
    // The balance on an edge (state::Ototo).
    u32 m_OtotoStep;                // 0x1070
    f32 reserved_1074;
    f32 m_OtotoFrame;               // 0x1078: frames in the state
    bool m_OtotoDepth;              // 0x107c: the stick points into or out of the screen
    u8 pad_107d[0x1080 - 0x107d];
    bool m_Star = false;            // 0x1080
    bool m_StarRequest = false;     // 0x1081
    bool reserved_1082 = false;
    u8 pad_1083;
    s32 m_StarTimer = 0;            // 0x1084: cleared by player::StarCancel
    Blink m_Blink;                  // 0x1088
    party::Party* m_Party = nullptr;  // 0x10a0: the partner with the player, null when none
    // The player stands in one of the map's "Party" areas; m_FollowPos stays where he entered it
    // and the partner does not come in (updateHit).
    bool m_InPartyArea = false;     // 0x10a8
    u8 pad_10a9[0x10b0 - 0x10a9];
    math::Vec3 m_FollowPos = math::Vec3::Zero();  // 0x10b0 (getPos)
    // The map's areas "BB_NoFollowPartyBig<n>" (for the partner of type 5 only) and
    // "BB_NoFollowParty<n>": whether they were looked for, and which exist (updateHit).
    bool m_NoFollowAreasChecked = false;  // 0x10c0
    bool m_NoFollowBigExists[16] = {};    // 0x10c1
    bool m_NoFollowExists[16] = {};       // 0x10d1
    bool m_PartyNoFollowArea = false;  // 0x10e1: the player stands in one of them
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
    bool reserved_1141 = false;
    u8 pad_1142[0x1144 - 0x1142];
    f32 reserved_1144 = 1.0f;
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
    bool reserved_1174 = false;     // set by init
    u8 pad_1175[0x1180 - 0x1175];
    math::Vec3 m_RecoverPos;        // 0x1180 (SetRecoverPos)
    bool reserved_1190 = false;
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
    // 0x1258: the stick of each of the last frames; the slide goes on with the stick held when it
    // now points against the oldest (Player::update).
    std::deque<math::Vec3> m_StickHistory;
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
    // big landings in the 2D stages are those from 4.8 higher (playLanding).
    f32 m_FallStartY = 0.0f;
    f32 m_KeepPosZ = 0.0f;          // 0x1300: the depth in the background and the 2D stages, put back every frame
    bool m_UsePushAnime = false;    // 0x1304
    u8 pad_1305[0x1308 - 0x1305];
    snd::Handle m_ShipSe;           // 0x1308: the ship mode's loop sound (playLanding)
    bool m_InWaterSe = false;       // 0x1318: the water sound was played (playLanding)
    u8 pad_1319[0x131c - 0x1319];
    f32 m_LastShipY = 0.0f;         // 0x131c: the height while out of the water (playLanding)
    eft::Handle m_ShipEffect;       // 0x1320: killed by player::EraseEffectForShipModeGame
    bool m_ShipEffectShown = false;  // 0x1338: cleared with it
    bool m_EraseEffectForPlaceShip = false;  // 0x1339
    bool m_StopShipModeLoopSound = false;    // 0x133a
    bool reserved_133b = false;
    u8 pad_133c[0x1340 - 0x133c];
    std::unique_ptr<SubModel> m_SubModel;  // 0x1340
    bool m_DisablePaperModeBgmControl = false;  // 0x1348
    u8 pad_1349[0x1350 - 0x1349];
    std::unique_ptr<fs::ResFile, std::function<void(fs::ResFile*)>> m_YoshiColorFile;  // 0x1350
    // Items the player drops off by himself. Unknown: only the constructor sets these up; nothing
    // reads them.
    bool reserved_1390 = false;
    bool reserved_1391 = false;
    u8 pad_1392[0x1398 - 0x1392];
    u64 reserved_1398 = 0;
    u64 reserved_13a0 = 0;
    // Debug switches: the last frame's place to recover to, and the reach of the access, drawn.
    // Unknown: nothing sets them, and only the calculations are left (updateHit).
    bool m_ShowRecoverPos = false;   // 0x13a8
    bool m_ShowAccessAngle = false;  // 0x13a9
    u8 pad_13aa[0x13b0 - 0x13aa];
    std::list<void*> m_AutoDisposList;  // 0x13b0
    std::list<void*>::iterator m_AutoDisposEnd = m_AutoDisposList.end();  // 0x13c8
    math::Vec3 m_AutoDisposPos = math::Vec3(nn::util::Vector3f::ConstantZero);  // 0x13d0
    f32 m_AutoDisposTime = 0.0f;                                                // 0x13e0
    u8 pad_13e4[0x13e8 - 0x13e4];
    math::RoundedNonuniformSpline m_AutoDisposPath;           // 0x13e8
    std::string m_AutoDisposSpot = "__AutoDisposItem__Spot";  // 0x1400
    // The vibration while the map object the player stands on moves (Player::update): its sound,
    // the object, and the object's position, rotation and "Evt_Vibration" bone last frame.
    snd::Handle m_StandVibSe;        // 0x1418
    chr::ChrHandle m_StandVibChr;    // 0x1428
    u8 pad_1448[0x1450 - 0x1448];
    math::Vec3 m_StandVibPos = math::Vec3(0.0f, 0.0f, 0.0f);      // 0x1450
    math::Vec3 m_StandVibRot = math::Vec3(0.0f, 0.0f, 0.0f);      // 0x1460
    math::Vec3 m_StandVibBonePos = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x1470
    // 0x1480: frames after a flight on Yoshi in which characters still take no jump of the player
    // (Chr::checkHit).
    f32 m_YoshiFlyEndTime = 0.0f;
};
static_assert(offsetof(Player, m_AutoDisposList) == 0x13b0, "Player layout");
static_assert(offsetof(Player, m_YoshiFlyEndTime) == 0x1480, "Player layout");

// FAKE: always false, but from another file (style.cpp), so that the constructor's clears of the switches stay
// apart.
bool SwitchOff();

/** The roll's top speed and acceleration now (RollWork::updateSpeed). */
void GetRollSpeedParams(Player* player, f32* speed, f32* accel);
/**
 * Plays one of the sounds of the equipped Attack FX badges (ITEM_BADGE_PIKKYORO_*) at `pos`, picked at
 * random. `player` is not read (the hammer spin passes its player).
 */
void PlayAttackFxSE(Player* player, const math::Vec3& pos);
/**
 * The locator `name` of the character's model, made the first time; null when the skeleton has no bone of
 * that name.
 */
gfx::lct::Locator* FindLocator(chr::Chr* chr, const char* name);

/**
 * Yoshi's model file names (body, back, dot) for each color. One table, shared by Player::init,
 * Player::applyYoshiColor and Npc::entry.
 */
extern __attribute__((visibility("hidden"))) const char* g_YoshiModels[7][3];

}  // namespace player
}  // namespace fld
}  // namespace wld

// Kept (possibly original): the node is instantiated in one file only (see wld::chr::StaticChrType).
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::player::Player, wld::chr::Chr>();
