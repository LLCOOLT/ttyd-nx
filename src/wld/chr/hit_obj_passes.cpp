// The passes of wld::chr::HitObj::walk (hit_obj.cpp): the faces near the object, then the ground, the
// ceilings and the walls. A unit of its own (from 0x7100902260, 1.0.1, on): main calls the sweeps of
// hit_obj.cpp as functions it knows nothing about. The names are invented after what the code does.

#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>

#include "global/c_collision_scene.h"
#include "global/c_tree_wii_u.h"
#include "script/game.h"
#include "wld/chr/chr.h"
#include "wld/chr/hit_obj_walk.h"
#include "global/c_model_wii_u.h"
#include "math/angle.h"
#include "math/vec3.h"
#include "nn/util/util_MathEst.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace chr {

namespace {

// The part of the scene's mesh that face `face` belongs to (as CCollisionScene::GetFacePartName).
// Early returns: the four results meet in one phi, so the two `- 1`s stay apart as in main.
u32 FindFacePart(const CCollisionScene* scene, u32 face) {
    u32 count = scene->m_Parts.m_Count;
    if (count < 2) {
        return 0;
    }
    if (scene->m_FaceWords != nullptr) {
        return scene->m_FaceWords[face];
    }
    for (u32 i = 1; i != count; i++) {
        if (face < scene->m_Parts.m_FaceStarts[i]) {
            return i - 1;
        }
    }
    return count - 1;
}

// The same, clamped to the part count.
u32 GetFacePart(const CCollisionScene* scene, u32 face) {
    u32 count = scene->m_Parts.m_Count;
    u32 part = FindFacePart(scene, face);
    return count > part ? part : count - 1;
}

// The face of the scene's mesh is of a part whose collision is switched off.
bool IsFacePartDisabled(const CCollisionScene* scene, u32 face) {
    return scene->m_Parts.m_Disabled[GetFacePart(scene, face)] != 0;
}

// The lesser and the greater of two values.
f32 Min(f32 a, f32 b) {
    return b < a ? b : a;
}
f32 Max(f32 a, f32 b) {
    return b > a ? b : a;
}

// The box around the points added to it (name invented).
struct PointBounds {
    PointBounds() : m_Inited(false) {}

    void add(const math::Vec3& p) {
        if (!m_Inited) {
            m_Inited = true;
            m_Low = p;
            m_High = p;
        } else {
            m_Low.set_x((m_Low.get_x() > p.get_x() ? p : m_Low).get_x());
            m_Low.set_y((m_Low.get_y() > p.get_y() ? p : m_Low).get_y());
            m_Low.set_z((m_Low.get_z() > p.get_z() ? p : m_Low).get_z());
            m_High.set_x((m_High.get_x() < p.get_x() ? p : m_High).get_x());
            m_High.set_y((m_High.get_y() < p.get_y() ? p : m_High).get_y());
            m_High.set_z((m_High.get_z() < p.get_z() ? p : m_High).get_z());
        }
    }

    math::Vec3 m_Low;
    math::Vec3 m_High;
    bool m_Inited;
};

// A box of half size `m_Half` in the frame `m_Mtx` (name invented).
struct HitBox {
    math::Vec3 m_Half;
    math::Mtx43 m_Mtx;
};

// Whether the triangle of `face` meets the box (its axes are the world's).
static inline bool TestBoxFace(const HitBox& box, const CFaceHitQuery::Face& face, math::Vec3* normal) {
    nn::util::Vector3fType a = math::Vec3(face.m_Vertices[0]._v) - box.m_Mtx.get_axis_w();
    nn::util::Vector3fType b = math::Vec3(face.m_Vertices[1]._v) - box.m_Mtx.get_axis_w();
    nn::util::Vector3fType c = math::Vec3(face.m_Vertices[2]._v) - box.m_Mtx.get_axis_w();
    f32 depth = 0.0f;
    // FIXME: TestAABBTriangle's sixth argument is the triangle's normal, as here.
    return TestAABBTriangle(&box.m_Half, nullptr, &a, &b, &c, reinterpret_cast<f32*>(normal), &depth);
}

// Notes the faces whose triangle meets the box in `infos` (up to 0x300), but not those of `exclude`;
// returns how many.
static inline u32 NoteBoxFaces(const HitBox& box, const CFaceList& faces, u64 exclude,
                               CFaceHitQuery::FaceInfo* infos) {
    u32 noted = 0;
    math::Vec3 normal(0.0f, 0.0f, 0.0f);
    const CFaceHitQuery::Face* face = faces.m_Faces;
    for (u32 i = faces.m_Count; i != 0; i--, face++) {
        if (vgetq_lane_f32(face->m_Normal._v, 0) == 2.0f || (face->m_Info.m_Attribute & exclude)) {
            continue;
        }
        normal = math::Vec3(face->m_Normal._v);
        if (!TestBoxFace(box, *face, &normal)) {
            continue;
        }
        infos[static_cast<s32>(noted)] = face->m_Info;
        noted++;
        if (!(noted < 0x300)) {
            break;
        }
    }
    return noted;
}

}  // namespace

// Gathers the faces `collect` asks for into `list` (hit_obj.cpp: of another file, main inlines it at the link).
void GatherFaces(HitFaceCollect* collect, CFaceList* list);

// 0x7100902260
bool HitObj::collectNearFaces(const CTreeWiiU* tree, const CCollisionSceneWiiU* scene, u64 exclude, u64 mask) {
    // The body: across the larger of the size's x and z, up from a step below the feet to a step
    // above the top of the body (in the air from the feet, half a step over the top), at the
    // start (nextPos) and at the end (pos) of the move.
    math::Vec3 extent = baseSize;
    HitBox query;
    f32 radius = extent.get_x() < extent.get_z() ? extent.get_z() : extent.get_x();
    extent.set_x(radius);
    extent.set_z(radius);
    HitBox moveBox;
    moveBox.m_Mtx = matrix;
    math::Vec3 start = nextPos;
    f32 step = offsetY;
    // FAKE: branch weight (docs/FAKES.md): main falls into the ground's arm.
    if (__builtin_expect_with_probability(!(m_Airborne | m_Rising), 1, 0.6)) {
        extent.set_y(baseSize.get_y() + step);
        start.set_y(nextPos.get_y() + (extent.get_y() - step));
    } else {
        f32 half = step * 0.5f;
        extent.set_y(baseSize.get_y() + half);
        start.set_y(nextPos.get_y() + extent.get_y());
    }
    math::Vec3 move = pos - nextPos;

    // The feet and the top of the body at both ends of the move.
    f32 top = step + (baseSize.get_y() + baseSize.get_y());
    PointBounds body;
    math::Vec3 point;
    point = nextPos;
    body.add(point);
    point.set_y(nextPos.get_y() + top);
    body.add(point);
    body.add(pos);
    point = pos;
    point.set_y(pos.get_y() + top);
    body.add(point);

    // The move's box: the body's box, a little higher, at both ends.
    math::Vec3 grown;
    grown.set_x(extent.get_x());
    grown.set_y(extent.get_y() * 1.01f);
    grown.set_z(extent.get_z());
    math::Vec3 low = start - grown;
    math::Vec3 high = start + grown;
    PointBounds box;
    box.add(low);
    box.add(high);
    box.add(move + low);
    box.add(move + high);
    math::Vec3 center = (box.m_High + box.m_Low) * 0.5f;
    math::Vec3 boxHalf = (box.m_High - box.m_Low) * 0.5f;

    query.m_Mtx = moveBox.m_Mtx;
    // The octree is searched with the box grown by 0.4 of the radius across and its height again.
    query.m_Half.set_x(extent.get_x() * 0.4f + boxHalf.get_x());
    query.m_Half.set_y(grown.get_y() + boxHalf.get_y());
    query.m_Half.set_z(extent.get_z() * 0.4f + boxHalf.get_z());
    query.m_Mtx.set_axis_w(center);
    moveBox.m_Half = boxHalf;
    moveBox.m_Mtx.set_axis_w(center);

    // Not read: main sets it up behind a guard and leaves only the guard.
    static const math::Vec3 s_Origin(0.0f, 0.0f, 0.0f);

    firstFaceFound = 0;
    firstFaceLeftOut = 0;
    nearInfoList.data = nullptr;
    nearInfoList.size = 0;
    g_CollisionParam.m_NearFacesTested = 0;

    // Up to three gatherings: with the grown box, then, when they find more faces than
    // CollisionParam::m_NearFaceLimit, with the move's box, then with that box halved across.
    s32 found = 0;
    // FAKE: loop pragma (docs/FAKES.md): main has the three gatherings unrolled.
#pragma clang loop unroll(full)
    for (s32 pass = 0; pass < 3; pass++) {
        if (pass == 1) {
            query = moveBox;
        } else if (pass == 2) {
            query.m_Half.set_x(moveBox.m_Half.get_x() * 0.5f);
            query.m_Half.set_z(moveBox.m_Half.get_z() * 0.5f);
        }
        HitFaceCollect collect;
        collect.m_SkipMesh = nullptr;
        collect.m_NoBoxTest = false;
        collect.m_SlopeTest = false;
        collect.m_Count = 0;
        collect.m_LeftOut = 0;
        collect.m_QueryCenter = query.m_Mtx.get_axis_w();
        collect.m_QueryHalf = query.m_Half;
        collect.m_BoxCenter = moveBox.m_Mtx.get_axis_w();
        collect.m_BoxHalf = moveBox.m_Half;
        collect.m_BodyMin = body.m_Low;
        collect.m_BodyMax = body.m_High;
        collect.m_Tree = tree;
        collect.m_Scene = scene;
        collect.m_Obj = this;
        collect.m_Exclude = exclude;
        collect.m_Mask = mask;
        collect.m_UseBounds = true;
        CFaceList list = {faceBuffer.m_Faces, faceBuffer.m_Count};
        GatherFaces(&collect, &list);
        found = collect.m_Count;
        s32 count = std::min(found, static_cast<s32>(faceBuffer.m_Count));
        if (pass == 0) {
            firstFaceFound = found;
            firstFaceLeftOut = collect.m_LeftOut;
            g_CollisionParam.m_NearFacesFound = found;
            g_CollisionParam.m_NearFacesKept = std::max(count, 0);
            g_CollisionParam.m_NearFacesDropped = found - std::max(count, 0);
        }
        faceCount = count;
        faces.m_Count = std::max(count, 1);
        faceLeftOut = collect.m_LeftOut;
        faces.m_Faces = faceBuffer.m_Faces;
        if (found <= g_CollisionParam.m_NearFaceLimit) {
            break;
        }
    }

    // The boxes the walk keeps the object in: the last search box and the move's box.
    boundsHalf = query.m_Half;
    boundsMtx = query.m_Mtx;
    moveBoxHalf = moveBox.m_Half;
    moveBoxMtx = moveBox.m_Mtx;
    g_CollisionParam.m_NearFacesTested = found;
    if (found != 0) {
        // The faces whose triangle meets the move's box (grown by a tenth of the radius across and
        // a fifth of the grown height) are noted for the debug display.
        prevMoveResult = moveResult;
        query.m_Half = math::Vec3(extent.get_x() * 0.1f + boxHalf.get_x(), grown.get_y() * 0.2f + boxHalf.get_y(),
                                  extent.get_z() * 0.1f + boxHalf.get_z());
        query.m_Mtx = moveBox.m_Mtx;
        u32 noted = NoteBoxFaces(query, faces, exclude, nearInfos);
        if (noted != 0) {
            nearInfoList.data = nearInfos;
            nearInfoList.size = noted;
        }
    }
    return found != 0;
}

