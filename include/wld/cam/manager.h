#pragma once

// The field camera. wld::cam::Manager drives the field's 3D camera (gfx::Camera, through its controller) from
// a stack of camera states, each a wld::cam::MainCamera; the cam script functions read and write the current
// one. Both derive from gfx::cam::CameraState, which adds nothing to gfx::cam::Viewproj. The class names are
// the game's; member names are invented from what the script functions do with them.

#include <list>

#include "gfx/cam/viewproj.h"
#include "math/bezier.h"
#include "math/rounded_nonuniform_spline.h"
#include "gfx/camera.h"
#include "gfx/scene_obj.h"
#include "math/angle.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "util/handle.h"
#include "types.h"
#include "wld/cam/road_camera.h"
#include "wld/cam/target.h"
#include "wld/chr/handle.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

class CScriptArray;

namespace gfx {
namespace cam {

class CameraState : public Viewproj {
public:
    /** Moves the camera on by `step` frames; 0 only works the view out again. */
    virtual void update(f32 step) = 0;
    /**
     * Starts the parts named by the bits of `option` over (MainCamera::reset lists them; -1 for all). 0 starts
     * none over.
     */
    virtual void reset(s32 option) = 0;
};

}  // namespace cam
}  // namespace gfx

namespace wld {
namespace cam {

class RoadData;

/**
 * A horizontal or vertical shift of the view: the camera runs ahead to the side the player walks to, so that
 * more of the way is seen. The shift is a percentage of half the screen.
 */
class Shift {
public:
    /** A new state's shift: in use, still, with the state's limits (MainCamera's constructor). */
    Shift(bool inverted, f32 reserveCount, f32 maxSpeed, f32 maxAccel) {
        m_Inverted = inverted;
        m_Use = true;
        m_Max = maxSpeed;
        m_ReserveCount = reserveCount;
        m_Accel = maxAccel;
        m_Value = 0.0f;
        m_Speed = 0.0f;
        m_Rate = 0.0f;
        m_Count = 0.0f;
        m_Moving = 0.0f;
        m_PrevPos[0] = 0.0f;
        m_PrevPos[1] = 0.0f;
        m_Velocity._v = vsetq_lane_f32(0.0f, m_Velocity._v, 0);
        m_Velocity._v = vsetq_lane_f32(0.0f, m_Velocity._v, 1);
        m_AutoCentering = false;
    }
    /** Back to no shift. */
    virtual void reset();
    /**
     * Moves the shift by `step` frames towards the side `target` walks to, seen through `viewMtx`. It ends at
     * `maxSpeed` times `rate` to either side; `reset` lets it run back to none. Returns it divided by `rate`.
     */
    virtual f32 update(f32 maxSpeed, f32 rate, f32 step, Target* target, bool reset, const math::Mtx43* viewMtx);
    /** The current shift. */
    virtual f32 getValue();
    /** Does nothing. */
    virtual void calc();

