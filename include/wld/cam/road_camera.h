#pragma once

// The camera that follows the road of a map (wld::cam::RoadCamera; the GameCube game's cam_road.c with a
// stack of blends added). Each frame it finds the curve of the road under the target, works out where the
// camera sits on that curve (RoadCamState), and blends from the curve it was on. A blend is a layer
// (RoadPlay): up to 16 run at once, each following the target on its own curve.

#include "math/vector.h"
#include "types.h"
#include "wld/cam/road_data.h"

namespace wld {
namespace cam {

/**
 * What the road camera works out on one curve for one frame (the GameCube game's CamRoadState).
 * The eye sits m_Distance away from the pivot, along m_Dir, raised by
 * m_Angle degrees; the look-at is the pivot turned by m_Rot degrees about the side axis.
 */
struct RoadCamState {
    /** The target and the floor probe it was worked out from. */
    f32 m_Target[3] = {};  // 0x00
    f32 m_Probe[3] = {};   // 0x0c
    // Both set once a curve was found.
    bool m_On = false;         // 0x18
    bool m_OnCurve = false;    // 0x19
    // A search from a play model found no floor above it, so the layer kept its curve.
    bool m_KeptCurve = false;  // 0x1a
    // m_Pos is the pivot of the last frame: cleared, the pivot starts anew on the curve.
    bool m_Valid = false;      // 0x1b
    // The limits of the curve the pivot is held at (ROAD_LIMIT_*).
    u32 m_LimitFlags = 0;  // 0x1c
    const CRCurve* m_Curve = nullptr;            // 0x20
    // The play model under the probe, if any. A new state leaves it unset.
    const RoadPlayModel* m_PlayModel;  // 0x28
    // The floor height under the probe (the curve's shapes).
    f32 m_FloorY = 0.0f;  // 0x30
    /** The pivot (the point the camera turns about). */
    f32 m_Pos[3] = {};  // 0x34
    /** The direction from the pivot to the eye, on the ground (x, z). */
    f32 m_Dir[2] = {};     // 0x40
    f32 m_Distance = 0.0f;   // 0x48
    f32 m_Angle = 0.0f;      // 0x4c: elevation, degrees
    f32 m_Rot = 0.0f;        // 0x50: look-at turn, degrees
    f32 m_Segment = 0.0f;    // 0x54: the curve segment the pivot is on
    f32 m_Shift = 0.0f;      // 0x58: the sideways shift it was worked out with
    f32 m_ShiftXRate = 0.0f; // 0x5c: the curve's
    // How far the pivot rose (or fell) when the blend to this state started.
    f32 m_StepY = 0.0f;      // 0x60
};
static_assert(sizeof(RoadCamState) == 0x68, "RoadCamState");

/** Why a blend started (RoadPlay::m_Flags; the bits of the GameCube game's compareCamRoad). */
enum RoadBlendFlag {
    ROAD_BLEND_CURVE = 0x1,       // another curve
    ROAD_BLEND_ON_CURVE = 0x2,    // back onto a curve
    ROAD_BLEND_LIMIT = 0x4,       // off a limit of the curve
    ROAD_BLEND_SEGMENT = 0x8,     // more than a segment away
    ROAD_BLEND_MOVE_XZ = 0x10,    // the pivot moved 0.8 or more on the ground
    ROAD_BLEND_MOVE_Y = 0x20,     // the pivot moved 0.25 or more up or down
    ROAD_BLEND_MOVE = 0x40,       // none of the others
    ROAD_BLEND_NEAR_END = 0x80,   // near the end of the curve
    // Left a play model that holds the blend: it runs as the target walks away.
    ROAD_BLEND_PLAY_MODEL = 0x100,
};

/**
 * A layer of the road camera: the state it goes to, the state it shows, and its blend from the
 * layer above it (the older one).
 */
class RoadPlay {
public:
    /** A layer that is off. */
    RoadPlay() { clear(); }
    /** Turns the layer off, with no blend (what RoadCamera::reset does to the bottom layer). */
    void clear() {
        m_Current.m_On = false;
        m_Target.m_On = false;
        m_Blending = false;
        m_BlendPos = false;
        m_Flags = 0;
        m_FinishBlend = false;
        m_BlendT = 0.0f;
        m_BlendSpeed = 0.0f;
        m_MoveFactor = 0.0f;
        m_MoveFactorLast = 0.0f;
        m_LastTarget = math::Vec3(0.0f, 0.0f, 0.0f);
        m_EndLimitRate = 1.0f;
        m_SideLimitRate = 1.0f;
        reserved_120 = 0;
        m_From = nullptr;
    }