// Notes the face `query` met in `contact`.
static void SetContactHit(HitObj::Contact* contact, const FaceHit& query) {
    contact->hit = true;
    contact->pad_21 = false;
    contact->normal = math::Vec3(query.m_Normal._v);
    contact->pos = math::Vec3(query.m_Pos._v);
    contact->info = query.m_Info;
}

// Copies `query` to `hit`.
static void SetFaceHit(FaceHit* hit, const FaceHit& query) {
    hit->m_Info = query.m_Info;
    hit->m_Time = query.m_Time;
    hit->m_Normal._v = vsetq_lane_f32(0.0f, query.m_Normal._v, 3);
    hit->m_Pos._v = vsetq_lane_f32(0.0f, query.m_Pos._v, 3);
    hit->m_Work._v = vsetq_lane_f32(0.0f, query.m_Work._v, 3);
}

// The faces of `obj`'s list that face down (ceilings), are not of `exclude` and not of a
// switched-off part of `scene`; -1 after the last.
// External `inline`, not static: ArgumentPromotion would load `exclude` at the call, before the guard.
inline void SelectCeilings(const HitObj* obj, const CCollisionScene& scene, const u64& exclude, s32* indices) {
    u32 faceCount = obj->faceCount;
    s32 count = 0;
    // The guard is written out: the scene's part tables are read only when there are faces.
    if (faceCount != 0) {
        CFaceHitQuery::Face* faces = obj->faces.m_Faces;
        u64 mask = exclude;
        u32 partCount = scene.m_Parts.m_Count;
        const u16* faceWords = scene.m_FaceWords;
        const u32* faceStarts = scene.m_Parts.m_FaceStarts;
        u32 lastPart = partCount - 1;
        const u32* disabled = scene.m_Parts.m_Disabled;
        u32 i = 0;
        do {
            indices[count] = -1;
            const CFaceHitQuery::Face& face = faces[static_cast<s32>(i)];
            if (vgetq_lane_f32(face.m_Normal._v, 0) == 2.0f || (face.m_Info.m_Attribute & mask) ||
                vgetq_lane_f32(face.m_Normal._v, 1) >= 0.0f) {
                continue;
            }
            if (face.m_Info.m_Mesh == -1) {
                // FAKE: keep partCount and faceWords loop-variant for SimpleLoopUnswitch while hoisted.
                FAKE_VALUE2(partCount, faceWords);
                u32 faceIdx = face.m_Info.m_Face;
                u32 part;
                if (partCount < 2) {
                    part = 0;
                } else if (faceWords != nullptr) {
                    part = faceWords[faceIdx];
                } else {
                    part = lastPart;
                    for (u32 j = 1; j != partCount; j++) {
                        if (faceStarts[j] > faceIdx) {
                            part = j - 1;
                            break;
                        }
                    }
                }
                if (!(partCount > part)) {
                    part = lastPart;
                }
                if (disabled[part] != 0) {
                    continue;
                }
            }
            indices[count++] = i;
        } while (++i != faceCount);
    }
    indices[count] = -1;
}

// FAKE: nn::util::CosEst written out with `y` hidden from the debug info (docs/FAKES.md): its
// DBG_VALUEs keep the A57 FP load balancing from choosing main's registers in GroundRing::check.
__attribute__((always_inline)) static inline f32 RingCosEst(f32 radian) {
    f32 sign;
    f32 x = nn::util::detail::ReduceRadian(&sign, radian);
    f32 x2 = x * x;
    __attribute__((nodebug)) f32 y = nn::util::detail::CosCoefficients[0];
    y = nn::util::detail::CosCoefficients[1] - y * x2;
    y = x2 * y - nn::util::detail::CosCoefficients[2];
    y = nn::util::detail::CosCoefficients[3] + x2 * y;
    y = x2 * y - nn::util::detail::CosCoefficients[4];
    y = x2 * y + 1.0f;
    return sign * y;
}

// 0x71009031e8
bool GroundRing::check() {
    m_Obj->ringChecked = true;
    // A ray down through the ring at (c, s) about the centre.
    auto ray = [this](f32 c, f32 s, FaceHit* hit) {
        math::Vec3 start = m_Center;
        start.set_x(c * m_Radius + start.get_x());
        start.set_z(start.get_z() + m_Radius * s);
        math::Vec3 end = start;
        start.set_y(start.get_y() + m_Up);
        end.set_y(end.get_y() - m_Length);
        return HitSegmentFaces(start, end, reinterpret_cast<CFaceHitQuery*>(hit), m_Faces, nullptr, m_Indices, 0, 0);
    };
    for (s32 i = 0; i < 8; i++) {
        f32 angle = (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180) * (i * 180.0f * 0.125f);
        f32 cos = RingCosEst(angle);
        f32 sin = nn::util::SinEst(angle);
        // The ray on this side of the centre (from m_Up above it to m_Length below) and the one
        // opposite.
        FaceHit near;
        if (!ray(cos, sin, &near)) {
            continue;
        }
        FaceHit far;
        if (!ray(-cos, -sin, &far)) {
            continue;
        }
        // Both floors within half the step height of each other; the lower one counts.
        f32 dy = vgetq_lane_f32(near.m_Pos._v, 1) - vgetq_lane_f32(far.m_Pos._v, 1);
        if (std::fabs(dy) > m_Obj->offsetY * 0.5f) {
            continue;
        }
        const FaceHit& lower = far.m_Time > near.m_Time ? far : near;
        f32 time = lower.m_Time;
        if (m_Found && !(time < m_Time)) {
            continue;
        }
        m_Found = true;
        m_Info = lower.m_Info;
        m_Time = time;
        m_Normal._v = vsetq_lane_f32(0.0f, lower.m_Normal._v, 3);
        m_Pos._v = vsetq_lane_f32(0.0f, lower.m_Pos._v, 3);
        reinterpret_cast<nn::util::Vector3fType*>(m_Work)->_v = vsetq_lane_f32(0.0f, lower.m_Work._v, 3);
    }
    bool found = m_Found;
    if (found) {
        // The ground contact and the first probe stand on it.
        HitObj::Contact& ground = m_Obj->groundContact;
        ground.hit = true;
        ground.pad_21 = false;
        ground.normal = m_Normal;
        ground.pos = m_Pos;
        ground.info = m_Info;

        HitObj::Contact& contact = m_Obj->contacts[0];
        contact.hit = true;
        contact.pad_21 = false;
        contact.normal = m_Normal;
        contact.pos = m_Pos;
        contact.info = m_Info;
        m_Obj->ringFound = true;
    }
    return found;
}

// 0x7100904140
bool HitObj::resolveGround(f32 dy, const CTreeWiiU* tree, const CCollisionSceneWiiU* scene,
                           const math::Vec3& moveDir, const u64& exclude, GroundHit* out) {
    (void)tree;
    (void)moveDir;
    math::Vec3 start;
    math::Vec3 end;
    FaceHit query;
    // Two frames turned 45 degrees each way about y; main builds them and never reads them.
    math::Mtx43 turnLeft;
    math::Mtx43 turnRight;
    f32 degree = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
    turnLeft.SetRotate(math::Vec3(degree * 0.0f, degree * 45.0f, degree * 0.0f));
    turnRight.SetRotate(math::Vec3(degree * 0.0f, degree * -45.0f, degree * 0.0f));
    math::Vec3 center = matrix.get_axis_w();
    HitFaceSelection floors;
    bool air = m_Airborne || m_Rising;
    bool meshesOnly = air && dy > 0.0f;
    f32 fall = -dy;
    floors.clear();
    floors.selectFloors(this, scene, exclude, false, meshesOnly);
    const s32* indices = floors.m_Indices;
    for (s32 i = 0; i < contactCount; i++) {
        contacts[i].reset();
    }
    groundContact.reset();
    out->m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);

    // The rays reach the half height and the step height below the centre while airborne (to
    // the feet), twice the step height on the ground (the step down a walk follows).
    f32 upY = std::max(fall, 0.0f);
    f32 length = baseSize.get_y() + ((m_Airborne || m_Rising ? offsetY : offsetY + offsetY) + 0.0001f);
    f32 best = 1e7f;
    u64 attribute = 0;
    math::Vec3 hitPos(0.0f, 0.0f, 0.0f);
    bool found = false;
    if (!groundContactOnly) {
        for (s32 i = 0; i < contactCount; i++) {
            // From where the probe was before the vertical move.
            math::Vec3 base;
            base = center + contacts[i].offset;
            start = base;
            start.set_y(base.get_y() + upY);
            end = base + contacts[i].dir * length;
            query.m_Info.m_Attribute = 0;
            if (!HitSegmentFaces(start, end, reinterpret_cast<CFaceHitQuery*>(&query), faces, nullptr, indices,
                                 0, 0)) {
                continue;
            }
            // The highest floor (met first) is the ground.
            if (query.m_Time < best) {
                SetContactHit(&groundContact, query);
                best = query.m_Time;
                attribute = query.m_Info.m_Attribute;
                hitPos = math::Vec3(query.m_Pos._v);
            }
            found = true;
            Contact& contact = contacts[i];
            contact.hit = true;
            contact.pad_21 = false;
            contact.normal = reinterpret_cast<const math::Vec3&>(query.m_Normal);
            contact.pos = reinterpret_cast<const math::Vec3&>(query.m_Pos);
            contact.info = query.m_Info;
        }
        if (!found && groundRingRadius > 0.0f) {
            // No probe stands: the ring of rays around the centre, from the bottom of the
            // shape before the move.
            GroundRing ring(groundRingRadius, this, faces, indices, center, upY - baseSize.get_y(), length);
            found = ring.check();
            if (found) {
                query.m_Info = ring.m_Info;
                query.m_Time = ring.m_Time;
                query.m_Normal._v = vsetq_lane_f32(0.0f, ring.m_Normal._v, 3);
                query.m_Pos._v = vsetq_lane_f32(0.0f, ring.m_Pos._v, 3);
                query.m_Work._v =
                    vsetq_lane_f32(0.0f, reinterpret_cast<const nn::util::Vector3fType*>(ring.m_Work)->_v, 3);
                best = query.m_Time;
                attribute = query.m_Info.m_Attribute;
                hitPos._v = vsetq_lane_f32(0.0f, query.m_Pos._v, 3);
            }
        }
    } else {
        // Only along the ground contact's ray.
        start = groundContact.offset;
        start.set_y(start.get_y() + upY);
        end = groundContact.offset + groundContact.dir * length;
        if (HitSegmentFaces(start, end, reinterpret_cast<CFaceHitQuery*>(&query), faces, nullptr, indices, 0, 0) &&
            query.m_Time < 1e7f) {
            best = query.m_Time;
            attribute = query.m_Info.m_Attribute;
            hitPos = math::Vec3(query.m_Pos._v);
            SetContactHit(&groundContact, query);
            SetContactHit(&contacts[0], query);
            found = true;
        }
    }
    if (!groundContact.hit) {
        // Nothing to stand on: the ground contact still notes the floor up to 1000 below.
        start = groundContact.offset;
        end = start;
        end.set_y(start.get_y() - 1000.0f);
        if (HitSegmentFaces(start, end, reinterpret_cast<CFaceHitQuery*>(&query), faces, nullptr, indices, 0, 0)) {
            SetContactHit(&groundContact, query);
        }
    }
    if (found) {
        out->m_Time = best;
        out->m_Attribute = attribute;
        out->m_Pos = hitPos;
    }
    return found;
}

