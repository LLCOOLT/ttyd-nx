#pragma once

// The states of the player's state machine (RTTI wld::fld::player::state::*, each derived from
// wld::fld::player::PlayerState, a wld::base::State<wld::fld::player::Player>). The state manager's constructor creates them.

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "eft/handle.h"
#include "math/vector.h"
#include "snd/handle_ptr.h"
#include "types.h"
#include "util/property.h"
#include "wld/base/state.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

/** Mario is hurt and thrown back. */
class Damage : public PlayerState {
public:
    Damage(const char* name, s32 id);
    void postCollision(Player* player) override;  // empty
    void exit(Player* player) override;           // empty
    void enter(Player* player) override;
    void update(Player* player) override;
};

/** Mario falls. */
class Fall : public PlayerState {
public:
    Fall(const char* name, s32 id);
    void update(Player* player) override;         // empty
    void postCollision(Player* player) override;  // empty
    void exit(Player* player) override;           // empty
    void enter(Player* player) override;
};

/** Mario swings the hammer. */
class Hammer : public PlayerState {
public:
    Hammer(const char* name, s32 id);
    void postCollision(Player* player) override;
    void exit(Player* player) override;
    void enter(Player* player) override;
    void update(Player* player) override;

    // 0x4d (the base's tail padding): cleared by the constructor; while set, the areas where the hammer hits the map
    // also get contacts of group 0x12 (EntryPlayerAreaHit).
    bool m_EntersMapHit = false;
};

/** Does nothing. */
class Idle : public PlayerState {
public:
    Idle(const char* name, s32 id);
    void update(Player* player) override;         // empty
    void postCollision(Player* player) override;  // empty
    void exit(Player* player) override;           // empty
    void enter(Player* player) override;
};

/** Mario is not started yet. */
class Init : public PlayerState {
public:
    Init(const char* name, s32 id);
    void enter(Player* player) override;          // empty
    void update(Player* player) override;         // empty
    void postCollision(Player* player) override;  // empty
    void exit(Player* player) override;           // empty
};

/** Mario starts a jump. */
class Jump : public PlayerState {
public:
    Jump(const char* name, s32 id);
    void postCollision(Player* player) override;  // empty
    void exit(Player* player) override;           // empty
    void enter(Player* player) override;
    void update(Player* player) override;
};

/** Mario is thrown back. */
class KnockBack : public PlayerState {
public:
    KnockBack(const char* name, s32 id);
    void postCollision(Player* player) override;  // empty
    void exit(Player* player) override;           // empty
    void enter(Player* player) override;
    void update(Player* player) override;
};

/** Mario teeters on an edge. */
class Ototo : public PlayerState {
public:
    Ototo(const char* name, s32 id);
    void postCollision(Player* player) override;
    void enter(Player* player) override;
    void update(Player* player) override;
    void exit(Player* player) override;

    snd::Handle m_Se;  // 0x50: the sound enter starts
};
static_assert(sizeof(Ototo) == 0x60, "Ototo layout");
static_assert(offsetof(Ototo, m_Se) == 0x50, "Ototo layout");

/**
 * The paper-plane state.
 */
class PlaneMode : public PlayerState {
public:
    PlaneMode(const char* name, s32 id);
    ~PlaneMode() override;                        // The key function
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;
    void exit(Player* player) override;

    /**
     * The tuning of the plane (RTTI wld::fld::player::state::PlaneMode::Params, a
     * util::Property).
     */
    class Params : public util::Property<Params> {
    public:
        const char* GetName() const override;   // ""
        const char* GetGroup() const override;  // ""

