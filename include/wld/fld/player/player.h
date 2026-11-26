#pragma once

// A player character (RTTI wld::fld::player::Player, derived from wld::chr::Chr; constructor
// 0x710052373c). Only the members the script natives use are mapped; offsets in comments are
// from the player.

#include <deque>
#include <string>
#include <string_view>
#include <vector>

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "eft/handle.h"
#include "math/vector.h"
#include "types.h"
#include "wld/base/state.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/fld/player/hammer.h"
#include "wld/res/res.h"

namespace wld {
namespace fld {
namespace party {
class Party;
}
namespace player {

class Player;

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

// The groups of the player's "." hit shape (HitShape::Part::group, collideMask): its own, and
// while it hides in Vivian's shadow (beginVivianHide).
const u32 PLAYER_GROUP = 1;
const u32 PLAYER_COLLIDE_MASK = 0x8d5a;
const u32 VIVIAN_HIDE_GROUP = 4;
const u32 VIVIAN_HIDE_COLLIDE_MASK = 0x108;

// SystemCtrl::type values.
const s32 SYSTEM_CTRL_NONE = 0;
const s32 SYSTEM_CTRL_DAMAGE = 6;
const s32 SYSTEM_CTRL_MAP_ENTRY = 7;  // set while the player enters the map by a link

// Player::m_BlinkMode values.
const s32 BLINK_MODE_END = 1;     // EndBlink
const s32 BLINK_MODE_SCRIPT = 3;  // StartBlink

// Bits of StopWait::flags.
const u32 STOP_WAIT_LANDING = 0x1;

// Bits of StopWait::keepFlags.
const u32 STOP_KEEP_HAMMER = 0x400;  // player::HammerKeep
const u32 STOP_KEEP_HAMMER_SWING = 0x40;  // set by player::Hammer, which waits until it is cleared

// StopRestart::mode once player::AutoRestart names the stop.
const s32 STOP_RESTART_AUTO = 1;

// Bits of Player::m_PartyAbilityButtons.
const u8 PARTY_ABILITY_BUTTON_KEEP = 0x2;

// Bits of Flags::event.
const u32 EVENT_PARTY_CHANGE = 0x8000000;  // set while the party change runs (WaitPartyChange)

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

// Bits of Flags::event (the script's EVENT_* constants).
const u32 EVENT_DAMAGE_PARAM = 0x100000;          // EVENT_SET_DAMAGE_PARAM
const u32 EVENT_DAMAGE_PARAM_REQUEST = 0x200000;  // EVENT_SET_DAMAGE_PARAM_REQUEST
const u32 ACTION_PARTY_NO_CALL = 0x800;  // party::Party::canBeCalled fails while set
const u32 EVENT_FLAG_CAMERA_NO_SHIFT = 0x800;  // EVENT_CAMERA_NO_SHIFT

// Bits of Flags::outside.
const u32 OUTSIDE_NO_ENCOUNT = 0x80;
const u32 OUTSIDE_NO_TOUCH_ITEM = 0x100;

// Constants of the player's actions (0x7100ed3ad0, 0x50 bytes of read-only data that the states
// and the state manager read; only the members used are named).
struct ActionParam {
    u8 pad_0[0x24];
    u32 ototoCount;  // 0x24: frames on an edge (SystemCtrl::edgeCount) before the Ototo state
    u8 pad_28[0x50 - 0x28];
};
extern __attribute__((visibility("hidden"))) const ActionParam g_ActionParam;

// Values the characters' and the player's movement reads and counts (0x7100ee5180; writable, and
// reached through the GOT from every unit; only the members used are named).
struct MoveWork {
    u8 pad_0[0x10];
    f32 jumpPower;      // 0x10
    u8 pad_14[0xb8 - 0x14];
    f32 jumpPowerNow;   // 0xb8: jumpPower as the rising state took it
    u8 pad_bc[0xd0 - 0xbc];
    f32 waterBaseY;     // 0xd0
    f32 waterRange;     // 0xd4: cleared when the rising state ends
    u8 pad_d8[0x144 - 0xd8];
    bool fixedSlitMode;  // 0x144 (player::SetFixedSlitMode)
    u8 pad_145[0x1f4 - 0x145];
    s32 fallCount;  // 0x1f4: falls off an edge in the plain style (state::Stay::postCollision)
};
extern MoveWork g_MoveWork;

// The model that follows the player's animations (the object at 0x1340; the class name is not
// known, its code is at 0x7100a86638 onward).
class SubModel {
public:
    void setAnime(std::string_view name, bool restart = false);  // 0x7100a86638
    void setMode(s32 mode);                                       // 0x7100a86a78
};

// The player's blinking (the object at 0x1088; the class is not mapped).
struct Blink {
    s32 mode;  // BLINK_MODE_*
    s32 timer;
    bool enabled;  // player::IsBlink
    s32 frame;
    s32 interval;  // frames shown or hidden
    s32 period;    // twice the interval
};

// A stop that restarts when its script ends (an element of StopWait::restarts, 0x38 bytes).
struct StopRestart {
    std::string name;           // the stop's name
    as::ContextHandle context;  // 0x18: the script whose end restarts it (player::AutoRestart)
    s32 mode;                   // 0x30: STOP_RESTART_*
};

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
    void restart(Player* player, std::string_view name, bool returnStatus);  // 0x7100542f34