    bool m_Inverted;   // 0x08: the shift follows the target's offset in depth, not the one to the side
    bool m_Use;        // 0x09: cleared, the shift stays none
    u8 pad_a[0xc - 0xa];
    f32 m_Value;       // 0x0c: the current shift
    f32 m_Speed;       // 0x10: the shift it moves to, its sign the side
    f32 m_Rate;        // 0x14: how much of the way there it goes in a frame, 0 to 1
    f32 m_Count;       // 0x18: how long the target has walked to one side
    f32 m_Moving;      // 0x1c: 1 while the shift moves
    f32 m_ReserveCount;  // 0x20: what m_Count must reach before the shift changes sides
    f32 m_Max;         // 0x24: the most it moves in a frame
    f32 m_Accel;       // 0x28: how much m_Rate grows in a frame
    f32 m_PrevPos[2];  // 0x2c: the target's last position on the ground (x, z)
    u8 pad_34[0x40 - 0x34];
    nn::util::Vector3f m_Velocity;  // 0x40: the smoothed move of the target on the ground (x, z)
    bool m_AutoCentering;  // 0x50: the shift goes back to the middle while the target walks the other axis
    u8 pad_51[0x54 - 0x51];
    // Used by PartyShift only: a factor that decays by m_DampRate a frame from m_DampStart.
    f32 m_Damp;       // 0x54
    f32 m_DampStart;  // 0x58
    f32 m_DampRate;   // 0x5c
};
static_assert(sizeof(Shift) == 0x60, "Shift layout");
static_assert(offsetof(Shift, m_Velocity) == 0x40, "Shift layout");
static_assert(offsetof(Shift, m_DampRate) == 0x5c, "Shift layout");

/** The shift that turns the view to where Flurrie blows while the partner uses her gust. */
class PartyShift : public Shift {
public:
    /** Not inverted, damped from 20 by 0.96 a frame. */
    PartyShift(f32 reserveCount, f32 maxSpeed, f32 maxAccel) : Shift(false, reserveCount, maxSpeed, maxAccel) {
        m_DampStart = 20.0f;
        m_DampRate = 0.96f;
        reset();
    }
    /** Back to no shift, and not paused. */
    void reset() override;
    /** Follows the partner's gust, and fades once it is over; the last value while paused. */
    f32 update(f32 maxSpeed, f32 rate, f32 step, Target* target, bool reset, const math::Mtx43* viewMtx) override;
    /** The shift, the other way round. */
    f32 getValue() override;
    /** Does nothing. */
    void calc() override;

    f32 m_LastValue;  // 0x60: what update returned last
    bool m_Paused;    // 0x64: cam::PausePartyShift
};
static_assert(offsetof(PartyShift, m_LastValue) == 0x60, "PartyShift layout");
static_assert(offsetof(PartyShift, m_Paused) == 0x64, "PartyShift layout");

/** The listener modes (Listener::m_Mode). */
enum ListenerMode {
    LISTENER_MODE_DEFAULT = 0,   // near Mario, or over the point the view looks at
    LISTENER_MODE_SCALE = 1,     // between the eye and the point looked at
    LISTENER_MODE_NEAR_XZ = 2,   // on the line of sight, nearest to a given point
    LISTENER_MODE_FIX_XYZ = 3,   // at a given point
    LISTENER_MODE_HOMING_Y = 4,  // at the point looked at, but at Mario's height
};

// An entry of Listener::m_History (16 bytes, copied whole): a position the view looked at.
using MainCameraHistoryEntry = nn::util::Vector3f;

/** Where a camera state puts the sound listener, the place in the world the player hears from. */
struct Listener {
    s32 m_Mode;      // LISTENER_MODE_*
    f32 m_Param[3];  // the point or rate the mode works with
    // Where the listener is.
    nn::util::Vector3f m_Pos;
    bool m_Disable;  // the listener stays where it is
    // The view has looked at the same point for the last frames (used by the default mode).
    bool m_Settled;  // 0x21
    bool m_AlwaysHomingPlayer;  // the default mode stays on Mario
    bool m_SmoothMove;          // a third of the way a frame, not at once
    u8 pad_24[0x28 - 0x24];
    // The last points the view looked at, the newest at the end.
    std::list<MainCameraHistoryEntry> m_History;  // 0x28

    /**
     * The default mode, disabled, with three zero points of history (m_AlwaysHomingPlayer is left as it is).
     */
    Listener() {
        m_Mode = LISTENER_MODE_DEFAULT;
        m_Param[0] = 0.0f;
        m_Param[1] = 0.0f;
        m_Param[2] = 0.0f;
        m_Pos._v = nn::util::neon::VectorSet(0.0f, 0.0f, 0.0f);
        m_Disable = true;
        m_Settled = false;
        m_SmoothMove = false;
        MainCameraHistoryEntry zero;
        nn::util::VectorZero(&zero);
        m_History.push_back(zero);
        m_History.push_back(zero);
        m_History.push_back(zero);
    }