void HitObj::growForHead() {
    math::Vec3 lift(0.0f, baseSize.get_y() + offsetY * 0.5f, 0.0f);
    f32 grownY = baseSize.get_y() + offsetY * 0.49f;
    size = baseSize;
    baseSize.set_y(grownY);
    matrix.set_axis_w(pos + lift);
}

// 0x7100902fe0
bool HitObj::checkHead(const CCollisionScene* scene, u64 exclude, FaceHit* out) {
    s32 indices[0x301];
    SelectCeilings(this, *scene, exclude, indices);
    // From the feet to the top of the head: the step height and twice the half height.
    math::Vec3 start(pos);
    f32 step = offsetY;
    f32 height = baseSize.get_y();
    math::Vec3 end(pos);
    end.set_y(step + (height + height) + end.get_y());
    FaceHit query;
    if (!HitSegmentFaces(start, end, reinterpret_cast<CFaceHitQuery*>(&query), faces, nullptr, indices, 0, 0) ||
        !(query.m_Time < 1e7f)) {
        return false;
    }
    if (out != nullptr) {
        SetFaceHit(out, query);
    }
    return true;
}

// 0x7100902ce0
bool HitObj::checkHeadBump(f32 floorY, const CTreeWiiU* tree, const CCollisionSceneWiiU* scene,
                          const math::Vec3& move, const u64& exclude, HeadBumpHit* out) {
    (void)tree;
    f32 rise = move.get_y();
    out->m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
    s32 indices[0x301];
    SelectCeilings(this, *scene, exclude, indices);
    math::Vec3 center = matrix.get_axis_w();
    f32 best = 1e7f;
    bool found = false;
    math::Vec3 hitPos(0.0f, 0.0f, 0.0f);
    for (s32 i = 0; i < 5; i++) {
        const Contact& probe = headProbes[i];
        math::Vec3 start;
        math::Vec3 base;
        // From the probe before the move (not below `floorY`) up the half height.
        math::Vec3 reach = probe.dir * baseSize.get_y();
        base = center + probe.offset;
        math::Vec3 end;
        end = base + reach;
        if (rise > 0.0f) {
            base.set_y(base.get_y() - rise);
        }
        math::Vec3 delta = base - move;
        f32 startY = base.get_y();
        if (startY < floorY) {
            startY = floorY;
        }
        start.set_x(delta.get_x());
        start.set_y(startY);
        start.set_z(delta.get_z());
        // FAKE: `query`'s storage is declared before the test, so that its lifetime ends with those of
        // `start` and `end` and the loop keeps a single join block (docs/FAKES.md).
        alignas(FaceHit) u8 storage[sizeof(FaceHit)];
        if (startY >= end.get_y()) {
            continue;
        }
        FaceHit& query = *new (storage) FaceHit;
        if (HitSegmentFaces(start, end, reinterpret_cast<CFaceHitQuery*>(&query), faces, nullptr, indices, 0, 0) &&
            query.m_Time < best) {
            found = true;
            hitPos._v = vsetq_lane_f32(0.0f, query.m_Pos._v, 3);
            SetFaceHit(&out->m_Hit, query);
            best = query.m_Time;
        }
    }
    if (found) {
        out->m_Time = best;
        out->m_Pos = hitPos;
    }
    return found;
}

// 0x7100903e20
// FAKE: noinline (docs/FAKES.md): main calls it three times out of line from HitObj::walk.
__attribute__((noinline)) void HitObj::updateRidePos(const CCollisionSceneWiiU* scene) {
    isResolved = false;
    if (m_Airborne || m_Rising) {
        return;
    }
    s32 count = contactCount;
    if (count < 1) {
        return;
    }
    // The contact pointer and the 64-bit counter are both the source's: the pointer steps before
    // the count's test (add, then subs next to the branch).
    Contact* list = contacts;
    for (u64 i = 0, n = static_cast<u32>(count); i < n; i++, list++) {
        Contact& contact = *list;
        if (!contact.hit || contact.group < 0) {
            continue;
        }
        // Stands on model mesh `group`: the position in the mesh's space, then through its
        // matrices.
        isResolved = true;
        s16 group = contact.group;
        rideMesh = group;
        const CMeshWiiU* mesh = GetModelMesh(scene, group);
        ridePos = pos;
        ridePos.set_y(math::TruncateToPow2(pos.get_y(), -16));
        ridePos -= mesh->m_Origin;
        rideLocal = ridePos;
        math::Mtx43 normal;
        mesh->GetNormalMatrix(&normal);
        ridePos = normal.Transform(ridePos);
        rideWorld = mesh->m_Matrix.Transform(ridePos);
        return;
    }
}

// Enters a face met at `pos` in `contacts`, unless the list is full.
static inline void AddContact(ContactList<MapContact>* contacts, const CFaceHitQuery::FaceInfo& info,
                              const math::Vec3& pos, const math::Vec3& normal) {
    if (static_cast<u64>(static_cast<s64>(contacts->capacity)) != contacts->count) {
        s32 index = static_cast<s32>(contacts->count++);
        MapContact& contact = contacts->data[index];
        contact.info = info;
        contact.pos = pos;
        contact.normal = normal;
    }
}

// The face the first hit of `list` came from, entered in `contacts` (with the hit's normal
// and where it was met), written straight into the buffer (main reads the hit after the count store).
static void AddFirstHit(ContactList<MapContact>* contacts, const HitFaceHitList& list) {
    const HitFaceHit& hit = list.firstHit();
    const CFaceHitQuery::Face* face = hit.m_Face;
    if (face == nullptr) {
        return;
    }
    AddContact(contacts, face->m_Info, hit.m_Pos, hit.m_Normal);
}

// 0x71009022a4
void HitFaceSelection::selectWalls(HitObj* obj, const CCollisionScene* scene, u64 exclude, bool slopeCheck,
                                   bool unused) {
    (void)unused;
    m_Count = 0;
    m_HasWater = false;
    m_Obj = obj;
    CFaceHitQuery::Face* faces = obj->faces.m_Faces;
    u32 faceMax = obj->faces.m_Count;
    m_Faces.m_Faces = faces;
    m_Faces.m_Count = faceMax;
    f32 floorY = g_CollisionParam.m_FloorNormalY;
    bool useWallMin = g_CollisionParam.m_UseWallMinNormalY;
    f32 wallMinY = g_CollisionParam.m_WallMinNormalY;
    for (u32 i = 0; i < obj->faceCount; i++) {
        m_Indices[m_Count] = -1;
        const CFaceHitQuery::Face& face = obj->faces.m_Faces[static_cast<s32>(i)];
        // FAKE: branch weight: main falls into the tests, the skip is the branch.
        if (__builtin_expect_with_probability(vgetq_lane_f32(face.m_Normal._v, 0) == 2.0f, 0, 0.6)) {
            continue;
        }
        if (face.m_Info.m_Attribute & exclude) {
            continue;
        }
        if (m_WaterOnly && !(face.m_Info.m_Attribute & 0x1000000440ull)) {
            continue;
        }
        if (m_SceneOnly && face.m_Info.m_Mesh != -1) {
            continue;
        }
        if (face.m_Info.m_Attribute & 0x1000000000002ull) {
            m_HasWater = true;
        }
        if (slopeCheck) {
            // Upright enough, or of the kinds that always count as walls (bit 23), and never
            // of bit 33.
            f32 normalY = vgetq_lane_f32(obj->faces.m_Faces[static_cast<s32>(i)].m_Normal._v, 1);
            bool upright = (face.m_Info.m_Attribute & (1ull << 23)) != 0 ||
                           (!(floorY < normalY) && (!useWallMin || !(wallMinY > normalY)));
            if (!upright || (face.m_Info.m_Attribute & (1ull << 33))) {
                continue;
            }
        }
        if (face.m_Info.m_Mesh < 0 && IsFacePartDisabled(scene, face.m_Info.m_Face)) {
            continue;
        }
        m_Indices[m_Count++] = i;
    }
    m_Indices[m_Count] = -1;
}