        f32 m_SePitchMin = -1.0f;           // 0x08
        f32 m_SePitchMax = 1.0f;            // 0x0c
        f32 m_SePitchDownStep = -0.03f;     // 0x10
        f32 m_SePitchUpStep = 0.02f;        // 0x14
        f32 m_SeVolumeMin = 0.5f;           // 0x18
        f32 m_SeVolumeMax = 1.0f;           // 0x1c
        bool m_UseSubWork = true;           // 0x20: the plane flies by m_SubWork, not by m_Work
        bool reserved_21 = true;            // 0x21
        bool m_DebugDraw = false;           // 0x22: the debug colours of Manager; nothing sets it
        u8 pad_23;
        f32 m_CameraBlend = 0.6f;           // 0x24: the camera blend's target while the plane flies
        f32 m_CameraBlendRate = 0.08f;      // 0x28: its step, as a part of the target
        f32 m_CameraBlendEndRate = 0.03f;   // 0x2c
        bool m_EndToJump = true;            // 0x30
        bool m_SkipCancelAnime = false;     // 0x31
        bool m_PlayEndAnime = true;         // 0x32
        bool m_UseStickAngle = true;        // 0x33
        bool m_InvertStickX = false;        // 0x34
        bool m_UseStickLevel = true;        // 0x35
        u8 pad_36[0x38 - 0x36];
        f32 m_StickDeadZone = 0.15f;        // 0x38
        f32 m_MaxRotate = 25.0f;            // 0x3c
        f32 m_LiftBaseAngle = -30.0f;       // 0x40
        f32 m_DiveAngle = -45.0f;           // 0x44
        f32 m_MinRotate = -60.0f;           // 0x48
        f32 m_StickUpSpeed = 5.0f;          // 0x4c
        f32 m_StickDownSpeed = -5.0f;       // 0x50
        f32 m_IdleUpReturn = -4.0f;         // 0x54
        f32 m_IdleDownReturn = -2.0f;       // 0x58
        f32 m_DiveRecoverMid = 0.15f;       // 0x5c
        f32 m_DiveRecoverMax = 0.45f;       // 0x60
        f32 m_DiveRecoverAngleMid = -30.0f; // 0x64
        f32 m_DiveRecoverAngleMax = -60.0f; // 0x68
        f32 m_SpeedNormal = 5.0f;           // 0x6c
        f32 m_SpeedPullUp = 5.0f;           // 0x70
        f32 m_SpeedDeepDive = 7.0f;         // 0x74
        f32 m_SpeedReturnRate = 0.1f;       // 0x78
        f32 m_GlideUpScale = 0.9f;          // 0x7c
        f32 m_GlideDownScale = 0.9f;        // 0x80
        f32 m_LiftScaleRate = 0.1f;         // 0x84: how much of the lift goes into the scale each frame
        f32 m_LiftStep = -1.0f;             // 0x88: what the lift changes by each frame
        f32 m_LiftCapScale = 6.0f;          // 0x8c
        bool m_UseLift = false;             // 0x90
        u8 pad_91[0x94 - 0x91];
        f32 m_WallAngle = 95.0f;        // 0x94: degrees; postCollision ends the plane at walls facing it more
        f32 m_RollDamping = -0.02f;         // 0x98
        f32 m_PullUpDamping = -0.0044f;     // 0x9c
        f32 m_Monitor[11] = {};             // 0xa0..0xc8
        f32 m_FixedRotateRate = 0.5f;       // 0xcc
    };
    // The tuning (built by a guarded initialiser in each file that includes
    // wld/fld/player/plane_mode_statics.h).
    static Params s_Params;
    // Two lists enter empties (guarded initialisers in the files that include
    // wld/fld/player/plane_mode_statics.h).
    // FAKE: vectors of void* here, whose destructor the game shares; PlaneMode::update reads them as math::Vec3.
    static std::vector<void*> s_Touched;
    static std::vector<void*> s_TouchedPrev;