    /** Moves the listener for a frame of the view `view`, as m_Mode says. */
    void update(const gfx::cam::View* view);
};
static_assert(sizeof(Listener) == 0x40, "Listener layout");
static_assert(offsetof(Listener, m_History) == 0x28, "Listener layout");

/**
 * A state of the field camera: a view with the settings that move it. It follows a target on the road of the
 * map or at a fixed distance, plays a camera animation, or stays as a script left it.
 */
class MainCamera : public gfx::cam::CameraState {
public:
    /** Deletes the road camera. */
    ~MainCamera() override;
    /** Works the view and the sound listener out for this frame. */
    void update(f32 step) override;
    /**
     * Starts parts of the state over: with bit 1 of `option` the horizontal shifts and the party's, with bit 2
     * the vertical shifts, with bit 3 the road camera. The sound listener follows again in any case.
     */
    virtual void reset(s32 option);
    /** Do nothing for a state. */
    virtual void beginAnim();
    virtual void endAnim();

    /** The defaults of a state, following the camera of `controller`. */
    explicit MainCamera(gfx::CameraController* controller);

    /** Takes every setting of `source` (called when a state is pushed). */
    void copyState(const MainCamera& source);

    char m_Name[0x80];
    bool m_UseRoad;  // the view follows m_Target
    bool m_UseAnim;  // the view plays the camera animation of m_AnimTarget
    u8 pad_29a[0x2a0 - 0x29a];
    // The point the road camera looks at when m_Target names nothing.
    StaticTarget m_StaticTarget;
    // The Y angle of the view (wld::base::Model::getCameraAngle returns it negated).
    f32 m_ViewAngleY;  // 0x2c0
    // The shift of the view towards where the player moves.
    bool m_DisableShiftX;
    u8 pad_2c5[0x2c8 - 0x2c5];
    // How far the horizontal shifts go, in percent of half the screen.
    f32 m_ShiftXRate;        // 0x2c8: m_ShiftTranslateX's (off a road)
    f32 m_ShiftXRateZScale;  // 0x2cc: 1; the camera itself does not read it
    f32 m_ShiftXViewRate;    // 0x2d0: m_ShiftX's
    f32 m_ShiftXReserveCount;
    f32 m_ShiftXMaxSpeed;
    f32 m_ShiftXMaxAccel;
    bool m_DisableShiftY;
    u8 pad_2e1[0x2e4 - 0x2e1];
    f32 m_ShiftYRate;        // m_ShiftTranslateY's
    f32 m_ShiftYRateZScale;  // scales the depth of the vertical shift on a road
    f32 m_ShiftYViewRate;  // 0x2ec: m_ShiftY's
    f32 m_ShiftYReserveCount;
    f32 m_ShiftYMaxSpeed;
    f32 m_ShiftYMaxAccel;
    u8 pad_2fc[0x300 - 0x2fc];
    Shift m_ShiftTranslateX;
    Shift m_ShiftTranslateY;
    // Two more shifts that update moves along. It does not use them for the view.
    Shift m_ShiftX;  // 0x3c0
    Shift m_ShiftY;  // 0x420
    // The shift towards the partner's gust.
    PartyShift m_PartyShift;  // 0x480
    // Where a camera animation is played from, in the animated model's frame: an offset and a
    // turn (degrees) about the model's facing (cleared by the constructor).
    nn::util::Vector3f m_AnimOffset;  // 0x4f0
    f32 m_AnimRotateY;               // 0x500
    u8 pad_504[0x508 - 0x504];
    // What the road camera looks at.
    TargetHandle m_Target;
    // What the camera animation follows, its frame and its name (Manager::playAnim).
    gfx::Handle<gfx::models::DefaultObj> m_AnimTarget;  // 0x528
    u32 m_AnimFrame;                // 0x548
    char m_AnimName[0x80];          // 0x54c
    // The next update starts the road camera over.
    bool m_ResetRoad;  // 0x5cc
    u8 pad_5cd[0x5d0 - 0x5cd];
    // The near plane for the background while on a road; only the bottom state's is used.
    f32 m_RoadProjectionNear;
    u8 pad_5d4[0x5d8 - 0x5d4];
    RoadCamera* m_Road;
    // Cleared, the state keeps the view it has: a state left in the middle of a change.
    bool m_Active;
    u8 pad_5e1[0x5e8 - 0x5e1];
    gfx::CameraController* m_Controller;  // 0x5e8
    Listener m_Listener;  // 0x5f0
};
static_assert(offsetof(MainCamera, m_AnimOffset) == 0x4f0, "MainCamera layout");
static_assert(offsetof(MainCamera, m_Target) == 0x508, "MainCamera layout");
static_assert(offsetof(MainCamera, m_Controller) == 0x5e8, "MainCamera layout");

/**
 * A cubic Hermite curve between two (value, slope) pairs, with the last value it gave. The slopes
 * are per unit of `span`, the length of the curve in the units its t runs over.
 */
struct HermiteSpan {
    nn::util::Float2 m_From;  // the value and slope at t = 0 (x and y)
    nn::util::Float2 m_To;    // the value and slope at t = 1
    nn::util::Float2 m_Out;   // the value and slope (per unit) at the last t
    /** Works m_Out out at `t` (0 to 1). */
    void eval(f32 t, f32 span) {
        f32 to = m_To.x;
        f32 slopeFrom = span * m_From.y;
        f32 slopeTo = span * m_To.y;
        f32 t2 = t * t;
        f32 t2x3 = t2 * 3.0f;
        f32 from = m_From.x;
        f32 t3 = t * t2;
        f32 t3x2 = t3 + t3;
        f32 t2x2 = t2 + t2;
        f32 diff = to - from;
        f32 h10 = t3 - t2x2;
        f32 h11 = t3 - t2;
        f32 h01 = t2x3 - t3x2;
        m_Out.x = h11 * slopeTo + ((t + h10) * slopeFrom + (from + diff * h01));
        f32 t2x6 = t2 * 6.0f;
        f32 dy = diff * (t * 6.0f - t2x6);
        f32 fromY = slopeFrom * (t2x3 + t * -4.0f + 1.0f);
        f32 toY = (t2x3 - (t + t)) * slopeTo;
        m_Out.y = (toY + (dy + fromY)) / span;
    }
    /** The point of the curve and its slope at `t`, for the curve that smooths the zoom's height. */
    // FAKE: a copy of eval with its statements in another order, as the game's two copies differ in it.
    void evalSmooth(f32 t, f32 span) {
        f32 t2 = t * t;
        f32 t3 = t * t2;
        f32 t2x3 = t2 * 3.0f;
        f32 t2x2 = t2 + t2;
        f32 diff = m_To.x - m_From.x;
        f32 slopeFrom = span * m_From.y;
        f32 slopeTo = span * m_To.y;
        f32 t3x2 = t3 + t3;
        f32 h10 = t3 - t2x2;
        f32 h11 = t3 - t2;
        f32 h01 = t2x3 - t3x2;
        m_Out.x = h11 * slopeTo + ((t + h10) * slopeFrom + (m_From.x + diff * h01));
        f32 t2x6 = t2 * 6.0f;
        f32 dy = diff * (t * 6.0f - t2x6);
        f32 fromY = slopeFrom * (t2x3 + t * -4.0f + 1.0f);
        f32 toY = (t2x3 - (t + t)) * slopeTo;
        m_Out.y = (toY + (dy + fromY)) / span;
    }
};
static_assert(sizeof(HermiteSpan) == 0x18, "HermiteSpan layout");

/**
 * The zoom of the field camera onto Mario. Manager::update runs it on the bottom state and hands its result to
 * that state's projection. The centre is Mario's head on the screen, and the strength depends on how tall he
 * stands on the screen: small in the distance, he is zoomed in on more. The strength is blended in by a phase
 * from 0 to 1 that the player's code moves (rolling, the paper plane and others). When a script names a
 * character with cam::SetCharacterBlendPhase, it also starts at full strength and fades as Mario walks off.
 */
class CharacterBlend {
public:
    /** Clears the phase and sets the follow parameters to their defaults. */
    CharacterBlend();
    /** Moves the zoom by `step` frames, with Mario as the camera state `camera` sees him. */
    void update(f32 step, MainCamera* camera);