// 0x7100902470
void HitFaceSelection::selectFloors(HitObj* obj, const CCollisionScene* scene, u64 exclude, bool unused,
                                    bool meshesOnly) {
    (void)unused;
    m_Count = 0;
    m_HasWater = false;
    m_Obj = obj;
    CFaceHitQuery::Face* faces = obj->faces.m_Faces;
    u32 faceMax = obj->faces.m_Count;
    m_Faces.m_Faces = faces;
    m_Faces.m_Count = faceMax;
    f32 floorY = g_CollisionParam.m_WalkFloorNormalY;
    for (u32 i = 0; i < obj->faceCount; i++) {
        m_Indices[m_Count] = -1;
        const CFaceHitQuery::Face& face = obj->faces.m_Faces[static_cast<s32>(i)];
        // FAKE: branch weight: main falls into the selection, the skip is the branch.
        if (__builtin_expect_with_probability(vgetq_lane_f32(face.m_Normal._v, 0) == 2.0f ||
                                                  (face.m_Info.m_Attribute & exclude) ||
                                                  !(vgetq_lane_f32(face.m_Normal._v, 1) >= floorY),
                                              0, 0.6)) {
            continue;
        }
        if (meshesOnly) {
            if (face.m_Info.m_Mesh < 0) {
                continue;
            }
        } else if (face.m_Info.m_Mesh < 0 && IsFacePartDisabled(scene, face.m_Info.m_Face)) {
            continue;
        }
        m_Indices[m_Count++] = i;
    }
    m_Indices[m_Count] = -1;
}

// 0x710090264c
bool SweepProbes(f32 rise, CeilingHit* out, HitObj* obj, const CCollisionSceneWiiU* scene, u64 exclude,
                 const HitFaceSelection* selection, const math::Vec3& from) {
    // The capsule stands on the step height over `from` and reaches the top of the body plus the
    // rise. Its probes (SweepProbeFaces) have half of 0.9 x minRadius for radius.
    f32 bottom = obj->offsetY;
    f32 top = bottom + (obj->baseSize.get_y() + obj->baseSize.get_y()) + rise;
    math::Vec3 center = from;
    center.set_y(bottom + center.get_y());
    f32 radius = obj->minRadius * 0.9f;
    // The first test is the whole capsule; when it meets a face, four halvings between the step
    // height (clear) and the full top (blocked) follow.
    bool met = false;
    f32 clear = bottom;
    f32 blocked = top;
    f32 height = top;
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 5; i++) {
        HitFaceHitList list = MakeHitList();
        list.m_Exclude = exclude;
        list.m_Height = height - bottom;
        SweepProbeFaces(radius, &list, center, selection);
        bool hit = !list.m_Hits.empty() && list.m_FirstTime < 1.0f;
        if (i == 0) {
            met = hit;
        }
        if (hit) {
            // The face met last is the one kept.
            const HitFaceHit& hitFace = list.m_Hits[list.m_First];
            out->m_Info = hitFace.m_Face->m_Info;
            const CFaceHitQuery::Face* face = hitFace.m_Face;
            out->m_Normal.set_x(vgetq_lane_f32(face->m_Normal._v, 0));
            out->m_Normal.set_y(vgetq_lane_f32(face->m_Normal._v, 1));
            out->m_Normal.set_z(vgetq_lane_f32(face->m_Normal._v, 2));
            blocked = height;
        } else {
            clear = height;
            if (i == 0) {
                return met;
            }
        }
        height = (clear + blocked) * 0.5f;
    }
    out->m_Depth = clear - top;
    (void)scene;
    return met;
}

// Notes in obj->moveResult the side `push` moved the object to, along its largest axis: 1 or 2
// for -x or +x, 4 or 8 for -y or +y, 0x10 or 0x20 for -z or +z.
static inline __attribute__((always_inline)) void NotePushSide(HitObj* obj, const math::Vec3& push) {
    f32 x = push.get_x();
    f32 y = push.get_y();
    f32 z = push.get_z();
    if (x == 0.0f && y == 0.0f && z == 0.0f) {
        return;
    }
    f32 ax = std::fabs(x);
    f32 ay = std::fabs(y);
    f32 az = std::fabs(z);
    if (ax > ay) {
        if (ax > az) {
            obj->moveResult = obj->moveResult | (x > 0.0f ? 2 : 1);
        }
    }
    if (ay > ax) {
        if (ay > az) {
            obj->moveResult = obj->moveResult | (y > 0.0f ? 8 : 4);
        }
    }
    if (az > ax) {
        if (az > ay) {
            obj->moveResult = obj->moveResult | (z > 0.0f ? 0x20 : 0x10);
        }
    }
}

// Whether a hit of `list` is on a face of the kinds `kinds`.
static bool HasHitOfKinds(const HitFaceHitList& list, u64 kinds) {
    s32 count = static_cast<s32>(list.m_Hits.size());
    for (s32 i = 0; i < count; i++) {
        const CFaceHitQuery::Face* face = list.m_Hits.data()[i].m_Face;
        if (face != nullptr && (face->m_Info.m_Attribute & kinds)) {
            return true;
        }
    }
    return false;
}

// `push` added to `sum` in x and z.
static inline void AddAcross(math::Vec3* sum, const math::Vec3& push) {
    sum->set_x(sum->get_x() + push.get_x());
    sum->set_z(sum->get_z() + push.get_z());
}

// Neither rising nor in the air.
inline bool IsGrounded(const HitObj* obj) {
    bool air = obj->m_Airborne;
    bool rise = obj->m_Rising;
    return !(air || rise);
}

// `v` without its height.
inline math::Vec3 Across(const math::Vec3& v) {
    math::Vec3 flat;
    flat = math::Vec3(v.get_x(), 0.0f, v.get_z());
    return flat;
}

// 0x7100903fb0
bool PushOutOfWalls(HitObj* obj, const math::Vec3& moveDir, const math::Vec3* prevPos,
                    const HitFaceSelection* selection, f32 dy, f32 fall, f32 floorY, const u64& exclude,
                    math::Vec3* push, bool* blocked, u32 pass) {
    *blocked = false;
    // Walking on the ground, tested where the object stands: pushes back against each other
    // within 10 degrees, or a start inside a face, block the walk.
    bool walking = false;
    if (prevPos == nullptr && !(moveDir.get_x() == 0.0f && moveDir.get_y() == 0.0f && moveDir.get_z() == 0.0f)) {
        walking = IsGrounded(obj);
    }
    // The heights above the feet the sphere's centre runs between: from 0.45 to the step height
    // for the step pass, from the step height up the body (twice the half height) for the front
    // pass, up half of it for the others.
    math::Vec3 center;
    f32 step = obj->offsetY;
    f32 half = obj->baseSize.get_y();
    f32 body[3] = {step, step + half, step + (half + half)};
    f32 middle[2] = {step, step + half};
    f32 feet[2] = {g_CollisionParam.m_StepBottom, step};
    center._v = nn::util::neon::VectorZero();
    u64 kinds = exclude;
    f32 radius = obj->maxRadius;
    f32 limit = obj->minRadius;
    f32* range;
    s32 top;
    switch (pass) {
    default:
        range = middle;
        top = 1;
        break;
    case WALL_PASS_FRONT:
        range = body;
        top = 2;
        break;
    case WALL_PASS_STEP: {
        // The step sphere grows with the time the object has stood still.
        f32 scale = g_CollisionParam.m_StepScaleMax;
        if (g_CollisionParam.m_StepGrowTime > 0.0f) {
            f32 low = g_CollisionParam.m_StepScaleMin;
            f32 t = obj->stayTime / g_CollisionParam.m_StepGrowTime;
            if (t > 1.0f) {
                t = 1.0f;
            }
            scale = low + (scale - low) * (t * (2.0f - t));
            scale = std::fmin(std::fmax(scale, 0.0f), 1.0f);
        }
        radius *= scale;
        if (obj->noStepWalls || radius <= 0.0f) {
            return false;
        }
        limit *= scale;
        range = feet;
        top = 1;
        break;
    }
    }
    // In the air the body reaches down to a tenth of the step height; Bowser's hip attack in
    // the 2D stages keeps it 5.2 up.
    if (!IsGrounded(obj) && !obj->fallFromWalk) {
        range[0] *= 0.1f;
    }
    if (obj->hipAttack && obj->koopa2D && range[1] > 5.2f) {
        range[0] = 5.2f;
    }
    // The capsule covers the vertical move too.
    f32 span = range[top] - range[0] - fall;
    f32 height = span > 0.0f ? std::fabs(dy) + span : 0.0f;

    // The sweep where the object stands, then once more after a push across (`across`).
    math::Vec3 total(0.0f, 0.0f, 0.0f);
    bool across = true;
    bool hit = false;
    bool inside = false;
    s32 i = 0;
    while (i < 2 && across) {
        bool first = i == 0;
        HitFaceHitList list = MakeHitList();
        list.m_Height = height;
        list.m_MinY = floorY;
        list.m_Exclude = kinds;
        list.setBody(obj->size.get_x(), obj->size.get_z(), obj->slopeTime, obj->slopeSet);
        math::Vec3 pos = obj->pos;
        math::Vec3 base;
        base.set_y(pos.get_y() + range[0]);
        base.set_x(total.get_x() + pos.get_x());
        base.set_z(total.get_z() + pos.get_z());
        math::Vec3 lowered = base;
        lowered.set_y(base.get_y() + dy);
        center._v = (dy < 0.0f ? lowered : base)._v;
        list.sweepSphere(radius, center, IsGrounded(obj), selection, 0);
        across = false;
        if (!list.m_Hits.empty() && list.m_FirstTime < 1.0f) {
            // Left by the `break` after a push; every other way out clears `across` again.
            do {
                list.sortHits(moveDir, prevPos == nullptr);
                AddFirstHit(&obj->walls, list);
                if (!(kinds & 0x8000)) {
                    obj->wallKind15 = HasHitOfKinds(list, 0x8000);
                    obj->wallWater = HasHitOfKinds(list, 0x1000000440ull);
                }
                math::Vec3 p = list.m_Push;
                bool wedged = list.m_Inside;
                obj->wallTouched = true;
                math::Vec3 sum = total + p;
                if (!first && total.Dot(Across(p)) < 0.0f) {
                    // The second push goes back against the first: a corner. Walking straight
                    // into it (within 10 degrees) blocks the walk.
                    math::Vec3 a = total;
                    math::Vec3 b = Across(p);
                    if (walking && a.Dot(b) / (a.Length() * b.Length()) <=
                                       -nn::util::CosEst(nn::util::DegreeToRadian(10.0f))) {
                        *blocked = true;
                    }
                    // The pushes taken back and forth onto each other (8 times, the last
                    // halved) until both walls are left.
                    total.set_x(sum.get_x());
                    total.set_z(sum.get_z());
                    for (s32 i = 8; i != 0; i--) {
                        math::Vec3 back = math::Vec3(0.0f, 0.0f, 0.0f) - b;
                        math::Vec3 onto;
                        Project(&onto, back, a);
                        if (i == 1) {
                            onto *= 0.5f;
                        }
                        AddAcross(&total, onto);
                        a = b;
                        b = onto;
                    }
                } else {
                    f32 x = p.get_x();
                    f32 z = p.get_z();
                    total.set_x(total.get_x() + x);
                    total.set_z(total.get_z() + z);
                    if (first) {
                        if (wedged) {
                            inside = true;
                            *blocked = true;
                        }
                    } else if (wedged && walking) {
                        *blocked = true;
                    }
                    if (x != 0.0f || z != 0.0f) {
                        hit = true;
                        across = true;
                        break;
                    }
                }
                across = false;
            } while (false);
        }
        i++;
    }

    if (inside && prevPos != nullptr) {
        // Started inside a face after a step: back to where the step started.
        math::Vec3 back = *prevPos - obj->pos;
        total.set_x(back.get_x());
        total.set_z(back.get_z());
        if (back.get_x() != 0.0f && back.get_z() != 0.0f) {
            hit = true;
        }
    }
    if (hit) {
        // A push is at most 0.95 of the smaller radius (from where the step started).
        f32 maxPush = limit * 0.95f;
        f32 maxSquared = maxPush * maxPush;
        if (prevPos == nullptr) {
            f32 length = total.get_x() * total.get_x() + total.get_z() * total.get_z();
            if (length > maxSquared) {
                f32 scale = maxPush / std::sqrt(length);
                total.set_x(total.get_x() * scale);
                total.set_z(total.get_z() * scale);
            }
        } else {
            math::Vec3 d = (obj->pos + total) - *prevPos;
            f32 length = d.LengthSquared();
            if (length > maxSquared) {
                f32 scale = maxPush / std::sqrt(length);
                total = (*prevPos + d * scale) - obj->pos;
            }
        }

        // Up to four settling sweeps against the water walls only, each push added, until one
        // does not push.
        math::Vec3 from = total + obj->pos;
        math::Vec3 settle(0.0f, 0.0f, 0.0f);
        bool settled = false;
        bool more = true;
        for (u32 count = 0; more && count < 4; count++) {
            HitFaceHitList list = MakeHitList();
            list.m_Height = height;
            list.m_MinY = floorY;
            list.m_Exclude = kinds;
            math::Vec3 at;
            at.set_y(obj->pos.get_y() + range[0]);
            at.set_x(from.get_x() + settle.get_x());
            at.set_z(from.get_z() + settle.get_z());
            center._v = at._v;
            list.setBody(obj->size.get_x(), obj->size.get_z(), obj->slopeTime, obj->slopeSet);
            bool grounded = IsGrounded(obj);
            list.m_Settle = true;
            list.sweepSphere(radius, center, grounded, selection, 0x1000000440ull);
            if (!list.m_Hits.empty() && list.m_FirstTime < 1.0f) {
                list.sortHits(moveDir, false);
                AddFirstHit(&obj->walls, list);
                settled = true;
                math::Vec3 p = list.m_Push;
                if (p.get_x() == 0.0f && p.get_z() == 0.0f) {
                    more = false;
                } else {
                    AddAcross(&settle, p);
                }
            }
        }
        if (settled) {
            math::Vec3 moved = (from + settle) - obj->pos;
            total = moved;
            total.set_y(0.0f);
            f32 limitSquared = limit * limit;
            f32 length = moved.get_x() * moved.get_x() + moved.get_z() * moved.get_z();
            if (length > limitSquared) {
                f32 scale = limit / std::sqrt(length);
                total.set_x(moved.get_x() * scale);
                total.set_z(moved.get_z() * scale);
            }
        }
    }
    *push = math::Vec3(total.get_x(), 0.0f, total.get_z());
    obj->wallPush = *push;
    return true;
}