    u8 pad_4d[0x50 - 0x4d];
    s32 m_Step = 0;  // 0x50: PLANE_STEP_*
    s32 m_Side = 0;  // 0x54: PLANE_SIDE_*
    s32 m_EndReason = 0;  // 0x58: PLANE_END_*
    u8 pad_5c[0x60 - 0x5c];
    /**
     * The flight is worked out twice every frame, in two ways that each keep their own numbers; the position comes from
     * one of them. The member names are invented, after what update does with them.
     */
    struct Glide {
        f32 rotate = 0.0f;       // 0x00: the plane's angle in degrees, below 0 with the nose down
        f32 fallSpeed = 0.0f;    // 0x04: added to the height, 0 or below
        f32 minRotate = 0.0f;    // 0x08: how far down the nose may point now
        f32 speed = 1.0f;        // 0x0c: along the plane's nose
        f32 speedGain = 2.0f;    // 0x10: what the speed gained last in a dive
        f32 rotateSpeed = 0.0f;  // 0x14: how fast the nose rises by itself
        f32 idleRotate = 0.0f;   // 0x18: how the nose sinks without the stick
        f32 reserved_1c = 0.0f;  // 0x1c
    };
    struct Roll {
        f32 rotate = 0.0f;     // 0x00: the plane's angle (player::GetPlaneModeRotate)
        f32 fallSpeed = 0.0f;  // 0x04
        f32 speed = 1.0f;      // 0x08
        f32 lift = 0.0f;       // 0x0c
        f32 minRotate = 0.0f;  // 0x10
        f32 maxSpeed = 0.0f;   // 0x14
    };
    std::unique_ptr<Glide> m_Work;    // 0x60: used when Params::m_UseSubWork is off
    std::unique_ptr<Roll> m_SubWork;  // 0x68: used when it is on, as it always is
    bool m_FrontStart = false;  // 0x70: the plane started towards PLANE_SIDE_FRONT
    bool m_SkipChecks = false;  // 0x71: ends the flight at the next update (player::ToNormalMode)
    u8 pad_72[0x78 - 0x72];
    snd::Handle m_Se;            // 0x78: stopped by exit
    f32 m_SeStep;                // 0x88: the way flown since the sound's pitch last changed
    f32 m_SePitch;               // 0x8c: the pitch of the flight's sound
    f32 m_StepTime = 0.0f;       // 0x90: frames not flown yet, or waited at the end
    // 0x94: the rotation is held at m_FixedRotate (player::FixPlaneModeRotate); update keeps its
    // speed while set.
    bool m_KeepSpeed = false;
    u8 pad_95[0x98 - 0x95];
    f32 m_FixedRotate = 0.0f;   // 0x98: player::FixPlaneModeRotate's rotation
    bool m_KeepPos = false;     // 0x9c: update leaves the player's position and postCollision ends nothing while set; exit clears it
    u8 pad_9d[0xa0 - 0x9d];
};
static_assert(offsetof(PlaneMode, m_Step) == 0x50, "PlaneMode layout");
static_assert(offsetof(PlaneMode, m_SeStep) == 0x88, "PlaneMode layout");
static_assert(offsetof(PlaneMode, m_KeepPos) == 0x9c, "PlaneMode layout");
static_assert(offsetof(PlaneMode::Params, m_CameraBlend) == 0x24, "PlaneMode::Params layout");
static_assert(offsetof(PlaneMode::Params, m_StickDeadZone) == 0x38, "PlaneMode::Params layout");
static_assert(offsetof(PlaneMode::Params, m_DiveRecoverMid) == 0x5c, "PlaneMode::Params layout");
static_assert(offsetof(PlaneMode::Params, m_GlideDownScale) == 0x80, "PlaneMode::Params layout");
static_assert(offsetof(PlaneMode::Params, m_FixedRotateRate) == 0xcc, "PlaneMode::Params layout");
static_assert(offsetof(PlaneMode::Glide, reserved_1c) == 0x1c, "PlaneMode::Glide layout");
static_assert(sizeof(PlaneMode::Roll) == 0x18, "PlaneMode::Roll layout");
static_assert(offsetof(PlaneMode::Roll, maxSpeed) == 0x14, "PlaneMode::Roll layout");
// The three statics are defined in wld/fld/player/plane_mode_statics.h.

/** PlaneMode::m_Step. */
enum PlaneStep {
    PLANE_STEP_JUMP = 1,          // up to the top of the jump
    PLANE_STEP_PAPER = 2,         // Mario turns into a sheet of paper
    PLANE_STEP_PAPER_ANIME = 3,   // until that animation ends
    PLANE_STEP_FOLD = 4,          // the sheet folds into the plane
    PLANE_STEP_FOLD_ANIME = 5,
    PLANE_STEP_TAKE_OFF = 6,
    PLANE_STEP_FLY = 7,           // the menu's shortcuts open in this step
    PLANE_STEP_END = 8,
    PLANE_STEP_END_WAIT = 9,      // stands still a moment, longer after a hit
    PLANE_STEP_UNFOLD = 10,
    PLANE_STEP_UNFOLD_ANIME = 11,
    PLANE_STEP_NORMAL = 12,       // the sheet turns into Mario (here only with Params::m_SkipCancelAnime)
    PLANE_STEP_NORMAL_ANIME = 13,
    PLANE_STEP_LEAVE = 14,        // on to the jump or the fall
};

/** PlaneMode::m_EndReason: what ended the flight. */
enum PlaneEndReason {
    PLANE_END_CANCEL = 1,   // B, Y or a script
    PLANE_END_2 = 2,        // Unknown: nothing sets it; it ends like PLANE_END_GROUND
    PLANE_END_GROUND = 3,
    PLANE_END_WALL = 4,     // also a door
    PLANE_END_CEILING = 5,
};

// PlaneMode::m_Side values: from the direction the plane starts in.
const s32 PLANE_SIDE_BACK = 1;   // 180 degrees or more
const s32 PLANE_SIDE_FRONT = 2;  // less than 180 degrees

/** KoopaBreath::m_Step. */
enum KoopaBreathStep {
    KOOPA_BREATH_STEP_BEGIN = -1,  // also while the state does not run
    KOOPA_BREATH_STEP_READY = 0,   // the stance
    KOOPA_BREATH_STEP_START = 1,
    KOOPA_BREATH_STEP_FIRE = 2,    // as long as B is held
    KOOPA_BREATH_STEP_END = 3,
};

