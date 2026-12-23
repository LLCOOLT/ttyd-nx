// The collision object that follows a character (wld::chr::HitObj) and its walk through the
// map's faces. The code sits between the player's WaterUp and HammerKaitenSwing states; none of
// it has RTTI or a name in the binary, so the names are invented after what the code does.
// This file has the object itself, the walk and the sweeps of a sphere or probe through the selected
// faces (main's code up to 0x7100902260, 1.0.1, where the unit's library functions end); the passes
// that use them are in hit_obj_passes.cpp.

#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>

#include "fake.h"
#include "global/c_collision_scene.h"
#include "global/c_tree_wii_u.h"
#include "script/game.h"
#include "wld/chr/chr.h"
#include "wld/chr/hit_obj_walk.h"
#include "global/c_model_wii_u.h"
#include "math/angle.h"
#include "math/axis_rotation.h"
#include "math/vec3.h"
#include "nn/util/util_MathEst.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace chr {

// 0x71008fb55c
// FAKE: noinline: main calls it out of line from Party::Manager wind functions.
__attribute__((noinline)) bool HitShape::Part::isHitMap(f32 scale, Part* part) {
    fld::player::Player* mario = fld::player::g_Manager->find("mario");
    // Only the wind's shape (kind 5).
    if (part == nullptr || part->kind != 5) {
        return false;
    }
    if (part->shape != nullptr) {
        part->shape->sizeRead = true;
    }
    // A segment from Mario, the part's radius times `scale` long (twice over), toward the side he
    // faces across the camera.
    math::Vec3 pos = mario->m_Position;
    f32 length = part->radius * scale;
    f32 y = pos.get_y() + 0.0f;
    f32 dir = mario->m_Dir;
    f32 side = (dir >= 0.0f && dir < 180.0f) ? 270.0f : 90.0f;
    f32 rad = (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180) * side;
    f32 sin = std::sin(rad);
    f32 cos = std::cos(rad);
    f32 endX = pos.get_x() + (length + length) * (cos * 0.0f - sin);
    f32 endZ = pos.get_z() + (sin * 0.0f + cos);
    math::Vec3 end(nn::util::neon::VectorSetLanes(endX, y, 0.0f));
    math::Vec3 start = pos;
    start.set_y(y);
    start.set_z(pos.get_z());
    CollisionResult result;
    CollisionSegment segment;
    segment.m_Start = start;
    end.set_z(endZ);
    segment.m_End = end;
    if (!g_CollisionScene->checkSegment(&result, segment, nullptr, ~2ull)) {
        return false;
    }
    // FAKE: branch weight: it decides the order of the blocks.
    if (__builtin_expect_with_probability(std::strcmp(result.m_Shape, "A_hako_hako") == 0, 0, 0.99)) {
        FAKE_BARRIER();
        return true;
    }
    return false;
}

// Empties `list` over `buffer`. (Provisional name; main inlines it.)
template <class T>
static inline void ResetList(ContactList<T>* list, T* buffer, s32 capacity) {
    list->data = buffer;
    list->capacity = capacity;
    list->count = 0;
}

// 0x71008fc8bc
HitObj::HitObj()
    : maxRadius(0.0f), minRadius(0.0f), slopeTime(0.0f), slopeSet(false), faceBuffer(nullptr, 0), faces(nullptr, 0),
      contacts(nullptr), contactCount(0), extraBuffer() {
    // The vectors, the matrices, the lists and the records of no mesh start through their own
    // constructors. The order of the statements decides the order of main's stores.
    checkUpper = true;
    checkSide = true;
    isResolved = false;
    rideMesh = 0;
    prevPos = math::Vec3(0.0f, 0.0f, 0.0f);
    pushCount = 0;
    offsetY = 0.0f;
    maxRadius = 0.0f;
    groundRingRadius = 0.0f;
    checkLower = true;
    pad_122d0 = false;
    shrinkWhenStuck = false;
    extraExcludeTime = 0.0f;
    slitMode = false;
    rollMode = false;
    shipMode = false;
    hipAttack = false;
    koopa2D = false;
    noStepWalls = false;
    fallFromWalk = false;
    jumpParam = 9999.0f;
    faceCount = 0;
    firstFaceFound = 0;
    faceLeftOut = 0;
    firstFaceLeftOut = 0;
    moveResult = 0;
    pad_12244 = false;
    groundContactOnly = false;
    // The probes: a ring of four (updateProbes places them) at 0.1 of the radius, the head
    // probes at 0.7.
    probeRate = 0.1f;
    probeRateWide = 0.7f;
    contacts = probes;
    contactCount = 4;
    groundContact.normal = math::Vec3(0.0f, 1.0f, 0.0f);
    groundContact.hit = false;
    m_Rising = false;
    m_Airborne = false;
    pad_12ce2 = false;
    pad_12ce3 = false;
    pad_12ce4 = false;
    headBlocked = false;
    noStepPass = false;
    onSlopeWall = false;
    groundHistory = 0;
    stayTime = 0.0f;
    prevMoveResult = 0;
    ringChecked = false;
    ringFound = false;
    stuckInWalls = false;
    wallKind15 = false;
    wallWater = false;
    stuckKind15 = false;
    stuckWater = false;
    stuck = false;
    faceBuffer.m_Faces = faceStorage;
    faceBuffer.m_Count = 0x300;
    wallTouched = false;
    bumpInfo.m_Mesh = -2;
    headInfo.m_Mesh = -2;
    // The contact lists over their buffers.
    ResetList(&ceilings, ceilingBuffer, 8);
    ResetList(&walls, wallBuffer, 16);
    ResetList(&floors, floorBuffer, 8);
    ResetList(&extras, extraBuffer, 8);
}

// Where the object goes for `next`: standing on a model mesh that is switched on and not of the kinds
// of bit 18, it goes where the mesh carried it. (Provisional name; main inlines it.)
static inline math::Vec3 FollowMesh(HitObj* obj, const math::Vec3& next, const math::Vec3& start,
                                    const CCollisionSceneWiiU* scene, f32 step) {
    const CMeshWiiU* mesh;
    if (!obj->isResolved || ((mesh = GetModelMesh(scene, obj->rideMesh))->m_Attribute & (1ull << 18)) ||
        mesh->m_Disabled) {
        math::Vec3 to = next;
        obj->pushCount = 0;
        for (s32 i = 0; i < 4; i++) {
            obj->pushHistory[i] = math::Vec3(0.0f, 0.0f, 0.0f);
        }
        return to;
    }
    math::Vec3 target;
    target = mesh->m_Matrix.Transform(obj->ridePos);
    // FAKE: hides that the fourth lane was just cleared; InstCombine keeps the uncleared vector in a
    // second register otherwise.
    FAKE_VALUE_FP(target._v);
    math::Vec3 move = next - start;
    // On ground flatter than 30 degrees (and a mesh not of bit 43), a carry that is more up or
    // down than across keeps only its height.
    if (!(mesh->m_Attribute & (1ull << 43))) {
        f32 slope = nn::util::RadianToDegree(nn::util::AcosEst(obj->groundContact.normal.get_y()));
        if (slope < 30.0f) {
            math::Vec3 d = target - obj->rideWorld;
            if (d.get_y() * d.get_y() > d.get_x() * d.get_x() + d.get_z() * d.get_z()) {
                target = math::Vec3(obj->rideLocal.get_x(), target.get_y(), obj->rideLocal.get_z());
            }
        }
    }
    // A mesh that did not move leaves the object where it stood on it.
    if (target == obj->rideWorld) {
        target = obj->rideLocal;
    }
    target = target + mesh->m_Origin + move;
    // The mesh's push: from the start to where it carried the object. It is taken only when it
    // rises at least jumpParam (9999 unless the character sets it).
    math::Vec3 push = target - move - obj->nextPos;
    obj->push = push;
    if (push.get_y() < obj->jumpParam) {
        push = math::Vec3(0.0f, 0.0f, 0.0f);
        obj->push = push;
        target = next;
    }
    // Per frame of `step`; then the average of the last four pushes.
    if (step > 0.0f) {
        obj->push /= step;
    }
    if (obj->pushCount == 4) {
        obj->pushHistory[0] = obj->pushHistory[1];
        obj->pushHistory[1] = obj->pushHistory[2];
        obj->pushHistory[2] = obj->pushHistory[3];
    }
    obj->pushCount = obj->pushCount >= 4 ? 4 : obj->pushCount + 1;
    obj->pushHistory[obj->pushCount - 1] = obj->push;
    math::Vec3 sum(0.0f, 0.0f, 0.0f);
    for (s32 i = 0; i < obj->pushCount; i++) {
        sum += obj->pushHistory[i];
    }
    obj->push = sum / static_cast<f32>(obj->pushCount);
    return target;
}