    std::vector<StopRestart> restarts;  // 0x0
    std::string name;  // 0x18: the stop's name (GetStopName, GetStopRequestName)
    u8 pad_30[0x34 - 0x30];
    u32 flags;  // STOP_WAIT_*
    u32 keepFlags;  // 0x38: STOP_KEEP_*
    bool request;
    bool stopped;
    // 0x3e: also keeps the stop state from counting its stay time (player::state::Stop).
    bool restarting;
    // 0x3f: cleared by player::EndPartyAbilityStop while the player is in the stop state.
    bool partyAbilityStop;
    bool nextNoWaitAccess;
    u8 pad_41[0x48 - 0x41];
    bool silhouette;  // player::EnableSilhouette, DisableSilhouette
    bool keepStar;
};

// What the player is made to do by the system (the object at 0x1008; the class is not mapped).
struct SystemCtrl {
    u8 pad_0[0x40];
    f32 stopTime;  // 0x40: cleared when the stop state starts
    u8 pad_44[0x4c - 0x44];
    f32 fallLimitY;  // 0x4c: +infinity once the falling state ends
    u8 pad_50[0x62 - 0x50];
    bool shipModeEnded;  // 0x62: set when the ship mode's end state is left
    u8 pad_63[0x80 - 0x63];
    s32 type;  // SYSTEM_CTRL_*
    u8 pad_84[0xe0 - 0x84];
    math::Vec3 dispOffsetPos;  // 0xe0: chr::SetDispOffsetPos for Mario
    u8 pad_f0[0x148 - 0xf0];
    u32 blinkCount;  // 0x148 (StartBlink; cleared by EndBlink)
    bool blinkBusy;  // 0x14c: StartBlink leaves the blink state alone while set; EndBlink clears it
    u8 pad_14d[0x170 - 0x14d];
    u32 edgeCount;  // 0x170: frames spent on an edge (the Ototo state starts at ActionParam::ototoCount)
    u8 pad_174[0x190 - 0x174];
    math::Vec3 pos;        // 0x190: the player's position (getPosX, ...)
    math::Vec3 prevPos;    // 0x1a0
    math::Vec3 centerPos;  // 0x1b0: one unit above the position
    u8 pad_1c0[0x1c4 - 0x1c0];
    f32 setPosY;           // 0x1c4: the height last set from outside
    u8 pad_1c8[0x1e0 - 0x1c8];
    s32 setPosCounter;     // 0x1e0: reset when the position is set
    u8 pad_1e4[0x22c - 0x1e4];
    s32 jumpCount;         // 0x22c: cleared when the rising state starts
};

// Event and outside flags (the object at 0x1018; the class is not mapped).
struct Flags {
    u32 action;   // the script's player::ACTION_* (ActionFlgCheck, SetActionFlg)
    u32 event;    // EventOn, EventOff, EventFlgCheck
    u32 outside;  // OUTSIDE_*
};

// The player's current style (the object at 0x1000; the class is not mapped).
struct PlayerStyle {
    const char* m_Name;  // "MarioYoshiRide", "MarioBarrelLift"
    u8 pad_8[0x10 - 0x8];
    const char* m_JumpDataName;  // 0x10: the style's entry of wld::chr::s_jumpData
    f32 m_HitOffsetY;  // 0x18: the HitObj's offsetY
    u8 pad_1c[0x20 - 0x1c];
    math::Vec3 m_HitSize;  // 0x20: the HitObj's size; x is its radius
    math::Vec3 m_SubSize;  // 0x30: copied with the style (use not known)
    u8 pad_40[0x60 - 0x40];
};

// A state of the player's state machine (RTTI wld::base::State<wld::fld::player::Player>).
typedef base::State<Player> State;

// The stick's turning (0x710053e274 updates it from the stick and returns the turns made).
struct StickSpin {
    f32 angle = 0.0f;     // 0x00: the stick's angle last frame
    f32 turned = 0.0f;    // 0x04: the degrees turned
    bool active = false;  // 0x08: the stick is out of its dead zone
    f32 frames = 0.0f;    // 0x0c: the frames it has been out
    bool done = false;    // 0x10: set once the frames pass 5
};

// The roll mode's turning (the object at PlayerStateManager + 0x5c; the class name is not known).
struct RollWork {
    // 0x71008e41b0: takes the player's direction (flipping the side when it turned by more than a
    // quarter) and works the roll's angles out again, `offset` added to the roll angle.
    // Out of line (src/wld/fld/player/states.cpp): the state manager's constructor inlines it only
    // at link time, after its own stores were merged.
    RollWork();
    void setDir(Player* player, f32 offset);
    // 0x71008e3fd8: the roll's angles from the player's direction. Not decompiled.
    void reset(Player* player);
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
};

// The player's state machine (RTTI wld::fld::player::PlayerStateManager, the object at 0xff8).
class PlayerStateManager : public base::StateManager<Player, PlayerStateId> {
public:
    explicit PlayerStateManager(Player* player);  // 0x710053b324
    ~PlayerStateManager() override;  // 0x710053c58c