/** Bowser's fire breath. */
class KoopaBreath : public PlayerState {
public:
    KoopaBreath(const char* name, s32 id);
    ~KoopaBreath() override;
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;
    void exit(Player* player) override;

    /** Ends the breath (player::ResetKoopaBreath). */
    void reset(Player* player);

    s32 m_Step = 0;              // 0x50: KOOPA_BREATH_STEP_*
    u8 pad_54[0x58 - 0x54];
    eft::Handle m_Effect;        // 0x58: the breath's effect, killed by exit
    snd::Handle m_Se;            // 0x70: the breath's sound, stopped by exit
    f32 m_Time = 0.0f;           // 0x80: milliseconds the fire has burnt
    u8 pad_84[0x88 - 0x84];
};
static_assert(sizeof(KoopaBreath) == 0x88, "KoopaBreath layout");
static_assert(offsetof(KoopaBreath, m_Step) == 0x50, "KoopaBreath layout");
static_assert(offsetof(KoopaBreath, m_Time) == 0x80, "KoopaBreath layout");

/** JabaraJump::m_Step: how far the bellows are charged. Only the last level gives the high jump. */
enum JabaraJumpStep {
    JABARA_JUMP_STEP_READY = 0,  // A is held, the stick not turned yet
    JABARA_JUMP_STEP_CHARGE_1 = 1,
    JABARA_JUMP_STEP_CHARGE_2 = 2,
    JABARA_JUMP_STEP_CHARGE_3 = 3,
};

/** The spring jump. */
class JabaraJump : public PlayerState {
public:
    JabaraJump(const char* name, s32 id);
    ~JabaraJump() override;
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;
    void exit(Player* player) override;

    f32 m_Duration = 2.0f;       // 0x50: update compares the time to it and to its half
    s32 m_Step = 0;              // 0x54: JABARA_JUMP_STEP_*
    bool m_Finished = false;     // 0x58: the high jump started; exit then leaves the music low
    u8 pad_59[0x60 - 0x59];
    snd::Handle m_Se;            // 0x60: the sound enter starts
};
static_assert(sizeof(JabaraJump) == 0x70, "JabaraJump layout");
static_assert(offsetof(JabaraJump, m_Duration) == 0x50, "JabaraJump layout");
static_assert(offsetof(JabaraJump, m_Se) == 0x60, "JabaraJump layout");

/** BeginShipMode::m_Step. */
enum BeginShipStep {
    BEGIN_SHIP_STEP_JUMP = 1,         // up to the top of the jump
    BEGIN_SHIP_STEP_PAPER = 2,        // Mario turns into paper
    BEGIN_SHIP_STEP_PAPER_ANIME = 3,  // until that animation ends
    BEGIN_SHIP_STEP_FOLD = 4,         // the paper folds into the boat
    BEGIN_SHIP_STEP_FOLD_ANIME = 5,
    BEGIN_SHIP_STEP_SHIP = 6,         // the ship mode is on
};

/** The start of the ship mode. */
class BeginShipMode : public PlayerState {
public:
    BeginShipMode(const char* name, s32 id);
    ~BeginShipMode() override;
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;  // empty
    void exit(Player* player) override;

    math::Vec3 m_Pos;            // 0x50: cleared by the constructor
    f32 m_Angle;                 // 0x60: update takes it modulo 360
    s32 m_Step;                  // 0x64: BEGIN_SHIP_STEP_*
    f32 m_CameraRate = 0.45f;     // 0x68: enter and update hand the three to the camera
    f32 m_CameraScale = 0.08f;    // 0x6c
    f32 m_CameraEndRate = 0.03f;  // 0x70
    u8 pad_74[0x80 - 0x74];
};
static_assert(offsetof(BeginShipMode, m_Pos) == 0x50, "BeginShipMode layout");
static_assert(offsetof(BeginShipMode, m_CameraEndRate) == 0x70, "BeginShipMode layout");

/** The start of the slit mode. */
class BeginSlitMode : public PlayerState {
public:
    BeginSlitMode(const char* name, s32 id);
    ~BeginSlitMode() override;
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;
    void exit(Player* player) override;

    bool m_Finished = false;  // 0x4d (the base's tail padding): set as update changes to the next state; exit tests it
};
static_assert(offsetof(BeginSlitMode, m_Finished) == 0x4d, "BeginSlitMode layout");