    // The character the script named. The zoom goes to Mario all the same.
    chr::ChrHandle m_Chr;
    // The zoom it works out for the bottom state's projection: the centre on the screen, the
    // scale (1 for none) and the alpha (Manager::update hands them to Projection::setZoom).
    f32 m_ZoomCenterX;  // 0x20: Mario's head on the screen
    f32 m_ZoomCenterY;  // 0x24: the head's height on the screen, smoothed
    f32 m_ZoomScale;    // 0x28: m_ScaleMax
    f32 m_ZoomAlpha;    // 0x2c: the zoom of the height curve, times m_ScaleBlend
    // A second centre, scale and strength, set to (0, 0, 1, 0) every frame and not read here.
    f32 m_ZoomSpare[4];  // 0x30
    f32 m_ScaleMax;      // 0x40: 2.0
    // How far above Mario's head the smoothed height aims, and the smoothed value; a move of the
    // aimed height by less than half m_Dead is ignored.
    f32 m_HeadOffsetY;   // 0x44: -0.1
    f32 m_SmoothedY;     // 0x48: the output of m_Smooth
    f32 m_Dead;          // 0x4c: 0.1
    f32 m_SmoothTime;    // 0x50: frames since the aim moved
    f32 m_SmoothMs;      // 0x54: how long m_Smooth takes, in milliseconds: 500
    f32 m_ScaleBlend;    // 0x58: the phase (0 to 1) moves this from m_FollowValue to 1
    u8 pad_5c[0x60 - 0x5c];
    // Mario's position last frame and where he stood when the follow began (the y is cleared).
    nn::util::Vector3fType m_LastPos;   // 0x60
    nn::util::Vector3fType m_StartPos;  // 0x70
    f32 m_PhaseBase;  // 0x80: cleared by the constructor, not read
    // The blend phase: its value now and last frame, and its speed per frame.
    f32 m_Phase;      // 0x84
    f32 m_PrevPhase;  // 0x88
    f32 m_PhaseSpeed;  // 0x8c
    f32 m_PhaseAccel;  // 0x90: cleared by the constructor, not read
    // The phase moves by m_Step a frame towards m_Target and stops there.
    f32 m_Current;  // 0x94
    f32 m_Step;     // 0x98
    f32 m_Target;   // 0x9c
    // The step and target to move to next: the player's code puts them into the two above when
    // m_NextStep is not 0.
    f32 m_NextStep;    // 0xa0
    f32 m_NextTarget;  // 0xa4
    f32 m_FollowBase;  // 0xa8: cleared by the constructor, not read
    // The follow's value (1 falling to 0 over the follow), last frame's, and its speed.
    f32 m_FollowValue;  // 0xac
    f32 m_FollowPrev;   // 0xb0
    f32 m_FollowSpeed;  // 0xb4
    f32 m_FollowAccel;  // 0xb8: cleared by the constructor, not read
    // The follow starts when both are set (a new character was named: m_Changed).
    bool m_FollowEnabled;  // 0xbc
    bool reserved_bd;      // set by the constructor, not read
    bool m_Changed;        // 0xbe
    bool reserved_bf;      // set by the constructor, not read
    // Values of m_FollowMode: what the value moves with.
    enum {
        FOLLOW_TIME = 0,
        FOLLOW_WALKED = 1,    // the distance Mario moved in the frame
        FOLLOW_FARTHEST = 2,  // the farthest he has been from m_StartPos
    };
    // The follow is running.
    bool m_Following;       // 0xc0
    u8 pad_c1[0xc4 - 0xc1];
    f32 m_Rate;             // 0xc4: set to 1 every frame
    s32 m_FollowMode;       // 0xc8: always FOLLOW_FARTHEST
    f32 m_FollowTime;       // 0xcc: frames
    f32 m_FollowMs;         // 0xd0: mode 0's length in milliseconds: 5000
    f32 m_FollowWalked;     // 0xd4: mode 1's distance
    f32 m_FollowDistance;   // 0xd8: mode 1's length: 100
    f32 m_FollowFarthest;   // 0xdc: mode 2's distance
    f32 m_FollowReach;      // 0xe0: mode 2's length: 40
    // After the follow, the value fades out: it holds for m_FadeHoldMs, then eases to 0 over
    // m_FadeMs.
    bool m_FadeOut;         // 0xe4: true
    u8 pad_e5[0xe8 - 0xe5];
    f32 m_FadeTime;         // 0xe8
    f32 m_FadeHoldMs;       // 0xec: 10000
    f32 m_FadeMs;           // 0xf0: 3000
    nn::util::Float2 m_Spare[3];  // 0xf4: not read
    // The follow's value from 1 to 0 over its length, and the aimed height's move.
    HermiteSpan m_Follow;   // 0x10c
    HermiteSpan m_Smooth;   // 0x124
    f32 m_HalfHeight;       // 0x13c: half Mario's height on the screen
    f32 m_HeightZoom;       // 0x140: the zoom the height curve gives
    u8 pad_144[0x150 - 0x144];
    /**
     * The curve from the height on the screen to the zoom: (height, zoom, slope angle in
     * degrees) at three points kept at least 0.01 apart in height.
     */
    nn::util::Vector4fType m_Points[3];  // 0x150
};
static_assert(offsetof(CharacterBlend, m_Follow) == 0x10c && offsetof(CharacterBlend, m_Points) == 0x150 &&
                  sizeof(CharacterBlend) == 0x180,
              "CharacterBlend layout");

/**
 * How a change between two states moves: a move type and its power, an easing curve, a script array of easing
 * curves or a spline.
 */
class ChangeMove {
public:
    enum Kind {
        KIND_NONE = 0,
        KIND_MOVE_TYPE = 1,
        KIND_EASING = 2,
        KIND_EASING_ARRAY = 3,
        KIND_SPLINE = 4,
    };