    Player* m_Player;  // 0x40
    s32 m_Unused48 = 0;  // 0x48: cleared by the constructor, read nowhere
    f32 m_RollCharge = 0.0f;  // 0x4c: GetRollModeChargeLevel: 360 per level

    // 0x710053f42c: on the ground: starts the Ototo state after long enough on an edge, and ends
    // the ship mode once the ship has landed.
    void checkGroundChange();
    // 0x7100542410: the end of every state's postCollision. Not decompiled.
    void postCollisionCommon();
    // 0x71005407ec: moves the player's height towards the ground or the water. Not decompiled.
    bool updateHeight();
    // 0x71005408f4: moves the player by the stick. Not decompiled.
    void updateStickMove();
    // 0x710053dfb0: the boots level and the stick's direction in the air. Not decompiled.
    void updateAirStick();
    // 0x710054042c: whether there is room to end the roll mode (player::IsRollNarrowArea). Not
    // decompiled.
    bool canEndRollMode();

    // Cleared with m_RollCharge by the constructor and as the roll and slit modes end; nothing sets them.
    bool m_Unused50 = false;  // 0x50
    s32 m_Unused54 = 0;       // 0x54
    bool m_Unused58 = false;  // 0x58
    RollWork m_Roll;  // 0x5c
    bool m_Unused98 = false;  // 0x98: cleared by the constructor, read nowhere
    StickSpin m_StickSpin;    // 0x9c: the stick's turning (the bellows in Stay, the spring jump)
};

// The state of the style change (state 0xf), which knows the state it leads to.
class StyleChangeState : public State {
public:
    StyleChangeState(const char* name, s32 id) : State(name, id) {}
    // By reference: the read is then aligned as an s32 and not as a member of the state, which
    // keeps it apart from the read of a state's id where both are compared.
    const s32& getNextId() const { return m_NextId; }