/** The end of the slit mode. */
class EndSlitMode : public PlayerState {
public:
    EndSlitMode(const char* name, s32 id);
    ~EndSlitMode() override;
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;
    void exit(Player* player) override;
};

/** The start of the roll mode. */
class BeginRollMode : public PlayerState {
public:
    BeginRollMode(const char* name, s32 id);
    ~BeginRollMode() override;
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;  // empty
    void exit(Player* player) override;

    bool m_AnimeChanged = false;  // 0x4d (the base's tail padding): set once update has changed the animation
    u8 pad_4e[0x50 - 0x4e];
    f32 m_CameraRate = 0.45f;     // 0x50: as BeginShipMode's: enter and exit hand them to the camera
    f32 m_CameraScale = 0.08f;    // 0x54
    f32 m_CameraEndRate = 0.03f;  // 0x58
    u8 pad_5c[0x60 - 0x5c];
};
static_assert(offsetof(BeginRollMode, m_AnimeChanged) == 0x4d, "BeginRollMode layout");
static_assert(offsetof(BeginRollMode, m_CameraEndRate) == 0x58, "BeginRollMode layout");

/** The end of the roll mode. */
class EndRollMode : public PlayerState {
public:
    EndRollMode(const char* name, s32 id);
    ~EndRollMode() override;
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;  // empty
    void exit(Player* player) override;
};

/** HammerKaiten::m_Step: how far the hammer is charged. */
enum HammerKaitenStep {
    HAMMER_KAITEN_STEP_READY = 0,  // B is held, the stick not turned yet
    HAMMER_KAITEN_STEP_CHARGE_1 = 1,
    HAMMER_KAITEN_STEP_CHARGE_2 = 2,
    HAMMER_KAITEN_STEP_CHARGE_3 = 3,
};

/** The charge of the spin hammer. */
class HammerKaiten : public PlayerState {
public:
    HammerKaiten(const char* name, s32 id);
    ~HammerKaiten() override;
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;
    void exit(Player* player) override;

    StickSpin m_Spin;            // 0x50: the stick's turning; enter clears all but the angle
    f32 m_MaxSpin = 2.0f;        // 0x64: the most turns update counts
    s32 m_Step = 0;              // 0x68: HAMMER_KAITEN_STEP_*
    u8 pad_6c[0x70 - 0x6c];
    snd::Handle m_Se;            // 0x70: the sound enter starts
};
static_assert(offsetof(HammerKaiten, m_Spin) == 0x50, "HammerKaiten layout");
static_assert(offsetof(HammerKaiten, m_Se) == 0x70, "HammerKaiten layout");

/** Sinking into water. */
class WaterDown : public PlayerState {
public:
    WaterDown(const char* name, s32 id);
    void exit(Player* player) override;           // empty
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;

    f32 m_Time;                  // 0x50: cleared by enter, advanced by update
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(WaterDown) == 0x58, "WaterDown layout");
static_assert(offsetof(WaterDown, m_Time) == 0x50, "WaterDown layout");

/** Rising out of water. */
class WaterUp : public PlayerState {
public:
    WaterUp(const char* name, s32 id);
    void exit(Player* player) override;           // empty
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;

    f32 m_Time = 0.0f;           // 0x50: cleared by enter, advanced by update
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(WaterUp) == 0x58, "WaterUp layout");
static_assert(offsetof(WaterUp, m_Time) == 0x50, "WaterUp layout");

/** The falling half of a jump. */
class AirDown : public PlayerState {
public:
    AirDown(const char* name, s32 id);
    void exit(Player* player) override;
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;

    f32 m_Time;              // 0x50: cleared by enter, advanced by the frame time in update
    bool m_Splashed = false; // 0x54: Bowser's splash into the water of his 2D stages was played
    u8 pad_55[0x58 - 0x55];
};
static_assert(sizeof(AirDown) == 0x58, "AirDown layout");
static_assert(offsetof(AirDown, m_Time) == 0x50, "AirDown layout");
static_assert(offsetof(AirDown, m_Splashed) == 0x54, "AirDown layout");

/** EndShipMode::m_Step. */
enum EndShipStep {
    END_SHIP_STEP_BEGIN = 1,
    END_SHIP_STEP_UNFOLD = 2,        // the boat unfolds into a sheet of paper
    END_SHIP_STEP_UNFOLD_ANIME = 3,  // until that animation ends
    END_SHIP_STEP_PAPER = 4,         // the paper turns into Mario
    END_SHIP_STEP_PAPER_ANIME = 5,
    END_SHIP_STEP_NORMAL = 6,        // the ship mode is off
};

