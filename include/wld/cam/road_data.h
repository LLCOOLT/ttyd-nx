#pragma once

// The road the field camera follows (wld::cam::RoadData and its curves, wld::cam::CRCurve; the class names
// are the game's). It comes with the map from a .cam file; scripts switch its curves on and off by name.

#include <functional>

#include "math/vector.h"
#include "types.h"

namespace wld {
namespace cam {

/** The limits that hold a point on a curve (RoadHit::m_LimitFlags, RoadCamState::m_LimitFlags). */
const u32 ROAD_LIMIT_END = 1 << 0;   // an end of the usable stretch (m_PointA, m_PointB)
const u32 ROAD_LIMIT_SIDE = 1 << 1;  // the greatest distance to one side (m_LimitA, m_LimitB)

/** One curve of the road (a "curve" record of the .cam file, CamCrv_*). */
struct CRCurve {
    char m_Name[0x40];
    // The pivot height: the target's (+ m_Height with m_RaiseTarget), or with m_FixedHeight
    // m_Height itself (+ the floor under the probe with m_FloorHeight).
    bool m_FixedHeight;    // 0x40
    bool m_FloorHeight;    // 0x41
    // The camera faces along world +x instead of the curve's normal.
    bool m_FixedDirection; // 0x42
    bool m_RaiseTarget;    // 0x43
    f32 m_Height;          // 0x44
    // Scales the speed of a blend into this curve (0: 1).
    f32 m_BlendSpeed;      // 0x48
    // Set while the camera ignores the curve (the script functions gmap::RoadCurveOff and RoadCurveOn).
    bool m_IsOff;  // 0x4c
    u8 pad_4d[0x50 - 0x4d];
    // The heading of the camera, degrees, against the curve's normal; m_HeadingOffset is taken
    // off it (gmap::RoadCurveSetOffsetRotY_Deg sets this one).
    f32 m_OffsetRotateY;  // 0x50
    // The points whose parameter starts and ends the usable stretch of the curve.
    s32 m_PointA;  // 0x54
    s32 m_PointB;  // 0x58
    // How far the pivot may leave the curve to either side (with m_UseSideLimits).
    f32 m_LimitA;  // 0x5c
    f32 m_LimitB;  // 0x60
    u8 pad_64[0x6c - 0x64];
    // The distance, elevation and look-at turn, each with an animation curve that replaces it
    // (RoadData::m_AnimCurves, sampled at the pivot's parameter) when its flag is set.
    f32 m_Distance;      // 0x6c
    s32 m_DistanceAnim;  // 0x70
    s32 m_UseDistanceAnim;
    f32 m_Angle;         // 0x78
    s32 m_AngleAnim;
    s32 m_UseAngleAnim;
    f32 m_Rot;           // 0x84
    s32 m_RotAnim;
    s32 m_UseRotAnim;
    // How far the sideways shift may move the view on this curve (MainCamera's shift X).
    f32 m_ShiftXRate;    // 0x90
    u8 pad_94;
    bool m_UseSideLimits;  // 0x95
    bool m_UseCeiling;     // 0x96
    bool m_UseFloor;       // 0x97
    /** Its box; a curve without shapes counts as a floor at the box's bottom. */
    f32 m_BoxMin[3];  // 0x98
    f32 m_BoxMax[3];  // 0xa4
    // Its points (then as many directions) in RoadData::m_CurvePoints, its floor shapes in
    // m_Groups and its clamp outlines in m_Areas.
    s32 m_PointOffset;  // 0xb0
    s32 m_PointCount;   // 0xb4
    s32 m_ShapeOffset;  // 0xb8
    s32 m_ShapeCount;   // 0xbc
    s32 m_AreaOffset;   // 0xc0
    s32 m_AreaCount;    // 0xc4
    u8 pad_c8[0xcc - 0xc8];
    f32 m_HeadingOffset;  // 0xcc: degrees
    s32 m_HeadingAnim;
    s32 m_UseHeadingAnim;
    s32 m_LimitAAnim;     // 0xd8
    s32 m_UseLimitAAnim;
    s32 m_LimitBAnim;     // 0xe0
    s32 m_UseLimitBAnim;
    // The pivot height is kept under m_Ceiling and over m_Floor when their flags are set.
    f32 m_Ceiling;  // 0xe8
    f32 m_Floor;    // 0xec
    u8 pad_f0[0x10c - 0xf0];
};
static_assert(sizeof(CRCurve) == 0x10c, "CRCurve");

/**
 * An animation curve of the road (the file's "animCurve"): a type "d..." gives m_Count
 * values, linear between them; "s..." m_Count value and step pairs, linear to the next value
 * where the step is 0 and held where it is not. Sampled over m_Min to m_Max.
 */
struct RoadParam {
    const char* m_Type;  // 0x00
    s32 m_Count;         // 0x08
    f32 m_Min;           // 0x0c
    f32 m_Max;           // 0x10
    u8 pad_14[0x18 - 0x14];
    const f32* m_Values;  // 0x18
};
static_assert(sizeof(RoadParam) == 0x20, "RoadParam layout");
static_assert(offsetof(RoadParam, m_Values) == 0x18, "RoadParam layout");

/** The file's "camera" record: the field of view (degrees), near and far. */
struct RoadProjection {
    f32 m_FovY;
    f32 m_Near;
    f32 m_Far;
};

/**
 * A play model (a "playShape" record of the file, PlyMdl_*): a volume of triangle strips the
 * player walks through. It is there to change curves smoothly: while the target is over one the
 * camera keeps its curve, and leaving one with m_HoldBlend makes the blend to the next curve run
 * only as far as the target walks. Scripts hide and show them (g_HiddenPlayModels).
 */
struct RoadPlayModel {
    char m_Name[0x58];
    // Its triangle strips: the first vertex, and the first strip and the strip count
    // (RoadData::m_Strips).
    s32 m_VertexBase;  // 0x58
    u8 pad_5c[0x60 - 0x5c];
    s32 m_StripStart;  // 0x60
    s32 m_StripCount;  // 0x64
    bool m_HoldBlend;  // 0x68
    u8 pad_69[0x70 - 0x69];
};
static_assert(sizeof(RoadPlayModel) == 0x70, "RoadPlayModel layout");
static_assert(offsetof(RoadPlayModel, m_HoldBlend) == 0x68, "RoadPlayModel layout");

/** A strip of a play model or a group: its first index and its index count. */
struct RoadStrip {
    s32 m_Start;
    s32 m_Count;
};

/**
 * A point of a curve, a clamp outline or a floor shape. The first half of a curve's points are its positions;
 * the second half, as many, are its directions on the ground (x, z) with the curve's parameter at that point
 * in y.
 */
struct RoadVertex {
    f32 x;
    f32 y;
    f32 z;
};

/**
 * A floor shape of a curve (CamCol_*) or a clamp outline (CamClp_*). A shape's strips are in
 * RoadData::m_Strips over m_Vertices. An outline's points are in m_CurvePoints instead:
 * m_StripStart is the first one, m_StripCount their number.
 */
struct RoadGroup {
    u8 pad_0[0x58];
    s32 m_VertexBase;  // 0x58
    u8 pad_5c[0x60 - 0x5c];
    s32 m_StripStart;  // 0x60
    s32 m_StripCount;  // 0x64
};
static_assert(sizeof(RoadGroup) == 0x68, "RoadGroup layout");
static_assert(offsetof(RoadGroup, m_StripCount) == 0x64, "RoadGroup layout");

/** Where a point meets a curve (the GameCube game's CamRoadHit). */
struct RoadHit {
    // The curve's parameter at the projected point (0 at one end, 1 at the other).
    f32 m_T;          // 0x00
    f32 pad_4;
    // The height of the probe (-1e6 before a hit).
    f32 m_Y;          // 0x08
    /** The projected point on the ground (x, z) and the curve's normal there. */
    f32 m_Pos[2];     // 0x0c
    f32 m_Normal[2];  // 0x14
    s32 m_Segment;    // 0x1c
    // The limits that held the point (ROAD_LIMIT_*).
    u32 m_LimitFlags; // 0x20
};
static_assert(sizeof(RoadHit) == 0x24, "RoadHit");

/** The road of a map: its curves, their floor shapes and outlines, and the play models. */
class RoadData {
public:
    /**
     * Calls `func` on the curves called `name` (whose names start with `name` with `startWith`) with false;
     * with `exclusive` also on every other curve, with true. Without either flag it stops at the first match.
     * True when a curve matched.
     */
    bool forEachCurve(const char* name, const std::function<void(CRCurve*, bool)>& func, bool startWith,
                      bool exclusive) const;
    /**
     * The same over the play models, by index. The name test is inverted: the models whose names differ count
     * as the matches (docs/KNOWN_GAME_BUGS.md).
     */
    bool forEachPlayModel(const char* name, const std::function<void(int, bool)>& func, bool startWith,
                          bool exclusive) const;