    ChangeMove() : m_Kind(KIND_NONE) {}
    ~ChangeMove() { clear(); }

    /** Lets go of what it holds. */
    void destroy() {
        switch (m_Kind) {
        case KIND_EASING_ARRAY:
            m_EasingArray->Release();
            break;
        case KIND_SPLINE:
            m_Spline.~RoundedNonuniformSpline();
            break;
        case KIND_EASING:
            m_Easing.~EasingParam();
            break;
        }
    }
    void clear() {
        destroy();
        m_Kind = KIND_NONE;
    }
    /** The move, over what it held (construct expects it destroyed). */
    void construct(u32 moveType, f32 pow) {
        m_Kind = KIND_MOVE_TYPE;
        m_MoveType = moveType;
        m_Pow = pow;
    }
    void construct(math::RoundedNonuniformSpline& rns) {
        m_Kind = KIND_SPLINE;
        new (&m_Spline) math::RoundedNonuniformSpline(rns);
    }
    void construct(CScriptArray& easing) {
        m_Kind = KIND_EASING_ARRAY;
        m_EasingArray = &easing;
        easing.AddRef();
    }
    void construct(math::bezier::EasingParam& easing) {
        m_Kind = KIND_EASING;
        new (&m_Easing) math::bezier::EasingParam(easing);
    }
    template <class... Args>
    void set(Args&... args) {
        destroy();
        construct(args...);
    }