// Cuts `walls` down to the faces of the water kinds and of bit 15 (0x1000008440).
static void KeepWaterWalls(HitFaceSelection* walls) {
    s32 count = walls->m_Count;
    s32 kept = 0;
    for (s32 i = 0; i < count; i++) {
        s32 index = walls->m_Indices[i];
        if (index < 0) {
            break;
        }
        if (walls->m_Faces.m_Faces[index].m_Info.m_Attribute & 0x1000008440ull) {
            if (i != kept) {
                walls->m_Indices[kept] = index;
            }
            kept++;
        }
    }
    walls->m_Count = kept;
    walls->m_Indices[kept] = -1;
}

// Whether a face of `walls` is of the kinds `kinds`.
static bool HasWallOfKinds(const HitFaceSelection* walls, u64 kinds) {
    const CFaceHitQuery::Face* faces = walls->m_Faces.m_Faces;
    for (s32 i = 0; i < walls->m_Count; i++) {
        s32 index = walls->m_Indices[i];
        if (index < 0) {
            break;
        }
        if (faces[index].m_Info.m_Attribute & kinds) {
            return true;
        }
    }
    return false;
}

// The object takes its stuck size (stuckSize) and the radii from it.
static void ShrinkToStuckSize(HitObj* obj) {
    math::Vec3 size = obj->stuckSize;
    f32 x = size.get_x();
    f32 z = size.get_z();
    obj->maxRadius = x < z ? z : x;
    obj->minRadius = z < x ? z : x;
    obj->baseSize = size;
    obj->size = size;
}

// Whether the object may still take its stuck size.
inline bool CanShrink(const HitObj* obj, bool shrunk) {
    return obj->shrinkWhenStuck && !shrunk;
}

// The object is stuck in the walls: the stuck size first (when allowed), then the kinds of bit 14
// left out for 60 frames, then the water walls only. False once it came to the last.
inline bool EscapeStuck(HitObj* obj, bool* shrunk, bool* escalated, u64* passExclude, u64* ceilingExclude,
                        u64* groundExclude, bool* slopeWall, u64 slopeWallAttribute, HitFaceSelection* walls,
                        bool* waterOnly) {
    obj->stuck = true;
    if (CanShrink(obj, *shrunk)) {
        ShrinkToStuckSize(obj);
        *shrunk = true;
        return true;
    }
    if (!(*escalated || g_CollisionParam.m_StuckWaterOnly)) {
        *passExclude |= 0x4000;
        *ceilingExclude |= 0x4000;
        *groundExclude |= 0x4000;
        if (*slopeWall && (slopeWallAttribute & 0x4000)) {
            *slopeWall = false;
        }
        obj->extraExcludeTime = 60.0f;
        *escalated = true;
        return true;
    }
    KeepWaterWalls(walls);
    *waterOnly = true;
    *passExclude &= ~0x8000ull;
    return false;
}