// 0x71008fd04c
// FAKE: noinline: main calls it out of line from HitObj::walk, checkMeshPassThrough, and CheckCTree::_checkMap.
__attribute__((noinline)) void HitObj::begin(const math::Vec3& next, const CCollisionSceneWiiU* scene, u32 flags, f32 step) {
    math::Vec3 start;
    start = pos;
    nextPos = start;
    // With bit 0 of `flags` the object only takes `next`.
    // FAKE: the branch weight lays this arm out first, as main has it.
    if (__builtin_expect_with_probability((flags & 1) != 0, 1, 0.6)) {
        pos = next;
        updateProbes();
        return;
    }
    ringChecked = false;
    ringFound = false;
    stuckInWalls = false;
    wallKind15 = false;
    wallWater = false;
    stuckKind15 = false;
    stuckWater = false;
    stuck = false;
    push = math::Vec3(0.0f, 0.0f, 0.0f);
    prevPos = start;
    math::Vec3 to = FollowMesh(this, next, start, scene, step);
    pos = to;
    updateProbes();
}

// 0x71008fd670
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) void HitObj::updateProbes() {
    // The shape's centre: the step height and the half height above the feet (2.3 above them
    // for the player's usual styles: 1.2 and 1.1).
    math::Vec3 lift(0.0f, offsetY + baseSize.get_y(), 0.0f);
    math::Vec3 center = pos + lift;
    matrix.set_axis_w(center);
    shapeCenter = center;
    // The position is taken back from the centre (rounded through it).
    pos = center - lift;
    if (koopa2D) {
        // Bowser's 2D stages: a row of up to 16 probes along x, about 2.2 apart, over
        // (1 - probeRate) of the size to each side.
        f32 half = (1.0f - probeRate) * baseSize.get_x();
        f32 width = half + half;
        s32 last = static_cast<s32>(std::floor(width / 2.2f) + 1.0f);
        if (last >= 15) {
            last = 15;
        }
        contacts = probes;
        contactCount = last + 1;
        for (s32 i = 0; i < contactCount; i++) {
            contacts[i].offset =
                math::Vec3(width * (static_cast<f32>(i) / static_cast<f32>(last)) - half, 0.0f, 0.0f);
        }
    } else {
        // Four probes close around the centre: the corners of probeRate times the larger of the
        // size's x and z (0.11 from the centre for the player, whose rate is 0.11 / size x).
        f32 x = baseSize.get_x();
        f32 z = baseSize.get_z();
        f32 radius = x < z ? z : x;
        f32 near = radius * probeRate;
        contacts = probes;
        contactCount = 4;
        probes[0].offset = math::Vec3(near, 0.0f, near);
        probes[1].offset = math::Vec3(near, 0.0f, -near);
        probes[2].offset = math::Vec3(-near, 0.0f, -near);
        probes[3].offset = math::Vec3(-near, 0.0f, near);
    }
    // The ground probes look down the frame's y axis, the head probes up it.
    math::Vec3 up(vsetq_lane_f32(0.0f, matrix.get_axis_y()._v, 3));
    math::Vec3 down = math::Vec3(0.0f, 0.0f, 0.0f) - up;
    for (s32 i = 0; i < contactCount; i++) {
        contacts[i].dir = down;
    }
    groundContact.offset = center;
    groundContact.dir = down;
    // The head probes: the corners of probeRateWide times the size (0.77 from the centre for the
    // player) and the centre.
    f32 x = baseSize.get_x() * probeRateWide;
    f32 z = baseSize.get_z() * probeRateWide;
    headProbes[0].offset = math::Vec3(x, 0.0f, z);
    headProbes[1].offset = math::Vec3(x, 0.0f, -z);
    headProbes[2].offset = math::Vec3(-x, 0.0f, -z);
    headProbes[3].offset = math::Vec3(-x, 0.0f, z);
    headProbes[4].offset = math::Vec3(0.0f, 0.0f, 0.0f);
    math::Vec3 axisY = matrix.get_axis_y();
    headProbes[4].dir = axisY;
    headProbes[3].dir = axisY;
    headProbes[2].dir = axisY;
    headProbes[1].dir = axisY;
    // The first one's is the same axis with the second's z.
    // FAKE: the copy is done on integer lanes, and the two assumes (neither lane has the bits of one
    // particular NaN) give both casts a second use, so InstCombine does not fold the z copy away.
    int32x4_t axisBits = vreinterpretq_s32_f32(vsetq_lane_f32(0.0f, matrix.get_axis_y()._v, 3));
    int32x4_t dirBits = vreinterpretq_s32_f32(headProbes[1].dir._v);
    __builtin_assume(axisBits[0] != 0x7fffffff);
    __builtin_assume(dirBits[2] != 0x7fffffff);
    *reinterpret_cast<int32x4_t*>(&headProbes[0].dir) = vsetq_lane_s32(vgetq_lane_s32(dirBits, 2), axisBits, 2);
}

// 0x71008fd8e8
// FAKE: noinline: main calls it out of line from its 9 callers.
__attribute__((noinline)) void HitObj::setPos(const math::Vec3& p) {
    pos = p;
    nextPos = p;
    startPos = p;
    pos = p;
    updateProbes();
    isResolved = false;
    clearPushes();
    pushCount = 0;
    prevPos = pos;
    for (s32 i = 0; i < contactCount; i++) {
        contacts[i].reset();
    }
    groundContact.reset();
}

// The nearest face of the mesh that the segment p-q (in the mesh's space) crosses from the front:
// where on the segment, and the face's normal. (Provisional name; main inlines it.)
// FAKE: always_inline, so that it is inlined at every use, as in main.
static inline __attribute__((always_inline)) bool CheckMeshFaces(const CMeshWiiU* mesh, const math::Vec3& p,
                                                                 const math::Vec3& q, f32* hitAt,
                                                                 math::Vec3* normal) {
    math::Vec3 dir = q - p;
    if (dir.LengthSquared() == 0.0f) {
        return false;
    }
    bool found = false;
    f32 best = 1e11f;
    u32 faceCount = mesh->m_FaceCount;
    for (u32 f = 0; f < faceCount; f++) {
        const CMeshT::Face& tri = mesh->m_Faces[f];
        const math::Vec3& faceNormal = *reinterpret_cast<const math::Vec3*>(tri.m_Normal);
        if (dir.Dot(faceNormal) >= 0.0f) {
            continue;
        }
        const nn::util::Vector3fType* v0 =
            reinterpret_cast<const nn::util::Vector3fType*>(&mesh->m_Vertices[tri.m_Indices[0]]);
        const nn::util::Vector3fType* v1 =
            reinterpret_cast<const nn::util::Vector3fType*>(&mesh->m_Vertices[tri.m_Indices[1]]);
        const nn::util::Vector3fType* v2 =
            reinterpret_cast<const nn::util::Vector3fType*>(&mesh->m_Vertices[tri.m_Indices[2]]);
        f32 at = 0.0f;
        if (!IntersectSegmentTriangle(&p, &q, v0, v1, v2, &at)) {
            continue;
        }
        if (!(at < best) || !(at > 0.0f)) {
            continue;
        }
        best = at;
        *hitAt = at;
        *normal = faceNormal;
        found = true;
    }
    return found;
}