    s32 m_Kind;
    union {
        struct {
            u32 m_MoveType;
            f32 m_Pow;
        };
        math::bezier::EasingParam m_Easing;
        CScriptArray* m_EasingArray;
        math::RoundedNonuniformSpline m_Spline;
    };
};
static_assert(sizeof(ChangeMove) == 0x40, "ChangeMove layout");

/**
 * The field camera: a stack of up to 16 camera states. Scripts change the state on top; a push or a pop moves
 * the camera smoothly from the old state to the new one.
 */
class Manager : public gfx::cam::CameraState {
public:
    /** The field camera of the controller `controller` (wld::Manager::startGame). */
    explicit Manager(gfx::CameraController* controller);
    /** Deletes the states. */
    ~Manager() override;
    /** Moves the camera by the current state and the change in progress, and the sound listener with it. */
    void update(f32 step) override;
    /** Starts parts of the current state over (MainCamera::reset). */
    virtual void reset(s32 option);
    /**
     * Plays the camera animation `name` (null: the first one) in the animation channel `frame` of the model
     * `target`. The camera goes there from the bottom state in `frames` milliseconds.
     */
    virtual void playAnim(util::HandlePtr* target, u32 frame, const char* name, f32 frames);
    /** Ends a camera animation: back to the bottom state at once, if the model it plays on still exists. */
    virtual void checkAnim();
    /** Does nothing. */
    virtual void updateAnim();

