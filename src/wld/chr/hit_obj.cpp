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
#include "math/vec3.h"
#include "nn/util/util_MathEst.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace chr {

// 0x71008fb55c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from Party::Manager wind functions.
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
    if (__builtin_expect_with_probability(std::strcmp(result.m_Shape, "A_hako_hako") == 0, 0, 0.99)) {
        FAKE_BARRIER();
        return true;
    }
    return false;
}

// 0x71008fc8bc
HitObj::HitObj() {
    // The vectors (the positions, the pushes, the sizes, the contacts' and the contact records'
    // points) and the kept boxes' / frame's matrices start through their own constructors.
    isResolved = false;
    rideMesh = 0;
    pushCount = 0;
    jumpParam = 9999.0f;
    offsetY = 0.0f;
    maxRadius = 0.0f;
    minRadius = 0.0f;
    groundRingRadius = 0.0f;
    slopeTime = 0.0f;
    slopeSet = false;
    faceBuffer.data = faceStorage;
    faceBuffer.size = 0x300;
    faces.data = nullptr;
    faces.size = 0;
    faceCount = 0;
    firstFaceFound = 0;
    faceLeftOut = 0;
    firstFaceLeftOut = 0;
    moveResult = 0;
    pad_122d0 = false;
    groundContactOnly = false;
    // The probes: a ring of four (updateProbes places them) at 0.1 of the radius, the head
    // probes at 0.7.
    probeRate = 0.1f;
    probeRateWide = 0.7f;
    contacts = probes;
    contactCount = 4;
    groundContact.part = 0;
    groundContact.normal = math::Vec3(0.0f, 1.0f, 0.0f);
    bumpInfo.m_Mesh = -2;
    headInfo.m_Mesh = -2;
    m_Rising = false;
    m_Airborne = false;
    headBlocked = false;
    noStepPass = false;
    onSlopeWall = false;
    groundHistory = 0;
    stayTime = 0.0f;
    prevMoveResult = 0;
    nearInfoList.data = nullptr;
    nearInfoList.size = 0;
    wallTouched = false;
    // The contact lists over their buffers, the records of no mesh.
    for (s32 i = 0; i < 8; i++) {
        ceilingBuffer[i].info.m_Mesh = -2;
    }
    for (s32 i = 0; i < 16; i++) {
        wallBuffer[i].info.m_Mesh = -2;
    }
    for (s32 i = 0; i < 8; i++) {
        floorBuffer[i].info.m_Mesh = -2;
    }
    for (s32 i = 0; i < 8; i++) {
        extraBuffer[i] = 0;
    }
    ceilings.data = ceilingBuffer;
    ceilings.capacity = 8;
    ceilings.count = 0;
    walls.data = wallBuffer;
    walls.capacity = 16;
    walls.count = 0;
    floors.data = floorBuffer;
    floors.capacity = 8;
    floors.count = 0;
    extras.data = extraBuffer;
    extras.capacity = 8;
    extras.count = 0;
    // The character collides with the map above, to the sides and below.
    checkUpper = true;
    checkSide = true;
    checkLower = true;
    ringChecked = false;
    ringFound = false;
    stuckInWalls = false;
    wallKind15 = false;
    wallWater = false;
    stuckKind15 = false;
    stuckWater = false;
    stuck = false;
    shrinkWhenStuck = false;
    extraExcludeTime = 0.0f;
    slitMode = false;
    rollMode = false;
    shipMode = false;
    hipAttack = false;
    koopa2D = false;
    noStepWalls = false;
    fallFromWalk = false;
}

// 0x71008fd04c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from HitObj::walk, checkMeshPassThrough, and CheckCTree::_checkMap.
__attribute__((noinline)) void HitObj::begin(const math::Vec3& next, const CCollisionSceneWiiU* scene, u32 flags, f32 step) {
    math::Vec3 start = pos;
    nextPos = start;
    // With bit 0 of `flags` the object only takes `next`.
    if (flags & 1) {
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
    pushes[0] = math::Vec3(0.0f, 0.0f, 0.0f);
    prevPos = start;
    // Standing on a model mesh that is switched on and not of the kinds of bit 18, the object
    // goes where the mesh carried it.
    const CMeshWiiU* mesh = isResolved ? GetModelMesh(scene, rideMesh) : nullptr;
    if (mesh == nullptr || (mesh->m_Attribute & (1ull << 18)) || mesh->m_Disabled) {
        pushCount = 0;
        for (s32 i = 1; i < 5; i++) {
            pushes[i] = math::Vec3(0.0f, 0.0f, 0.0f);
        }
        pos = next;
        updateProbes();
        return;
    }
    math::Vec3 carried = mesh->m_Matrix.Transform(ridePos);
    // On ground flatter than 30 degrees (and a mesh not of bit 43), a carry that is more up or
    // down than across keeps only its height.
    if (!(mesh->m_Attribute & (1ull << 43))) {
        f32 slope = nn::util::RadianToDegree(nn::util::AcosEst(groundContact.normal.get_y()));
        if (slope < 30.0f) {
            math::Vec3 d = carried - rideWorld;
            if (d.get_y() * d.get_y() > d.get_x() * d.get_x() + d.get_z() * d.get_z()) {
                carried = math::Vec3(rideLocal.get_x(), carried.get_y(), rideLocal.get_z());
            }
        }
    }
    // A mesh that did not move leaves the object where it stood on it.
    if (carried == rideWorld) {
        carried = rideLocal;
    }
    math::Vec3 move = next - start;
    math::Vec3 target = carried + mesh->m_Origin + move;
    // The mesh's push: from the start to where it carried the object. It is taken only when it
    // rises at least jumpParam (9999 unless the character sets it).
    math::Vec3 push = target - move - nextPos;
    pushes[0] = push;
    if (push.get_y() < jumpParam) {
        push = math::Vec3(0.0f, 0.0f, 0.0f);
        pushes[0] = push;
        target = next;
    }
    // Per frame of `step`; then the average of the last four pushes.
    if (step > 0.0f) {
        pushes[0] = push * (1.0f / step);
    }
    if (pushCount == 4) {
        pushes[1] = pushes[2];
        pushes[2] = pushes[3];
        pushes[3] = pushes[4];
    }
    pushCount = pushCount >= 4 ? 4 : pushCount + 1;
    pushes[pushCount] = pushes[0];
    math::Vec3 sum(0.0f, 0.0f, 0.0f);
    for (s32 i = 1; i <= pushCount; i++) {
        sum = sum + pushes[i];
    }
    pushes[0] = sum * (1.0f / static_cast<f32>(pushCount));
    pos = target;
    updateProbes();
}

// 0x71008fd670
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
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
    // particular NaN) give both casts a second use, so InstCombine does not fold the z copy away
    // (docs/FAKES.md).
    int32x4_t axisBits = vreinterpretq_s32_f32(vsetq_lane_f32(0.0f, matrix.get_axis_y()._v, 3));
    int32x4_t dirBits = vreinterpretq_s32_f32(headProbes[1].dir._v);
    __builtin_assume(axisBits[0] != 0x7fffffff);
    __builtin_assume(dirBits[2] != 0x7fffffff);
    *reinterpret_cast<int32x4_t*>(&headProbes[0].dir) = vsetq_lane_s32(vgetq_lane_s32(dirBits, 2), axisBits, 2);
}