/** The end of the ship mode. */
class EndShipMode : public PlayerState {
public:
    EndShipMode(const char* name, s32 id);
    ~EndShipMode() override;
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;
    void exit(Player* player) override;

    void setLanding(math::Vec3 pos, f32 dir) {
        m_LandPos = pos;
        m_LandDir = dir;
    }

    u8 pad_4d[0x50 - 0x4d];
    math::Vec3 m_LandPos;  // 0x50: where the ship landed
    f32 m_LandDir;         // 0x60
    s32 m_Step;            // 0x64: END_SHIP_STEP_*
    u8 pad_68[0x70 - 0x68];
};
static_assert(offsetof(EndShipMode, m_LandPos) == 0x50, "EndShipMode layout");
static_assert(offsetof(EndShipMode, m_Step) == 0x64, "EndShipMode layout");

/** Mario stands. */
class Stay : public PlayerState {
public:
    Stay(const char* name, s32 id);
    void postCollision(Player* player) override;
    void enter(Player* player) override;
    void update(Player* player) override;
    void exit(Player* player) override;

    bool m_EventStarted = false;  // 0x4d: set once enter has started the "player_stay" script
    s32 m_AnimeWait = 0;          // 0x50: frames left before update changes the animation
    f32 m_DangerTime = 0.0f;      // 0x54: advanced by 2 a frame; -1 while off
    snd::Handle m_DangerVoice;    // 0x58: the "V_MAR_Danger" voice enter starts
};
static_assert(sizeof(Stay) == 0x68, "Stay layout");
static_assert(offsetof(Stay, m_EventStarted) == 0x4d, "Stay layout");
static_assert(offsetof(Stay, m_DangerVoice) == 0x58, "Stay layout");

/**
 * The rising half of a jump.
 */
class AirUp : public PlayerState {
public:
    AirUp(const char* name, s32 id);
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;
    void exit(Player* player) override;

    u8 pad_4d[0x50 - 0x4d];
    f32 m_JabaraTime = -1.0f;  // 0x50: frames of a spring jump, which falls after 30; -1 for other jumps
    u8 pad_54[0x58 - 0x54];
};
static_assert(offsetof(AirUp, m_JabaraTime) == 0x50, "AirUp layout");

/** Mario runs. */
class Run : public PlayerState {
public:
    Run(const char* name, s32 id);
    void exit(Player* player) override;           // empty
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;

    f32 m_Dir = 0.0f;        // 0x50: the player's direction, taken by enter and update
    f32 m_TurnTime = 0.0f;   // 0x54: cleared by enter, counted down by the frame time in update
};
static_assert(sizeof(Run) == 0x58, "Run layout");
static_assert(offsetof(Run, m_Dir) == 0x50, "Run layout");
static_assert(offsetof(Run, m_TurnTime) == 0x54, "Run layout");

/** A script or the system stops Mario. */
class Stop : public PlayerState {
public:
    Stop(const char* name, s32 id);
    void update(Player* player) override;
    void enter(Player* player) override;
    void postCollision(Player* player) override;
    void exit(Player* player) override;

    bool m_EndHammer = false;  // 0x4d: put the hammer away once the stop-and-wait no longer keeps it
    std::string m_Anime = "";  // 0x50
};
static_assert(sizeof(Stop) == 0x68, "Stop layout");
static_assert(offsetof(Stop, m_EndHammer) == 0x4d, "Stop layout");
static_assert(offsetof(Stop, m_Anime) == 0x50, "Stop layout");

/** Mario walks. */
class Walk : public PlayerState {
public:
    Walk(const char* name, s32 id);
    void exit(Player* player) override;           // empty
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;
};

/** The style change, which knows the state it leads to. */
class StyleChange : public PlayerState {
public:
    StyleChange(const char* name, s32 id);
    ~StyleChange() override;
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;
    void exit(Player* player) override;
    /** The state the change goes to. */
    const s32& getNextId() const { return m_NextId; }

    s32 m_NextId;                // 0x50
    u8 pad_54[0x58 - 0x54];
    std::string m_Anime;         // 0x58: the animation enter sets
    std::string m_StartStyle;    // 0x70: the style enter gives the player
    std::string m_EndStyle;      // 0x88: the style update gives the player at the end
    std::function<void()> m_OnEnd;  // 0xa0: called by update at the end
};
static_assert(sizeof(StyleChange) == 0xd0, "StyleChange layout");
static_assert(offsetof(StyleChange, m_NextId) == 0x50, "StyleChange layout");
static_assert(offsetof(StyleChange, m_Anime) == 0x58, "StyleChange layout");
static_assert(offsetof(StyleChange, m_OnEnd) == 0xa0, "StyleChange layout");

