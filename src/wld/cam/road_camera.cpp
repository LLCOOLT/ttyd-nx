// wld::cam::RoadCamera: the camera that follows the road of a map (the GameCube game's
// cam_road.c), and the road geometry tests of wld::cam::RoadData.
//
// A frame (RoadCamera::calc):
//  1. find the curve under the floor probe (calcCamRoad): the switched-on curve whose floor
//     shapes have the highest triangle under the probe wins; the bottom layer keeps its curve
//     unless it may search;
//  2. project the target onto that curve (RoadData::hitCurve), clamp it into the curve's
//     outline, and work out the pivot height, the heading, the distance, the elevation and the
//     look-at turn from the curve's record (or its animation curves);
//  3. compare the new state with the bottom layer's: a jump (another curve, back onto a curve,
//     far along the curve, a stair step) pushes a new blend layer, timed from how far the view
//     would swing;
//  4. move every layer's blend (cosine ease) from the layer above it, the older layers still
//     following the target on their own curves;
//  5. build the eye and look-at from the bottom layer.

#include "wld/cam/road_camera.h"

#include <math.h>
#include <string.h>

#include "math/math.h"
#include "wld/cam/road_data.h"

namespace wld {
namespace cam {

f32 g_RoadStepLimits[4] = {0.5f, 0.0f, 0.4f, 0.8f};
f32 g_RoadBlendWeights[5] = {2.0f, 10.0f, 10.0f, 3.0f, 7.0f};
u32 g_HiddenPlayModels[4];

// The road data a search runs over (passed by address to the collision helpers).
struct RoadHitWork {
    const RoadData* m_Data;
};

// A point of a curve, clamp outline, or vertex array.
struct RoadVertex {
    f32 x;
    f32 y;
    f32 z;
};

namespace {

// The height below every floor.
const f32 NO_FLOOR = -1e8f;

// The smallest angle between two headings, degrees.
inline f32 AngleDiff(f32 a, f32 b) {
    f32 d = fabsf(a - b);
    return d > 180.0f ? 360.0f - d : d;
}

// The cosine ease of a blend (the GC game's hokanRate with no offsets): 0 to 1, slow at both ends.
inline f32 BlendRate(f32 t) {
    f32 rate = (2.0f - ((2.0f / (1.0f + 1.0f)) * (math::CosRad(t * 3.141592f + 0.0f) + (1.0f - 1.0f) * 0.5f) + 1.0f)) *
               0.500001f;
    return rate > 1.0f ? 1.0f : rate;
}

}  // namespace

// 0x71003d5390
static __attribute__((noinline)) static __attribute__((noinline)) s32 collisionTri_simple(f32 px, f32 py, f32 pz, f32 ax, f32 ay, f32 az,
                                                       f32 bx, f32 by, f32 bz, f32 cx, f32 cy, f32 cz, f32* dist)
    __asm__("_ZN3wld3camL19collisionTri_simpleEN4math4Vec3ES2_S2_S2_Pf");
static __attribute__((noinline)) s32 collisionTri_simple(f32 px, f32 py, f32 pz, f32 ax, f32 ay, f32 az,
                                                       f32 bx, f32 by, f32 bz, f32 cx, f32 cy, f32 cz, f32* dist) {
    struct Vec3f {
        f32 x, y, z;
        Vec3f operator-(const Vec3f& o) const { return {x - o.x, y - o.y, z - o.z}; }
        Vec3f Cross(const Vec3f& o) const {
            return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x};
        }
        f32 Dot(const Vec3f& o) const { return x * o.x + y * o.y + z * o.z; }
    };
    Vec3f p{px, py, pz};
    Vec3f a{ax, ay, az};
    Vec3f b{bx, by, bz};
    Vec3f c{cx, cy, cz};
    // Straight down from `p` onto the triangle abc; keeps the highest hit in `dist`.
    const Vec3f dir{0.0f, -1.0f, 0.0f};
    Vec3f e2 = c - a;
    Vec3f e1 = a - b;
    Vec3f e3 = b - c;
    Vec3f n = e2.Cross(e1);
    if (n.x == 0.0f && n.y == 0.0f && n.z == 0.0f) {
        return false;
    }
    f32 nd = n.Dot(p - a);
    f32 ndir = n.Dot(dir);
    if (nd > 0.0f) {
        if (ndir >= 0.0f) {
            return false;
        }
        if ((p - a).Dot(e2.Cross(dir)) > 0.0f || (p - b).Dot(e1.Cross(dir)) > 0.0f ||
            (p - c).Dot(e3.Cross(dir)) > 0.0f) {
            return false;
        }
    } else {
        if (ndir <= 0.0f) {
            return false;
        }
        if ((p - a).Dot(e2.Cross(dir)) < 0.0f || (p - b).Dot(e1.Cross(dir)) < 0.0f ||
            (p - c).Dot(e3.Cross(dir)) < 0.0f) {
            return false;
        }
    }
    f32 t = -nd / ndir;
    f32 y = p.y + dir.y * t;
    if (y < *dist) {
        return false;
    }
    *dist = y;
    return true;
}

namespace {

// The triangle fans of `stripCount` strips from `stripStart` under `pos`: the highest hit goes into
// `dist`, and each strip stops at its first hit.
inline bool CollisionStrips(const RoadData* data, s32 vertexBase, s32 stripStart, s32 stripCount,
                            const math::Vec3& pos, f32* dist) {
    bool hit = false;
    for (s32 i = 0; i < stripCount; i++) {
        const RoadStrip& strip = data->m_Strips[stripStart + i];
        s32 count = strip.m_Count - 1;
        if (count < 2) {
            count = 1;
        }
        const s32* indices = &data->m_Indices[strip.m_Start];
        const RoadVertex* verts = reinterpret_cast<const RoadVertex*>(data->m_Vertices) + vertexBase;
        for (s32 j = 1; j < count; j++) {
            const RoadVertex& a = verts[indices[0]];
            const RoadVertex& b = verts[indices[j]];
            const RoadVertex& c = verts[indices[j + 1]];
            if (collisionTri_simple(pos.get_x(), pos.get_y(), pos.get_z(), a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z,
                                    dist)) {
                hit = true;
                break;
            }
        }
    }
    return hit;
}

}  // namespace

// The play models under `pos` (those g_HiddenPlayModels does not hide); the highest goes into
// `out` and its height into `dist`.
// 0x71003d23d4
static __attribute__((noinline)) bool collisionPlayModels(RoadHitWork* work, const math::Vec3* pos, f32* dist,
                                const RoadPlayModel** out) {
    const RoadData* data = work->m_Data;
    if (data->m_PlayModelCount < 1) {
        return false;
    }
    bool found = false;
    const RoadPlayModel* model = data->m_PlayModels;
    for (s32 i = 0; i < data->m_PlayModelCount; i++, model++) {
        if (i < 0x80 && ((g_HiddenPlayModels[i >> 5] >> (i & 0x1f)) & 1) != 0) {
            continue;
        }
        s32 stripCount = model->m_StripCount;
        if (stripCount < 1) {
            continue;
        }
        s32 vbase = model->m_VertexBase;
        const RoadVertex* verts = reinterpret_cast<const RoadVertex*>(data->m_Vertices) + vbase;
        const RoadStrip* strips = &data->m_Strips[model->m_StripStart];
        for (s32 j = 0; j < stripCount; j++, strips++) {
            s32 start = strips->m_Start;
            s32 end = strips->m_Count - 1;
            const RoadData* curData = work->m_Data;
            const s32* indices = &curData->m_Indices[start];
            for (s32 k = 1; k < end; k++) {
                const RoadVertex& a = verts[indices[0]];
                const RoadVertex& b = verts[indices[k]];
                const RoadVertex& c = verts[indices[k + 1]];
                if (collisionTri_simple(pos->get_x(), pos->get_y(), pos->get_z(), a.x, a.y, a.z, b.x, b.y, b.z,
                                        c.x, c.y, c.z, dist)) {
                    *out = model;
                    found = true;
                    break;
                }
            }
        }
        data = work->m_Data;
    }
    return found;
}

// The floor shapes of `curve` under `pos`; the highest hit goes into `dist`.
// 0x71003d257c
static __attribute__((noinline)) bool collisionGroup(RoadHitWork* work, const math::Vec3* pos, const CRCurve* curve, f32* dist) {
    s32 shapeCount = curve->m_ShapeCount;
    if (shapeCount < 1) {
        return false;
    }
    bool found = false;
    const RoadGroup* shape = &work->m_Data->m_Groups[curve->m_ShapeOffset];
    for (s32 i = 0; i < shapeCount; i++, shape++) {
        const RoadData* data = work->m_Data;
        s32 stripCount = shape->m_StripCount;
        if (stripCount < 1) {
            continue;
        }
        s32 vbase = shape->m_VertexBase;
        const RoadVertex* verts = reinterpret_cast<const RoadVertex*>(data->m_Vertices) + vbase;
        const RoadStrip* strips = &data->m_Strips[shape->m_StripStart];
        for (s32 j = 0; j < stripCount; j++, strips++) {
            s32 start = strips->m_Start;
            s32 end = strips->m_Count - 1;
            const RoadData* curData = work->m_Data;
            const s32* indices = &curData->m_Indices[start];
            for (s32 k = 1; k < end; k++) {
                const RoadVertex& a = verts[indices[0]];
                const RoadVertex& b = verts[indices[k]];
                const RoadVertex& c = verts[indices[k + 1]];
                if (collisionTri_simple(pos->get_x(), pos->get_y(), pos->get_z(), a.x, a.y, a.z, b.x, b.y, b.z,
                                        c.x, c.y, c.z, dist)) {
                    found = true;
                    break;
                }
            }
        }
    }
    return found;
}

// The value of the animation curve `param` at `x`.
// 0x71003d28d0
static f32 getParamValue(f32 x, const RoadParam* param) {
    f32 t = (x - param->m_Min) / (param->m_Max - param->m_Min);
    // 's' first: main tests 'd' (0x64) and then 's' (the switch is laid out from the last test).
    if (param->m_Type[0] == 's') {
        s32 last = param->m_Count - 1;
        t *= static_cast<f32>(last);
        s32 i = static_cast<s32>(t);
        if (i >= last) {
            s32 k = last * 2;
            return param->m_Values[k];
        }
        const f32* values = param->m_Values;
        if (i < 0) {
            return values[0];
        }
        f32 value = values[i << 1];
        // FAKE: branch weight (docs/FAKES.md): main falls into `return value` and puts the blend last.
        if (__builtin_expect_with_probability(values[(i << 1) + 1] == 0.0f, 0, 0.6)) {
            f32 next = values[(i + 1) << 1];   // read before t is reduced
            t -= static_cast<f32>(i);
            return (1.0f - t) * value + t * next;
        }
        return value;
    }
    if (param->m_Type[0] == 'd') {
        s32 last = param->m_Count - 1;
        t *= static_cast<f32>(last);
        s32 i = static_cast<s32>(t);
        if (i >= last) {
            return param->m_Values[param->m_Count - 1];
        }
        if (i < 0) {
            return param->m_Values[0];
        }
        t -= static_cast<f32>(i);
        f32 value = param->m_Values[i];
        return (1.0f - t) * value + t * param->m_Values[i + 1];
    }
    return 0.0f;
}

// 0x71003d2710
bool RoadData::hitCurve(const CRCurve* curve, const math::Vec3* pos, RoadHit* hit) const {
    // The projection onto the curve.
    RoadHit inArea;
    RoadHit onCurve;
    onCurve.m_Normal[0] = 0.0f;
    onCurve.m_Normal[1] = 0.0f;
    onCurve.m_Y = -1e6f;
    if (!collisionCurve(0, curve, pos, &onCurve)) {
        return false;
    }
    *hit = onCurve;
    if (curve->m_AreaCount == 0 || m_AreaCount == 0) {
        return true;
    }
    // Then into the curve's (first) clamp outline and back onto the curve, until the point stops
    // moving (at most about ten rounds).
    s32 offset = curve->m_AreaOffset;
    const RoadGroup* area = &m_Areas[offset];
    u32 round = 0;
    f32 moved;
    do {
        f32 x = onCurve.m_Pos[0];
        f32 z = onCurve.m_Pos[1];
        math::Vec3 point(x, 1e8f, z);
        bool hitArea = collisionCurve(1, area, &point, &inArea);
        register f32 x_s0 asm("s0") = x;
        register f32 z_s1 asm("s1") = z;
        asm volatile("" : "+w"(z_s1), "+w"(x_s0));
        if (!hitArea) {
            return true;
        }
        f32 dx = inArea.m_Pos[0] - x_s0;
        f32 dz = inArea.m_Pos[1] - z_s1;
        if (dx * dx + dz * dz < 0.001f) {
            return true;
        }
        point = math::Vec3(inArea.m_Pos[0], 1e8f, inArea.m_Pos[1]);
        hit->m_LimitFlags |= inArea.m_LimitFlags;
        bool hitCurve2 = collisionCurve(0, curve, &point, &onCurve);
        register f32 inX_s0 asm("s0") = inArea.m_Pos[0];
        register f32 inZ_s1 asm("s1") = inArea.m_Pos[1];
        asm volatile("" : "+w"(inZ_s1), "+w"(inX_s0));
        if (!hitCurve2) {
            return true;
        }
        u32 limitFlags = hit->m_LimitFlags;
        *hit = onCurve;
        hit->m_LimitFlags |= limitFlags;
        moved = (inX_s0 - onCurve.m_Pos[0]) * (inX_s0 - onCurve.m_Pos[0]) +
                (inZ_s1 - onCurve.m_Pos[1]) * (inZ_s1 - onCurve.m_Pos[1]);
    } while (!(moved < 0.001f) && round++ < 10);
    return true;
}

// A point of a curve or of a clamp outline in RoadData::m_CurvePoints. The first half of a
// curve's points are its positions; the second half, as many, are its directions on the ground
// (x, z) with the curve's parameter at that point in y.

namespace {

// The length of (x, z).
inline f32 LengthXZ(f32 x, f32 z) {
    f32 sq = x * x + z * z;
    return sq == 0.0f ? 0.0f : sqrtf(sq);
}

inline f32 ClampCos(f32 c) {
    if (c < -1.0f) {
        return -1.0f;
    }
    return c > 1.0f ? 1.0f : c;
}

// A side limit at the curve parameter `t`: its animation curve when that is on.
inline f32 SideLimit(const RoadData* data, f32 value, s32 anim, s32 useAnim, f32 t) {
    return useAnim ? getParamValue(t, &data->m_AnimCurves[anim]) : value;
}

}  // namespace

// The projection of `pos` on the curve's polyline (mode 0) or on a clamp outline (mode 1, a
// RoadGroup whose strip range gives its points), the GC game's collisionCurve. Each segment
// between two points with different parameters is tried in turn; the nearest one the point lies
// between (in front of the start's direction, behind the end's) wins. A segment whose two
// directions agree is straight: the point drops onto it. One whose directions differ bends as
// an arc about where their sideways lines meet. A point repeated with the same parameter is a
// corner: next to it the distance is taken from the corner point itself.
// With side limits (a curve with m_UseSideLimits), a point past m_PointA's or m_PointB's
// parameter is held at that end, and the sideways distance is kept within m_LimitA / m_LimitB
// (or their animation curves), the flags saying which held (bit 0 an end, bit 1 a side). An
// outline pulls a point that is outside it back onto its line.
// 0x71003d5620
bool RoadData::collisionCurve(s32 mode, const void* line, const math::Vec3* pos, RoadHit* out) const {
    s32 half;
    const RoadVertex* points;
    const RoadVertex* dirs;
    s32 pointA;
    s32 pointB;
    f32 limitA;
    f32 limitB;
    const s32* limitAAnim;
    const s32* limitBAnim;
    bool noLimits;
    if (mode == 0) {
        const CRCurve* curve = static_cast<const CRCurve*>(line);
        s32 offset = curve->m_PointOffset;
        half = curve->m_PointCount / 2;
        points = reinterpret_cast<const RoadVertex*>(m_CurvePoints) + offset;
        dirs = reinterpret_cast<const RoadVertex*>(m_CurvePoints) + (offset + half);
        limitA = curve->m_LimitA;
        limitB = curve->m_LimitB;
        limitAAnim = &curve->m_LimitAAnim;
        limitBAnim = &curve->m_LimitBAnim;
        pointA = curve->m_PointA;
        pointB = curve->m_PointB;
        noLimits = !curve->m_UseSideLimits;
    } else {
        const RoadGroup* area = static_cast<const RoadGroup*>(line);
        s32 offset = area->m_StripStart;
        half = area->m_StripCount / 2;
        points = reinterpret_cast<const RoadVertex*>(m_CurvePoints) + offset;
        dirs = reinterpret_cast<const RoadVertex*>(m_CurvePoints) + (offset + half);
        limitA = 0.0f;
        limitB = 0.0f;
        limitAAnim = nullptr;
        limitBAnim = nullptr;
        pointA = 0;
        pointB = 1;
        noLimits = true;
    }

    f32 tA = dirs[pointA].y;
    f32 tB = dirs[pointB].y;
    if (fabsf(tB - tA) < 0.0001f) {
        tA = tB;
    }

    const RoadVertex* ptA = &points[pointA];
    const RoadVertex* dirA = &dirs[pointA];
    const RoadVertex* ptB = &points[pointB];
    const RoadVertex* dirB = &dirs[pointB];

    bool hit = false;
    f32 best = 1e8f;
    for (u32 i = 0; static_cast<s32>(i) < half - 1; i++) {
        f32 t0 = dirs[i].y;
        f32 t1 = dirs[i + 1].y;
        if (t0 == t1) {
            continue;
        }
        bool cornerBefore;
        size_t start;
        f32 dir0x;
        f32 dir0z;
        f32 startDirX;
        f32 startDirZ;
        if (i != 0 && t0 == dirs[i - 1].y) {
            start = i - 1;
            dir0x = dirs[i].x;
            dir0z = dirs[i].z;
            cornerBefore = true;
            startDirX = dirs[start].x;
            startDirZ = dirs[start].z;
        } else {
            start = i;
            dir0x = dirs[i].x;
            dir0z = dirs[i].z;
            cornerBefore = false;
            startDirX = dir0x;
            startDirZ = dir0z;
        }
        f32 px = pos->get_x();
        f32 pz = pos->get_z();
        const RoadVertex* pt0 = &points[start];
        f32 x0 = pt0->x;
        f32 y0 = pt0->y;
        f32 z0 = pt0->z;
        f32 dx0 = px - x0;
        f32 dz0 = pz - z0;
        if (startDirX * dx0 + startDirZ * dz0 < 0.0f) {
            continue;
        }
        bool cornerAfter;
        size_t end;
        f32 dir1x;
        f32 dir1z;
        f32 endDirX;
        f32 endDirZ;
        if (static_cast<s32>(i) < half - 2 && dirs[i + 2].y == t1) {
            end = i + 2;
            dir1x = dirs[i + 1].x;
            dir1z = dirs[i + 1].z;
            cornerAfter = true;
            endDirX = dirs[end].x;
            endDirZ = dirs[end].z;
        } else {
            end = i + 1;
            dir1x = dirs[i + 1].x;
            dir1z = dirs[i + 1].z;
            cornerAfter = false;
            endDirX = dir1x;
            endDirZ = dir1z;
        }
        f32 x1 = points[end].x;
        f32 z1 = points[end].z;
        f32 dx1 = px - x1;
        f32 dz1 = pz - z1;
        if (endDirX * dx1 + endDirZ * dz1 >= 0.0f) {
            continue;
        }

        f32 side0x = -dir0z;
        f32 side0z = dir0x;
        f32 side1x = -dir1z;
        f32 side1z = dir1x;
        if (fabsf(dir1z - dir0z) < 0.01f && fabsf(dir0x - dir1x) < 0.01f) {
            side0x = side1x = (side1x - dir0z) * 0.5f;
            side0z = side1z = (dir0x + dir1x) * 0.5f;
        }
        f32 dist;
        u32 limitFlags = 0;

        if (side0x == side1x && side0z == side1z) {
            f32 s;
            if (side0x != 0.0f) {
                s = (pz + side0z * ((x0 - px) / side0x) - z0) / (dir0z - side0z * (dir0x / side0x));
            } else if (side0z != 0.0f) {
                s = (px + ((z0 - pz) / side0z) * side0x - x0) / (dir0x - (dir0z / side0z) * side0x);
            } else {
                s = 0.0f;
            }
            f32 footX = x0 + dir0x * s;
            f32 footZ = z0 + dir0z * s;
            f32 segX = x1 - x0;
            f32 segZ = z1 - z0;
            f32 u;
            if (segX != 0.0f) {
                u = (footX - x0) / segX;
            } else if (segZ != 0.0f) {
                u = (footZ - z0) / segZ;
            } else {
                u = 0.0f;
            }
            if (u < 0.0f) {
                u = 0.0f;
                footX = x0;
                footZ = z0;
            } else if (u > 1.0f) {
                u = 1.0f;
                footX = x0 + segX;
                footZ = z0 + segZ;
            }
            f32 offX = px - footX;
            f32 offZ = pz - footZ;
            dist = LengthXZ(offX, offZ);
            if (dist >= best) {
                continue;
            }
            f32 t = t0 + (t1 - t0) * u;
            if (!noLimits) {
                if (t < tA) {
                    f32 a = limitAAnim[1] ? getParamValue(tA, &m_AnimCurves[limitAAnim[0]]) : limitA;
                    f32 b = limitBAnim[1] ? getParamValue(tA, &m_AnimCurves[limitBAnim[0]]) : limitB;
                    f32 d = dist;
                    u32 flags = 0;
                    if (side0x * offX + side0z * offZ < 0.0f) {
                        if (d > a) {
                            d = a;
                            flags = 2;
                        }
                    } else {
                        if (d > b) {
                            d = b;
                            flags = 2;
                        }
                        d = -d;
                    }
                    out->m_T = tA;
                    out->m_Pos[0] = ptA->x + d * dirA->z;
                    out->m_Pos[1] = ptA->z - d * dirA->x;
                    out->m_Normal[0] = dirA->x;
                    out->m_Normal[1] = dirA->z;
                    out->m_Y = y0;
                    out->m_Segment = pointA;
                    out->m_LimitFlags = flags | 1;
                    best = dist;
                    hit = true;
                    continue;
                }
                if (t > tB) {
                    f32 a = limitAAnim[1] ? getParamValue(tB, &m_AnimCurves[limitAAnim[0]]) : limitA;
                    f32 b = limitBAnim[1] ? getParamValue(tB, &m_AnimCurves[limitBAnim[0]]) : limitB;
                    f32 d = dist;
                    u32 flags = 0;
                    if (side0x * offX + side0z * offZ < 0.0f) {
                        if (d > a) {
                            d = a;
                            flags = 2;
                        }
                    } else {
                        if (d > b) {
                            d = b;
                            flags = 2;
                        }
                        d = -d;
                    }
                    out->m_T = tB;
                    out->m_Pos[0] = ptB->x + d * dirB->z;
                    out->m_Pos[1] = ptB->z - d * dirB->x;
                    out->m_Normal[0] = dirB->x;
                    out->m_Normal[1] = dirB->z;
                    out->m_Y = y0;
                    out->m_Segment = pointB;
                    out->m_LimitFlags = flags | 1;
                    best = dist;
                    hit = true;
                    continue;
                }
                f32 a = limitAAnim[1] ? getParamValue(t, &m_AnimCurves[limitAAnim[0]]) : limitA;
                f32 b = limitBAnim[1] ? getParamValue(t, &m_AnimCurves[limitBAnim[0]]) : limitB;
                if (side0x * offX + side0z * offZ < 0.0f) {
                    if (dist > a) {
                        limitFlags = 2;
                        offX = (offX / dist) * a;
                        offZ = (offZ / dist) * a;
                    }
                } else {
                    if (dist > b) {
                        limitFlags = 2;
                        offX = (offX / dist) * b;
                        offZ = (offZ / dist) * b;
                    }
                }
            } else {
                if (mode != 0 && side0x * offX + side0z * offZ >= 0.0f) {
                    offX = 0.0f;
                    offZ = 0.0f;
                }
            }
            out->m_T = t;
            out->m_Normal[1] = dir0z + (dir1z - dir0z) * u;
            out->m_Pos[1] = footZ + offZ;
            out->m_Normal[0] = dir0x + (dir1x - dir0x) * u;
            out->m_Y = y0;
            out->m_Pos[0] = footX + offX;
            out->m_Segment = i;
        } else {
            f32 s;
            if (side1x != 0.0f) {
                f32 den = side0z - side1z * (side0x / side1x);
                if (den == 0.0f) {
                    continue;
                }
                s = (z1 + side1z * ((x0 - x1) / side1x) - z0) / den;
            } else {
                if (side1z == 0.0f) {
                    continue;
                }
                f32 den = side0x - side1x * (side0z / side1z);
                if (den == 0.0f) {
                    continue;
                }
                s = (x1 + ((z0 - z1) / side1z) * side1x - x0) / den;
            }
            f32 cx = x0 + side0x * s;
            f32 cz = z0 + side0z * s;
            f32 r0x = x0 - cx;
            f32 r0z = z0 - cz;
            f32 r0 = LengthXZ(r0x, r0z);
            f32 rpx = px - cx;
            f32 rpz = pz - cz;
            f32 rp = LengthXZ(rpx, rpz);
            f32 r1x = x1 - cx;
            f32 r1z = z1 - cz;
            f32 r1 = LengthXZ(r1x, r1z);
            f32 turn = -(z1 - z0) * r0x + (x1 - x0) * r0z;

            f32 ratio;
            f32 sign;
            f32 dirX;
            f32 dirZ;
            f32 baseX;
            f32 baseZ;
            f32 offX;
            f32 offZ;
            if (cornerBefore && dir0x * dx0 + dir0z * dz0 < 0.0f) {
                dist = LengthXZ(dx0, dz0);
                ratio = 0.0f;
                sign = dx0 * r0x + dz0 * r0z > 0.0f ? 1.0f : -1.0f;
                dirX = dir0x;
                dirZ = dir0z;
                baseX = x0;
                baseZ = z0;
                offX = dx0;
                offZ = dz0;
            } else if (cornerAfter && dir1x * dx1 + dir1z * dz1 > 0.0f) {
                dist = LengthXZ(dx1, dz1);
                ratio = 1.0f;
                sign = dx1 * r1x + dz1 * r1z > 0.0f ? 1.0f : -1.0f;
                dirX = dir1x;
                dirZ = dir1z;
                baseX = x1;
                baseZ = z1;
                offX = dx1;
                offZ = dz1;
            } else {
                f32 c0 = (r0x * rpx + r0z * rpz) / (r0 * rp);
                if (c0 < -1.0f) {
                    c0 = -1.0f;
                } else if (c0 > 1.0f) {
                    c0 = 1.0f;
                }
                f32 c1 = (r1x * rpx + r1z * rpz) / (rp * r1);
                if (c1 < -1.0f) {
                    c1 = -1.0f;
                } else if (c1 > 1.0f) {
                    c1 = 1.0f;
                }
                f32 a0 = acosf(c0);
                f32 a1 = acosf(c1);
                ratio = a0 / (a0 + a1);
                f32 d = (rp - r0) + ((rp - r1) - (rp - r0)) * ratio;
                sign = d < 0.0f ? -1.0f : 1.0f;
                f32 r = r0 + (r1 - r0) * ratio;
                f32 f = r / (r + d);
                dist = d < 0.0f ? -d : d;
                baseX = cx + rpx * f;
                baseZ = cz + rpz * f;
                offX = px - baseX;
                offZ = pz - baseZ;
                if (turn > 0.0f) {
                    dirX = rpz / rp;
                    dirZ = -rpx / rp;
                } else {
                    dirX = -rpz / rp;
                    dirZ = rpx / rp;
                }
            }
            if (dist >= best) {
                continue;
            }
            f32 t = t0 + (t1 - t0) * ratio;
            if (!noLimits) {
                if (t < tA) {
                    f32 ptAx = ptA->x;
                    f32 ptAz = ptA->z;
                    f32 dirAx = dirA->x;
                    f32 dirAz = dirA->z;
                    f32 a = limitAAnim[1] ? getParamValue(tA, &m_AnimCurves[limitAAnim[0]]) : limitA;
                    f32 b = limitBAnim[1] ? getParamValue(tA, &m_AnimCurves[limitBAnim[0]]) : limitB;
                    f32 d = dist;
                    u32 flags = 0;
                    if (turn > 0.0f) {
                        if (sign < 0.0f) {
                            goto arc_a_a;
                        }
                        goto arc_a_b;
                    } else {
                        if (sign < 0.0f) {
                            goto arc_a_b;
                        }
                        goto arc_a_a;
                    }
                arc_a_b:
                    if (d > b) {
                        d = b;
                        flags = 2;
                    }
                    d = -d;
                    goto arc_a_store;
                arc_a_a:
                    if (d > a) {
                        d = a;
                        flags = 2;
                    }
                arc_a_store:
                    out->m_T = tA;
                    out->m_Pos[0] = ptAx + d * dirAz;
                    out->m_Pos[1] = ptAz - d * dirAx;
                    out->m_Normal[0] = dirAx;
                    out->m_Normal[1] = dirAz;
                    out->m_Y = y0;
                    out->m_Segment = pointA;
                    out->m_LimitFlags = flags | 1;
                    best = dist;
                    hit = true;
                    continue;
                }
                if (t > tB) {
                    f32 ptBx = ptB->x;
                    f32 ptBz = ptB->z;
                    f32 dirBx = dirB->x;
                    f32 dirBz = dirB->z;
                    f32 a = limitAAnim[1] ? getParamValue(tB, &m_AnimCurves[limitAAnim[0]]) : limitA;
                    f32 b = limitBAnim[1] ? getParamValue(tB, &m_AnimCurves[limitBAnim[0]]) : limitB;
                    f32 d = dist;
                    u32 flags = 0;
                    if (turn > 0.0f) {
                        if (sign < 0.0f) {
                            goto arc_b_a;
                        }
                        goto arc_b_b;
                    } else {
                        if (sign < 0.0f) {
                            goto arc_b_b;
                        }
                        goto arc_b_a;
                    }
                arc_b_b:
                    if (d > b) {
                        d = b;
                        flags = 2;
                    }
                    d = -d;
                    goto arc_b_store;
                arc_b_a:
                    if (d > a) {
                        d = a;
                        flags = 2;
                    }
                arc_b_store:
                    out->m_T = tB;
                    out->m_Pos[0] = ptBx + d * dirBz;
                    out->m_Pos[1] = ptBz - d * dirBx;
                    out->m_Normal[0] = dirBx;
                    out->m_Normal[1] = dirBz;
                    out->m_Y = y0;
                    out->m_Segment = pointB;
                    out->m_LimitFlags = flags | 1;
                    best = dist;
                    hit = true;
                    continue;
                }
                f32 a = limitAAnim[1] ? getParamValue(t, &m_AnimCurves[limitAAnim[0]]) : limitA;
                f32 b = limitBAnim[1] ? getParamValue(t, &m_AnimCurves[limitBAnim[0]]) : limitB;
                f32 scale = 1.0f;
                if (turn > 0.0f) {
                    if (sign < 0.0f) {
                        goto arc_in_a;
                    }
                    goto arc_in_b;
                } else {
                    if (sign < 0.0f) {
                        goto arc_in_b;
                    }
                    goto arc_in_a;
                }
            arc_in_b:
                if (dist > b) {
                    scale = b / dist;
                    limitFlags = 2;
                }
                goto arc_in_scale;
            arc_in_a:
                if (dist > a) {
                    scale = a / dist;
                    limitFlags = 2;
                }
            arc_in_scale:
                offX *= scale;
                offZ *= scale;
            } else {
                if (mode != 0) {
                    if (turn > 0.0f) {
                        if (sign < 0.0f) {
                            goto arc_store;
                        }
                        goto arc_clamp;
                    } else {
                        if (sign < 0.0f) {
                            goto arc_clamp;
                        }
                    }
                    goto arc_store;
                arc_clamp:
                    if (dist > 0.0f) {
                        offX = 0.0f;
                        offZ = 0.0f;
                        limitFlags = 3;
                    }
                }
            }
        arc_store:
            out->m_T = t;
            out->m_Normal[1] = dirZ;
            out->m_Y = y0;
            out->m_Pos[0] = baseX + offX;
            out->m_Pos[1] = baseZ + offZ;
            out->m_Normal[0] = dirX;
            out->m_Segment = i;
        }
        best = dist;
        hit = true;
        out->m_LimitFlags = limitFlags;
    }
    return hit;
}

// The state on the curve under `probe` (the GC game's calcCamRoad). `play` is the layer it is
// for: its curve is kept unless `search` lets the probe pick another. `aspect` and `shift` give the
// sideways shift. `limitRateA` / `limitRateB` are the layer's side-limit follow rates; with no
// curve the target and probe go to `noCurveTarget` / `noCurveProbe`. True when the curve was
// picked by the floor search (or stood on a play model).
// 0x71003d17f4
static bool calcCamRoad(f32 aspect, f32 shift, f32 step, RoadCamState* out, const math::Vec3* target,
                        const math::Vec3* probe, RoadPlay* play, bool search, RoadData* data, f32* limitRateA,
                        f32* limitRateB, math::Vec3* noCurveTarget, math::Vec3* noCurveProbe) {
    RoadHitWork work = {data};
    math::Vec3 probePos = *probe;
    math::Vec3 targetPos = *target;
    const RoadPlayModel* playModel = nullptr;
    const CRCurve* curve = nullptr;
    RoadHit hit;
    bool picked = false;
    bool kept = false;

    // The curve: the layer's own, unless it may search. A search starts below every floor, or
    // from a play model under the probe; a search from a play model that finds no floor above
    // it keeps the layer's curve.
    const CRCurve* current = play->m_Target.m_On ? play->m_Target.m_Curve : nullptr;
    f32 floorY = play->m_Target.m_On ? play->m_Target.m_FloorY : 0.0f;
    bool doSearch = false;
    bool mustFind = true;
    const CRCurve* fallback = nullptr;
    f32 searchFrom = NO_FLOOR;
    if (current == nullptr) {
        if (!search) {
            goto none;
        }
        doSearch = true;
    } else {
        f32 modelY = NO_FLOOR;
        if (collisionPlayModels(&work, &probePos, &modelY, &playModel)) {
            if (search) {
                if (current->m_FixedHeight && current->m_FloorHeight) {
                    // A floor-height curve reads its floor again from the play model's height.
                    f32 y = modelY;
                    if (collisionGroup(&work, &probePos, current, &y)) {
                        floorY = y;
                    }
                }
                doSearch = true;
                mustFind = false;
                fallback = current;
                searchFrom = modelY;
            } else {
                // On a play model the layer's curve stands as if searched.
                if (data->hitCurve(current, &targetPos, &hit)) {
                    curve = current;
                    picked = true;
                }
            }
        } else if (search) {
            doSearch = true;
        }
    }

    if (doSearch) {
        // Every switched-on curve: the highest floor shape under the probe wins; a curve with
        // no shapes counts as a floor at its box's bottom when that is not above the probe.
        f32 best = searchFrom;
        const CRCurve* found = nullptr;
        const CRCurve* c = data->m_Curves;
        for (s32 i = 0; i < data->m_CurveCount; i++, c++) {
            if (c->m_IsOff) {
                continue;
            }
            if (c->m_ShapeCount == 0) {
                f32 bottom = c->m_BoxMin[1];
                if (bottom <= probePos.get_y() && bottom > best) {
                    best = bottom;
                    found = c;
                }
            } else {
                f32 y = best;
                if (collisionGroup(&work, &probePos, c, &y)) {
                    best = y;
                    found = c;
                }
            }
        }
        if (found != nullptr) {
            floorY = best;
        }
        kept = !mustFind && found == nullptr;
        if (kept) {
            found = fallback;
        }
        if (found != nullptr && data->hitCurve(found, &targetPos, &hit)) {
            curve = found;
            picked = true;
        } else if (current == nullptr) {
            goto none;
        }
    }
    if (curve == nullptr) {
        if (current == nullptr || !data->hitCurve(current, &targetPos, &hit)) {
            goto none;
        }
        curve = current;
    }

    {
        f32 t = hit.m_T < 0.0f ? 0.0f : (hit.m_T > 1.0f ? 1.0f : hit.m_T);
        const RoadParam* anims = data->m_AnimCurves;
        f32 distance = curve->m_UseDistanceAnim ? getParamValue(t, &anims[curve->m_DistanceAnim]) : curve->m_Distance;
        f32 angle = curve->m_UseAngleAnim ? getParamValue(t, &anims[curve->m_AngleAnim]) : curve->m_Angle;
        f32 rot = curve->m_UseRotAnim ? getParamValue(t, &anims[curve->m_RotAnim]) : curve->m_Rot;

        // The pivot height.
        f32 y;
        if (!curve->m_FixedHeight) {
            y = targetPos.get_y();
            if (curve->m_RaiseTarget) {
                y += curve->m_Height;
            }
        } else {
            y = curve->m_Height;
            if (curve->m_FloorHeight) {
                y = floorY + curve->m_Height;
            }
        }
        if (curve->m_UseCeiling) {
            y = fminf(y, curve->m_Ceiling);
        }
        if (curve->m_UseFloor && y <= curve->m_Floor) {
            y = curve->m_Floor;
        }

        // The direction from the pivot to the eye: the curve's normal (or world +x), turned by
        // the curve's heading less its heading offset.
        f32 nx = curve->m_FixedDirection ? 1.0f : hit.m_Normal[0];
        f32 nz = curve->m_FixedDirection ? 0.0f : hit.m_Normal[1];
        f32 sideX = -nz;
        f32 sideZ = nx;
        f32 len = nz * nz + nx * nx;
        if (len != 0.0f) {
            len = sqrtf(len);
            sideX /= len;
            sideZ /= len;
        }
        f32 offset = curve->m_UseHeadingAnim ? getParamValue(t, &anims[curve->m_HeadingAnim]) : curve->m_HeadingOffset;
        f32 heading = (curve->m_OffsetRotateY - offset) * (3.1415927f / 180.0f);
        f32 s = math::SinRad(heading);
        f32 c = math::CosRad(heading);
        f32 dirX = sideZ * s - sideX * c;
        f32 dirZ = -(c * -sideZ - sideX * s);

        f32 pivotX = hit.m_Pos[0];
        f32 pivotZ = hit.m_Pos[1];
        u32 limits = hit.m_LimitFlags;
        if (play->m_Target.m_On) {
            // The sideways shift: a point moved across the view by the shift's share of the
            // visible half-width at the curve's distance, projected onto the curve again. The
            // pivot goes there at once.
            f32 halfFov = data->m_Projection->m_FovY * 0.5f / 180.0f * 3.141592f;
            f32 width = distance * math::TanRad(halfFov) * aspect;
            f32 prevMove = play->m_Target.m_Shift * width * 0.01f;
            math::Vec3 side(targetPos.get_x() - dirZ * prevMove, 1e6f, targetPos.get_z() + dirX * prevMove);
            RoadHit sideHit;
            data->hitCurve(curve, &side, &sideHit);
            f32 move = width * shift * 0.01f;
            side = math::Vec3(targetPos.get_x() - dirZ * move, 1e6f, targetPos.get_z() + dirX * move);
            if (data->hitCurve(curve, &side, &sideHit)) {
                // A limit newly reached stops the follow on that side.
                if (!(sideHit.m_LimitFlags & 1) && (play->m_Target.m_LimitFlags & 1)) {
                    *limitRateA = 0.0f;
                }
                if (!(sideHit.m_LimitFlags & 2) && (play->m_Target.m_LimitFlags & 2)) {
                    *limitRateB = 0.0f;
                }
                limits = sideHit.m_LimitFlags;
                if (play->m_Target.m_Valid) {
                    // Back along the view from the shifted point to the line through the
                    // layer's last pivot.
                    f32 px = play->m_Target.m_Pos[0];
                    f32 pz = play->m_Target.m_Pos[2];
                    f32 dx = sideHit.m_Pos[0] - px;
                    f32 dz = sideHit.m_Pos[1] - pz;
                    f32 t;
                    f32 s;
                    if (fabsf(dirX) <= fabsf(-dirZ)) {
                        f32 denom = -dirZ - dirX * (dirX / dirZ);
                        t = (dz - dirX * (dx / -dirZ)) / denom;
                        s = (dx + dirX * t) / -dirZ;
                    } else {
                        f32 denom = dirZ * (-dirZ / dirX) - dirX;
                        s = (dx + dirZ * (dz / dirX)) / denom;
                        t = (dz + dirZ * s) / dirX;
                    }
                    pivotX = px + t * (-dirX) - dirZ * s;
                    pivotZ = pz + dirX * s - dirZ * t;
                }
            } else {
                limits = 0;
            }
        }
        if (!(limits & 1) && (!play->m_Target.m_On || (play->m_Target.m_LimitFlags & 1))) {
            *limitRateA = 0.0f;
        }
        if (!(limits & 2) && (!play->m_Target.m_On || (play->m_Target.m_LimitFlags & 2))) {
            *limitRateB = 0.0f;
        }
        // The follow rates come back at m_StepLimits[2] and [3] a frame (halved).
        f32 rate = *limitRateA + g_RoadStepLimits[2] * step * 0.5f;
        *limitRateA = rate > 1.0f ? 1.0f : rate;
        rate = *limitRateB + g_RoadStepLimits[3] * step * 0.5f;
        *limitRateB = rate > 1.0f ? 1.0f : rate;

        out->m_Target[0] = targetPos.get_x();
        out->m_Target[1] = targetPos.get_y();
        out->m_Target[2] = targetPos.get_z();
        out->m_Probe[0] = probePos.get_x();
        out->m_Probe[1] = probePos.get_y();
        out->m_Probe[2] = probePos.get_z();
        out->m_On = true;
        out->m_OnCurve = true;
        out->m_KeptCurve = kept;
        out->m_Valid = true;
        out->m_LimitFlags = limits;
        out->m_Curve = curve;
        out->m_PlayModel = playModel;
        out->m_FloorY = floorY;
        out->m_Pos[0] = pivotX;
        out->m_Pos[1] = y;
        out->m_Pos[2] = pivotZ;
        out->m_Dir[0] = -dirX;
        out->m_Dir[1] = -dirZ;
        out->m_Distance = distance;
        out->m_Angle = angle;
        out->m_Rot = rot;
        out->m_Segment = static_cast<f32>(hit.m_Segment);
        out->m_Shift = shift;
        out->m_ShiftXRate = curve->m_ShiftXRate;
        return picked;
    }

none:
    if (noCurveTarget != nullptr) {
        *noCurveTarget = *target;
        *noCurveProbe = *probe;
    }
    return false;
}

// 0x71003d29e0
RoadCamera::RoadCamera() {
    m_Data = nullptr;
    m_Play = &m_Layers[0];
    m_BlendWeights = g_RoadBlendWeights;
    m_StepLimits = g_RoadStepLimits;
    m_HiddenPlayModels = g_HiddenPlayModels;
    m_Top = 0;
    m_Snap = false;
    m_SearchFromPlayModel = false;
    m_RecoverPlaySearch = false;
}

// 0x71003d3334
void RoadCamera::copyState(const RoadCamera& source) {
    RoadPlay* play = m_Play;
    *this = source;
    m_Play = play;
    *m_Play = *source.m_Play;
}

// 0x71003d35b4
void RoadCamera::calc(f32 aspect, f32 near, f32 shift, f32 step, const math::Vec3* target,
                      const math::Vec3* probe, RoadView* out, bool search) {
    m_TargetPos = *target;
    m_ProbePos = *probe;

    // cam::RoadReset with recoverPlaySearch: the curve is searched from the play model under the
    // probe, from eight points 1.25 around it, a quarter below the model's height.
    if (m_SearchFromPlayModel) {
        RoadHitWork work = {m_Data};
        math::Vec3 point = *probe;
        f32 modelY = -1e8f;
        const RoadPlayModel* model = nullptr;
        if (collisionPlayModels(&work, &point, &modelY, &model)) {
            static const f32 around[8][2] = {
                {1.0f, 0.0f}, {-1.0f, 0.0f}, {0.0f, 1.0f}, {0.0f, -1.0f},
                {0.71f, 0.71f}, {0.71f, -0.71f}, {-0.71f, 0.71f}, {-0.71f, -0.71f},
            };
            f32 best = modelY - 0.25f;
            const CRCurve* found = nullptr;
            for (s32 k = 0; k < 8; k++) {
                math::Vec3 p(probe->get_x() + around[k][0] * 1.25f, best, probe->get_z() + around[k][1] * 1.25f);
                const CRCurve* c = m_Data->m_Curves;
                for (s32 i = 0; i < m_Data->m_CurveCount; i++, c++) {
                    if (c->m_IsOff) {
                        continue;
                    }
                    f32 y = best;
                    if (c->m_ShapeCount == 0 ? (c->m_BoxMin[1] <= p.get_y() && (y = c->m_BoxMin[1]) > best)
                                             : collisionGroup(&work, &p, c, &y)) {
                        best = y;
                        found = c;
                    }
                }
            }
            if (found != nullptr) {
                m_Play->m_Target.m_Curve = found;
                m_Play->m_Target.m_FloorY = best;
                m_Play->m_Target.m_Shift = 0.0f;
                m_Play->m_Target.m_LimitFlags = 0;
                m_Play->m_Target.m_Pos[0] = 0.0f;
                m_Play->m_Target.m_Pos[1] = 0.0f;
                m_Play->m_Target.m_Pos[2] = 0.0f;
                m_Play->m_Target.m_Valid = false;
                m_Play->m_Target.m_On = true;
            }
        }
        m_SearchFromPlayModel = false;
    }

    // The new state of the bottom layer, from where it was (or from nothing when searching).
    RoadCamState next = {};
    if (!search) {
        next = m_Play->m_Target;
    }
    const math::Vec3* probeUsed = probe;
    math::Vec3 probes[9];
    if (g_RoadProbeRadius != 0.0f) {
        // Nine probes (the target, four at the radius and four on the diagonals); the one over
        // the highest floor is used.
        f32 r = g_RoadProbeRadius;
        f32 d = r * 0.7072136f;
        f32 x = probe->get_x();
        f32 y = probe->get_y();
        f32 z = probe->get_z();
        probes[0] = *probe;
        probes[1] = math::Vec3(x + 0.0f, y + 0.0f, z - r);
        probes[2] = math::Vec3(x - r, y + 0.0f, z + 0.0f);
        probes[3] = math::Vec3(x + r, y + 0.0f, z + 0.0f);
        probes[4] = math::Vec3(x + 0.0f, y + 0.0f, z + r);
        probes[5] = math::Vec3(x - d, y + 0.0f, z - d);
        probes[6] = math::Vec3(x + d, y + 0.0f, z - d);
        probes[7] = math::Vec3(x - d, y + 0.0f, z + d);
        probes[8] = math::Vec3(x + d, y + 0.0f, z + d);
        f32 highest = -100000.0f;
        u32 pick = 0;
        for (u32 i = 0; i < 9; i++) {
            bool on = calcCamRoad(aspect, shift, step, &next, target, &probes[i], m_Play, search, m_Data,
                                  &m_Play->m_LimitRateA, &m_Play->m_LimitRateB, &m_NoCurveTarget, &m_NoCurveProbe);
            if ((i == 0 || on) && next.m_FloorY > highest && fabsf(highest - next.m_FloorY) > 1e-05f) {
                highest = next.m_FloorY;
                pick = i;
            }
        }
        probeUsed = &probes[pick];
    }
    calcCamRoad(aspect, shift, step, &next, target, probeUsed, m_Play, search, m_Data, &m_Play->m_LimitRateA,
                &m_Play->m_LimitRateB, &m_NoCurveTarget, &m_NoCurveProbe);

    // Compare with the bottom layer (the GC game's compareCamRoad): small moves along the same
    // curve follow at once; a jump starts a blend.
    RoadCamState& prev = m_Play->m_Target;
    bool blend = false;
    u32 flags = 0;
    f32 speed = 0.0f;
    if (m_Snap) {
        m_Snap = false;
    } else if (prev.m_On) {
        bool sameCurve = next.m_Curve == prev.m_Curve;
        bool sameState = sameCurve && (next.m_OnCurve ? prev.m_OnCurve : prev.m_LimitFlags == 0);
        if (sameState) {
            // A floor-height curve whose pivot steps by more than 0.2 blends (a stair); else
            // neighbouring segments and a wrap over the whole curve follow at once.
            if (next.m_Curve == nullptr || !next.m_Curve->m_FixedHeight || fabsf(next.m_Pos[1] - prev.m_Pos[1]) <= 0.2f) {
                s32 d = static_cast<s32>(next.m_Segment) - static_cast<s32>(prev.m_Segment);
                u32 n = d < 0 ? -d : d;
                s32 span = next.m_Curve->m_PointB - next.m_Curve->m_PointA;
                if (n <= 1 || static_cast<s32>(n) >= span - 1) {
                    goto follow;
                }
                flags = static_cast<s32>(n) >= span - 2 ? ROAD_BLEND_NEAR_END : 0;
            }
        }
        if (prev.m_PlayModel != nullptr && prev.m_PlayModel->m_HoldBlend &&
            (next.m_PlayModel == nullptr || !next.m_PlayModel->m_HoldBlend)) {
            flags |= ROAD_BLEND_PLAY_MODEL;
        }
        if (!sameCurve) {
            flags |= ROAD_BLEND_CURVE;
        }
        if (next.m_OnCurve) {
            if (!prev.m_OnCurve) {
                flags |= ROAD_BLEND_ON_CURVE;
            }
        } else if (prev.m_LimitFlags != 0) {
            flags |= ROAD_BLEND_LIMIT;
        }
        if (fabsf(next.m_Segment - prev.m_Segment) > 1.0f) {
            flags |= ROAD_BLEND_SEGMENT;
        }
        // How long: the arcs the eye would travel for the heading, elevation and look-at turn,
        // the change of distance and the pivot's moves, each weighted; the longest wins, at
        // most 90 frames.
        f32 dot = next.m_Dir[0] * prev.m_Dir[0] + next.m_Dir[1] * prev.m_Dir[1];
        dot = dot > 1.0f ? 1.0f : (dot < -1.0f ? -1.0f : dot);
        f32 heading = fabsf(nn::util::AcosEst(dot) * (180.0f / 3.1415927f));
        f32 circle = next.m_Distance * 6.2831855f;
        speed = g_RoadBlendWeights[0] * ((circle * AngleDiff(heading, 0.0f)) / 360.0f);
        f32 v = g_RoadBlendWeights[1] * ((circle * AngleDiff(next.m_Angle, prev.m_Angle)) / 360.0f);
        speed = v > speed ? v : speed;
        v = g_RoadBlendWeights[2] * ((circle * AngleDiff(next.m_Rot, prev.m_Rot)) / 360.0f);
        speed = v > speed ? v : speed;
        v = g_RoadBlendWeights[3] * fabsf(next.m_Distance - prev.m_Distance);
        speed = v > speed ? v : speed;
        f32 dx = next.m_Pos[0] - prev.m_Pos[0];
        f32 dz = next.m_Pos[2] - prev.m_Pos[2];
        f32 moveXZ = dx * dx + dz * dz;
        moveXZ = moveXZ == 0.0f ? 0.0f : sqrtf(moveXZ);
        f32 moveY = fabsf(next.m_Pos[1] - prev.m_Pos[1]);
        if (flags < ROAD_BLEND_PLAY_MODEL && speed < 0.01f && moveXZ < 0.8f && moveY < 0.3f) {
            goto follow;
        }
        if (moveXZ >= 0.8f) {
            flags |= ROAD_BLEND_MOVE_XZ;
        }
        if (moveY >= 0.25f) {
            flags |= ROAD_BLEND_MOVE_Y;
        }
        v = moveXZ * g_RoadBlendWeights[4];
        speed = v > speed ? v : speed;
        v = moveY * g_RoadBlendWeights[4];
        speed = v > speed ? v : speed;
        if (speed > 90.0f) {
            speed = 90.0f;
        }
        if (speed < 20.0f) {
            speed = 20.0f;
        }
        speed = 1.0f / speed;
        if (next.m_Curve != nullptr && next.m_Curve->m_BlendSpeed != 0.0f) {
            speed *= next.m_Curve->m_BlendSpeed;
        }
        if (flags == 0) {
            flags = ROAD_BLEND_MOVE;
        }
        // A blend that would end before the one running is slowed most of the way to it.
        f32 left = (1.0f - m_Layers[0].m_BlendT) / m_Layers[0].m_BlendSpeed;
        left = left <= 0.0f ? 0.0f : left;
        if (!m_Layers[0].m_Blending) {
            left = 0.0f;
        }
        if (1.0f / speed < left) {
            speed = speed * 0.1f + (1.0f / left) * 0.9f;
        }
        blend = true;
    }
follow:
    if (blend) {
        m_Play->m_Target.m_StepY = next.m_Pos[1] - m_Play->m_Target.m_Pos[1];
        // Push: every layer moves up one (the 16th is dropped) and the bottom one blends from
        // the one above it to the new state.
        s32 top = m_Top < 15 ? m_Top + 1 : 15;
        for (s32 i = top; i > 0; i--) {
            m_Layers[i] = m_Layers[i - 1];
            m_Layers[i].m_From = &m_Layers[i - 1];
        }
        m_Top = m_Top > 14 ? 15 : m_Top + 1;
        RoadPlay* play = m_Play;
        play->m_Flags = flags;
        play->m_Blending = true;
        play->m_BlendT = 0.0f;
        play->m_Target = next;
        play->m_BlendSpeed = speed;
        play->m_MoveFactor = 0.0f;
        play->m_MoveFactorLast = 0.0f;
        play->m_BlendStart = *target;
        play->m_BlendDistance = 0.0f;
        // The pivot blends only when either side is held (a limit or a clamp), or its curve
        // uses a fixed height or a sideways shift; else it follows the target at once.
        const CRCurve* to = play->m_Target.m_Curve;
        const CRCurve* from = m_Layers[1].m_Target.m_Curve;
        play->m_BlendPos = play->m_Target.m_LimitFlags != 0 || m_Layers[1].m_Target.m_LimitFlags != 0 ||
                           (to != nullptr && to->m_FixedHeight) || (from != nullptr && from->m_FixedHeight) ||
                           (to != nullptr && to->m_ShiftXRate != 0.0f) ||
                           (from != nullptr && from->m_ShiftXRate != 0.0f);
        if (play->m_FinishBlend) {
            play->m_BlendT = 1.0f;
            play->m_FinishBlend = false;
        }
    } else {
        m_Play->m_Target = next;
    }

    // Move every layer, the oldest first.
    for (s32 i = m_Top; i >= 0; i--) {
        RoadPlay& layer = m_Layers[i];
        if (i > 0) {
            // An older layer follows the target on its own curve. A fixed-height curve keeps the
            // height it had before its stair step (else it would jump with the new floor).
            math::Vec3 t = *target;
            const CRCurve* c = layer.m_Target.m_Curve;
            if (c != nullptr && c->m_FixedHeight && !c->m_RaiseTarget && layer.m_Target.m_StepY != 0.0f) {
                f32 y = layer.m_Target.m_Pos[1];
                if (layer.m_Target.m_StepY >= 0.0f ? y < t.get_y() : t.get_y() < y) {
                    t.set_y(y);
                }
            }
            calcCamRoad(aspect, shift, step, &layer.m_Target, &t, probe, &layer, false, m_Data, &layer.m_LimitRateA,
                        &layer.m_LimitRateB, nullptr, nullptr);
        }
        if (!layer.m_Blending) {
            layer.m_Current = layer.m_Target;
            continue;
        }
        if (i >= 15) {
            layer.m_Blending = false;
            layer.m_Current = layer.m_Target;
            continue;
        }
        f32 t;
        if (!(layer.m_Flags & ROAD_BLEND_PLAY_MODEL)) {
            t = layer.m_BlendT + layer.m_BlendSpeed * step;
        } else {
            // Leaving a play model: the blend moves only while the target walks away from
            // where it started, by how far it moved this frame.
            f32 factor = 0.0f;
            if (i < 1) {
                math::Vec3 moved = *target - layer.m_LastTarget;
                f32 m = sqrtf(moved.get_x() * moved.get_x() + moved.get_z() * moved.get_z()) * 2.3f;
                m = m > 1.0f ? 1.0f : m;
                factor = layer.m_MoveFactor;
                if (factor < m) {
                    layer.m_MoveFactor = m;
                    factor = m;
                }
                f32 dx = target->get_x() - layer.m_BlendStart.get_x();
                f32 dz = target->get_z() - layer.m_BlendStart.get_z();
                f32 away = sqrtf(dx * dx + dz * dz);
                if (away <= layer.m_BlendDistance) {
                    factor = 0.0f;
                    layer.m_MoveFactor = 0.0f;
                } else {
                    layer.m_BlendDistance = away;
                }
                if (layer.m_Target.m_PlayModel != nullptr && layer.m_Target.m_PlayModel->m_HoldBlend) {
                    // Still in a holding play model: start over from here.
                    layer.m_MoveFactor = 0.0f;
                    factor = 0.0f;
                    layer.m_BlendStart = *target;
                    layer.m_BlendDistance = 0.0f;
                }
            }
            f32 last = layer.m_MoveFactorLast + (factor - layer.m_MoveFactorLast);
            layer.m_MoveFactor = factor * 0.0f;
            layer.m_MoveFactorLast = last;
            t = layer.m_BlendT + last * layer.m_BlendSpeed * step;
        }
        layer.m_BlendT = t;
        layer.m_LastTarget = *target;
        if (t >= 1.0f) {
            // Done: this layer replaces everything above it.
            layer.m_BlendT = 1.0f;
            layer.m_Blending = false;
            layer.m_Current = layer.m_Target;
            continue;
        }
        // The blend from the layer above: the pivot (when it blends), the heading the short way
        // round, the distance, the elevation, the look-at turn and the shift rate.
        const RoadCamState& from = m_Layers[i + 1].m_Current;
        RoadCamState& cur = layer.m_Current;
        f32 r = BlendRate(t);
        if (!layer.m_BlendPos) {
            cur.m_Pos[0] = layer.m_Target.m_Pos[0];
            cur.m_Pos[1] = layer.m_Target.m_Pos[1];
            cur.m_Pos[2] = layer.m_Target.m_Pos[2];
        } else {
            cur.m_Pos[0] = from.m_Pos[0] + r * (layer.m_Target.m_Pos[0] - from.m_Pos[0]);
            cur.m_Pos[1] = from.m_Pos[1] + r * (layer.m_Target.m_Pos[1] - from.m_Pos[1]);
            cur.m_Pos[2] = from.m_Pos[2] + r * (layer.m_Target.m_Pos[2] - from.m_Pos[2]);
        }
        f32 a = atan2f(from.m_Dir[0], from.m_Dir[1]);
        f32 b = atan2f(layer.m_Target.m_Dir[0], layer.m_Target.m_Dir[1]);
        while (a - b > 3.1415927f) {
            a -= 6.2831855f;
        }
        while (a - b < -3.1415927f) {
            a += 6.2831855f;
        }
        a += r * (b - a);
        cur.m_Dir[0] = nn::util::SinEst(a);
        cur.m_Dir[1] = nn::util::CosEst(a);
        cur.m_Distance = from.m_Distance + r * (layer.m_Target.m_Distance - from.m_Distance);
        cur.m_Angle = from.m_Angle + r * (layer.m_Target.m_Angle - from.m_Angle);
        cur.m_Rot = from.m_Rot + r * (layer.m_Target.m_Rot - from.m_Rot);
        cur.m_ShiftXRate = from.m_ShiftXRate + r * (layer.m_Target.m_ShiftXRate - from.m_ShiftXRate);
    }
    // The stack ends at the first layer that is not blending.
    for (s32 i = 0; i <= m_Top; i++) {
        if (!m_Layers[i].m_Blending) {
            m_Top = i;
            break;
        }
    }

    // The view of the bottom layer: the eye m_Distance from the pivot along m_Dir, raised by
    // m_Angle; the look-at the pivot turned about the side axis by m_Rot.
    out->m_FovY = m_Data->m_Projection->m_FovY;
    out->m_Near = near;
    out->m_Far = 1000.0f;
    const RoadCamState& view = m_Play->m_Current;
    if (!view.m_On) {
        out->m_Eye[0] = 0.0f;
        out->m_Eye[1] = 100.0f;
        out->m_Eye[2] = 100.0f;
        out->m_At[0] = 0.0f;
        out->m_At[1] = 0.0f;
        out->m_At[2] = 0.0f;
        return;
    }
    f32 angle = view.m_Angle * 3.141592f / 180.0f;
    f32 flat = view.m_Distance * nn::util::CosEst(angle);
    f32 ex = view.m_Dir[0] * flat;
    f32 ey = view.m_Distance * nn::util::SinEst(angle);
    f32 ez = view.m_Dir[1] * flat;
    out->m_Eye[0] = view.m_Pos[0] + ex;
    out->m_Eye[1] = view.m_Pos[1] + ey;
    out->m_Eye[2] = view.m_Pos[2] + ez;
    // Rodrigues' rotation of the eye-to-pivot vector about the side axis (-dir.z, 0, dir.x).
    f32 rot = view.m_Rot * (3.1415927f / 180.0f);
    f32 s = sinf(rot);
    f32 c = cosf(rot);
    f32 k = 1.0f - c;
    f32 axisLen = sqrtf(view.m_Dir[1] * view.m_Dir[1] + view.m_Dir[0] * view.m_Dir[0]);
    f32 axX = axisLen == 0.0f ? 0.0f : -view.m_Dir[1] / axisLen;
    f32 axZ = axisLen == 0.0f ? 0.0f : view.m_Dir[0] / axisLen;
    f32 axY = 0.0f;
    f32 vx = -ex;
    f32 vy = -ey;
    f32 vz = -ez;
    out->m_At[0] = out->m_Eye[0] + (c + k * axX * axX) * vx + (k * axX * axY - s * axZ) * vy + (k * axX * axZ + s * axY) * vz;
    out->m_At[1] = out->m_Eye[1] + (k * axX * axY + s * axZ) * vx + (c + k * axY * axY) * vy + (k * axY * axZ - s * axX) * vz;
    out->m_At[2] = out->m_Eye[2] + (k * axX * axZ - s * axY) * vx + (k * axY * axZ + s * axX) * vy + (c + k * axZ * axZ) * vz;
}

// 0x71003d51e0
void RoadCamera::reset() {
    // Keeps the name of the bottom layer's curve and its floor height, clears the layers and the
    // tuning, and finds the curve again by name. A requested play model search is taken on.
    RoadPlay* play = m_Play;
    char name[0x40];
    const char* found = nullptr;
    f32 floorY = 0.0f;
    name[0] = '\0';
    if (play->m_Target.m_On && play->m_Target.m_Curve != nullptr) {
        floorY = play->m_Target.m_FloorY;
        strncpy(name, play->m_Target.m_Curve->m_Name, sizeof(name));
        name[sizeof(name) - 1] = '\0';
        found = name;
    }
    bool recover = m_RecoverPlaySearch;
    s32 searchIndex = m_SearchIndex;
    RoadData* data = m_Data;
    play->clear();
    m_Snap = true;
    m_Top = 0;
    m_RecoverPlaySearch = false;
    m_StepLimits[0] = 0.5f;
    m_StepLimits[1] = 0.0f;
    m_StepLimits[2] = 0.39999998f;
    m_StepLimits[3] = 0.79999995f;
    m_BlendWeights[0] = 2.0f;
    m_BlendWeights[1] = 10.0f;
    m_BlendWeights[2] = 10.0f;
    m_BlendWeights[3] = 3.0f;
    m_BlendWeights[4] = 7.0f;
    m_SearchState = 0;
    m_SearchIndex = searchIndex;
    m_Data = data;
    m_SearchFromPlayModel = recover;
    if (found == nullptr || found[0] == '\0' || data == nullptr) {
        return;
    }
    const CRCurve* curve = data->m_Curves;
    RoadPlay* targetPlay = m_Play;
    for (s32 i = 0; i < data->m_CurveCount; i++, curve++) {
        if (strcmp(curve->m_Name, found) == 0) {
            RoadCamState& state = targetPlay->m_Target;
            state.m_Curve = curve;
            state.m_FloorY = floorY;
            state.m_Shift = 0.0f;
            state.m_LimitFlags = 0;
            state.m_Pos[0] = 0.0f;
            state.m_Pos[1] = 0.0f;
            state.m_Pos[2] = 0.0f;
            state.m_Valid = false;
            state.m_On = true;
            return;
        }
    }
}

}  // namespace cam
}  // namespace wld