    /** Switches the matching curves off (and with `exclusive`, the others on). */
    void CurveOff(const char* name, bool startWith, bool exclusive);
    /** Switches the matching curves on (and with `exclusive`, the others off). */
    void CurveOn(const char* name, bool startWith, bool exclusive);
    /** Sets the Y rotation offset of the matching curves. */
    void CurveSetOffsetRotateY(const char* name, f32 deg, bool startWith);

    /** The projection of `pos` on `curve`, kept inside the curve's clamp outline; false when there is none. */
    bool hitCurve(const CRCurve* curve, const math::Vec3* pos, RoadHit* hit) const;
    /**
     * The projection of `pos` on a curve (`mode` 0) or on a clamp outline (mode 1); false when it lies beside
     * every segment.
     */
    bool collisionCurve(s32 mode, const void* curve, const math::Vec3* pos, RoadHit* out) const;

    u8 pad_0[0xc4];
    s32 m_CurveGroupCount;  // 0xc4: none means the state has no road
    s32 m_CurveCount;  // 0xc8
    u8 pad_cc[0xe0 - 0xcc];
    s32 m_AreaCount;  // 0xe0
    u8 pad_e4[0xe8 - 0xe4];
    s32 m_PlayModelCount;  // 0xe8
    u8 pad_ec[0xf0 - 0xec];
    const RoadProjection* m_Projection;  // 0xf0
    CRCurve* m_Curves;  // 0xf8
    // The geometry: the floor shapes, the strips, the curve points, the vertices and the strip
    // indices.
    const RoadGroup* m_Groups;   // 0x100
    const RoadStrip* m_Strips;   // 0x108
    const RoadVertex* m_CurvePoints;  // 0x110
    const RoadVertex* m_Vertices;     // 0x118
    const s32* m_Indices;        // 0x120
    // The clamp outlines and the animation curves.
    const RoadGroup* m_Areas;       // 0x128
    const RoadParam* m_AnimCurves;  // 0x130
    RoadPlayModel* m_PlayModels;  // 0x138
};
static_assert(sizeof(RoadData) == 0x140, "RoadData layout");
static_assert(offsetof(RoadData, m_Strips) == 0x108, "RoadData layout");
static_assert(offsetof(RoadData, m_PlayModels) == 0x138, "RoadData layout");

}  // namespace cam
}  // namespace wld