// 0x71008fd8e8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from its 9 callers.
__attribute__((noinline)) void HitObj::setPos(const math::Vec3& p) {
    pos = p;
    nextPos = p;
    startPos = p;
    pos = p;
    updateProbes();
    isResolved = false;
    for (s32 i = 0; i < 5; i++) {
        pushes[i] = math::Vec3(0.0f, 0.0f, 0.0f);
    }
    pushCount = 0;
    prevPos = pos;
    for (s32 i = 0; i < contactCount; i++) {
        contacts[i].reset();
    }
    groundContact.reset();
}

// The nearest face of the mesh that the segment p-q (in the mesh's space) crosses from the front:
// where on the segment, and the face's normal. (Provisional name; main inlines it.)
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
bool HitObj::checkMeshPassThrough(const void* unused, HitObj* obj, const CCollisionSceneWiiU* scene, u64 exclude) {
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

// A leg of CheckWallSegments: tested only if non-degenerate and not rising.
static inline __attribute__((always_inline)) bool CheckWallLeg(const math::Vec3& from, const math::Vec3& to,
                                                               WallSegmentHit* out, CFaceList& list,
                                                               CFaceHitQuery::Face* faces, u32 faceMax,
                                                               const HitFaceSelection& walls) {
    // FAKE: branch weight (0.6) keeps leg 1's y/z != check laid out before fcmp <= as in main.
    if ((from.get_x() != to.get_x() ||
         __builtin_expect_with_probability(from.get_y() != to.get_y() || from.get_z() != to.get_z(), 1, 0.6)) &&
        to.get_y() <= from.get_y()) {
        list = {faces, faceMax};
        return HitSegmentFaces(from, to, &out->m_Query, &list, nullptr, walls.m_Indices, 0, 0);
    }
    return false;
}

// 0x71008fe08c
// FAKE: noinline (docs/FAKES.md): main calls it twice out of line from HitObj::walk.
__attribute__((noinline)) bool CheckWallSegments(WallSegmentHit* out, HitObj* obj, const CCollisionSceneWiiU* scene,
                       const math::Vec3& start, const math::Vec3& end, u64 exclude) {
    HitFaceSelection walls;
    walls.m_Obj = nullptr;
    walls.m_HasWater = false;
    walls.m_WaterOnly = true;
    walls.m_Faces = nullptr;
    walls.m_FaceMax = 0;
    walls.m_Count = 0;
    walls.m_SceneOnly = out->m_SceneOnly;
    walls.selectWalls(obj, scene, exclude, false, true);
    CFaceHitQuery::Face* faces = walls.m_Faces;
    u32 faceMax = walls.m_FaceMax;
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
    CFaceList list;
    // A leg that rises, or has no length, is not tested.
    for (int i = 0; i < 2; ++i) {
        if (CheckWallLeg(from, to, out, list, faces, faceMax, walls)) {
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

// Enters the face `hit` met in `contacts`.
static void AddFaceHit(ContactList<MapContact>* contacts, const FaceHit& hit) {
    if (contacts->count != static_cast<u64>(static_cast<s64>(contacts->capacity))) {
        s32 idx = static_cast<s32>(contacts->count++);
        MapContact& contact = contacts->data[idx];
        contact.info = hit.m_Info;
        const math::Vec3& pos = *reinterpret_cast<const math::Vec3*>(&hit.m_Pos);
        const math::Vec3& normal = *reinterpret_cast<const math::Vec3*>(&hit.m_Normal);
        contact.pos = pos;
        contact.normal = normal;
    }
}

// 0x71008fb700
void HitObj::walk(const CTreeWiiU* tree, const CCollisionSceneWiiU* scene, u64 exclude) {
    // The kinds each pass leaves out besides `exclude` (the character's getCollisionMask):
    // bit 15 always; the walls and the passes through faces bit 21 too (not during the hip
    // attack outside Bowser's 2D stages), the ground and the ceilings bit 52; bit 14 as well
    // while extraExcludeTime runs.
    // FAKE: anchors this + 0x17520 (&probeInfos[0].m_Mesh) as the base for the 0x17520..0x17f64 block
    // (koopa2D, extraExcludeTime, contact lists, wallTouched, checkSide, and the 16 unrolled m_Mesh = -2
    // stores) matching main's x24 register; CodeGenPrepare splits at 0x17690 across the contactCount branch
    // otherwise (docs/FAKES.md).
    u8* hiBase = reinterpret_cast<u8*>(this) + offsetof(HitObj, probeInfos) + offsetof(CFaceHitQuery::FaceInfo, m_Mesh);
    FAKE_VALUE(hiBase);
    auto hiAt = [hiBase](size_t off) -> u8* { return hiBase + (off - 0x17520); };
    bool& hiKoopa2D = *reinterpret_cast<bool*>(hiAt(offsetof(HitObj, koopa2D)));
    f32& hiExtraExcludeTime = *reinterpret_cast<f32*>(hiAt(offsetof(HitObj, extraExcludeTime)));
    bool& hiWallTouched = *reinterpret_cast<bool*>(hiAt(offsetof(HitObj, wallTouched)));
    bool& hiCheckSide = *reinterpret_cast<bool*>(hiAt(offsetof(HitObj, checkSide)));
    ContactList<MapContact>& hiCeilings = *reinterpret_cast<ContactList<MapContact>*>(hiAt(offsetof(HitObj, ceilings)));
    ContactList<MapContact>& hiWalls = *reinterpret_cast<ContactList<MapContact>*>(hiAt(offsetof(HitObj, walls)));
    ContactList<MapContact>& hiFloors = *reinterpret_cast<ContactList<MapContact>*>(hiAt(offsetof(HitObj, floors)));
    ContactList<u64>& hiExtras = *reinterpret_cast<ContactList<u64>*>(hiAt(offsetof(HitObj, extras)));

    u64 passExclude = exclude | 0x208000;
    u64 ceilingExclude = exclude | 0x10000000008000ull;
    u64 groundExclude = passExclude;
    if (hipAttack && !hiKoopa2D) {
        groundExclude &= ~0x200000ull;
    }
    if (hiExtraExcludeTime > 0.0f) {
        passExclude = exclude | 0x20c000;
        ceilingExclude = exclude | 0x1000000000c000ull;
        groundExclude |= 0x4000;
    }
    bool wasAirborne = m_Airborne;
    math::Vec3 target = pos;
    math::Vec3 from = nextPos;
    // The faces met this frame start empty.
    hiWalls.data = wallBuffer;
    hiWalls.capacity = 16;
    hiFloors.data = floorBuffer;
    hiFloors.capacity = 8;
    hiCeilings.data = ceilingBuffer;
    hiCeilings.capacity = 8;
    hiExtras.data = extraBuffer;
    hiExtras.capacity = 8;
    bumpInfo.m_Mesh = -2;
    headInfo.m_Mesh = -2;
    hiWallTouched = false;
    hiCeilings.count = 0;
    hiWalls.count = 0;
    hiFloors.count = 0;
    hiExtras.count = 0;
    math::Vec3 moveDir(0.0f, 0.0f, 0.0f);
    // A moving mesh that passed through the object since the last frame takes it along; a wall
    // on the way from the old start to there stops it.
    math::Vec3 oldStart = nextPos;
    if (checkMeshPassThrough(nullptr, this, scene, passExclude)) {
        WallSegmentHit hit;
        hit.m_SceneOnly = true;
        ClearQuery(&hit.m_Query);
        math::Vec3 carried = nextPos;
        if (CheckWallSegments(&hit, this, scene, oldStart, carried, passExclude)) {
            math::Vec3 move = target - from;
            math::Vec3 wall(hit.m_Query.m_Pos._v);
            startPos = wall;
            pos = wall;
            nextPos = wall;
            updateProbes();
            math::Vec3 next = move + wall;
            begin(next, scene, 1, 0.0f);
        }
    }
    target = pos;
    from = nextPos;
    math::Vec3 move = target - from;
    // Riding a slope of the kinds of bit 23 while airborne: the move into its normal is taken
    // off.
    bool slopeWall = onSlopeWall;
    bool cornered = false;
    u64 slopeAttribute = slopeWallAttribute;
    if (slopeWall && static_cast<u8>(groundContact.part) != 0 && move.get_y() < 0.0f) {
        math::Vec3 normal = groundContact.normal;
        f32 length = normal.LengthSquared();
        math::Vec3 into;
        if (length != 0.0f) {
            f32 dot = move.Dot(normal);
            into = normal * (dot / length);
        } else {
            into = move;
        }
        move = move - into;
    }
    onSlopeWall = false;
    slopeWallAttribute = 0;
    // Three flags of the frame not traced yet, and headBlocked.
    std::memset(pad_12ce2, 0, sizeof(pad_12ce2));
    headBlocked = false;
    if (m_Rising) {
        groundHistory = 0;
    } else {
        groundHistory = (groundHistory << 1) | (m_Airborne ? 0u : 1u);
    }
    f32 dy = move.get_y();
    math::Vec3 flat = move;
    flat.set_y(0.0f);
    math::Vec3 flatRaw = flat;
    if (flat.LengthSquared() > 0.0f) {
        flat.set_z(move.get_z());
        flat.Normalize();
        moveDir = flat;
    }
    if (dy <= 0.0f) {
        ceilingExclude |= 0x200000;
    }

    // The faces near the whole move, then the object goes back to where it started: the walls
    // pass moves it across, then the ground pass up or down.
    collectNearFaces(tree, scene, exclude, 0);
    pos = nextPos;
    startPos = nextPos;
    updateProbes();
    moveResult = 0;
    isResolved = false;
    if (!wasAirborne) {
        moveResult = HIT_OBJ_MOVE_ON_GROUND;
    }
    HitFaceSelection wallFaces;
    wallFaces.clear();
    wallFaces.m_Faces = nullptr;
    f32 moveLength = move.Length();
    f32 flatLength = flatRaw.Length();
    wallFaces.selectWalls(this, scene, exclude, true, false);
    bool pushed = false;
    bool waterOnly = false;

    // Airborne or rising: the probes swept along the rise find the ceiling it meets
    // (SweepProbes) and cut the rise there.
    f32 fall = 0.0f;
    bool rising = false;
    bool sweepMissed = false;
    if (m_Airborne || m_Rising) {
        HitFaceSelection all;
        all.clear();
        all.m_Faces = nullptr;
        all.selectWalls(this, scene, ceilingExclude, false, true);
        CeilingHit ceiling;
        ceiling.m_Depth = 0.0f;
        ceiling.m_Normal = math::Vec3(0.0f, 0.0f, 0.0f);
        math::Vec3 sweepFrom = from;
        sweepMissed = true;
        if (SweepProbes(std::max(dy, 0.0f), &ceiling, this, scene, ceilingExclude, &all, sweepFrom)) {
            rising = dy > 0.0f;
            if (dy > 0.0f) {
                // The head meets the ceiling: noted, and the rise ends under it.
                bumpInfo = ceiling.m_Info;
                f32 newDy = dy + ceiling.m_Depth;
                if (hiCeilings.count != static_cast<u64>(static_cast<s64>(hiCeilings.capacity))) {
                    s32 idx = static_cast<s32>(hiCeilings.count++);
                    MapContact& contact = hiCeilings.data[idx];
                    contact.info = ceiling.m_Info;
                    f32 top = offsetY + (baseSize.get_y() + baseSize.get_y());
                    math::Vec3 hitPos = sweepFrom;
                    hitPos.set_y(ceiling.m_Depth + (dy + (sweepFrom.get_y() + top)));
                    contact.pos = hitPos;
                    contact.normal = ceiling.m_Normal;
                }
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
        floorFaces.m_Faces = nullptr;
        floorFaces.selectFloors(this, scene, groundExclude, 1, false);
        bool found = false;
        bool slope = false;
        f32 down = dy > 0.0f ? 0.0f : dy;
        for (s32 i = 0; i < contactCount; i++) {
            math::Vec3 base = pos + contacts[i].offset;
            math::Vec3 start = base;
            math::Vec3 end = start;
            start.set_y(start.get_y() + 0.001f);
            end.set_y((down - offsetY) + end.get_y());
            CFaceHitQuery query;
            ClearQuery(&query);
            CFaceList list = {floorFaces.m_Faces, floorFaces.m_FaceMax};
            if (HitSegmentFaces(start, end, &query, &list, nullptr, floorFaces.m_Indices, 0, 0) &&
                vgetq_lane_f32(query.m_Pos._v, 1) > floorY) {
                found = true;
                slope = (query.m_Info.m_Attribute >> 23) & 1;
                floorY = vgetq_lane_f32(query.m_Pos._v, 1);
            }
        }
        if (found) {
            if (!slope && (m_Airborne || m_Rising)) {
                floorY += offsetY;
            }
        } else {
            floorY = -99999.0f;
            if (groundRingRadius > 0.0f) {
                GroundRing ring;
                ring.m_Radius = groundRingRadius;
                ring.m_Obj = this;
                ring.m_Faces = {faces.data, faces.size};
                ring.m_Indices = floorFaces.m_Indices;
                math::Vec3 center = matrix.get_axis_w();
                ring.m_Center = center;
                ring.m_Center.set_y(dy + center.get_y());
                ring.m_Up = std::max(-dy, 0.0f) - baseSize.get_y();
                ring.m_Length = baseSize.get_y() + ((m_Airborne || m_Rising) ? offsetY : offsetY + offsetY);
                if (ring.check()) {
                    floorY = vgetq_lane_f32(ring.m_Pos._v, 1);
                    if (!((ring.m_Info.m_Attribute >> 23) & 1) && (m_Airborne || m_Rising)) {
                        floorY += offsetY;
                    }
                }
            }
        }
    }

    // The walls pass across the move (ResolveWalls), then the step pass and, standing still,
    // the body once more (ResolveStep).
    bool shrunk = false;
    math::Vec3 shrunkSize(0.0f, 0.0f, 0.0f);
    math::Vec3 flatMove = move;
    flatMove.set_y(0.0f);
    bool moved = moveLength != 0.0f;
    // Keep `passExclude` / `ceilingExclude` / `groundExclude` cleanly anchored.
    ResolveWalls(flatLength, dy, fall, floorY, &shrunk, &shrunkSize, this, scene, &passExclude, &ceilingExclude,
                 &groundExclude, &slopeWall, &wallFaces, &waterOnly, &pushed, &cornered, slopeAttribute,
                 math::Vec3(from), flatMove, math::Vec3(moveDir), moved);
    ResolveStep(dy, fall, floorY, this, scene, &wallFaces, &pushed, passExclude, ceilingExclude, groundExclude,
                waterOnly, math::Vec3(from), moved);

    // The vertical move.
    f32 newY = dy + pos.get_y();
    pos.set_y(newY);
    startPos = pos;
    nextPos = pos;
    updateProbes();

    GroundHit ground;
    ground.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
    if (resolveGround(dy, tree, scene, moveDir, groundExclude, &ground)) {
        f32 groundY = ground.m_Pos.get_y();
        // A slope of the kinds of bit 23 counts as ground only when flat (and never once the
        // walls pass was blocked in a corner).
        bool sloped = ((ground.m_Attribute >> 23) & 1) && !cornered &&
                      !(std::fabs(groundContact.normal.get_y() - 1.0f) < 0.01f);
        if (!sloped) {
            // Rising, the ground only stops the object once it has gone below it; a floor of
            // the one-way kinds (bit 46) never lifts the object from below.
            bool snap = !(m_Rising && groundY <= newY);
            if (snap && ((ground.m_Attribute >> 46) & 1) && groundY > pos.get_y()) {
                snap = false;
            }
            if (snap) {
                // Snapped: the feet go to the floor's height at once.
                pos.set_y(groundY);
                startPos = pos;
                nextPos = pos;
                updateProbes();
                moveResult |= HIT_OBJ_MOVE_ON_GROUND;
                if (!m_Rising) {
                    m_Airborne = false;
                }
                updateRidePos(scene);
                // A ceiling within the head's height once on the ground (the step height at most
                // 1.2 for it, the half height grown by 0.49 of it).
                f32 step = offsetY;
                f32 headStep = step;
                if (step > 1.4f) {
                    headStep = 1.2f;
                    offsetY = 1.2f;
                }
                math::Vec3 grown = baseSize;
                size = grown;
                f32 grownY = grown.get_y();
                math::Vec3 headTop(0.0f, grownY + headStep * 0.5f, 0.0f);
                grown.set_y(grownY + headStep * 0.49f);
                baseSize = grown;
                matrix.set_axis_w(pos + headTop);
                FaceHit head;
                if (checkHead(scene, ceilingExclude, &head)) {
                    AddFaceHit(&hiCeilings, head);
                    headBlocked = true;
                    headInfo = head.m_Info;
                }
                offsetY = step;
                baseSize = size;
                updateProbes();
            } else {
                isResolved = false;
                pushCount = 0;
                m_Airborne = true;
                for (s32 i = 0; i < 5; i++) {
                    pushes[i] = math::Vec3(0.0f, 0.0f, 0.0f);
                }
            }
        } else {
            if (m_Airborne || m_Rising) {
                // A slope of the kinds that only count as ground when flat: the object keeps to it
                // (no higher than it is) and notes it.
                if ((ground.m_Attribute >> 46) & 1) {
                    f32 y = pos.get_y();
                    y = groundY > y ? y : groundY;
                    pos = math::Vec3(pos.get_x(), y, pos.get_z());
                    nextPos = pos;
                    startPos = pos;
                    updateProbes();
                } else {
                    pos.set_y(ground.m_Pos.get_y());
                    nextPos = pos;
                    startPos = pos;
                    updateProbes();
                }
                onSlopeWall = true;
                slopeWallAttribute = ground.m_Attribute;
            }
            isResolved = false;
            pushCount = 0;
            m_Airborne = true;
            for (s32 i = 0; i < 5; i++) {
                pushes[i] = math::Vec3(0.0f, 0.0f, 0.0f);
            }
        }
    } else {
        // Airborne.
        isResolved = false;
        pushCount = 0;
        m_Airborne = true;
        for (s32 i = 0; i < 5; i++) {
            pushes[i] = math::Vec3(0.0f, 0.0f, 0.0f);
        }
        if (!sweepMissed) {
            // The head probes against the ceilings while rising.
            math::Vec3 grown = baseSize;
            size = grown;
            f32 grownY = grown.get_y();
            math::Vec3 bumpTop(0.0f, grownY + offsetY * 0.5f, 0.0f);
            grown.set_y(grownY + offsetY * 0.49f);
            baseSize = grown;
            matrix.set_axis_w(pos + bumpTop);
            HeadBumpHit bump;
            bump.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
            math::Vec3 rose = pos - from;
            if (checkHeadBump(floorY, tree, scene, rose, ceilingExclude, &bump)) {
                // The head stops under the ceiling (2.1 half heights below it) and the rise
                // ends.
                AddFaceHit(&hiCeilings, bump.m_Hit);
                pos = math::Vec3(pos.get_x(), bump.m_Pos.get_y() + baseSize.get_y() * -2.1f, pos.get_z());
                startPos = pos;
                nextPos = pos;
                updateProbes();
                bumpInfo = bump.m_Hit.m_Info;
                m_Rising = false;
                moveResult = HIT_OBJ_MOVE_HEAD_BUMP;
            } else {
                pos = math::Vec3(pos.get_x(), from.get_y() + dy, pos.get_z());
                startPos = pos;
                nextPos = pos;
                updateProbes();
                if (rising) {
                    m_Rising = false;
                    moveResult = HIT_OBJ_MOVE_HEAD_BUMP;
                }
            }
            pos = pos;
            updateProbes();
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
        start.set_y(from.get_y() + 0.05f);
        math::Vec3 end = pos;
        end.set_y(pos.get_y() + 0.05f);
        if (!hiCheckSide) {
            start = end;
            start.set_y(from.get_y() + 0.05f);
        }
        if (CheckWallSegments(&hit, this, scene, start, end, passExclude)) {
            math::Vec3 half = (from + math::Vec3(hit.m_Query.m_Pos._v)) * 0.5f;
            startPos = half;
            pos = half;
            nextPos = half;
            updateProbes();
            moveResult |= HIT_OBJ_MOVE_ON_GROUND;
            updateRidePos(scene);
            baseSize = size;
            updateProbes();
        } else {
            // Kept inside the box about boundsMtx's centre.
            math::Vec3 low = boundsMtx.get_axis_w() - boundsHalf;
            math::Vec3 high = boundsMtx.get_axis_w() + boundsHalf;
            math::Vec3 kept(std::fmin(std::fmax(pos.get_x(), low.get_x()), high.get_x()),
                            std::fmin(std::fmax(pos.get_y(), low.get_y()), high.get_y()),
                            std::fmin(std::fmax(pos.get_z(), low.get_z()), high.get_z()));
            if (!(kept == pos)) {
                startPos = kept;
                pos = kept;
                nextPos = kept;
                updateProbes();
            }
        }
    }
    // The faces the probes stand on, for the debug display.
    for (s32 i = 0; i < 16; i++) {
        *reinterpret_cast<s16*>(hiBase + i * sizeof(CFaceHitQuery::FaceInfo)) = -2;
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
// assume gives (FAKE, see include/global/c_collision_scene.h).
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

// 0x71008fe298
void SweepSphereFaces(f32 radius, HitFaceHitList* list, const math::Vec3& center, bool grounded,
                      const HitFaceSelection* selection, u64 only) {
    list->m_Radius = radius;
    const CFaceHitQuery::Face* faces = selection->m_Faces;
    for (const s32* index = selection->m_Indices; *index != -1; index++) {
        const CFaceHitQuery::Face& face = faces[*index];
        u64 attribute = face.m_Info.m_Attribute;
        if (only != 0 && (attribute & only) == 0) {
            continue;
        }
        if (list->m_Exclude & attribute) {
            continue;
        }
        math::Vec3 normal(face.m_Normal._v);
        if (list->m_FacingOnly && normal.Dot(list->m_Dir) < 0.0f) {
            continue;
        }
        // The slopes: at least CollisionParam's lower bound, and in the air no more than its
        // upper one (the bit-23 faces are always tested).
        if (!(attribute & (1ull << 23))) {
            f32 slope = GetSlopeAngle(normal);
            if (grounded) {
                if (slope < g_CollisionParam.m_SlopeAngleMin) {
                    continue;
                }
            } else if (slope < g_CollisionParam.m_SlopeAngleMin || slope > g_CollisionParam.m_SlopeAngleMax) {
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
        f32 height = list->m_Height;
        if (start.get_y() < list->m_MinY) {
            f32 y = start.get_y();
            start.set_y(list->m_MinY);
            height += y - list->m_MinY;
        }
        nn::util::Vector3fType up = math::Vec3(0.0f, 1.0f, 0.0f);
        if (height <= 0.0f) {
            height = 0.0f;
        }
        bool hit;
        if (height > 0.0f) {
            hit = HitCapsuleTriangle(radius, height, &result, &start, &face.m_Vertices[0], &face.m_Vertices[1],
                                     &face.m_Vertices[2], &face.m_Normal, &up);
        } else {
            hit = HitSphereTriangle(radius, &result, &start, &face.m_Vertices[0], &face.m_Vertices[1],
                                    &face.m_Vertices[2], &face.m_Normal, &up);
        }

        // The debug ellipse test: an object whose sizes across differ (or any, with
        // m_EllipseRound) is tested again in the space where its ellipse, turned by m_Angle
        // degrees about y, is a circle of `radius`, and the hit is taken back out of it.
        if (g_CollisionParam.m_EllipseTest && list->m_SizeX > 0.0f && list->m_SizeZ > 0.0f &&
            !(!g_CollisionParam.m_EllipseRound && list->m_SizeX == list->m_SizeZ)) {
            math::Mtx43 turn;
            turn.SetRotateAxis('y', -list->m_Angle);
            math::Mtx43 toEllipse =
                math::Mtx43::MakeTranslation(-start) * turn *
                math::Mtx43::MakeScale(math::Vec3(radius / list->m_SizeX, 1.0f, radius / list->m_SizeZ));
            turn.SetRotateAxis('y', list->m_Angle);
            math::Mtx43 fromEllipse =
                math::Mtx43::MakeScale(math::Vec3(list->m_SizeX / radius, 1.0f, list->m_SizeZ / radius)) * turn *
                math::Mtx43::MakeTranslation(start);
            math::Vec3 a = toEllipse.Transform(math::Vec3(face.m_Vertices[0]._v));
            math::Vec3 b = toEllipse.Transform(math::Vec3(face.m_Vertices[1]._v));
            math::Vec3 c = toEllipse.Transform(math::Vec3(face.m_Vertices[2]._v));
            math::Vec3 turnedNormal = (b - a).Cross(c - a);
            turnedNormal.Normalize();
            nn::util::Vector3fType origin = math::Vec3::Zero();
            nn::util::Vector3fType va = a;
            nn::util::Vector3fType vb = b;
            nn::util::Vector3fType vc = c;
            nn::util::Vector3fType vn = turnedNormal;
            hit = HitCapsuleTriangle(radius, height, &result, &origin, &va, &vb, &vc, &vn, &up);
            result.m_Pos = fromEllipse.Transform(math::Vec3(result.m_Pos._v));
            math::Vec3 push = fromEllipse.TransformNormal(math::Vec3(result.m_Push._v));
            result.m_Push = push;
            if (hit) {
                g_CollisionParam.m_EllipsePush = push;
                g_CollisionParam.m_EllipseFlatPushed = push;
                g_CollisionParam.m_EllipsePushLength = push.Length();
                g_CollisionParam.m_EllipseFlatPushedLength = push.Length();
            }
            // Only the push along the face's normal across, for lists that ask for it.
            if (list->m_Ellipse && g_CollisionParam.m_EllipseFlatPush) {
                math::Vec3 across(normal.get_x(), 0.0f, normal.get_z());
                if (across.LengthSquared() != 0.0f) {
                    across.Normalize();
                }
                f32 lengthSquared = across.LengthSquared();
                if (lengthSquared != 0.0f) {
                    push = across * (push.Dot(across) / lengthSquared);
                }
                if (hit) {
                    g_CollisionParam.m_EllipseFlatPushed = push;
                    g_CollisionParam.m_EllipseFlatPushedLength = push.Length();
                }
                result.m_Push = push;
            }
            g_CollisionParam.m_EllipsePushPercent =
                g_CollisionParam.m_EllipseFlatPushedLength / g_CollisionParam.m_EllipsePushLength * 100.0f;
        }
        if (!hit) {
            continue;
        }

        // On the ground a wall (or a bit-33 face) met in the lowest tenth of the capsule is left
        // to the step pass; a face met from behind (across) is not kept.
        math::Vec3 pos(result.m_Pos._v);
        bool floorLike = normal.get_y() > g_CollisionParam.m_UpperFaceNormalY && !(attribute & (1ull << 33));
        if (grounded && !floorLike && pos.get_y() < center.get_y() + height * 0.1f) {
            continue;
        }
        math::Vec3 flat = pos - center;
        flat.set_y(0.0f);
        if (normal.Dot(flat) > 0.0f) {
            continue;
        }
        HitFaceHit entry;
        entry.m_Face = &face;
        entry.m_Time = result.m_Time;
        entry.m_Angle = 0.0f;
        entry.m_Pos = pos;
        entry.m_Offset = pos - center;
        entry.m_Normal = normal;
        entry.m_Work[0] = result.m_Work[0];
        entry.m_Work[1] = result.m_Work[1];
        list->add(entry);
    }
}

// FAKE: (docs/FAKES.md) the face's normal read through a helper: main forms a fresh address for the
// normal after the test call instead of reusing the call argument's, which a plain read merges.
static inline math::Vec3 FaceNormal(const CFaceHitQuery::Face& face) {
    return math::Vec3(face.m_Normal._v);
}

// The hit a probe keeps, with the test's push.
static inline void AddProbeHit(HitFaceHitList* list, const CFaceHitQuery::Face& face, const CapsuleTriangleHit& result,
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

// 0x71008fed98
void SweepProbeFaces(f32 radius, HitFaceHitList* list, const math::Vec3& center, const HitFaceSelection* selection) {
    // A probe is a sphere of half the radius (a capsule when the list has a height), tested
    // against the selected faces low enough to be walls or ceilings (normal Y at most
    // CollisionParam::m_UpperFaceNormalY) or of bit 33.
    const CFaceHitQuery::Face* faces = selection->m_Faces;
    CapsuleTriangleHit result;
    result.m_Hit = false;
    result.m_Time = 0.0f;
    result.m_Pos._v = nn::util::neon::VectorZero();
    result.m_Push._v = nn::util::neon::VectorZero();
    list->m_Radius = radius * 0.5f;
    for (const s32* index = selection->m_Indices; *index != -1; index++) {
        const CFaceHitQuery::Face& face = faces[*index];
        bool steep = !(vgetq_lane_f32(face.m_Normal._v, 1) <= g_CollisionParam.m_UpperFaceNormalY) &&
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
        AddProbeHit(list, face, result, pos, center, normal);
        // Only the first unless CollisionParam asks for every hit.
        if (!g_CollisionParam.m_SweepAllHits) {
            return;
        }
    }
}

// FAKE: always_inline copy of libc++'s std::remove_if (docs/FAKES.md): main inlines the three
// remove_if calls of SortFaceHits; ours keeps two of them out of line.
template <class It, class Pred>
static __attribute__((always_inline)) inline It RemoveIfInline(It first, It last, Pred pred) {
    first = std::find_if<It, Pred&>(first, last, pred);
    if (first != last) {
        It i = first;
        while (++i != last) {
            if (!pred(*i)) {
                *first = std::move(*i);
                ++first;
            }
        }
    }
    return first;
}

// 0x71008fef40
void SortFaceHits(HitFaceHitList* list, const math::Vec3& velocity, bool skipSideTest) {
    list->m_Push = math::Vec3(0.0f, 0.0f, 0.0f);
    list->m_Inside = false;
    if (list->m_Hits.empty() || !(list->m_FirstTime < 1.0f)) {
        return;
    }

    // Hits ahead of the move on both its sides: the shape is wedged in.
    if (!skipSideTest &&
        !(velocity.get_x() == 0.0f && velocity.get_y() == 0.0f && velocity.get_z() == 0.0f)) {
        bool left = false;
        bool right = false;
        s32 count = static_cast<s32>(list->m_Hits.size());
        for (s32 i = 0; i < count; i++) {
            const math::Vec3& offset = list->m_Hits[i].m_Offset;
            if (velocity.Dot(offset) < 0.0f) {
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
            list->m_Inside = true;
            return;
        }
    }

    // Each hit, newest first, marked as met on an edge when the way to it is not straight
    // against its face's normal.
    std::deque<SortedFaceHit> sorted;
    s32 count = static_cast<s32>(list->m_Hits.size());
    for (s32 i = 0; i < count; i++) {
        const HitFaceHit& hit = list->m_Hits[i];
        math::Vec3 inward = math::Vec3(0.0f, 0.0f, 0.0f) - hit.m_Normal;
        inward.Normalize();
        math::Vec3 way = hit.m_Offset;
        way.Normalize();
        SortedFaceHit entry;
        entry.m_Index = i;
        entry.m_Edge = (inward - way).LengthSquared() > 0.01f;
        sorted.push_front(entry);
    }

    // CollisionParam::m_HitSortMode picks which hits count and how their directions are taken.
    bool edgeByNormal = false;  // edge hits are taken in the direction of their face
    bool faceByNormal = false;  // face hits are, edge hits by the way to them
    switch (g_CollisionParam.m_HitSortMode) {
    case 1:
        edgeByNormal = true;
        break;
    case 2:
        // Only the face hits.
        sorted.erase(RemoveIfInline(sorted.begin(), sorted.end(),
                                    [](const SortedFaceHit& entry) { return entry.m_Edge; }),
                     sorted.end());
        break;
    case 3:
        std::partition(sorted.begin(), sorted.end(), [](const SortedFaceHit& entry) { return !entry.m_Edge; });
        break;
    case 4:
        std::partition(sorted.begin(), sorted.end(), [](const SortedFaceHit& entry) { return entry.m_Edge; });
        break;
    case 5:
        // Only the face hits when there is one.
        if (std::count_if(sorted.begin(), sorted.end(), [](const SortedFaceHit& entry) { return !entry.m_Edge; }) !=
            0) {
            sorted.erase(RemoveIfInline(sorted.begin(), sorted.end(),
                                        [](const SortedFaceHit& entry) { return entry.m_Edge; }),
                         sorted.end());
        }
        break;
    case 6:
        // Only the face hits when there is one; otherwise mode 6 works as mode 1.
        if (std::count_if(sorted.begin(), sorted.end(), [](const SortedFaceHit& entry) { return !entry.m_Edge; }) !=
            0) {
            sorted.erase(RemoveIfInline(sorted.begin(), sorted.end(),
                                        [](const SortedFaceHit& entry) { return entry.m_Edge; }),
                         sorted.end());
        } else {
            edgeByNormal = true;
        }
        break;
    case 7: {
        // Marked again across (x and z), and an edge hit lying along the normal of a face hit
        // counts as a face hit.
        sorted.clear();
        for (s32 i = 0; i < static_cast<s32>(list->m_Hits.size()); i++) {
            const HitFaceHit& hit = list->m_Hits[i];
            math::Vec3 inward = math::Vec3(0.0f, 0.0f, 0.0f) - hit.m_Normal;
            inward.set_y(0.0f);
            inward.Normalize();
            math::Vec3 way = hit.m_Offset;
            way.set_y(0.0f);
            way.Normalize();
            SortedFaceHit entry;
            entry.m_Index = i;
            entry.m_Edge = (inward - way).LengthSquared() > 0.01f;
            sorted.push_front(entry);
        }
        for (SortedFaceHit& entry : sorted) {
            if (!entry.m_Edge) {
                continue;
            }
            math::Vec3 way = list->m_Hits[entry.m_Index].m_Offset;
            way.set_y(0.0f);
            way.Normalize();
            for (const SortedFaceHit& face : sorted) {
                if (face.m_Edge) {
                    continue;
                }
                math::Vec3 normal = list->m_Hits[face.m_Index].m_Normal;
                normal.set_y(0.0f);
                normal.Normalize();
                if (way.Dot(normal) > 0.99f) {
                    entry.m_Edge = false;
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
    if (!sorted.empty()) {
        f32 low = 0.0f;
        f32 high = 0.0f;
        bool first = true;
        for (const SortedFaceHit& entry : sorted) {
            HitFaceHit& hit = list->m_Hits[entry.m_Index];
            f32 x = hit.m_Offset.get_x();
            f32 z = hit.m_Offset.get_z();
            bool atCenter = x == 0.0f && z == 0.0f;
            f32 angle = atCenter ? math::CalcDir(-hit.m_Normal.get_x(), -hit.m_Normal.get_z()) : math::CalcDir(x, z);
            hit.m_Angle = angle;
            if (edgeByNormal && entry.m_Edge) {
                angle = math::CalcDir(-hit.m_Normal.get_x(), -hit.m_Normal.get_z());
                hit.m_Angle = angle;
            }
            if (faceByNormal) {
                angle = (!entry.m_Edge || atCenter) ? math::CalcDir(-hit.m_Normal.get_x(), -hit.m_Normal.get_z())
                                                     : math::CalcDir(x, z);
                hit.m_Angle = angle;
            }
            if (first) {
                low = angle;
                high = angle;
                first = false;
                continue;
            }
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
                if (std::fabs(aboveHigh) <= std::fabs(belowLow)) {
                    high += aboveHigh;
                } else {
                    low += belowLow;
                }
            } else if (aboveHigh > 0.0f) {
                high += aboveHigh;
            } else if (belowLow < 0.0f) {
                low += belowLow;
            }
        }

        // Hits all round (an arc of 179 degrees or more): inside, with no push. Otherwise the
        // push comes from the only hit, or from the first one.
        const HitFaceHit* hit;
        if (list->m_Hits.size() == 1) {
            hit = &list->m_Hits[0];
        } else if (high - low < 179.0f) {
            hit = &list->m_Hits[list->m_First];
        } else {
            list->m_Inside = true;
            hit = nullptr;
        }
        if (hit != nullptr) {
            f32 x = hit->m_Offset.get_x();
            f32 z = hit->m_Offset.get_z();
            if (x == 0.0f && z == 0.0f) {
                // Met at the centre: a whole radius out along the face's normal across.
                list->m_Push.set_x(hit->m_Normal.get_x());
                list->m_Push.set_y(hit->m_Normal.get_y());
                list->m_Push.set_y(0.0f);
                list->m_Push.set_z(hit->m_Normal.get_z());
                list->m_Push.Normalize();
                list->m_Push *= list->m_Radius;
            } else if (g_CollisionParam.m_EllipseTest && list->m_SizeX > 0.0f && list->m_SizeZ > 0.0f &&
                       !(!g_CollisionParam.m_EllipseRound && list->m_SizeX == list->m_SizeZ)) {
                // The debug ellipse test: its push across, noted with the hit's position.
                math::Vec3 push(hit->m_PushOut._v);
                list->m_Push.set_x(push.get_x());
                list->m_Push.set_z(push.get_z());
                g_CollisionParam.m_SortPush = list->m_Push;
                g_CollisionParam.m_SortHitPos = hit->m_Pos;
            } else {
                // Out across until the hit is a radius away.
                f32 scale = list->m_Radius / std::sqrt(x * x + z * z) - 1.0f;
                if (scale > 0.0f) {
                    list->m_Push.set_x(x * -scale);
                    list->m_Push.set_z(z * -scale);
                } else {
                    list->m_Push.set_x(0.0f);
                    list->m_Push.set_z(0.0f);
                }
            }
            if (std::fabs(list->m_Push.get_x()) <= 0.0001f) {
                list->m_Push.set_x(0.0f);
            }
            if (std::fabs(list->m_Push.get_z()) <= 0.0001f) {
                list->m_Push.set_z(0.0f);
            }
        }
    }
}

}  // namespace chr
}  // namespace wld