    s32 m_NextId;  // 0x50
};

class Player : public chr::Chr {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Player, chr::Chr>(); }

    // Declared first so that it stays the key function: the vtable is not emitted until the
    // destructor is written.
    ~Player() override;  // 0x7100523e34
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
            blink.mode = BLINK_MODE_SCRIPT;
            blink.timer = 0;
            s32 interval = frame > 60 ? 3 : 1;
            blink.interval = interval;
            blink.frame = 0;
            blink.period = interval * 2;
            blink.enabled = true;
        }
    }
    // Ends the blinking (player::EndBlink).
    void endBlink() {
        m_Model->m_Visible = true;
        m_StatusFlags &= ~chr::STATUS_MUTEKI;
        m_SystemCtrl->blinkCount = 0;
        if (m_Blink.mode == BLINK_MODE_SCRIPT) {
            m_Blink.enabled = false;
            m_HouseOut = true;
            m_Blink.mode = BLINK_MODE_END;
            m_Blink.timer = 0;
            m_Blink.frame = 0;
            m_Blink.interval = 0;
            m_Blink.period = 0;
            m_StyleFlags &= ~chr::STYLE_BLINK;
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
    bool isDisableMoveStickX() const;
    bool isDisableMoveStickY() const;
    bool isStar() const;
    // Mario rides Yoshi (style "MarioYoshiRide"; player::IsYoshiRide). src/wld/fld/player/style.cpp.
    bool isYoshiRide() const;
    // Mario carries Bobbery's barrel (style "MarioBarrelLift"; player::IsBarrelLift). The same file.
    bool isBarrelLift() const;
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
    bool isPlainStage() const {
        s32 type = m_Pera->m_Type;
        bool koopa = m_Koopa2D;
        return type != chr::PERA_BACKGROUND && !koopa;
    }
    // The model has animations and plays `name` now.
    bool isAnime(const char* name) const {
        return m_Model->getObj()->m_AnimSet->m_Anims[0] != nullptr && m_AnimeNames[0] == name;
    }
    // The jump in use is the jabara jump ("mario_jabarajump"). src/wld/fld/player/style.cpp.
    bool isJabaraJumpData() const;
    // FAKE: the foot flags are read as a whole (a volatile read; see FAKES.md).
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
        m_StateManager->m_Roll.stop();
        m_StateManager->m_Roll.setDir(m_StateManager->m_Player, 0.0f);
    }

    bool m_SucceededHipAttack;      // 0xf20
    bool m_SucceededHipAttackNow;   // 0xf21
    bool m_FailedHipAttack;         // 0xf22
    bool m_SucceededKaitenHammer;   // 0xf23
    bool m_SucceededJabaraJump;     // 0xf24
    bool m_SucceededPartyAbility;   // 0xf25
    bool m_LectureMode;             // 0xf26
    bool m_MinigameRollMode;        // 0xf27
    bool m_MinigameSlitMode;        // 0xf28
    bool m_MinigameMode;            // 0xf29
    bool m_DisablePinchAnim;        // 0xf2a
    u8 pad_f2b;
    u32 m_LectureMask;              // 0xf2c (LECTURE_*)
    bool m_DisableJump;             // 0xf30
    bool m_DisableAccess;           // 0xf31
    bool m_DisableWalk;             // 0xf32
    bool m_DisableHammer;           // 0xf33
    u8 pad_f34[0xf37 - 0xf34];
    bool m_ForcePartyAbility;       // 0xf37: isStartPartyAbility succeeds at once
    bool m_ForceMenu;               // 0xf38: isEnableMenu succeeds at once
    bool m_ForceShortcut[4];        // 0xf39: isEnableShortcut1 ... 4 succeed at once
    bool m_ForceQuickMenu;          // 0xf3d: isEnableQuickMenu succeeds at once
    u8 pad_f3e[0xf40 - 0xf3e];
    bool m_DisableMenu;             // 0xf40
    bool m_DisableMenuBy[2];        // 0xf41: two more switches that close the shortcuts
    bool m_DisableMenuForParty;     // 0xf43
    bool m_DisableShortcut;         // 0xf44
    bool m_DisableShortcutBy;       // 0xf45: one more switch that closes the quick menu
    bool m_ForceEnableHelp;         // 0xf46
    bool m_MenuStopSE;              // 0xf47
    bool m_ShortcutStopSE;          // 0xf48
    bool m_DisableCallParty;        // 0xf49
    bool m_DisableCallPartyHint;    // 0xf4a
    bool m_ForceCallPartyHint;      // 0xf4b: isEnableCallPartyHint succeeds (the hint is not shut)
    bool m_DisableMoveStickX;       // 0xf4c
    bool m_DisableMoveStickY;       // 0xf4d
    bool m_DisableMoveStickXSys;    // 0xf4e
    bool m_DisableMoveStickYSys;    // 0xf4f
    bool m_LockHammerDir;           // 0xf50
    u8 pad_f51[0xf54 - 0xf51];
    f32 m_HammerDir;                // 0xf54
    bool m_LockConfettiDir;         // 0xf58
    u8 pad_f59[0xf5c - 0xf59];
    f32 m_ConfettiDir;              // 0xf5c
    u8 pad_f60[0xf64 - 0xf60];
    bool m_DisableSysAnime;         // 0xf64
    u8 pad_f65[0xf68 - 0xf65];
    res::ResHandle m_ScriptRes;     // 0xf68: the player's script file (the damage event runs in it)
    u8 pad_f88[0xfb2 - 0xf88];
    u8 m_PartyAbilityButtons;       // 0xfb2 (PARTY_ABILITY_BUTTON_*)
    u8 pad_fb3;
    u32 m_Buttons;                  // 0xfb4: the buttons the player's actions read
    u8 pad_fb8[0xfc0 - 0xfb8];
    u32 m_HintFlags;                // 0xfc0: bit 5 shuts the hint of the partner's call
    u8 pad_fc4[0xfcc - 0xfc4];
    f32 m_HitOffsetY;               // 0xfcc (getHitOffsetY)
    f32 m_HitOffsetZ;               // 0xfd0 (getHitOffsetZ)
    bool m_StickLimit;              // 0xfd4 (SetStickLimit)
    u8 pad_fd5[0xfd8 - 0xfd5];
    math::Vec2 m_StickLimitDir;     // 0xfd8: the stick direction the limit allows
    u32 m_ModeMask;                 // 0xfe0 (MINIGAME_*, IRAI_*, LOCKER_*)
    u32 m_DisabledButtons;          // 0xfe4: the buttons whose action is turned off
    u8 pad_fe8[0xff8 - 0xfe8];
    PlayerStateManager* m_StateManager;  // 0xff8
    PlayerStyle* m_Style;           // 0x1000
    SystemCtrl* m_SystemCtrl;       // 0x1008
    u8 pad_1010[0x1018 - 0x1010];
    Flags* m_Flags;                 // 0x1018
    Hammer* m_Hammer;               // 0x1020
    StopWait* m_StopWait;           // 0x1028
    bool m_InDamageEvent;           // 0x1030: cleared by ExitDamageEvent
    u8 pad_1031[0x1034 - 0x1031];
    s32 m_DamageType;               // 0x1034
    as::ContextHandle m_DamageEvent;  // 0x1038: the script player::Damage runs ("player_damage_event")
    chr::ChrHandle m_DamageChr;     // 0x1050 (GetDamageChr)
    u8 pad_1070[0x1080 - 0x1070];
    bool m_Star;                    // 0x1080
    bool m_StarRequest;             // 0x1081
    u8 pad_1082[0x1084 - 0x1082];
    s32 m_StarTimer;                // 0x1084: cleared by player::StarCancel
    // The blink lives in a buffer of words.
    Blink m_Blink;                  // 0x1088
    Blink& getBlink() { return m_Blink; }
    party::Party* m_Party;          // 0x10a0: the partner with the player, null when none
    u8 pad_10a8[0x10b0 - 0x10a8];
    math::Vec3 m_FollowPos;         // 0x10b0 (getPos)
    u8 pad_10c0[0x10e1 - 0x10c0];
    bool m_PartyNoFollowArea;       // 0x10e1
    u8 pad_10e2[0x10f0 - 0x10e2];
    math::Vec3 m_PartyNoFollowWarpPos;  // 0x10f0
    bool m_PartyForceRecoverArea;   // 0x1100
    u8 pad_1101[0x1110 - 0x1101];
    math::Vec3 m_PartyForceRecoverWarpPos;  // 0x1110
    bool m_GameOver;                // 0x1120
    bool m_DisableGameOver;         // 0x1121
    u8 pad_1122[0x1128 - 0x1122];
    std::string m_GameOverFunc;     // 0x1128: the declaration of the game over's function (SetGameOverFunc)
    bool m_JumpDataOnce;            // 0x1140: m_JumpData was set for the next jump only (ChangeJumpParamOnce)
    u8 pad_1141[0x1148 - 0x1141];
    bool m_DisableFollowItem;       // 0x1148
    bool m_FallFromWalk;            // 0x1149: the fall started in the walk or run state
    u8 pad_114a[0x1150 - 0x114a];
    math::Vec3 m_MovePower;         // 0x1150 (SetMovePower: x, 0, z)
    f32 m_MovePowerY;               // 0x1160
    bool m_MovePowerForPaperModeGame;  // 0x1164
    u8 pad_1165[0x1168 - 0x1165];
    f32 m_StickMoveScale;           // 0x1168
    bool m_DisableMoveX[2];         // 0x116c: negative, positive
    u8 pad_116e[0x1170 - 0x116e];
    f32 m_NoStickUpAngle;           // 0x1170
    u8 pad_1174[0x1180 - 0x1174];
    math::Vec3 m_RecoverPos;        // 0x1180 (SetRecoverPos)
    u8 pad_1190[0x1198 - 0x1190];
    std::deque<bool> m_RunHistory;  // 0x1198: whether the player ran, by frame (CheckRun)
    std::deque<math::Vec3> m_PosHistory;  // 0x11c8: the positions of the last frames (GetFallPower)
    u8 pad_11f8[0x1200 - 0x11f8];
    math::Vec3 m_SlideVec;          // 0x1200
    math::Vec3 m_SlideVecPrev;      // 0x1210
    u8 pad_1220[0x1290 - 0x1220];
    as::ContextHandle m_StayEvent;  // 0x1290: "player_stay"
    as::ContextHandle m_SystemCtrlEvent;  // 0x12a8: the script of a SYSTEM_CTRL_DAMAGE ("<name>_fall")
    as::ContextHandle m_PartyEvent;  // 0x12c0: "system_party_hello"; stopped when a partner's damage reaction starts
    as::ContextHandle m_PartyByeEvent;  // 0x12d8: "system_party_bye"
    bool m_JabaraJumping;           // 0x12f0: set when the jump is the "mario_jabarajump"
    bool m_DisablePartyAbility;     // 0x12f1: the partner's ability cannot start
    u8 pad_12f2[0x12f8 - 0x12f2];
    bool m_Koopa2D;                 // 0x12f8: Bowser's 2D stages (setKoopa2DMode)
    u8 pad_12f9[0x1304 - 0x12f9];
    bool m_UsePushAnime;            // 0x1304
    u8 pad_1305[0x1320 - 0x1305];
    eft::Handle m_ShipEffect;       // 0x1320: killed by player::EraseEffectForShipModeGame
    bool m_ShipEffectShown;         // 0x1338: cleared with it
    bool m_EraseEffectForPlaceShip;  // 0x1339
    bool m_StopShipModeLoopSound;    // 0x133a
    u8 pad_133b[0x1340 - 0x133b];
    SubModel* m_SubModel;            // 0x1340
    bool m_DisablePaperModeBgmControl;  // 0x1348
};

}  // namespace player
}  // namespace fld
}  // namespace wld

// FAKE: see wld::chr::StaticChrType.
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::player::Player, wld::chr::Chr>();