// 0x7100904c90
void ResolveWalls(f32 moveLength, f32 dy, f32 fall, f32 floorY, bool* shrunk, math::Vec3* shrunkSize, HitObj* obj,
                  const CCollisionSceneWiiU* scene, u64* passExclude, u64* ceilingExclude, u64* groundExclude,
                  bool* slopeWall, HitFaceSelection* walls, bool* waterOnly, bool* pushed, bool* cornered,
                  u64 slopeWallAttribute, math::Vec3 from, math::Vec3 flatMove, math::Vec3 moveDir,
                  bool moved) {
    (void)scene;
    *shrunk = false;
    *shrunkSize = obj->size;
    // Each time the body is found inside the walls the walk first takes the stuck size (when
    // allowed), then leaves out the kinds of bit 14 for 60 frames, then keeps only the water
    // walls.
    bool escalated = false;
    bool onSlopeWall = *slopeWall;
    if (IsGrounded(obj) || onSlopeWall) {
        // Up to three tries to get the body (the capsule from the step height up twice the half
        // height, of the larger radius) out of the walls it stands in.
        for (s32 i = 0; i < 3; i++) {
            // The hit list lives only until the inside test is known.
            bool inside = false;
            {
                u64 exclude = *passExclude;
                f32 offsetY = obj->offsetY;
                f32 height = obj->baseSize.get_y() + obj->baseSize.get_y();
                HitFaceHitList list = MakeHitList();
                list.m_Height = height;
                list.m_Exclude = exclude;
                list.setBody(obj->size.get_x(), obj->size.get_z(), obj->slopeTime, obj->slopeSet);
                math::Vec3 center = obj->pos;
                center.set_y(center.get_y() + offsetY);
                list.sweepSphere(obj->maxRadius, center, IsGrounded(obj), walls, 0);
                if (!list.m_Hits.empty() && list.m_FirstTime < 1.0f) {
                    math::Vec3 none(0.0f, 0.0f, 0.0f);
                    list.sortHits(none, true);
                    inside = list.m_Inside;
                }
            }
            if (!inside) {
                break;
            }
            obj->stuck = true;
            if (CanShrink(obj, *shrunk)) {
                ShrinkToStuckSize(obj);
                *shrunk = true;
            } else if (!(escalated || g_CollisionParam.m_StuckWaterOnly)) {
                *passExclude |= 0x4000;
                *ceilingExclude |= 0x4000;
                *groundExclude |= 0x4000;
                if (*slopeWall && (slopeWallAttribute & 0x4000)) {
                    *slopeWall = false;
                }
                obj->extraExcludeTime = 60.0f;
                escalated = true;
            } else {
                KeepWaterWalls(walls);
                *waterOnly = true;
                *passExclude &= ~0x8000ull;
            }
        }
    }

    if (!obj->checkSide) {
        // The sides are not tested: the whole move at once. The start position is carried along.
        obj->pos += flatMove;
        math::Vec3 next;
        next = obj->nextPos;
        obj->pos = (obj->pos - from) + next;
        obj->nextPos = obj->pos;
    } else {
        if (!moved) {
            g_CollisionParam.m_ExtraExcludeTime = obj->extraExcludeTime;
            return;
        }
        // The move across in 1 to 8 sub-steps of about a quarter of the smaller radius; after
        // each the front pass (PushOutOfWalls) pushes the body out of the walls. Step 0 tests
        // the start; a sub-step whose last push still points along the move is not taken and
        // one more is added.
        math::Vec3 start;
        start = obj->pos;
        f32 steps = std::floor(moveLength / (obj->minRadius * 0.25f));
        steps = std::fmin(std::fmax(steps, 1.0f), 8.0f);
        s8 count = static_cast<s8>(steps);
        math::Vec3 step = flatMove / static_cast<f32>(static_cast<s32>(steps));
        math::Vec3 subStep = step;
        math::Vec3 push(0.0f, 0.0f, 0.0f);
        if (count >= 0) {
            bool clearAtStart = false;
            s32 halvings = 0;
            s32 i = 0;
            bool pushedLast = false;
            s32 extra = 0;
            do {
                math::Vec3 prev(0.0f, 0.0f, 0.0f);
                const math::Vec3* prevPtr = nullptr;
                if (i == 0) {
                    bool water = *waterOnly;
                    if (IsGrounded(obj) && water) {
                        continue;
                    }
                } else {
                    prev = obj->pos;
                    prevPtr = &prev;
                    if (pushedLast && subStep.Dot(push) > 0.0f) {
                        extra = 1;
                    } else {
                        obj->pos += subStep;
                    }
                }
                math::Vec3 before = push;
                bool pushedBefore = pushedLast;
                bool blocked = false;
                if (!PushOutOfWalls(obj, moveDir, prevPtr, walls, dy, fall, floorY, *passExclude, &push, &blocked,
                                    WALL_PASS_FRONT)) {
                    pushedLast = false;
                    continue;
                }
                if (!blocked) {
                    NotePushSide(obj, push);
                    if (push.get_x() != 0.0f || push.get_y() != 0.0f || push.get_z() != 0.0f) {
                        pushedLast = true;
                        obj->pos += push;
                        *pushed = true;
                    } else {
                        pushedLast = false;
                        clearAtStart |= i == 0;
                    }
                    continue;
                }
                if (i == 0 && IsGrounded(obj)) {
                    // Blocked where it stands on the ground: no push.
                    push = math::Vec3(0.0f, 0.0f, 0.0f);
                    pushedLast = false;
                    continue;
                }
                // Blocked: back to before the sub-step.
                pushedLast = false;
                if (prevPtr != nullptr) {
                    obj->pos = *prevPtr;
                    push = math::Vec3(0.0f, 0.0f, 0.0f);
                }
                bool slope = *slopeWall;
                bool water = *waterOnly;
                bool stuck = slope || i == 0;
                bool escape = stuck && !water;
                if (escape) {
                    // The stuck size, more kinds left out, or the water walls only, and the move
                    // starts over.
                    if (EscapeStuck(obj, shrunk, &escalated, passExclude, ceilingExclude, groundExclude, slopeWall,
                                    slopeWallAttribute, walls, waterOnly)) {
                        push = before;
                        pushedLast = pushedBefore;
                    } else {
                        obj->stuckKind15 = HasWallOfKinds(walls, 0x8000);
                        obj->stuckWater = HasWallOfKinds(walls, 0x1000000440ull);
                        pushedLast = false;
                    }
                    if (i > 0) {
                        pushedLast = false;
                        i = 0;
                        clearAtStart = false;
                        push = math::Vec3(0.0f, 0.0f, 0.0f);
                        obj->pos = start;
                    }
                    i--;
                    continue;
                }
                if (slope) {
                    *cornered = true;
                } else if (clearAtStart && i == 1 && halvings == 0) {
                    // The first sub-step is tried again at half its length.
                    halvings = 1;
                    clearAtStart = true;
                    subStep *= 0.5f;
                    push = before;
                    pushedLast = pushedBefore;
                    i = 0;
                    continue;
                }
                *pushed = true;
                break;
            } while (i++ < extra + count);
        }
        math::Vec3 next;
        next = obj->nextPos;
        math::Vec3 carried;
        carried = obj->pos - from;
        obj->pos = next + carried;
        obj->nextPos = obj->pos;
    }
    obj->updateProbes();
    g_CollisionParam.m_ExtraExcludeTime = obj->extraExcludeTime;
}

// 0x71009060b0
void ResolveStep(f32 dy, f32 fall, f32 floorY, HitObj* obj, const CCollisionSceneWiiU* scene,
                 const HitFaceSelection* walls, bool* pushed, u64 passExclude, u64 ceilingExclude,
                 u64 groundExclude, bool waterOnly, math::Vec3 from, bool moved) {
    (void)scene;
    (void)ceilingExclude;
    (void)groundExclude;
    if (obj->checkSide) {
        bool stepBlocked = false;
        math::Vec3 push(0.0f, 0.0f, 0.0f);
        // On the ground the low step sphere pushes the feet off the risers.
        bool air = obj->m_Airborne;
        bool rise = obj->m_Rising;
        bool grounded = !(air || rise);
        if (grounded && !obj->noStepPass) {
            math::Vec3 none(0.0f, 0.0f, 0.0f);
            if (PushOutOfWalls(obj, none, nullptr, walls, dy, fall, floorY, passExclude, &push, &stepBlocked,
                               WALL_PASS_STEP)) {
                if (push.get_x() != 0.0f || push.get_y() != 0.0f || push.get_z() != 0.0f) {
                    *pushed = true;
                }
                obj->pos = obj->pos + push;
                obj->nextPos = obj->pos;
                obj->updateProbes();
                NotePushSide(obj, push);
            }
        }
        // Standing still, the body is pushed out where it stands (or put back at the start).
        bool frontBlocked = false;
        if (!moved) {
            // The zero direction is a temporary: a scoped local's lifetime end would give the
            // !moved branches their own join, and GVN would then forward frontBlocked on the moved path.
            if (!PushOutOfWalls(obj, math::Vec3(0.0f, 0.0f, 0.0f), nullptr, walls, dy, fall, floorY, passExclude,
                                &push, &frontBlocked, WALL_PASS_FRONT)) {
                obj->nextPos = from;
                obj->startPos = from;
                obj->pos = from;
                obj->updateProbes();
            } else {
                obj->pos = obj->pos + push;
                obj->nextPos = obj->pos;
                obj->updateProbes();
                NotePushSide(obj, push);
                if (push.get_x() != 0.0f || push.get_y() != 0.0f || push.get_z() != 0.0f) {
                    *pushed = true;
                }
            }
        }
        // Logical or: SimplifyCFG speculates the frontBlocked load, which drops its range (the `and #1`).
        g_CollisionParam.m_WallsBlocked = stepBlocked || frontBlocked;
    }
    if (waterOnly && !*pushed) {
        obj->stuckInWalls = true;
    }
}