// 0x71008fda20
// FAKE: weak: keeps the unread first argument, which main passes.
__attribute__((weak)) bool HitObj::checkMeshPassThrough(const void* unused, HitObj* obj, const CCollisionSceneWiiU* scene, u64 exclude) {
    (void)unused;
    math::Vec3 target = obj->nextPos;
    math::Vec3 move = obj->pos - target;
    s32 count = scene->GetMeshCount();
    if (count < 1) {
        return false;
    }
    // The nearest crossing so far (as a fraction of the segment, below 1), the mesh and the
    // face's normal (in the mesh's space).
    f32 nearest = 1.0f;
    math::Vec3 hitPos = target;
    math::Vec3 hitNormal(0.0f, 0.0f, 0.0f);
    const CMeshWiiU* hitMesh = nullptr;
    // Once a mesh of the water kinds is crossed, only those count.
    bool waterHit = false;
    // Where the last crossed face was met; CheckMeshFaces leaves it alone when there is none.
    f32 hitAt;
    for (s32 i = 0; i != count; i++) {
        // FIXME: GetWork is not const.
        CMeshWiiU* mesh = const_cast<CMeshWiiU*>(GetModelMesh(scene, i));
        // FIXME: main tests the whole word at 0x19c, not only its first bit.
        if (mesh->m_Disabled) {
            continue;
        }
        u64 attribute = mesh->m_Attribute;
        u64 water = attribute & 0x1000000440ull;
        if (waterHit && water == 0) {
            continue;
        }
        // The mesh the object stands on is passed over, and so is every mesh of the kinds of bit
        // 18 when the object stands on one of those (two separate tests in main: the second one
        // also catches the standing mesh itself when it has bit 18).
        if (obj->isResolved) {
            const CMeshWiiU* ride = GetModelMesh(scene, obj->rideMesh);
            bool kind18 = (attribute & (1ull << 18)) != 0;
            if (ride == mesh && !kind18) {
                continue;
            }
            if ((ride->m_Attribute & (1ull << 18)) && kind18) {
                continue;
            }
        }
        // The mesh's move over the last frame: where it carried the object's last position.
        const math::Mtx43* motion = static_cast<const math::Mtx43*>(mesh->GetWork());
        if (motion == nullptr) {
            continue;
        }
        math::Vec3 carried;
        carried = motion->Transform(obj->prevPos);
        math::Vec3 drift = carried - target;
        if (drift.LengthSquared() >= 400.0f) {
            continue;
        }
        // The segment from just past the carried point back to the start must pass within 1.01
        // radii of the mesh's centre.
        math::Vec3 from = carried + drift * 0.001f;
        math::Vec3 center = mesh->m_Origin + mesh->m_WorldCenter;
        math::Vec3 path = target - from;
        f32 t = path.Dot(center - from) / path.Dot(path);
        t = std::min(std::max(t, 0.0f), 1.0f);
        math::Vec3 step(t * path.get_x(), t * path.get_y(), t * path.get_z());
        math::Vec3 closest(from.get_x() + step.get_x(), from.get_y() + step.get_y(), from.get_z() + step.get_z());
        f32 distanceSquared = (closest - center).LengthSquared();
        f32 reach = mesh->m_Radius * 1.01f;
        if (!(distanceSquared <= reach * reach)) {
            continue;
        }
        // The segment in the mesh's space (its turn and scale, about m_Origin), raised by 0.001.
        math::Mtx43 toMesh = mesh->m_Matrix;
        toMesh.set_axis_w(mesh->m_Origin);
        toMesh.Inverse();
        math::Vec3 p;
        p = toMesh.Transform(from);
        math::Vec3 q;
        // toMesh.Transform(target) written out: Transform's fmla takes its operands the other way
        // round here (vfmaq_laneq_f32 against main's vfmaq_n_f32).
        float32x4_t qv = vmulq_n_f32(toMesh.get_axis_x()._v, target.get_x());
        qv = vfmaq_n_f32(qv, toMesh.get_axis_y()._v, target.get_y());
        qv = vfmaq_n_f32(qv, toMesh.get_axis_z()._v, target.get_z());
        q = math::Vec3(vaddq_f32(toMesh.get_axis_w()._v, qv));
        p.set_y(p.get_y() + 0.001f);
        q.set_y(q.get_y() + 0.001f);
        if (mesh->m_Attribute & exclude) {
            continue;
        }
        // The nearest face the segment crosses from the front.
        math::Vec3 normal;
        if (!CheckMeshFaces(mesh, p, q, &hitAt, &normal)) {
            continue;
        }
        // A nearer crossing wins; so does the first one of the water kinds.
        if (!(hitAt < nearest) && (waterHit || water == 0)) {
            continue;
        }
        waterHit = water != 0 || waterHit;
        nearest = hitAt;
        hitPos = from + path * hitAt;
        hitNormal = normal;
        hitMesh = mesh;
    }
    if (!(nearest < 1.0f)) {
        return false;
    }
    // The object is put where the face was crossed, 0.01 off it along the face's normal
    // (through m_InvMatrix, its last row included), and the frame's move starts again from
    // there.
    hitNormal = hitMesh->m_InvMatrix.Transform(hitNormal);
    math::Vec3 put = hitPos + hitNormal * 0.01f;
    obj->startPos = put;
    obj->pos = put;
    obj->nextPos = put;
    obj->updateProbes();
    math::Vec3 next = move + put;
    obj->begin(next, scene, 1, 0.0f);
    return true;
}

// 0x71008fe08c
// FAKE: weak: main calls it twice out of line from HitObj::walk, which assumes nothing about it.
__attribute__((weak)) bool CheckWallSegments(WallSegmentHit* out, HitObj* obj, const CCollisionSceneWiiU* scene,
                       const math::Vec3& start, const math::Vec3& end, u64 exclude) {
    HitFaceSelection walls;
    walls.m_Obj = nullptr;
    walls.m_HasWater = false;
    walls.m_WaterOnly = true;
    walls.m_Faces.m_Faces = nullptr;
    walls.m_Faces.m_Count = 0;
    walls.m_Count = 0;
    walls.m_SceneOnly = out->m_SceneOnly;
    walls.selectWalls(obj, scene, exclude, false, true);
    CFaceHitQuery::Face* faces = walls.m_Faces.m_Faces;
    u32 faceMax = walls.m_Faces.m_Count;
    // Down: across first, then down; up: up first, then across.
    math::Vec3 b(start);
    b.set_y(end.get_y());
    math::Vec3 a(end);
    a.set_y(start.get_y());
    bool down = !(end.get_y() >= start.get_y());
    math::Vec3 corner = down ? math::Vec3(a) : math::Vec3(b);
    corner.set_z(down ? end.get_z() : start.get_z());
    math::Vec3 from(start);
    math::Vec3 to;
    to = corner;
    // A leg that rises, or has no length, is not tested.
    for (int i = 0; i < 2; ++i) {
        // FAKE: branch weight (0.6) keeps leg 1's y/z != check laid out before fcmp <= as in main.
        if ((from.get_x() != to.get_x() ||
             __builtin_expect_with_probability(from.get_y() != to.get_y() || from.get_z() != to.get_z(), 1, 0.6)) &&
            to.get_y() <= from.get_y() &&
            HitSegmentFaces(from, to, &out->m_Query, CFaceList(faces, faceMax), nullptr, walls.m_Indices, 0, 0)) {
            return true;
        }
        from = corner;
        // FAKE: preserves lane 3 as undef/wzr insert on leg 2's `from` instead of folding to corner's lane 3.
        union { u32 u; f32 f; } zw = { __builtin_annotation(0u, "fake") };
        from._v = vsetq_lane_f32(zw.f, from._v, 3);
        to = end;
    }
    return false;
}