    /** The state on top, which scripts change. */
    MainCamera* current() const { return m_States[m_Level]; }
    /** True while the camera changes from the previous state to the current one. */
    bool isChanging() const { return m_ChangeCount < m_ChangeFrames; }

    /**
     * Pushes a copy of the current state and changes to it over `frames` frames, the move given
     * as a type and power (math::MOVE_TYPE_*), a spline or easing curves. The forms with two moves
     * give the rotation its own. The curve forms do not read `pow`.
     */
    void pushState(f32 frames, f32 pow, u32 moveType);
    void pushState(f32 frames, f32 pow, u32 moveType, u32 moveTypeRot);
    void pushState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns);
    void pushState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot);
    void pushState(f32 frames, f32 pow, CScriptArray& easing);
    void pushState(f32 frames, f32 pow, CScriptArray& easing, CScriptArray& easingRot);
    void pushState(f32 frames, f32 pow, math::bezier::EasingParam& easing);
    void pushState(f32 frames, f32 pow, math::bezier::EasingParam& easing, math::bezier::EasingParam& easingRot);
    /** Pops the current state and changes back to the one below. */
    // FAKE: noinline: the game calls these functions, where the compiler would copy them into the callers.
    __attribute__((noinline)) void popState(f32 frames, f32 pow, u32 moveType);
    __attribute__((noinline)) void popState(f32 frames, f32 pow, u32 moveType, u32 moveTypeRot);
    __attribute__((noinline)) void popState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns);
    __attribute__((noinline)) void popState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot);
    __attribute__((noinline)) void popState(f32 frames, f32 pow, CScriptArray& easing);
    __attribute__((noinline)) void popState(f32 frames, f32 pow, CScriptArray& easing, CScriptArray& easingRot);
    __attribute__((noinline)) void popState(f32 frames, f32 pow, math::bezier::EasingParam& easing);
    __attribute__((noinline)) void popState(f32 frames, f32 pow, math::bezier::EasingParam& easing, math::bezier::EasingParam& easingRot);
    /** The body of popState and of the second half of periodState. */
    template <class... Args>
    void popTo(f32 frames, Args&&... args) {
        if (m_Level == 0) {
            return;
        }
        bool wasChanging = isChanging();
        m_PrevLevel = m_Level;
        m_Level--;
        m_ChangeFrames = frames;
        setChangeMove(frames, static_cast<Args&&>(args)...);
        m_ChangeCount = 0.0f;
        current()->m_Active = true;
        endChange(wasChanging, frames);
    }
    /**
     * Pushes a copy of the current state at once and changes back from it over `frames` frames: the camera
     * eases from what it shows now to where the state below goes meanwhile.
     */
    void periodState(f32 frames, f32 pow, u32 moveType);
    void periodState(f32 frames, f32 pow, u32 moveType, u32 moveTypeRot);
    void periodState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns);
    void periodState(f32 frames, f32 pow, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot);
    void periodState(f32 frames, f32 pow, CScriptArray& easing);
    void periodState(f32 frames, f32 pow, CScriptArray& easing, CScriptArray& easingRot);
    void periodState(f32 frames, f32 pow, math::bezier::EasingParam& easing);
    void periodState(f32 frames, f32 pow, math::bezier::EasingParam& easing, math::bezier::EasingParam& easingRot);
    /**
     * After a change has started: a change still running before it leaves the previous state as
     * it was shown, and a change of no frames happens at once.
     */
    void endChange(bool wasChanging, f32 frames) {
        if (wasChanging) {
            m_States[m_PrevLevel]->m_Active = false;
            m_States[m_PrevLevel]->copyTo(m_Camera);
            m_States[m_PrevLevel]->m_Listener.m_Pos = m_ListenerPos;
        }
        if (frames == 0.0f) {
            m_ChangeAtOnce = true;
        }
    }
    /**
     * The move of the change about to start, over `frames` frames: none when it has no frames. The forms with
     * two curves give the rotation its own.
     */
    void setChangeMove(f32 frames, f32 pow, u32 moveType);
    void setChangeMove(f32 frames, math::RoundedNonuniformSpline& rns);
    void setChangeMove(f32 frames, CScriptArray& easing);
    void setChangeMove(f32 frames, math::bezier::EasingParam& easing);
    void setChangeMove(f32 frames, f32 pow, u32 moveType, u32 moveTypeRot);
    void setChangeMove(f32 frames, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot);
    void setChangeMove(f32 frames, CScriptArray& easing, CScriptArray& easingRot);
    void setChangeMove(f32 frames, math::bezier::EasingParam& easing, math::bezier::EasingParam& easingRot);
    /** Drops the states above `level` and changes back to it over `frames` frames. */
    // FAKE: noinline on the forms with two moves: the game calls them, where the compiler would copy them.
    void revertState(s32 level, f32 frames, f32 pow, u32 moveType);
    __attribute__((noinline)) void revertState(s32 level, f32 frames, f32 pow, u32 moveType, u32 moveTypeRot);
    void revertState(s32 level, f32 frames, f32 pow, math::RoundedNonuniformSpline& rns);
    __attribute__((noinline)) void revertState(s32 level, f32 frames, f32 pow, math::RoundedNonuniformSpline& rns, math::RoundedNonuniformSpline& rnsRot);
    void revertState(s32 level, f32 frames, f32 pow, CScriptArray& easing);
    __attribute__((noinline)) void revertState(s32 level, f32 frames, f32 pow, CScriptArray& easing, CScriptArray& easingRot);
    void revertState(s32 level, f32 frames, f32 pow, math::bezier::EasingParam& easing);
    __attribute__((noinline)) void revertState(s32 level, f32 frames, f32 pow, math::bezier::EasingParam& easing, math::bezier::EasingParam& easingRot);

    gfx::CameraController* m_Controller;
    gfx::Camera* m_Camera;
    CharacterBlend* m_CharacterBlend;
    // The road of the current map, null when it has none.
    RoadData* m_RoadData;  // 0x230
    MainCamera** m_States;
    s32 m_StateCapacity;
    // The length of the change between two states, in frames, and how far it is.
    f32 m_ChangeFrames;
    // The move of the change, and the rotation's own when m_UseMoveRot is set.
    ChangeMove m_Move;     // 0x248
    ChangeMove m_MoveRot;  // 0x288
    bool m_UseMoveRot;     // 0x2c8
    u8 pad_2c9[0x2cc - 0x2c9];
    f32 m_ChangeCount;
    s32 m_PrevLevel;
    // The current state's index in m_States.
    s32 m_Level;
    u8 pad_2d8[0x2e0 - 0x2d8];
    nn::util::Vector3f m_ListenerPos;  // where the sound listener is, blended during a change
    bool m_ChangeAtOnce;               // the camera jumped in this frame: a change of no frames
    bool m_ForceUpdatePera;            // the characters turn to the camera at once in this frame
    u8 pad_2f2[0x2f8 - 0x2f2];
    // A handle the constructor leaves empty (no reader found yet).
    util::HandleBase m_Handle;  // 0x2f8
    u8 pad_318[0x320 - 0x318];
};
static_assert(sizeof(Manager) == 0x320, "Manager layout");
static_assert(offsetof(Manager, m_RoadData) == 0x230, "Manager layout");
static_assert(offsetof(Manager, m_Handle) == 0x2f8, "Manager layout");

/** The direction to the right of the field camera, on the ground (src/script/cam.cpp). */
math::Vec3 GetDirRight();

/** The field's 3D camera. */
inline gfx::Camera* GetCamera() {
    return ::g_Wld->m_GfxObj->getCamera3d();
}

/** Its manager (set once the field has started). */
inline Manager* GetManager() {
    return static_cast<Manager*>(GetCamera()->m_Controller->m_State);
}

}  // namespace cam

namespace base {

/** The heading of the camera that sees the model, in degrees. */
inline f32 Model::getCamAngle() const {
    if (m_CamManager != nullptr) {
        return -m_CamManager->current()->m_ViewAngleY;
    }
    const gfx::cam::View* view = m_Scene->m_Camera->m_View;
    return math::AngleABf(view->m_Eye.GetX(), view->m_Eye.GetZ(), view->m_At.GetX(), view->m_At.GetZ());
}

}  // namespace base
}  // namespace wld