// 0x7100905a78
void CollectSceneFaces(HitFaceCollect* collect, CFaceList* out, HitFaceBounds* bounds) {
    const CTreeWiiU* tree = collect->m_Tree;
    const HitObj* obj = collect->m_Obj;
    bool grounded = true;
    if (obj != nullptr) {
        bool air = obj->m_Airborne;
        bool rise = obj->m_Rising;
        grounded = !(air || rise);
    }
    const CCollisionSceneWiiU* scene = collect->m_Scene;
    u64 mask = collect->m_Mask;
    u64 exclude = collect->m_Exclude;
    bool useBounds = collect->m_UseBounds;
    math::Vec3 center = collect->m_QueryCenter;
    math::Vec3 half = collect->m_QueryHalf;
    CTreeNode* node = nullptr;
    CTreeNode* root = tree->m_Root;
    if (root == nullptr) {
        return;
    }
    // The box's centre must lie in the root cell, grown by the box's width, on the tree's axes
    // (0: x and z, 1: x and y, 2: z and y, else all three).
    f32 cx = center.get_x();
    f32 cy = center.get_y();
    f32 cz = center.get_z();
    f32 width = half.get_x() * 2.0f;
    f32 reach = width + root->m_Size;
    const math::Vec3& rootCenter = root->m_Center;
    bool inside;
    s32 dim = tree->m_Dimension;
    if (dim == 2) {
        inside = rootCenter.get_z() - reach <= cz && rootCenter.get_z() + reach >= cz &&
                 rootCenter.get_y() - reach <= cy && rootCenter.get_y() + reach >= cy;
    } else if (dim == 0) {
        inside = rootCenter.get_x() - reach <= cx && rootCenter.get_x() + reach >= cx &&
                 rootCenter.get_z() - reach <= cz && rootCenter.get_z() + reach >= cz;
    } else if (dim == 1) {
        inside = rootCenter.get_x() - reach <= cx && rootCenter.get_x() + reach >= cx &&
                 rootCenter.get_y() - reach <= cy && rootCenter.get_y() + reach >= cy;
    } else {
        inside = rootCenter.get_x() - reach <= cx && rootCenter.get_x() + reach >= cx &&
                 rootCenter.get_y() - reach <= cy && rootCenter.get_y() + reach >= cy &&
                 rootCenter.get_z() - reach <= cz && rootCenter.get_z() + reach >= cz;
    }
    if (!inside) {
        return;
    }
    // The cell of the tree no smaller than the box that holds its centre.
    FindTreeNode(width, cx, cy, cz, tree->m_Dimension, root, &node);
    if (node == nullptr || scene->m_Mesh.m_FaceCount == 0 || node->m_Faces.m_Count == 0) {
        return;
    }
    math::Vec3 min = center - half;
    math::Vec3 max = center + half;
    u32 count = node->m_Faces.m_Count;
    for (u32 i = 0; i != count; i++) {
        u32 index = i < node->m_Faces.m_Count ? node->m_Faces.m_Data[i] : 0xffffffff;
        // Faces of a switched-off part, of `exclude`, or (with a mask) not of it are left out.
        u32 part = FindFacePart(scene, index);
        if (scene->m_Parts.m_Disabled[scene->m_Parts.m_Count > part ? part : scene->m_Parts.m_Count - 1] != 0) {
            continue;
        }
        u32 clamped = scene->m_Parts.m_Count > part ? part : scene->m_Parts.m_Count - 1;
        u64 attribute = scene->m_Parts.m_Attributes[clamped];
        if (attribute & exclude) {
            continue;
        }
        if (mask != 0 && (attribute & mask) == 0) {
            continue;
        }
        // The face's box (moved up by its part's offset) must meet the box.
        f32 offsetY = scene->m_PartOffsetY[part];
        const CCollisionScene::FaceBox& box = scene->m_FaceBoxes[index];
        if (box.m_Min.get_x() > max.get_x() || min.get_x() > box.m_Max.get_x() || box.m_Min.get_z() > max.get_z() ||
            min.get_z() > box.m_Max.get_z()) {
            continue;
        }
        if (max.get_y() < box.m_Min.get_y() + offsetY || min.get_y() > box.m_Max.get_y() + offsetY) {
            continue;
        }
        const CMeshT::Face& tri = scene->m_Mesh.m_Faces[index];
        if (useBounds) {
            bounds->testBox(box.m_Min, box.m_Max);
        }
        math::Vec3 a;
        math::Vec3 b;
        math::Vec3 c;
        std::memcpy(&a, scene->m_Mesh.m_Vertices[tri.m_Indices[0]].m_Pos, sizeof(a));
        std::memcpy(&b, scene->m_Mesh.m_Vertices[tri.m_Indices[1]].m_Pos, sizeof(b));
        std::memcpy(&c, scene->m_Mesh.m_Vertices[tri.m_Indices[2]].m_Pos, sizeof(c));
        a.set_y(offsetY + a.get_y());
        b.set_y(offsetY + b.get_y());
        c.set_y(offsetY + c.get_y());
        math::Vec3 normal = *reinterpret_cast<const math::Vec3*>(tri.m_Normal);
        if (collect->m_SlopeTest) {
            f32 slope = GetSlopeAngle(normal);
            if (!(slope >= g_CollisionParam.m_SlopeAngleMin && slope <= g_CollisionParam.m_SlopeAngleMax)) {
                continue;
            }
        }
        // FIXME: TestBoxTriangle's last argument is the triangle's normal.
        if (!collect->m_NoBoxTest &&
            !TestBoxTriangle(center, a, b, c, collect->m_QueryHalf, reinterpret_cast<f32*>(&normal))) {
            continue;
        }
        // The face, and its back too for the two-sided kinds (bit 5); `behind` notes that the
        // box's centre lies behind the side written. (-0.0f keeps the store's compare apart from
        // the one checkFace gets, as main has it; see docs/FAKES.md.)
        f32 side = (center - a).Dot(normal);
        u32 partCount = scene->m_Parts.m_Count;
        u32 word = scene->m_Parts.m_Flags[partCount > part ? part : partCount - 1];
        bool front = side < 0.0f;
        if (useBounds) {
            bounds->checkFace(normal, attribute, side < 0.0f, grounded);
        }
        if (bounds->m_LeftOut) {
            collect->m_LeftOut++;
        } else {
            if (collect->m_Count < out->m_Count) {
                bool behind = side < -0.0f;
                SetFaceTriangle(static_cast<s32>(collect->m_Count) + out->m_Faces, normal, a, b, c);
                CFaceHitQuery::Face* face = static_cast<s32>(collect->m_Count) + out->m_Faces;
                face->m_Info.m_Mesh = -1;
                face->m_Info.m_Behind = behind;
                face->m_Info.m_Reversed = false;
                face->m_Info.m_Attribute = attribute;
                face->m_Info.m_PartWord = word;
                face->m_Info.m_Face = index;
            }
            collect->m_Count++;
        }
        if (!(attribute & (1ull << 5))) {
            continue;
        }
        normal = math::Vec3(0.0f, 0.0f, 0.0f) - *reinterpret_cast<const math::Vec3*>(tri.m_Normal);
        bool behind = !front;
        if (useBounds) {
            bounds->checkFace(normal, attribute, behind, grounded);
        }
        if (bounds->m_LeftOut) {
            collect->m_LeftOut++;
            continue;
        }
        if (collect->m_Count < out->m_Count) {
            SetFaceTriangle(static_cast<s32>(collect->m_Count) + out->m_Faces, normal, a, c, b);
            CFaceHitQuery::Face* face = static_cast<s32>(collect->m_Count) + out->m_Faces;
            face->m_Info.m_Mesh = -1;
            face->m_Info.m_Behind = behind;
            face->m_Info.m_Attribute = attribute;
            face->m_Info.m_Reversed = true;
            face->m_Info.m_PartWord = word;
            face->m_Info.m_Face = index;
        }
        collect->m_Count++;
    }
}

// HitFaceBounds::testBox, checkFace and SetFaceTriangle: CollectModelFaces has them inlined, CollectSceneFaces calls them.
static inline void TestBounds(HitFaceBounds* bounds, const math::Vec3& min, const math::Vec3& max) {
    bounds->m_Above = min.get_y() > bounds->m_BoxMax.get_y();
    bounds->m_Below = max.get_y() < bounds->m_BoxMin.get_y();
    bounds->m_Outside = false;
    if (min.get_x() > bounds->m_Max.get_x() || max.get_x() < bounds->m_Min.get_x() || min.get_z() > bounds->m_Max.get_z() ||
        max.get_z() < bounds->m_Min.get_z()) {
        bounds->m_Outside = true;
    }
}

static inline void CheckFaceBounds(HitFaceBounds* bounds, const math::Vec3& normal, u64 attribute, bool behind,
                                   bool grounded) {
    bounds->m_LeftOut = false;
    // Never the water kinds.
    if (attribute & 0x1000000440ull) {
        return;
    }
    // A face whose box lies outside the body's across, with the box's centre behind it, is left
    // out by its slope: on the ground when it is at least CollisionParam's lower slope angle, in
    // the air when it is between the two.
    if (bounds->m_Outside && behind) {
        f32 angle = GetSlopeAngle(normal);
        if (!grounded ? (angle >= g_CollisionParam.m_SlopeAngleMin && angle <= g_CollisionParam.m_SlopeAngleMax)
                      : angle >= g_CollisionParam.m_SlopeAngleMin) {
            bounds->m_LeftOut = true;
            return;
        }
    }
    // One above the move's box is left out when it faces up more than m_UpperFaceNormalY, one
    // below it when it is too steep to stand on.
    if (bounds->m_Above && !(normal.get_y() <= g_CollisionParam.m_UpperFaceNormalY)) {
        bounds->m_LeftOut = true;
    } else if (bounds->m_Below && !(normal.get_y() >= g_CollisionParam.m_WalkFloorNormalY)) {
        bounds->m_LeftOut = true;
    }
}

static inline void WriteFaceTriangle(CFaceHitQuery::Face* face, const math::Vec3& normal, const math::Vec3& a,
                                     const math::Vec3& b, const math::Vec3& c) {
    *reinterpret_cast<math::Vec3*>(&face->m_Normal) = normal;
    *reinterpret_cast<math::Vec3*>(&face->m_Vertices[0]) = a;
    *reinterpret_cast<math::Vec3*>(&face->m_Vertices[1]) = b;
    *reinterpret_cast<math::Vec3*>(&face->m_Vertices[2]) = c;
}

// The slope of a face in degrees, 0 for a flat floor (GetSlopeAngle, which main has inlined here down to
// the octant table).
static inline f32 NormalSlope(const math::Vec3& normal) {
    f32 x = normal.get_x();
    f32 z = normal.get_z();
    f32 h = std::sqrt(x * x + z * z);
    return math::CalcDir(h, -normal.get_y());
}

// Whether the triangle a, b, c meets the box `center` +- `half`: its box first.
static inline bool TestTriangle(const math::Vec3& center, const math::Vec3& a, const math::Vec3& b,
                                const math::Vec3& c, const nn::util::Vector3fType& half, math::Vec3* normal) {
    nn::util::Vector3fType ra = a - center;
    nn::util::Vector3fType rb = b - center;
    nn::util::Vector3fType rc = c - center;
    math::Vec3 da(ra._v);
    math::Vec3 db(rb._v);
    math::Vec3 dc(rc._v);
    math::Vec3 limit(half._v);
    if (Min(Min(da.get_x(), db.get_x()), dc.get_x()) > limit.get_x() ||
        Max(Max(da.get_x(), db.get_x()), dc.get_x()) < -limit.get_x() ||
        Min(Min(da.get_y(), db.get_y()), dc.get_y()) > limit.get_y() ||
        Max(Max(da.get_y(), db.get_y()), dc.get_y()) < -limit.get_y() ||
        Min(Min(da.get_z(), db.get_z()), dc.get_z()) > limit.get_z() ||
        Max(Max(da.get_z(), db.get_z()), dc.get_z()) < -limit.get_z()) {
        return false;
    }
    f32 t;
    // FIXME: TestAABBTriangle's first argument is the half size and its sixth the triangle's normal.
    return TestAABBTriangle(&half, nullptr, &ra, &rb, &rc, reinterpret_cast<f32*>(normal), &t);
}

// Whether the box of half size `half` reaches `mesh`, `offset` from the mesh's centre to the box's.
static inline bool TestMeshBox(const CMeshWiiU& mesh, bool scaled, const math::Vec3& offset, const math::Vec3& half) {
    if (mesh.m_IsTransformed) {
        // A turned mesh: the box must reach the mesh's bounding sphere. The gap from the box
        // to the centre is taken through the normal matrix when the mesh is also scaled.
        math::Vec3 size(half);
        math::Vec3 gap;
        gap.set_x(std::fmax(std::fabs(offset.get_x()) - size.get_x(), 0.0f));
        gap.set_y(std::fmax(std::fabs(offset.get_y()) - size.get_y(), 0.0f));
        gap.set_z(std::fmax(std::fabs(offset.get_z()) - size.get_z(), 0.0f));
        if (scaled) {
            math::Mtx43 normalMatrix;
            mesh.GetNormalMatrix(&normalMatrix);
            gap = normalMatrix.Transform(gap);
        }
        if (!(gap.LengthSquared() <= mesh.m_Radius * mesh.m_Radius)) {
            return false;
        }
    } else {
        // Otherwise the box must meet the mesh's box grown by a tenth (its half size taken
        // through the matrix when the mesh is scaled).
        math::Vec3 meshHalf;
        meshHalf = mesh.m_HalfSize;
        if (scaled) {
            math::Vec3 size = mesh.m_Matrix.Transform(meshHalf);
            meshHalf = math::Vec3(std::fabs(size.get_x()), std::fabs(size.get_y()), std::fabs(size.get_z()));
        }
        math::Vec3 reach = meshHalf + half;
        f32 reachX = reach.get_x() * 1.1f;
        f32 reachY = reach.get_y() * 1.1f;
        f32 reachZ = reach.get_z() * 1.1f;
        if (offset.get_x() < -reachX || offset.get_x() > reachX || offset.get_y() < -reachY ||
            offset.get_y() > reachY || offset.get_z() < -reachZ || offset.get_z() > reachZ) {
            return false;
        }
    }
    return true;
}