    // The state on the layer's curve this frame (what the script functions call "comp end").
    RoadCamState m_Target;   // 0x00
    // What the layer shows: m_Target, or the blend from the older layer towards it.
    RoadCamState m_Current;  // 0x68
    // A blend runs (what the script functions call "comp").
    bool m_Blending;         // 0xd0
    // The pivot blends too (else it is taken from m_Target).
    bool m_BlendPos;         // 0xd1
    // Ends the blend at once (cam::SetIgnoreCompOnce).
    bool m_FinishBlend;      // 0xd2
    u8 pad_d3;
    f32 m_BlendT;            // 0xd4: 0 to 1
    f32 m_BlendSpeed;        // 0xd8: per frame
    // For ROAD_BLEND_PLAY_MODEL: how far the target moved last frame, times 2.3 (at most 1).
    f32 m_MoveFactor;        // 0xdc
    f32 m_MoveFactorLast;    // 0xe0
    math::Vec3 m_LastTarget;   // 0xf0
    // For ROAD_BLEND_PLAY_MODEL: where the target was when the blend started, and the farthest
    // it has been from there since.
    math::Vec3 m_BlendStart;   // 0x100
    f32 m_BlendDistance;       // 0x110
    u32 m_Flags;             // 0x114: RoadBlendFlag
    // Two rates, for the ends of the curve and for its sides: 0 when the pivot comes free of that
    // limit, then back to 1 (RoadCamera::m_StepLimits). Nothing reads them for the view.
    f32 m_EndLimitRate;      // 0x118
    f32 m_SideLimitRate;     // 0x11c
    u64 reserved_120;              // 0x120
    // The layer this one blends from.
    RoadPlay* m_From;        // 0x128
};
static_assert(sizeof(RoadPlay) == 0x130, "RoadPlay");

/** The view RoadCamera::calc gives. */
struct RoadView {
    f32 m_FovY;    // degrees, from the road file
    f32 m_Near;
    f32 m_Far;     // 1000
    f32 m_Eye[3];
    f32 m_At[3];
};

/**
 * Tuning that every road camera shares; RoadCamera::reset rewrites it. [2] and [3] are the steps of
 * RoadPlay::m_EndLimitRate and m_SideLimitRate; [0] and [1] are not read.
 */
extern f32 g_RoadStepLimits[4];
/** The blend length weights: heading arc, elevation arc, look-at turn arc, distance, pivot move. */
extern f32 g_RoadBlendWeights[5];
/** The play models RoadPlayModelControl hides (128 bits). */
extern u32 g_HiddenPlayModels[4];
// The radius of the extra floor probes around the target; 0 tests the target alone.
extern f32 g_RoadProbeRadius;

/** A state's road camera. */
class RoadCamera {
public:
    /** The layers and the tuning. */
    RoadCamera();
    /** Takes the layers and the tuning of `source`, keeping its own m_Play. */
    void copyState(const RoadCamera& source);
    /**
     * The road camera of a frame (the GameCube game's camRoadMain): finds the state on the curve under `probe`,
     * starts a blend when it jumps, moves the blends by `step` frames, and writes the view of the bottom
     * layer into `out`. `aspect` and `shift` give the sideways shift (a percentage of the visible
     * half-width); `search` lets the bottom layer look for another curve.
     */
    void calc(const math::Vec3* target, const math::Vec3* probe, f32 aspect, f32 near, f32 shift, f32 step,
              RoadView* out, bool search);
    /** Forgets the layers and finds the current curve again by name (camRoadReset). */
    void reset();

    RoadData* m_Data;    // 0x00
    // The bottom layer (m_Layers[0]), which gives the view.
    RoadPlay* m_Play;    // 0x08
    RoadPlay m_Layers[16];  // 0x10
    // The topmost layer still blending.
    s32 m_Top;           // 0x1310
    // The next frame takes the new state with no blend (a reset, a new room).
    bool m_Snap;         // 0x1314
    // The next frame searches the curves from the play model under the probe.
    bool m_SearchFromPlayModel;  // 0x1315
    // cam::RoadReset's request for that; reset moves it to m_SearchFromPlayModel.
    bool m_RecoverPlaySearch;    // 0x1316
    u8 pad_1317;
    f32* m_StepLimits;    // 0x1318: g_RoadStepLimits
    f32* m_BlendWeights;  // 0x1320: g_RoadBlendWeights
    // The target and probe of the last frame that found no curve.
    math::Vec3 m_NoCurveTarget;  // 0x1330
    math::Vec3 m_NoCurveProbe;   // 0x1340
    // This frame's target and probe.
    math::Vec3 m_TargetPos;      // 0x1350
    math::Vec3 m_ProbePos;       // 0x1360
    s32 m_SearchIndex;           // 0x1370: -1 (set when a road starts, not by the constructor)
    // Cleared by reset; not read by the road camera.
    u32 m_SearchState;  // 0x1374
    u32* m_HiddenPlayModels;     // 0x1378: g_HiddenPlayModels
};
static_assert(sizeof(RoadCamera) == 0x1380, "RoadCamera");

}  // namespace cam
}  // namespace wld