static void ClearQuery(CFaceHitQuery* query) {
    query->m_Normal._v = nn::util::neon::VectorZero();
    query->m_Pos._v = nn::util::neon::VectorZero();
    query->m_Work[0] = 0;
    query->m_Work[1] = 0;
    query->m_Info.m_Mesh = -2;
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

// Enters the face `hit` met in `contacts`.
static inline void AddFaceHit(ContactList<MapContact>* contacts, const FaceHit& hit) {
    AddContact(contacts, hit.m_Info, *reinterpret_cast<const math::Vec3*>(&hit.m_Pos),
               *reinterpret_cast<const math::Vec3*>(&hit.m_Normal));
}

// Puts the object at `p` and starts the rest of the frame's move there. `p` may be one of the
// object's own positions.
static inline void PlaceObject(HitObj* obj, const math::Vec3& p) {
    obj->nextPos = p;
    obj->startPos = p;
    obj->pos = p;
    obj->updateProbes();
}

// Moves only the object's position to `p`.
static inline void MoveObject(HitObj* obj, const math::Vec3& p) {
    obj->pos = p;
    obj->updateProbes();
}

// What HitObj::checkMeshPassThrough takes first and does not read (an object of the walk's stack
// that the walk never writes).
struct MeshPassThrough {};

// The faces the object meets in a frame start empty: its lists over their buffers, and no ceiling met.
static inline void ResetContacts(HitObj* obj) {
    obj->bumpInfo.m_Mesh = -2;
    obj->headInfo.m_Mesh = -2;
    obj->wallTouched = false;
    ResetList(&obj->ceilings, obj->ceilingBuffer, 8);
    ResetList(&obj->walls, obj->wallBuffer, 16);
    ResetList(&obj->floors, obj->floorBuffer, 8);
    ResetList(&obj->extras, obj->extraBuffer, 8);
}

// 0x71008fb700
void HitObj::walk(const CTreeWiiU* tree, const CCollisionSceneWiiU* scene, u64 exclude) {
    // The kinds each pass leaves out besides `exclude` (the character's getCollisionMask):
    // bit 15 always; the walls and the passes through faces bit 21 too (not during the hip
    // attack outside Bowser's 2D stages), the ground and the ceilings bit 52; bit 14 as well
    // while extraExcludeTime runs.
    u64 passExclude = exclude | 0x208000;
    u64 ceilingExclude = exclude | 0x10000000008000ull;
    u64 groundExclude = passExclude;
    if (hipAttack && !koopa2D) {
        groundExclude &= ~0x200000ull;
    }
    if (extraExcludeTime > 0.0f) {
        passExclude = exclude | 0x20c000;
        ceilingExclude = exclude | 0x1000000000c000ull;
        groundExclude |= 0x4000;
    }
    bool wasAirborne = m_Airborne;
    ResetContacts(this);
    math::Vec3 moveDir(0.0f, 0.0f, 0.0f);
    {
        MeshPassThrough passThrough;
        math::Vec3 oldStart = nextPos;
        math::Vec3 oldTarget = pos;
        math::Vec3 oldFrom = nextPos;
        if (checkMeshPassThrough(&passThrough, this, scene, passExclude)) {
            WallSegmentHit hit;
            ClearQuery(&hit.m_Query);
            hit.m_SceneOnly = true;
            math::Vec3 carried = nextPos;
            if (CheckWallSegments(&hit, this, scene, oldStart, carried, passExclude)) {
                math::Vec3 move;
                move = oldTarget - oldFrom;
                PlaceObject(this, math::Vec3(hit.m_Query.m_Pos._v));
                begin(move + math::Vec3(hit.m_Query.m_Pos._v), scene, 1, 0.0f);
            }
        }
    }
    math::Vec3 from = nextPos;
    math::Vec3 move;
    move = pos - from;
    // Riding a slope of the kinds of bit 23 while airborne: the move into its normal is taken
    // off.
    u64 slopeAttribute = slopeWallAttribute;
    bool slopeWall = onSlopeWall;
    bool cornered = false;
    if (slopeWall && groundContact.hit && move.get_y() < 0.0f) {
        math::Vec3 into;
        Project(&into, move, groundContact.normal);
        move = move - into;
    }
    onSlopeWall = false;
    slopeWallAttribute = 0;
    // Three flags of the frame not traced yet, and headBlocked.
    pad_12ce2 = false;
    pad_12ce3 = false;
    pad_12ce4 = false;
    headBlocked = false;
    if (m_Rising) {
        groundHistory = 0;
    } else {
        groundHistory = (m_Airborne ? 0u : 1u) | (groundHistory << 1);
    }
    f32 dy = move.get_y();
    f32 moveLength = move.Length();
    math::Vec3 flat = move;
    flat.set_y(0.0f);
    f32 flatLength = flat.Length();
    if (flat.LengthSquared() > 0.0f) {
        flat.set_z(move.get_z());
        flat.Normalize();
    }
    moveDir._v = flat._v;
    if (dy <= 0.0f) {
        ceilingExclude |= 0x200000;
    }

    // The faces near the whole move, then the object goes back to where it started: the walls
    // pass moves it across, then the ground pass up or down.
    collectNearFaces(tree, scene, exclude, 0);
    PlaceObject(this, nextPos);
    moveResult = 0;
    isResolved = false;
    if (!wasAirborne) {
        moveResult = HIT_OBJ_MOVE_ON_GROUND;
    }
    // Where the passes start from, and the move across.
    math::Vec3 passFrom;
    passFrom = from;
    math::Vec3 flatMove;
    flatMove = math::Vec3(move.get_x(), 0.0f, move.get_z());

    HitFaceSelection wallFaces;
    wallFaces.clear();
    wallFaces.selectWalls(this, scene, exclude, true, false);
    bool waterOnly = false;
    bool pushed = false;

    // Airborne or rising: the probes swept along the rise find the ceiling it meets
    // (SweepProbes) and cut the rise there.
    f32 fall = 0.0f;
    bool rising = false;
    bool sweepMissed = false;
    if (m_Airborne || m_Rising) {
        math::Vec3 sweepFrom = passFrom;
        HitFaceSelection all;
        all.clear();
        all.selectWalls(this, scene, ceilingExclude, false, true);
        CeilingHit ceiling;
        ceiling.m_Normal = math::Vec3(0.0f, 0.0f, 0.0f);
        ceiling.m_Depth = 0.0f;
        sweepMissed = true;
        if (SweepProbes(std::max(dy, 0.0f), &ceiling, this, scene, ceilingExclude, &all, sweepFrom)) {
            rising = dy > 0.0f;
            if (dy > 0.0f) {
                // The head meets the ceiling: noted, and the rise ends under it.
                f32 height = offsetY + (baseSize * 2.0f).get_y();
                math::Vec3 top = sweepFrom;
                top.set_y(ceiling.m_Depth + (dy + (sweepFrom.get_y() + height)));
                f32 newDy = dy + ceiling.m_Depth;
                bumpInfo = ceiling.m_Info;
                AddContact(&ceilings, ceiling.m_Info, top, ceiling.m_Normal);
                dy = newDy;
            } else {
                dy = ceiling.m_Depth < dy ? ceiling.m_Depth : dy;
            }
            sweepMissed = false;
            if (dy < 0.0f) {
                fall = -dy;
            }
        }
    }

    // The floor under the object before the walls pass: the highest floor a ray from each
    // probe meets between just above the feet and the step height below the fall, or the
    // ground ring; -99999 for none. The walls pass does not push the object below it.

    f32 floorY = -99999.0f;
    if (m_Airborne || m_Rising || dy <= offsetY * -0.5f) {
        HitFaceSelection floorFaces;
        floorFaces.clear();
        floorFaces.selectFloors(this, scene, groundExclude, true, false);
        bool slope = false;
        bool found = false;
        f32 down = std::min(dy, 0.0f);
        for (s32 i = 0; i < contactCount; i++) {
            math::Vec3 start = pos + contacts[i].offset;
            math::Vec3 end = start;
            start.set_y(start.get_y() + 0.001f);
            end.set_y(down - offsetY + end.get_y());
            CFaceHitQuery query;
            ClearQuery(&query);
            if (HitSegmentFaces(start, end, &query, floorFaces.m_Faces, nullptr, floorFaces.m_Indices, 0, 0) &&
                vgetq_lane_f32(query.m_Pos._v, 1) > floorY) {
                found = true;
                slope = (query.m_Info.m_Attribute >> 23) & 1;
                floorY = vgetq_lane_f32(query.m_Pos._v, 1);
            }
        }
        if (!found && groundRingRadius > 0.0f) {
            math::Vec3 center = matrix.get_axis_w();
            center.set_y(dy + center.get_y());
            GroundRing ring(groundRingRadius, this, faces, floorFaces.m_Indices, center,
                            std::max(-dy, 0.0f) - baseSize.get_y(),
                            baseSize.get_y() + ((m_Airborne || m_Rising) ? offsetY : offsetY + offsetY));
            if (ring.check()) {
                found = true;
                slope = (ring.m_Info.m_Attribute & 0x800000) != 0;
                floorY = vgetq_lane_f32(ring.m_Pos._v, 1);
            }
        }
        if (!found) {
            floorY = -99999.0f;
        } else if (!slope && (m_Airborne || m_Rising)) {
            floorY += offsetY;
        }
    }

    // The walls pass across the move (ResolveWalls), then the step pass and, standing still,
    // the body once more (ResolveStep).
    bool shrunk;  // set by ResolveWalls first thing
    math::Vec3 shrunkSize(0.0f, 0.0f, 0.0f);
    bool moved = moveLength != 0.0f;
    ResolveWalls(&shrunk, &shrunkSize, this, scene, &passExclude, &ceilingExclude, &groundExclude, &slopeWall,
                 &wallFaces, &waterOnly, &pushed, &cornered, slopeAttribute, flatLength, dy, fall, floorY, passFrom,
                 flatMove, moveDir, moved);
    ResolveStep(dy, fall, floorY, this, scene, &wallFaces, &pushed, passExclude, ceilingExclude, groundExclude,
                waterOnly, passFrom, moved);

    // The vertical move.
    f32 newY = dy + pos.get_y();
    math::Vec3 raised = pos;
    raised.set_y(newY);
    PlaceObject(this, raised);

    GroundHit ground;
    ground.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
    if (resolveGround(dy, tree, scene, moveDir, groundExclude, &ground)) {
        bool landed = false;
        // A slope of the kinds of bit 23 counts as ground only when flat (and always once the
        // walls pass was blocked in a corner).
        bool sloped = ((ground.m_Attribute >> 23) & 1) && !cornered &&
                      !(std::fabs(groundContact.normal.get_y() - 1.0f) < 0.01f);
        if (sloped) {
            if (m_Airborne || m_Rising) {
                // The object keeps to the slope (one of the one-way kinds, bit 46, never lifts
                // it) and notes it.
                if ((ground.m_Attribute >> 46) & 1) {
                    f32 y = ground.m_Pos.get_y() > pos.get_y() ? pos.get_y() : ground.m_Pos.get_y();
                    math::Vec3 p(pos.get_x(), y, pos.get_z());
                    nextPos = p;
                    startPos = p;
                    pos = p;
                    updateProbes();
                } else {
                    math::Vec3 p(pos.get_x(), ground.m_Pos.get_y(), pos.get_z());
                    nextPos = p;
                    startPos = p;
                    pos = math::Vec3(pos.get_x(), ground.m_Pos.get_y(), pos.get_z());
                    updateProbes();
                }
                onSlopeWall = true;
                slopeWallAttribute = ground.m_Attribute;
            }
        } else if (!(m_Rising && ground.m_Pos.get_y() <= newY) &&
                   !(((ground.m_Attribute >> 46) & 1) && ground.m_Pos.get_y() > pos.get_y())) {
            // Rising, the ground only stops the object once it has gone below it; a floor of the
            // one-way kinds (bit 46) never lifts the object from below. Otherwise the feet go to
            // the floor's height at once.
            PlaceObject(this, math::Vec3(pos.get_x(), ground.m_Pos.get_y(), pos.get_z()));
            moveResult |= HIT_OBJ_MOVE_ON_GROUND;
            if (!m_Rising) {
                m_Airborne = false;
            }
            updateRidePos(scene);
            // A ceiling within the head's height once on the ground (the step height at most
            // 1.2 for it, the half height grown by 0.49 of it).
            f32 step = offsetY;
            if (step > 1.4f) {
                offsetY = 1.2f;
            }
            growForHead();
            FaceHit head;
            if (checkHead(scene, ceilingExclude, &head)) {
                AddFaceHit(&ceilings, head);
                headBlocked = true;
                headInfo = head.m_Info;
            }
            offsetY = step;
            baseSize = size;
            updateProbes();
            landed = true;
        }
        if (!landed) {
            isResolved = false;
            pushCount = 0;
            m_Airborne = true;
            clearPushes();
        }
    } else {
        // Airborne.
        isResolved = false;
        pushCount = 0;
        m_Airborne = true;
        clearPushes();
        if (!sweepMissed) {
            // The head probes against the ceilings while rising.
            growForHead();
            HeadBumpHit bump;
            math::Vec3 rose = pos - passFrom;
            if (checkHeadBump(floorY, tree, scene, rose, ceilingExclude, &bump)) {
                // The head stops under the ceiling (2.1 half heights below it) and the rise
                // ends.
                AddFaceHit(&ceilings, bump.m_Hit);
                PlaceObject(this, math::Vec3(pos.get_x(), bump.m_Pos.get_y() + baseSize.get_y() * -2.1f,
                                             pos.get_z()));
                bumpInfo = bump.m_Hit.m_Info;
                m_Rising = false;
                moveResult = HIT_OBJ_MOVE_HEAD_BUMP;
            } else {
                PlaceObject(this, math::Vec3(pos.get_x(), from.get_y() + dy, pos.get_z()));
                if (rising) {
                    m_Rising = false;
                    moveResult = HIT_OBJ_MOVE_HEAD_BUMP;
                }
            }
            MoveObject(this, pos);
            updateRidePos(scene);
            baseSize = size;
            updateProbes();
        }
    }

    if (from.get_x() != pos.get_x() || from.get_y() != pos.get_y() || from.get_z() != pos.get_z()) {
        // The path once more, 0.05 above the start and the end (only straight up at the end
        // when the sides are not tested): a wall on it puts the object halfway back, on the
        // ground.
        WallSegmentHit hit;
        hit.m_SceneOnly = false;
        ClearQuery(&hit.m_Query);
        math::Vec3 start = from;
        math::Vec3 end = pos;
        start.set_y(from.get_y() + 0.05f);
        end.set_y(end.get_y() + 0.05f);
        if (!checkSide) {
            math::Vec3 below = end;
            below.set_y(from.get_y() + 0.05f);
            start = below;
        }
        if (CheckWallSegments(&hit, this, scene, start, end, passExclude)) {
            PlaceObject(this, (from + math::Vec3(hit.m_Query.m_Pos._v)) * 0.5f);
            moveResult |= HIT_OBJ_MOVE_ON_GROUND;
            updateRidePos(scene);
            baseSize = size;
            updateProbes();
        } else {
            // Kept inside the box about boundsMtx's centre.
            math::Vec3 low = boundsMtx.get_axis_w() - boundsHalf;
            math::Vec3 high = boundsMtx.get_axis_w() + boundsHalf;
            end = math::Vec3(std::fmin(std::fmax(pos.get_x(), low.get_x()), high.get_x()),
                             std::fmin(std::fmax(pos.get_y(), low.get_y()), high.get_y()),
                             std::fmin(std::fmax(pos.get_z(), low.get_z()), high.get_z()));
            if (!(end == pos)) {
                PlaceObject(this, end);
            }
        }
    }
    // The faces the probes stand on, for the debug display.
    CFaceHitQuery::FaceInfo* probeInfo = probeInfos;
    for (s32 i = 0; i < 16; i++) {
        probeInfo[i].m_Mesh = -2;
    }
    for (s32 i = 0; i < contactCount; i++) {
        probeInfos[i] = contacts[i].info;
    }
    groundContactOnly = false;
    startPos = pos;
    if (shrunk) {
        // The walls pass took the stuck size: it stays.
        f32 x = shrunkSize.get_x();
        f32 z = shrunkSize.get_z();
        maxRadius = x < z ? z : x;
        baseSize = shrunkSize;
        size = shrunkSize;
        minRadius = z < x ? z : x;
    }
}

// 0x71009006a8
namespace {
// Main keeps the vector's begin and end from before the allocation and the new element's copy and
// walks the old elements with them, which clang only does when the list cannot alias that memory,
// so the push goes through a __restrict pointer. Main reads m_Hits' begin again after moving the
// old elements: its relocation loop is outside the noalias scope, which MemAllocator::construct's
// assume gives (include/global/c_collision_scene.h).
// FAKE: the __restrict pointer.
void PushHit(HitFaceHitList* __restrict list, const HitFaceHit& hit) {
    list->m_Hits.push_back(hit);
}
}  // namespace

void HitFaceHitList::add(const HitFaceHit& hit) {
    PushHit(this, hit);
    if (m_FirstTime < 0.0f || hit.m_Time < m_FirstTime) {
        m_FirstTime = hit.m_Time;
        m_First = static_cast<s32>(m_Hits.size()) - 1;
        m_FirstPos = hit.m_Pos;
        m_FirstNormal = hit.m_Normal;
    }
}

HitFaceHitList MakeHitList() {
    HitFaceHitList list;
    list.m_Hits.reserve(0x900);
    return list;
}

void HitFaceHitList::setBody(f32 sizeX, f32 sizeZ, f32 angle, bool ellipse) {
    m_SizeX = sizeX;
    m_SizeZ = sizeZ;
    m_Angle = angle;
    m_Ellipse = ellipse;
}

// FAKE: a function of this file for ResolveWalls.
void SetBodyPos(HitObj* obj, const math::Vec3& pos) { obj->pos = pos; }

const HitFaceHit& HitFaceHitList::firstHit() const { return m_Hits[m_First]; }

// The slope of a face in degrees, 0 for a flat floor (GetSlopeAngle of the passes, which main has
// inlined here).
static inline f32 FaceSlope(const CFaceHitQuery::Face& face) {
    math::Vec3 normal(face.m_Normal._v);
    f32 x = normal.get_x();
    f32 z = normal.get_z();
    f32 h = std::sqrt(x * x + z * z);
    return math::CalcDir(h, -math::Vec3(face.m_Normal._v).get_y());
}

// Whether the debug flags' debug ellipse test covers an object of these sizes across: both of
// them, and not equal unless m_EllipseRound is on.
static inline bool IsEllipse(f32 sizeX, f32 sizeZ) {
    if (!collision::dbg::g_DebugFlag.m_EllipseTest || !(sizeX > 0.0f)) {
        return false;
    }
    bool circle = !collision::dbg::g_DebugFlag.m_EllipseRound && (sizeX == sizeZ);
    return !(!(sizeZ > 0.0f) || circle);
}

// The hit a sweep keeps, with the test's push.
static inline void AddSweepHit(HitFaceHitList* list, const CFaceHitQuery::Face& face, const CapsuleTriangleHit& result,
                               const math::Vec3& pos, const math::Vec3& center, const math::Vec3& normal) {
    HitFaceHit entry;
    entry.m_Face = &face;
    entry.m_Time = result.m_Time;
    entry.m_Angle = 0.0f;
    entry.m_Pos = pos;
    entry.m_Offset = entry.m_Pos - center;
    entry.m_Normal = normal;
    math::Vec3 push;
    push = math::Vec3(result.m_Push._v);
    entry.m_PushOut = push;
    list->add(entry);
}

// `v` scaled to length 1, or `fallback` when it has no length.
static inline math::Vec3 NormalizeOr(const math::Vec3& v, const math::Vec3& fallback) {
    math::Vec3 unit(v);
    if (!unit.Normalize()) {
        unit = fallback;
    }
    return unit;
}

// 0x71008fec88
void HitFaceHitList::sweepSphere(f32 radius, const math::Vec3& center, bool grounded, const HitFaceSelection* selection, u64 only) {
    const CFaceHitQuery::Face* faces = selection->m_Faces.m_Faces;
    m_Radius = radius;
    for (const s32* index = selection->m_Indices; *index != -1; index++) {
        const CFaceHitQuery::Face& face = faces[*index];
        u64 attribute = face.m_Info.m_Attribute;
        if (only != 0 && (attribute & only) == 0) {
            continue;
        }
        if (m_Exclude & attribute) {
            continue;
        }
        if (m_FacingOnly && math::Vec3(face.m_Normal._v).Dot(m_Dir) < 0.0f) {
            continue;
        }
        // The slopes: at least the debug flags' lower bound, and in the air no more than its
        // upper one (the bit-23 faces are always tested).
        if (!(attribute & (1ull << 23))) {
            f32 slope = FaceSlope(face);
            if (grounded) {
                if (!(slope >= collision::dbg::g_DebugFlag.m_SlopeAngleMin)) {
                    continue;
                }
            } else if (!(slope >= collision::dbg::g_DebugFlag.m_SlopeAngleMin) || !(slope <= collision::dbg::g_DebugFlag.m_SlopeAngleMax)) {
                continue;
            }
        }

        // The sphere is kept no lower than m_MinY, the capsule above it shortened by as much;
        // with no length left it is a sphere.
        CapsuleTriangleHit result;
        result.m_Hit = false;
        result.m_Time = 0.0f;
        result.m_Pos._v = nn::util::neon::VectorZero();
        result.m_Push._v = nn::util::neon::VectorZero();
        math::Vec3 start = center;
        f32 height = m_Height;
        if (start.get_y() < m_MinY) {
            f32 lift = start.get_y() - m_MinY;
            start.set_y(m_MinY);
            height += lift;
            if (!(height > 0.0f)) {
                height = 0.0f;
            }
        }
        bool hit;
        {
            // The way up is set after the face's addresses are taken.
            nn::util::Vector3fType up;
            nn::util::Vector3fType sphereUp;
            if (height > 0.0f) {
                hit = HitCapsuleTriangle(radius, height, &result, &start, &face.m_Vertices[0], &face.m_Vertices[1],
                                         &face.m_Vertices[2], &face.m_Normal, &(up = math::Vec3(0.0f, 1.0f, 0.0f)));
            } else {
                hit = HitSphereTriangle(radius, &result, &start, &face.m_Vertices[0], &face.m_Vertices[1],
                                        &face.m_Vertices[2], &face.m_Normal,
                                        &(sphereUp = math::Vec3(0.0f, 1.0f, 0.0f)));
            }
        }

        // The debug ellipse test: an object whose sizes across differ (or any, with
        // m_EllipseRound) is tested again in the space where its ellipse, turned by m_Angle
        // degrees about y, is a circle of `radius`, and the hit is taken back out of it.
        if (IsEllipse(m_SizeX, m_SizeZ)) {
            f32 angle = m_Angle;
            math::Mtx43 turn;
            math::SetRotateAxisAngle(turn, math::Vec3(0.0f, 1.0f, 0.0f), angle);
            math::Mtx43 turnBack;
            math::SetRotateAxisAngle(turnBack, math::Vec3(0.0f, 1.0f, 0.0f), -angle);
            f32 ratioX = radius / m_SizeX;
            f32 ratioZ = radius / m_SizeZ;
            // The scale's vector in halves, as VectorSet builds it.
            float32x2_t ratioLow = {ratioX, 1.0f};
            float32x2_t ratioHigh = {ratioZ, 0.0f};
            // FAKE: main keeps the 1.0 of this half in v24 and the zero vector in v25.
            FAKE_VALUE_FP(ratioLow);
            math::Mtx43 scale = math::Mtx43::MakeScale(math::Vec3(vcombine_f32(ratioLow, ratioHigh)));
            math::Mtx43 toEllipse = math::Mtx43::MakeTranslation(-start) * turnBack;
            // FAKE: the two rows' values delay `-start` to its place in main.
            FAKE_VALUE_FP(scale._m.val[1]);
            FAKE_VALUE_FP(scale._m.val[2]);
            toEllipse *= scale;
            math::Vec3 a = toEllipse.Transform(math::Vec3(face.m_Vertices[0]._v));
            math::Vec3 b = toEllipse.Transform(math::Vec3(face.m_Vertices[1]._v));
            math::Vec3 c = toEllipse.Transform(math::Vec3(face.m_Vertices[2]._v));
            math::Vec3 turnedNormal = (b - a).Cross(c - a);
            turnedNormal.Normalize();
            math::Mtx43 fromEllipse =
                math::Mtx43::MakeScale(math::Vec3(m_SizeX / radius, 1.0f, m_SizeZ / radius)) * turn *
                math::Mtx43::MakeTranslation(start);
            const math::Vec3& origin = math::Vec3Static::Zero();
            nn::util::Vector3fType up = math::Vec3(0.0f, 1.0f, 0.0f);
            hit = HitCapsuleTriangle(radius, height, &result, &origin, &a, &b, &c, &turnedNormal, &up);
            reinterpret_cast<math::Vec3&>(result.m_Pos) = fromEllipse.Transform(math::Vec3(result.m_Pos._v));
            math::Vec3 push;
            push = fromEllipse.TransformNormal(math::Vec3(result.m_Push._v));
            result.m_Push = push;
            if (hit) {
                collision::dbg::g_DebugFlag.m_EllipsePush = push;
                collision::dbg::g_DebugFlag.m_EllipsePushLength = push.Length();
                collision::dbg::g_DebugFlag.m_EllipseFlatPushed = push;
                collision::dbg::g_DebugFlag.m_EllipseFlatPushedLength = push.Length();
            }
            // Only the push along the face's normal across, for lists that ask for it.
            if (m_Ellipse && collision::dbg::g_DebugFlag.m_EllipseFlatPush) {
                math::Vec3 flatNormal(face.m_Normal._v);
                flatNormal.set_y(0.0f);
                math::Vec3 across = NormalizeOr(flatNormal, math::Vec3Static::Zero());
                f32 lengthSquared = across.LengthSquared();
                if (lengthSquared != 0.0f) {
                    push = across * (push.Dot(across) / lengthSquared);
                }
                if (hit) {
                    collision::dbg::g_DebugFlag.m_EllipseFlatPushed = push;
                    collision::dbg::g_DebugFlag.m_EllipseFlatPushedLength = push.Length();
                }
                reinterpret_cast<math::Vec3&>(result.m_Push) = push;
            }
            collision::dbg::g_DebugFlag.m_EllipsePushPercent =
                collision::dbg::g_DebugFlag.m_EllipseFlatPushedLength / collision::dbg::g_DebugFlag.m_EllipsePushLength * 100.0f;
        }
        if (!hit) {
            continue;
        }

        // On the ground a wall (or a bit-33 face) met in the lowest tenth of the capsule is left
        // to the step pass; a face met from behind (across) is not kept.
        bool upward = !(math::Vec3(face.m_Normal._v).get_y() <= collision::dbg::g_DebugFlag.m_UpperFaceNormalY);
        bool plain = !(face.m_Info.m_Attribute & (1ull << 33));
        math::Vec3 pos(result.m_Pos._v);
        math::Vec3 base = center;
        bool floorLike = upward && plain;
        bool pass = !grounded || floorLike;
        if (!pass && pos.get_y() < base.get_y() + height * 0.1f) {
            continue;
        }
        math::Vec3 flat = pos - base;
        flat.set_y(0.0f);
        if (!(math::Vec3(face.m_Normal._v).Dot(flat) <= 0.0f)) {
            continue;
        }
        AddSweepHit(this, face, result, pos, base, math::Vec3(face.m_Normal._v));
    }
}

// FAKE: the face's normal read through a helper: main forms a fresh address for the normal after
// the test call instead of reusing the call argument's, which a plain read merges.
static inline math::Vec3 FaceNormal(const CFaceHitQuery::Face& face) {
    return math::Vec3(face.m_Normal._v);
}

// 0x71008ff788
void SweepProbeFaces(f32 radius, HitFaceHitList* list, const math::Vec3& center, const HitFaceSelection* selection) {
    // A probe is a sphere of half the radius (a capsule when the list has a height), tested
    // against the selected faces low enough to be walls or ceilings (normal Y at most
    // DebugFlag::m_UpperFaceNormalY) or of bit 33.
    const CFaceHitQuery::Face* faces = selection->m_Faces.m_Faces;
    CapsuleTriangleHit result;
    result.m_Hit = false;
    result.m_Time = 0.0f;
    result.m_Pos._v = nn::util::neon::VectorZero();
    result.m_Push._v = nn::util::neon::VectorZero();
    list->m_Radius = radius * 0.5f;
    for (const s32* index = selection->m_Indices; *index != -1; index++) {
        const CFaceHitQuery::Face& face = faces[*index];
        bool steep = !(vgetq_lane_f32(face.m_Normal._v, 1) <= collision::dbg::g_DebugFlag.m_UpperFaceNormalY) &&
                     !(face.m_Info.m_Attribute & (1ull << 33));
        if ((list->m_Exclude & face.m_Info.m_Attribute) || steep) {
            continue;
        }
        nn::util::Vector3fType start = center;
        f32 probeRadius = list->m_Radius;
        const nn::util::Vector3fType* v0 = &face.m_Vertices[0];
        const nn::util::Vector3fType* v1 = &face.m_Vertices[1];
        const nn::util::Vector3fType* v2 = &face.m_Vertices[2];
        const nn::util::Vector3fType* n = &face.m_Normal;
        nn::util::Vector3fType up;
        bool hit;
        if (list->m_Height > 0.0f) {
            nn::util::Vector3fType capsuleUp = math::Vec3(0.0f, 1.0f, 0.0f);
            hit = HitCapsuleTriangle(probeRadius, list->m_Height, &result, &start, v0, v1, v2, n, &capsuleUp);
        } else {
            up = math::Vec3(0.0f, 1.0f, 0.0f);
            hit = HitSphereTriangle(probeRadius, &result, &start, v0, v1, v2, n, &up);
        }
        if (!hit) {
            continue;
        }
        // Only a face met from its front (across).
        math::Vec3 pos(result.m_Pos._v);
        math::Vec3 normal = FaceNormal(face);
        math::Vec3 flat = pos - center;
        flat.set_y(0.0f);
        if (!(normal.Dot(flat) <= 0.0f)) {
            continue;
        }
        AddSweepHit(list, face, result, pos, center, normal);
        // Only the first unless m_SweepAllHits asks for every hit.
        if (!collision::dbg::g_DebugFlag.m_SweepAllHits) {
            return;
        }
    }
}

template <class C, class P>
static inline void EraseIf(C& sorted, P pred) {
    sorted.erase(std::remove_if(sorted.begin(), sorted.end(), pred), sorted.end());
}

// 0x71008ff930
void HitFaceHitList::sortHits(const math::Vec3& velocity, bool skipSideTest) {
    m_Push = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Inside = false;
    if (m_Hits.empty() | !(m_FirstTime < 1.0f)) {
        return;
    }

    // Hits ahead of the move on both its sides: the shape is wedged in.
    if (!skipSideTest &&
        !(velocity.get_x() == 0.0f && velocity.get_y() == 0.0f && velocity.get_z() == 0.0f)) {
        bool left = false;
        bool right = false;
        s32 count = static_cast<s32>(m_Hits.size());
        for (s32 i = 0; i < count; i++) {
            const math::Vec3& offset = m_Hits[i].m_Offset;
            if (!(velocity.Dot(offset) >= 0.0f)) {
                continue;
            }
            f32 side = velocity.Cross(offset).get_y();
            if (side > 0.0f) {
                left = true;
            } else if (side < 0.0f) {
                right = true;
            }
        }
        if (left && right) {
            m_Inside = true;
            return;
        }
    }

    // Each hit, newest first, marked as met on an edge when the way to it is not straight
    // against its face's normal.
    std::deque<SortedFaceHit> sorted;
    s32 count = static_cast<s32>(m_Hits.size());
    for (s32 i = 0; i < count; i++) {
        const HitFaceHit& hit = m_Hits[i];
        math::Vec3 inward = math::Vec3(0.0f, 0.0f, 0.0f) - hit.m_Normal;
        inward.Normalize();
        math::Vec3 way = hit.m_Offset;
        way.Normalize();
        sorted.emplace_front(i, (inward - way).LengthSquared() > 0.01f);
    }

    // DebugFlag::m_HitSortMode picks which hits count and how their directions are taken.
    bool edgeByWay = true;  // edge hits are taken by the way to them, else in the direction of their face
    bool faceByNormal = false;  // face hits are, edge hits by the way to them
    switch (collision::dbg::g_DebugFlag.m_HitSortMode) {
    case 1:
        edgeByWay = false;
        break;
    case 2:
        // Only the face hits.
        EraseIf(sorted, [](SortedFaceHit entry) { return entry.second; });
        break;
    case 3:
        std::partition(sorted.begin(), sorted.end(), [](SortedFaceHit entry) { return !entry.second; });
        break;
    case 4:
        std::partition(sorted.begin(), sorted.end(), [](SortedFaceHit entry) { return entry.second; });
        break;
    case 5:
        // Only the face hits when there is one.
        if (std::count_if(sorted.begin(), sorted.end(), [](SortedFaceHit entry) { return !entry.second; }) !=
            0) {
            EraseIf(sorted, [](SortedFaceHit entry) { return entry.second; });
        }
        break;
    case 6:
        // Only the face hits when there is one; otherwise mode 6 works as mode 1.
        if (std::count_if(sorted.begin(), sorted.end(), [](SortedFaceHit entry) { return !entry.second; }) !=
            0) {
            EraseIf(sorted, [](SortedFaceHit entry) { return entry.second; });
        } else {
            edgeByWay = false;
        }
        break;
    case 7: {
        // Marked again across (x and z), and an edge hit lying along the normal of a face hit
        // counts as a face hit.
        sorted.clear();
        s32 hitCount = static_cast<s32>(m_Hits.size());
        for (s32 i = 0; i < hitCount; i++) {
            const HitFaceHit& hit = m_Hits[i];
            math::Vec3 inward = math::Vec3(0.0f, 0.0f, 0.0f) - hit.m_Normal;
            inward.set_y(0.0f);
            inward.Normalize();
            math::Vec3 way = hit.m_Offset;
            way.set_y(0.0f);
            way.Normalize();
            sorted.emplace_front(i, (inward - way).LengthSquared() > 0.01f);
        }
        for (SortedFaceHit& entry : sorted) {
            if (!entry.second) {
                continue;
            }
            math::Vec3 way = m_Hits[entry.first].m_Offset;
            way.set_y(0.0f);
            way.Normalize();
            for (const SortedFaceHit& face : sorted) {
                if (face.second) {
                    continue;
                }
                math::Vec3 normal = m_Hits[face.first].m_Normal;
                normal.set_y(0.0f);
                normal.Normalize();
                if (way.Dot(normal) > 0.99f) {
                    entry.second = false;
                    break;
                }
            }
        }
        faceByNormal = true;
        break;
    }
    default:
        break;
    }

    // The arc (degrees, as math::CalcDir) the hits' directions span, each widening it at the
    // nearer end. Each hit keeps its direction in m_Angle.
    f32 low = 0.0f;
    f32 high = 0.0f;
    bool any = false;
    for (SortedFaceHit entry : sorted) {
        HitFaceHit& hit = m_Hits[entry.first];
        f32 x = hit.m_Offset.get_x();
        f32 z = hit.m_Offset.get_z();
        auto isFace = [&]() { return !entry.second; };
        f32 angle;
        // FAKE: branch weight: lays the blocks of the two CalcDir calls out as main.
        if (__builtin_expect_with_probability(x == 0.0f && z == 0.0f, 1, 0.6)) {
            angle = math::CalcDir(-hit.m_Normal.get_x(), -hit.m_Normal.get_z());
        } else {
            angle = math::CalcDir(x, z);
        }
        hit.m_Angle = angle;
        if (entry.second && !edgeByWay) {
            angle = math::CalcDir(-hit.m_Normal.get_x(), -hit.m_Normal.get_z());
            hit.m_Angle = angle;
        }
        if (faceByNormal) {
            if (isFace()) {
                angle = math::CalcDir(-hit.m_Normal.get_x(), -hit.m_Normal.get_z());
            } else if (x != 0.0f || z != 0.0f) {
                angle = math::CalcDir(x, z);
            } else {
                angle = math::CalcDir(-hit.m_Normal.get_x(), -hit.m_Normal.get_z());
            }
            hit.m_Angle = angle;
        }
        if (!any) {
            low = angle;
            high = angle;
        } else {
            f32 belowLow = angle - low;
            while (belowLow < -180.0f) {
                belowLow += 360.0f;
            }
            while (belowLow >= 180.0f) {
                belowLow -= 360.0f;
            }
            f32 aboveHigh = angle - high;
            while (aboveHigh < -180.0f) {
                aboveHigh += 360.0f;
            }
            while (aboveHigh >= 180.0f) {
                aboveHigh -= 360.0f;
            }
            if (aboveHigh > 0.0f && belowLow < 0.0f) {
                // FAKE: branch weight: the polarity of main's branch.
                if (__builtin_expect_with_probability(!(std::fabs(aboveHigh) <= std::fabs(belowLow)), 0, 0.6)) {
                    low += belowLow;
                } else {
                    high += aboveHigh;
                }
            } else if (aboveHigh > 0.0f) {
                high += aboveHigh;
            } else if (belowLow < 0.0f) {
                low += belowLow;
            }
        }
        any = true;
    }
    if (!any) {
        return;
    }

    // Hits all round (an arc of 179 degrees or more): inside, with no push. Otherwise the push
    // comes from the only hit, or from the first one.
    const HitFaceHit* hit = nullptr;
    if (m_Hits.size() == 1) {
        hit = &m_Hits[0];
    } else if (high - low >= 179.0f) {
        m_Inside = true;
    } else {
        hit = &m_Hits[m_First];
    }
    if (hit != nullptr) {
        f32 x = hit->m_Offset.get_x();
        f32 z = hit->m_Offset.get_z();
        if (x == 0.0f && z == 0.0f) {
            // Met at the centre: a whole radius out along the face's normal across.
            m_Push = hit->m_Normal;
            m_Push.set_y(0.0f);
            math::Vec3 push = m_Push;
            if (!push.Normalize()) {
                push = math::Vec3(0.0f, 0.0f, 0.0f);
            }
            m_Push = push;
            m_Push *= m_Radius;
        } else if (IsEllipse(m_SizeX, m_SizeZ)) {
            // The debug ellipse test: its push across, noted with the hit's position.
            const math::Vec3& push = reinterpret_cast<const math::Vec3&>(hit->m_PushOut);
            m_Push.set_x(push.get_x());
            m_Push.set_z(push.get_z());
            collision::dbg::g_DebugFlag.m_SortPush = m_Push;
            collision::dbg::g_DebugFlag.m_SortHitPos = hit->m_Pos;
        } else {
            // Out across until the hit is a radius away.
            f32 length = std::sqrt(x * x + z * z);
            f32 scale = m_Radius / length - 1.0f;
            if (scale <= 0.0f) {
                m_Push = math::Vec3(0.0f, m_Push.get_y(), 0.0f);
            } else {
                m_Push.set_x(x * -scale);
                m_Push.set_z(z * -scale);
            }
        }
        if (std::fabs(m_Push.get_x()) <= 0.0001f) {
            m_Push.set_x(0.0f);
        }
        if (std::fabs(m_Push.get_z()) <= 0.0001f) {
            m_Push.set_z(0.0f);
        }
    }
}

// The faces of the scene's and of the model's meshes, with the bounds of the move's box and the body's.
static inline void CollectFaces(HitFaceCollect* collect, CFaceList* list) {
    HitFaceBounds bounds;
    bounds.m_BoxMin = collect->m_BoxCenter - collect->m_BoxHalf;
    bounds.m_BoxMax = collect->m_BoxCenter + collect->m_BoxHalf;
    bounds.m_Above = false;
    bounds.m_Below = false;
    bounds.m_Outside = false;
    bounds.m_LeftOut = false;
    bounds.m_Min = collect->m_BodyMin;
    bounds.m_Max = collect->m_BodyMax;
    CollectSceneFaces(collect, list, &bounds);
    CollectModelFaces(collect, list, &bounds);
}

HitFaceCollect::HitFaceCollect(math::Vec3 queryCenter, math::Vec3 queryHalf, math::Vec3 boxCenter,
                               math::Vec3 boxHalf) {
    m_QueryCenter = queryCenter;
    m_QueryHalf = queryHalf;
    m_BoxCenter = boxCenter;
    m_BoxHalf = boxHalf;
}

void HitFaceCollect::setBody(const math::Vec3& bodyMin, const math::Vec3& bodyMax) {
    m_BodyMin = bodyMin;
    m_BodyMax = bodyMax;
}

// FAKE: TestAABBTriangle called as if its box did not escape, which keeps the box's values over the calls;
// CollectModelFaces needs the plain declaration.
using TestAABBTriangleNoEscape = bool (*)(__attribute__((noescape)) const nn::util::Vector3fType* half, const f32* extent,
                                          const nn::util::Vector3fType* a, const nn::util::Vector3fType* b,
                                          const nn::util::Vector3fType* c, f32* normal, f32* depth);

bool TestBoxFace(const HitBox& box, const math::Vec3& center, const CFaceHitQuery::Face& face, math::Vec3* normal) {
    nn::util::Vector3fType a = math::Vec3(face.m_Vertices[0]._v) - center;
    nn::util::Vector3fType b = math::Vec3(face.m_Vertices[1]._v) - center;
    nn::util::Vector3fType c = math::Vec3(face.m_Vertices[2]._v) - center;
    f32 depth = 0.0f;
    // FIXME: TestAABBTriangle's sixth argument is the triangle's normal, as here.
    return reinterpret_cast<TestAABBTriangleNoEscape>(TestAABBTriangle)(&box.m_Half, nullptr, &a, &b, &c,
                                                                        reinterpret_cast<f32*>(normal), &depth);
}

void KeepFaces(HitObj* obj, s32 found) {
    s32 count = std::min(found, static_cast<s32>(obj->faceBuffer.m_Count));
    obj->faceCount = count;
    obj->faces.m_Count = std::max(count, 1);
    obj->faces.m_Faces = obj->faceBuffer.m_Faces;
}

void GatherFaces(HitFaceCollect* collect, CFaceList list) {
    collect->m_Count = 0;
    collect->m_LeftOut = 0;
    CollectFaces(collect, &list);
    if (collect->m_Count < list.m_Count) {
        CFaceHitQuery::Face& end = list.m_Faces[static_cast<s32>(collect->m_Count)];
        end.m_Normal._v = vsetq_lane_f32(2.0f, end.m_Normal._v, 0);
        end.m_Info.m_Mesh = -2;
    }
}

}  // namespace chr
}  // namespace wld