// 0x71009060c8
void CollectModelFaces(HitFaceCollect* collect, CFaceList* out, HitFaceBounds* bounds) {
    const CCollisionSceneWiiU* scene = collect->m_Scene;
    const HitObj* obj = collect->m_Obj;
    bool grounded = true;
    if (obj != nullptr) {
        bool air = obj->m_Airborne;
        bool rise = obj->m_Rising;
        grounded = !(air || rise);
    }
    const math::Vec3& half = collect->m_QueryHalf;
    nn::util::Vector3fType boxHalf = half;
    math::Vec3 center = collect->m_QueryCenter;
    const CMeshWiiU* skipMesh = collect->m_SkipMesh;
    u64 mask = collect->m_Mask;
    u64 exclude = collect->m_Exclude;
    bool useBounds = collect->m_UseBounds;
    s32 total = scene->GetMeshCount();
    math::Vec3 min = center - half;
    math::Vec3 max = center + half;
    // Which side of a face the object is on is taken from its start across, at the box's height.
    math::Vec3 sideFrom = center;
    if (obj != nullptr) {
        sideFrom = obj->nextPos;
        sideFrom.set_y(center.get_y());
    }
    // The meshes the scene's grid lists for the box; all of them without a grid, or when it
    // lists none.
    CCollisionScene::FaceLists::List entries;
    if (scene->m_FaceLists != nullptr) {
        entries = scene->m_FaceLists->GetEntries(min, max);
    }
    bool all;
    u32 count;
    if (entries.empty()) {
        all = true;
        count = scene->GetMeshCount();
    } else {
        all = false;
        count = entries.size();
    }
    for (u32 i = 0; i != count; i++) {
        s32 index = all ? static_cast<s32>(i) : static_cast<s32>(entries[static_cast<s32>(i)]);
        if (index >= total) {
            continue;
        }
        const CMeshWiiU* mesh = GetModelMesh(scene, index);
        if (mesh->m_Disabled) {
            continue;
        }
        if (mesh->m_Attribute & exclude) {
            continue;
        }
        if (mask != 0 && (mesh->m_Attribute & mask) == 0) {
            continue;
        }
        if (skipMesh != nullptr && skipMesh == mesh) {
            continue;
        }
        // The box's centre in the mesh's space (its vertices are kept relative to m_Origin), and
        // from the mesh's centre.
        math::Vec3 local = center - mesh->m_Origin;
        math::Vec3 offset = local - mesh->m_WorldCenter;
        bool scaled = mesh->m_IsScaled;
        bool transformed = mesh->m_IsTransformed;
        if (!TestMeshBox(*mesh, scaled, offset, half)) {
            continue;
        }
        bool moved = scaled || transformed;
        for (u32 f = 0; f < mesh->m_FaceCount; f++) {
            const CMeshT::Face& tri = mesh->m_Faces[f];
            math::Vec3 a = *reinterpret_cast<const math::Vec3*>(mesh->m_Vertices[tri.m_Indices[0]].m_Pos);
            math::Vec3 b = *reinterpret_cast<const math::Vec3*>(mesh->m_Vertices[tri.m_Indices[1]].m_Pos);
            math::Vec3 c = *reinterpret_cast<const math::Vec3*>(mesh->m_Vertices[tri.m_Indices[2]].m_Pos);
            math::Vec3 normal = *reinterpret_cast<const math::Vec3*>(tri.m_Normal);
            if (moved) {
                a = mesh->m_Matrix.Transform(a);
                b = mesh->m_Matrix.Transform(b);
                c = mesh->m_Matrix.Transform(c);
                if (mesh->m_IsNonUniform) {
                    // A stretched mesh: the normal again from the triangle, straight up when it
                    // has no area.
                    math::Vec3 across = (b - a).Cross(c - a);
                    if (!across.Normalize()) {
                        across = math::Vec3(0.0f, 1.0f, 0.0f);
                    }
                    normal = across;
                } else if (transformed) {
                    normal = mesh->m_InvMatrix.Transform(normal);
                }
            }
            if (collect->m_SlopeTest) {
                f32 slope = NormalSlope(normal);
                if (!(slope >= g_CollisionParam.m_SlopeAngleMin) || !(slope <= g_CollisionParam.m_SlopeAngleMax)) {
                    continue;
                }
            }
            // Its box must meet the box, then the triangle.
            if (!TestTriangle(local, a, b, c, boxHalf, &normal)) {
                continue;
            }
            // The triangle in the world.
            f32 side = (sideFrom - mesh->m_Origin - a).Dot(normal);
            math::Vec3 worldA = a + mesh->m_Origin;
            math::Vec3 worldB = b + mesh->m_Origin;
            math::Vec3 worldC = c + mesh->m_Origin;
            u64 attribute = mesh->m_Attribute;
            u32 word = mesh->m_Flags;
            if (useBounds) {
                PointBounds box;
                box.add(worldA);
                box.add(worldB);
                box.add(worldC);
                TestBounds(bounds, box.m_Low, box.m_High);
                CheckFaceBounds(bounds, normal, attribute, side < 0.0f, grounded);
            }
            if (bounds->m_LeftOut) {
                collect->m_LeftOut++;
            } else {
                if (collect->m_Count < out->m_Count) {
                    WriteFaceTriangle(static_cast<s32>(collect->m_Count) + out->m_Faces, normal, worldA, worldB, worldC);
                    CFaceHitQuery::Face* face = static_cast<s32>(collect->m_Count) + out->m_Faces;
                    face->m_Info.m_Behind = side < 0.0f;
                    face->m_Info.m_Mesh = index;
                    face->m_Info.m_Reversed = false;
                    face->m_Info.m_Attribute = attribute;
                    face->m_Info.m_PartWord = word;
                    face->m_Info.m_Face = f;
                }
                collect->m_Count++;
            }
            // The back of the two-sided kinds (bit 5).
            if (!(attribute & (1ull << 5))) {
                continue;
            }
            normal = math::Vec3(0.0f, 0.0f, 0.0f) - normal;
            bool behind = !(side < 0.0f);
            if (useBounds) {
                CheckFaceBounds(bounds, normal, attribute, behind, grounded);
            }
            if (bounds->m_LeftOut) {
                collect->m_LeftOut++;
                continue;
            }
            if (collect->m_Count < out->m_Count) {
                WriteFaceTriangle(static_cast<s32>(collect->m_Count) + out->m_Faces, normal, worldA, worldC, worldB);
                CFaceHitQuery::Face* face = static_cast<s32>(collect->m_Count) + out->m_Faces;
                face->m_Info.m_Mesh = index;
                face->m_Info.m_Behind = behind;
                face->m_Info.m_Reversed = true;
                face->m_Info.m_Attribute = attribute;
                face->m_Info.m_PartWord = word;
                face->m_Info.m_Face = f;
            }
            collect->m_Count++;
        }
    }
}

// 0x71009070b0
void HitFaceBounds::testBox(const math::Vec3& min, const math::Vec3& max) {
    TestBounds(this, min, max);
}

// 0x710090717c
void HitFaceBounds::checkFace(const math::Vec3& normal, u64 attribute, bool behind, bool grounded) {
    CheckFaceBounds(this, normal, attribute, behind, grounded);
}

// 0x7100907130: the points come by value in v0-v3 (Vector3fType, not math::Vec3, whose copy constructor
// makes it an indirect argument).
bool TestBoxTriangle(nn::util::Vector3fType center, nn::util::Vector3fType a, nn::util::Vector3fType b,
                     nn::util::Vector3fType c, const math::Vec3& halfSize, f32* normal) {
    nn::util::Vector3fType va = {vsubq_f32(a._v, center._v)};
    nn::util::Vector3fType vb = {vsubq_f32(b._v, center._v)};
    nn::util::Vector3fType vc = {vsubq_f32(c._v, center._v)};
    f32 t;
    return TestAABBTriangle(&halfSize, nullptr, &va, &vb, &vc, normal, &t);
}

// 0x7100907368
void SetFaceTriangle(CFaceHitQuery::Face* face, const math::Vec3& normal, const math::Vec3& a,
                     const math::Vec3& b, const math::Vec3& c) {
    WriteFaceTriangle(face, normal, a, b, c);
}

// 0x7100907410
void FindTreeNode(f32 size, f32 x, f32 y, f32 z, s32 plane, CTreeNode* node, CTreeNode** found) {
    if (*found != nullptr) {
        return;
    }
    // Down into the first child of at least `size` that holds the point on the plane's axes.
    bool bigChild = false;
    for (u32 i = 0; i < CTreeNode::CHILD_MAX; i++) {
        CTreeNode* child = node->m_Children[i];
        if (child == nullptr || !(child->m_Size >= size)) {
            continue;
        }
        f32 half = child->m_Size;
        const math::Vec3& c = child->m_Center;
        bool holds;
        if (plane == 2) {
            holds = c.get_z() - half <= z && z <= c.get_z() + half && c.get_y() - half <= y &&
                    y <= c.get_y() + half;
        } else if (plane == 1) {
            holds = c.get_x() - half <= x && x <= c.get_x() + half && c.get_y() - half <= y &&
                    y <= c.get_y() + half;
        } else if (plane == 0) {
            holds = c.get_x() - half <= x && x <= c.get_x() + half && c.get_z() - half <= z &&
                    z <= c.get_z() + half;
        } else {
            holds = c.get_x() - half <= x && x <= c.get_x() + half && c.get_y() - half <= y &&
                    y <= c.get_y() + half && c.get_z() - half <= z && z <= c.get_z() + half;
        }
        if (holds) {
            FindTreeNode(size, x, y, z, plane, child, found);
            if (*found != nullptr) {
                return;
            }
        }
        bigChild = true;
    }
    // No child of that size: this node.
    if (!bigChild) {
        *found = node;
    }
}

// 0x7100907590
f32 GetSlopeAngle(const math::Vec3& normal) {
    // The angle of (horizontal length, y) from straight up, by the octant table of angleABf.
    f32 x = normal.get_x();
    f32 z = normal.get_z();
    f32 h = std::sqrt(x * x + z * z);
    return angleABf(0.0f, 0.0f, h, -normal.get_y());
}

}  // namespace chr
}  // namespace wld