/** HipAttack::m_Step. */
enum HipAttackStep {
    HIP_ATTACK_STEP_HANG = 0,  // the turn in the air
    HIP_ATTACK_STEP_FALL = 1,
    HIP_ATTACK_STEP_LAND = 2,  // the impact, one frame
    HIP_ATTACK_STEP_WAIT = 3,  // until Mario may move again
};

/** The hip attack. */
class HipAttack : public PlayerState {
public:
    HipAttack(const char* name, s32 id);
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;
    void exit(Player* player) override;

    s64 m_Time = 0;              // 0x50: advanced by the frame time (microseconds)
    s32 m_Step = 0;              // 0x58: HIP_ATTACK_STEP_*
    bool m_NoSave = false;       // 0x5c: cleared by enter and update; postCollision saves the height only while clear
    u8 pad_5d[0x60 - 0x5d];
    f32 m_PrevY = 0.0f;          // 0x60: the player's height, saved by postCollision
    f32 m_StartSpeed = 0.4f;     // 0x64: the speed enter starts from
    f32 m_Speed = 0.0f;          // 0x68
    f32 m_SpeedAdd = 0.1f;       // 0x6c: added to the speed every frame
    f32 m_SpeedMax = 0.8f;       // 0x70
    f32 m_WaitTime = 0.0f;       // 0x74: cleared by enter, advanced by the frame time in update
    bool m_YSaved = false;       // 0x78: m_SavedY is set
    bool m_PassedSavedY = false; // 0x79: the player came back up to m_SavedY
    u8 pad_7a[0x7c - 0x7a];
    f32 m_SavedY = 0.0f;         // 0x7c
};
static_assert(sizeof(HipAttack) == 0x80, "HipAttack layout");
static_assert(offsetof(HipAttack, m_Time) == 0x50, "HipAttack layout");
static_assert(offsetof(HipAttack, m_SpeedAdd) == 0x6c, "HipAttack layout");
static_assert(offsetof(HipAttack, m_SavedY) == 0x7c, "HipAttack layout");

/** The partner's ability. */
class PartyAbility : public PlayerState {
public:
    PartyAbility(const char* name, s32 id);
    ~PartyAbility() override;
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;
    void exit(Player* player) override;

    std::string m_ShadowBox;     // 0x50: the "BB_Vivian" box the hidden player was in last; "" for none
    u8 pad_68[0x70 - 0x68];
    math::Vec3 m_StartHitSize;   // 0x70: the hit size enter keeps, given back to the player by exit
    f32 m_Time = 0.0f;           // 0x80: frames hidden, since the last put-back
    u8 pad_84[0x90 - 0x84];
};
static_assert(offsetof(PartyAbility, m_ShadowBox) == 0x50, "PartyAbility layout");
static_assert(offsetof(PartyAbility, m_Time) == 0x80, "PartyAbility layout");

/** Flying on Yoshi. */
class YoshiFlying : public PlayerState {
public:
    YoshiFlying(const char* name, s32 id);
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;
    void exit(Player* player) override;

    f32 m_SwingAngle;            // 0x50: grows by 7 a frame; the height swings by its sine
    f32 m_SwingHeight;           // 0x54
    f32 m_Time;                  // 0x58: advanced by update, compared to 60
    u8 pad_5c[0x60 - 0x5c];
    snd::Handle m_Se;            // 0x60: the sound enter starts, stopped by exit
    eft::Handle m_Effect;        // 0x70: the effect enter starts, faded by exit
};
static_assert(sizeof(YoshiFlying) == 0x88, "YoshiFlying layout");
static_assert(offsetof(YoshiFlying, m_SwingAngle) == 0x50, "YoshiFlying layout");
static_assert(offsetof(YoshiFlying, m_Effect) == 0x70, "YoshiFlying layout");

/** JabaraHitFall::m_Step. */
enum JabaraFallStep {
    JABARA_FALL_STEP_CRASH = 0,     // the hit's animation
    JABARA_FALL_STEP_STICK = 1,     // 0.3 seconds flat under the ceiling
    JABARA_FALL_STEP_COME_OFF = 2,
    JABARA_FALL_STEP_DROP = 3,      // the fall starts
    JABARA_FALL_STEP_FALL = 4,
    JABARA_FALL_STEP_LAND = 5,
    JABARA_FALL_STEP_WAIT = 6,      // 0.3 seconds on the ground, then a jump
};

/** The fall after the spring jump hit something. */
class JabaraHitFall : public PlayerState {
public:
    JabaraHitFall(const char* name, s32 id);
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;
    void exit(Player* player) override;

    s64 m_Time = 0;              // 0x50: advanced by the frame time (microseconds)
    s32 m_Step = 0;              // 0x58: JABARA_FALL_STEP_*
    bool m_Landed = false;       // 0x5c: set by postCollision as the fall meets the ground
    bool m_Played = false;       // 0x5d: the ground is near: the sounds of the animation were stopped
    u8 pad_5e[0x60 - 0x5e];
    f32 m_WaitTime = 0.0f;       // 0x60: the frames of the fall
    u8 pad_64[0x68 - 0x64];
};
static_assert(sizeof(JabaraHitFall) == 0x68, "JabaraHitFall layout");
static_assert(offsetof(JabaraHitFall, m_Time) == 0x50, "JabaraHitFall layout");
static_assert(offsetof(JabaraHitFall, m_WaitTime) == 0x60, "JabaraHitFall layout");

/** The spring jump's grab. */
class JabaraGrab : public PlayerState {
public:
    JabaraGrab(const char* name, s32 id);
    ~JabaraGrab() override;
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;
    void exit(Player* player) override;

    std::string m_BarShape;      // 0x50: the bar's "BB_Grab" shape, which update keeps the player inside
    f32 m_Side = 0.0f;           // 0x68: 1 after enter; update tests its sign
    u8 pad_6c[0x70 - 0x6c];
};
static_assert(sizeof(JabaraGrab) == 0x70, "JabaraGrab layout");
static_assert(offsetof(JabaraGrab, m_BarShape) == 0x50, "JabaraGrab layout");
static_assert(offsetof(JabaraGrab, m_Side) == 0x68, "JabaraGrab layout");

/** HammerKaitenSwing::m_Step. */
enum KaitenSwingStep {
    KAITEN_SWING_STEP_WIND_UP = 0,    // the first half of the swing's animation
    KAITEN_SWING_STEP_SWING = 1,
    KAITEN_SWING_STEP_HIT = 2,        // something solid stopped the hammer
    KAITEN_SWING_STEP_HIT_WAIT = 3,
    KAITEN_SWING_STEP_END = 4,        // the spin has run out
    KAITEN_SWING_STEP_LAST_TURN = 5,  // the last turn at charge level 3, without a hammer
    KAITEN_SWING_STEP_END_WAIT = 6,
    KAITEN_SWING_STEP_LEAVE = 7,
};

/** The swing of the spin hammer. */
class HammerKaitenSwing : public PlayerState {
public:
    HammerKaitenSwing(const char* name, s32 id);
    ~HammerKaitenSwing() override;
    void enter(Player* player) override;
    void update(Player* player) override;
    void postCollision(Player* player) override;
    void exit(Player* player) override;

    s32 m_Step = 0;              // 0x50: KAITEN_SWING_STEP_*
    f32 m_Time = 0.0f;           // 0x54: milliseconds spun, or waited after it
    f32 m_PrevTime = 0.0f;       // 0x58: the time of the frame before
    bool m_Restarted = false;    // 0x5c: the spin starts this frame, from the angle 0
    u8 pad_5d[0x60 - 0x5d];
    math::Vec3 m_HitNormal;      // 0x60: the direction of the face the hammer hit
    math::Vec3 m_HitPos;         // 0x70: where it hit
    f32 m_HitAngle;              // 0x80: the angle Mario had turned to at the hit
    bool m_PassedSet = false;    // 0x84: m_PassedFrame is set
    u8 pad_85[0x88 - 0x85];
    f32 m_PassedFrame = 0.0f;    // 0x88: the frame of the spin at which the hammer last passed through something
    bool m_Passing = false;      // 0x8c: it was passing through something the frame before
    u8 pad_8d[0x90 - 0x8d];
    s32 m_Level = 0;             // 0x90: the level of the charge, 1 to 3
    u8 pad_94[0x98 - 0x94];
    eft::Handle m_Effect;        // 0x98
    std::vector<void*> m_Hits;   // 0xb0: cleared by enter; Unknown: what it holds
    u8 pad_c8[0xd0 - 0xc8];
};
static_assert(sizeof(HammerKaitenSwing) == 0xd0, "HammerKaitenSwing layout");
static_assert(offsetof(HammerKaitenSwing, m_Step) == 0x50, "HammerKaitenSwing layout");
static_assert(offsetof(HammerKaitenSwing, m_HitAngle) == 0x80, "HammerKaitenSwing layout");
static_assert(offsetof(HammerKaitenSwing, m_Hits) == 0xb0, "HammerKaitenSwing layout");

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
