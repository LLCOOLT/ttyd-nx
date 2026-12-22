// The collision object that follows a character (wld::chr::HitObj) and its walk through the
// map's faces. The code sits between the player's WaterUp and HammerKaitenSwing states; none of
// it has RTTI or a name in the binary, so the names are invented after what the code does.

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

// Mesh `index` of the scene's model: the array's, then the extra ones.
const CMeshWiiU* GetModelMesh(const CCollisionScene* scene, u32 index) {
    const CModel& model = scene->m_Model;
    if (index < model.m_MeshCount) {
        return &model.m_Meshes[index];
    }
    return model.m_ExtraMeshes[index - model.m_MeshCount];
}

// The least and the greatest of three values.
f32 Min3(f32 a, f32 b, f32 c) {
    f32 ab = a > b ? b : a;
    return c < ab ? c : ab;
}
f32 Max3(f32 a, f32 b, f32 c) {
    f32 ab = b > a ? b : a;
    return c > ab ? c : ab;
}

}  // namespace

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

// 0x7100901870
bool HitObj::collectNearFaces(const CTreeWiiU* tree, const CCollisionSceneWiiU* scene, u64 exclude, u64 mask) {
    // The body: across the larger of the size's x and z, up from a step below the feet to a step
    // above the top of the body (in the air from the feet, half a step over the top), at the
    // start (nextPos) and at the end (pos) of the move.
    f32 step = offsetY;
    f32 half = baseSize.get_y();
    f32 radius = baseSize.get_x() < baseSize.get_z() ? baseSize.get_z() : baseSize.get_x();
    bool air = m_Airborne || m_Rising;
    f32 reach = air ? half + step * 0.5f : half + step;
    f32 startY = air ? nextPos.get_y() + (half + step * 0.5f) : nextPos.get_y() + half;
    math::Vec3 extent(radius, reach, radius);
    math::Vec3 grown(radius, reach * 1.01f, radius);
    math::Vec3 start(nextPos.get_x(), startY, nextPos.get_z());
    math::Vec3 move = pos - nextPos;
    math::Vec3 startMin = start - grown;
    math::Vec3 startMax = start + grown;
    math::Vec3 endMin = move + startMin;
    math::Vec3 endMax = move + startMax;
    math::Vec3 boxMin(startMin.get_x() < endMin.get_x() ? startMin.get_x() : endMin.get_x(),
                      startMin.get_y() < endMin.get_y() ? startMin.get_y() : endMin.get_y(),
                      startMin.get_z() < endMin.get_z() ? startMin.get_z() : endMin.get_z());
    math::Vec3 boxMax(startMax.get_x() > endMax.get_x() ? startMax.get_x() : endMax.get_x(),
                      startMax.get_y() > endMax.get_y() ? startMax.get_y() : endMax.get_y(),
                      startMax.get_z() > endMax.get_z() ? startMax.get_z() : endMax.get_z());
    math::Vec3 center = (boxMax + boxMin) * 0.5f;
    math::Vec3 boxHalf = (boxMax - boxMin) * 0.5f;
    // The feet and the top of the body at both ends of the move.
    f32 top = step + (half + half);
    math::Vec3 bodyMin(nextPos.get_x() < pos.get_x() ? nextPos.get_x() : pos.get_x(),
                       nextPos.get_y() < pos.get_y() ? nextPos.get_y() : pos.get_y(),
                       nextPos.get_z() < pos.get_z() ? nextPos.get_z() : pos.get_z());
    f32 nextTop = nextPos.get_y() + top;
    f32 posTop = pos.get_y() + top;
    math::Vec3 bodyMax(nextPos.get_x() > pos.get_x() ? nextPos.get_x() : pos.get_x(),
                       nextTop > posTop ? nextTop : posTop,
                       nextPos.get_z() > pos.get_z() ? nextPos.get_z() : pos.get_z());
    // The octree is searched with the box grown by 0.4 of the radius across and its height again.
    math::Vec3 queryHalf(radius * 0.4f + boxHalf.get_x(), reach * 1.01f + boxHalf.get_y(),
                         radius * 0.4f + boxHalf.get_z());

    firstFaceFound = 0;
    firstFaceLeftOut = 0;
    nearInfoList.data = nullptr;
    nearInfoList.size = 0;
    g_CollisionParam.m_NearFacesTested = 0;

    // Up to three gatherings: with the grown box, then, when they find more faces than
    // CollisionParam::m_NearFaceLimit, with the move's box, then with that box halved across.
    HitFaceBounds bounds;
    bounds.m_BoxMin = center - boxHalf;
    bounds.m_BoxMax = center + boxHalf;
    bounds.m_Min = bodyMin;
    bounds.m_Max = bodyMax;
    u32 found = 0;
    s32 kept = 0;
    auto collectPass = [&](const math::Vec3& qHalf, bool first) {
        HitFaceCollect collect;
        collect.m_QueryCenter = center;
        collect.m_QueryHalf = qHalf;
        collect.m_BoxCenter = center;
        collect.m_BoxHalf = boxHalf;
        collect.m_BodyMin = bodyMin;
        collect.m_BodyMax = bodyMax;
        collect.m_Tree = tree;
        collect.m_Scene = scene;
        collect.m_Obj = this;
        collect.m_SkipMesh = nullptr;
        collect.m_Exclude = exclude;
        collect.m_Mask = mask;
        collect.m_UseBounds = true;
        collect.m_NoBoxTest = false;
        collect.m_SlopeTest = false;
        collect.m_Count = 0;
        collect.m_LeftOut = 0;
        CFaceList list;
        list.m_Faces = faceBuffer.data;
        list.m_Count = faceBuffer.size;
        CollectSceneFaces(&collect, &list, &bounds);
        CollectModelFaces(&collect, &list, &bounds);
        found = collect.m_Count;
        // A normal x of 2 ends the list.
        if (found < faceBuffer.size) {
            CFaceHitQuery::Face& end = faceBuffer.data[found];
            end.m_Normal._v = vsetq_lane_f32(2.0f, end.m_Normal._v, 0);
            end.m_Info.m_Mesh = -2;
        }
        kept = static_cast<s32>(found) < static_cast<s32>(faceBuffer.size) ? static_cast<s32>(found)
                                                                            : static_cast<s32>(faceBuffer.size);
        if (first) {
            firstFaceFound = found;
            firstFaceLeftOut = collect.m_LeftOut;
            g_CollisionParam.m_NearFacesFound = found;
            s32 counted = kept < 0 ? 0 : kept;
            g_CollisionParam.m_NearFacesKept = counted;
            g_CollisionParam.m_NearFacesDropped = found - counted;
        }
        faceCount = kept;
        faces.size = kept > 1 ? kept : 1;
        faceLeftOut = collect.m_LeftOut;
        faces.data = faceBuffer.data;
    };
    collectPass(queryHalf, true);
    if (static_cast<s32>(found) > g_CollisionParam.m_NearFaceLimit) {
        queryHalf = boxHalf;
        collectPass(queryHalf, false);
        if (static_cast<s32>(found) > g_CollisionParam.m_NearFaceLimit) {
            queryHalf = math::Vec3(boxHalf.get_x() * 0.5f, boxHalf.get_y(), boxHalf.get_z() * 0.5f);
            collectPass(queryHalf, false);
        }
    }

    // The boxes the walk keeps the object in: the last search box and the move's box.
    boundsHalf = queryHalf;
    boundsMtx = matrix;
    boundsMtx.set_axis_w(center);
    moveBoxHalf = boxHalf;
    moveBoxMtx = matrix;
    moveBoxMtx.set_axis_w(center);
    g_CollisionParam.m_NearFacesTested = found;
    if (found == 0) {
        return false;
    }

    // The faces whose triangle meets the move's box (grown by a tenth of the radius across and
    // a fifth of the grown height) are noted for the debug display.
    prevMoveResult = moveResult;
    nn::util::Vector3fType triHalf =
        math::Vec3(radius * 0.1f + boxHalf.get_x(), reach * 1.01f * 0.2f + boxHalf.get_y(),
                   radius * 0.1f + boxHalf.get_z());
    s32 count = 0;
    const CFaceHitQuery::Face* face = faces.data;
    for (s32 i = faces.size; i != 0; i--, face++) {
        if (vgetq_lane_f32(face->m_Normal._v, 0) == 2.0f || (face->m_Info.m_Attribute & exclude)) {
            continue;
        }
        nn::util::Vector3fType normal = face->m_Normal;
        nn::util::Vector3fType a;
        nn::util::Vector3fType b;
        nn::util::Vector3fType c;
        a._v = vsubq_f32(face->m_Vertices[0]._v, center._v);
        b._v = vsubq_f32(face->m_Vertices[1]._v, center._v);
        c._v = vsubq_f32(face->m_Vertices[2]._v, center._v);
        f32 depth = 0.0f;
        // FIXME: TestAABBTriangle's sixth argument is the triangle's normal, as here.
        if (!TestAABBTriangle(&triHalf, nullptr, &a, &b, &c, reinterpret_cast<f32*>(&normal), &depth)) {
            continue;
        }
        nearInfos[count++] = face->m_Info;
        if (count >= 0x300) {
            break;
        }
    }
    if (count != 0) {
        nearInfoList.data = nearInfos;
        nearInfoList.size = count;
    }
    return true;
}


static void ClearQuery(CFaceHitQuery* query) {
    std::memset(static_cast<void*>(query), 0, sizeof(*query));
    query->m_Info.m_Word10 = 0xfffe;
}

// Notes the face `query` met in `contact`.
static void SetContactHit(HitObj::Contact* contact, const FaceHit& query) {
    contact->part = 1;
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
static inline void SelectCeilings(const HitObj* obj, const CCollisionScene& scene, u64 exclude, s32* indices) {
    u32 faceCount = obj->faceCount;
    s32 count = 0;
    // The guard is written out: the scene's part tables are read only when there are faces.
    if (faceCount != 0) {
        CFaceHitQuery::Face* faces = obj->faces.data;
        u32 partCount = scene.m_Parts.m_Count;
        const u16* faceWords = scene.m_FaceWords;
        const u32* faceStarts = scene.m_Parts.m_FaceStarts;
        u32 lastPart = partCount - 1;
        const u32* disabled = scene.m_Parts.m_Disabled;
        u32 i = 0;
        do {
            indices[count] = -1;
            const CFaceHitQuery::Face& face = faces[static_cast<s32>(i)];
            if (vgetq_lane_f32(face.m_Normal._v, 0) == 2.0f || (face.m_Info.m_Attribute & exclude) ||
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
        CFaceList list = {m_Faces.m_Faces, m_Faces.m_Count};
        return HitSegmentFaces(start, end, reinterpret_cast<CFaceHitQuery*>(hit), &list, nullptr, m_Indices, 0, 0);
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
        ground.part = 1;
        ground.normal = m_Normal;
        ground.pos = m_Pos;
        ground.info = m_Info;

        HitObj::Contact& contact = m_Obj->contacts[0];
        contact.part = 1;
        contact.normal = m_Normal;
        contact.pos = m_Pos;
        contact.info = m_Info;
        m_Obj->ringFound = true;
    }
    return found;
}

// 0x7100903750
bool HitObj::resolveGround(f32 dy, const CTreeWiiU* tree, const CCollisionSceneWiiU* scene,
                           const math::Vec3& moveDir, const u64& exclude, GroundHit* out) {
    (void)tree;
    (void)moveDir;
    FaceHit query;
    // Two frames turned 45 degrees each way about y; main builds them and never reads them.
    math::Mtx43 turnLeft;
    math::Mtx43 turnRight;
    f32 degree = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
    turnLeft.SetRotate(math::Vec3(degree * 0.0f, degree * 45.0f, degree * 0.0f));
    turnRight.SetRotate(math::Vec3(degree * 0.0f, degree * -45.0f, degree * 0.0f));
    math::Vec3 center = matrix.get_axis_w();

    // The floors: while airborne and rising only those of the model's meshes.
    HitFaceSelection floors;
    floors.clear();
    bool air = m_Airborne || m_Rising;
    floors.selectFloors(this, scene, exclude, 0, air && dy > 0.0f);
    for (s32 i = 0; i < contactCount; i++) {
        contacts[i].reset();
    }
    groundContact.reset();
    out->m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);

    // The rays reach the half height and the step height below the centre while airborne (to
    // the feet), twice the step height on the ground (the step down a walk follows).
    f32 upY = std::max(-dy, 0.0f);
    f32 length = baseSize.get_y() + (air ? offsetY : offsetY + offsetY) + 0.0001f;
    CFaceList list = {faces.data, faces.size};
    f32 best = 1e7f;
    u64 attribute = 0;
    math::Vec3 hitPos(0.0f, 0.0f, 0.0f);
    bool found = false;
    if (!groundContactOnly) {
        for (s32 i = 0; i < contactCount; i++) {
            Contact& contact = contacts[i];
            // From where the probe was before the vertical move.
            math::Vec3 base = center + contact.offset;
            math::Vec3 start(base.get_x(), base.get_y() + upY, base.get_z());
            math::Vec3 end = base + contact.dir * length;
            query.m_Info.m_Attribute = 0;
            if (!HitSegmentFaces(start, end, reinterpret_cast<CFaceHitQuery*>(&query), &list, nullptr,
                                 floors.m_Indices, 0, 0)) {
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
            SetContactHit(&contact, query);
        }
        if (!found && groundRingRadius > 0.0f) {
            // No probe stands: the ring of rays around the centre, from the bottom of the
            // shape before the move.
            GroundRing ring;
            ring.m_Radius = groundRingRadius;
            ring.m_Obj = this;
            ring.m_Faces = list;
            ring.m_Indices = floors.m_Indices;
            ring.m_Center = center;
            ring.m_Up = upY - baseSize.get_y();
            ring.m_Length = length;
            found = ring.check();
            if (found) {
                query.m_Info = ring.m_Info;
                query.m_Time = ring.m_Time;
                query.m_Normal._v = vsetq_lane_f32(0.0f, ring.m_Normal._v, 3);
                query.m_Pos._v = vsetq_lane_f32(0.0f, ring.m_Pos._v, 3);
                query.m_Work._v =
                    vsetq_lane_f32(0.0f, reinterpret_cast<const nn::util::Vector3fType*>(ring.m_Work)->_v, 3);
                best = ring.m_Time;
                attribute = ring.m_Info.m_Attribute;
                hitPos = ring.m_Pos;
            }
        }
    } else {
        // Only along the ground contact's ray.
        math::Vec3 base = groundContact.offset;
        math::Vec3 start(base.get_x(), base.get_y() + upY, base.get_z());
        math::Vec3 end = base + groundContact.dir * length;
        if (HitSegmentFaces(start, end, reinterpret_cast<CFaceHitQuery*>(&query), &list, nullptr,
                            floors.m_Indices, 0, 0) &&
            query.m_Time < 1e7f) {
            SetContactHit(&groundContact, query);
            SetContactHit(&contacts[0], query);
            best = query.m_Time;
            attribute = query.m_Info.m_Attribute;
            hitPos = math::Vec3(query.m_Pos._v);
            found = true;
        }
    }
    if (groundContact.part == 0) {
        // Nothing to stand on: the ground contact still notes the floor up to 1000 below.
        math::Vec3 start = groundContact.offset;
        math::Vec3 end(start.get_x(), start.get_y() - 1000.0f, start.get_z());
        if (HitSegmentFaces(start, end, reinterpret_cast<CFaceHitQuery*>(&query), &list, nullptr,
                            floors.m_Indices, 0, 0)) {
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
    CFaceList list = {faces.data, faces.size};
    if (!HitSegmentFaces(start, end, reinterpret_cast<CFaceHitQuery*>(&query), &list, nullptr, indices, 0, 0) ||
        !(query.m_Time < 1e7f)) {
        return false;
    }
    if (out != nullptr) {
        SetFaceHit(out, query);
    }
    return true;
}

// 0x7100902ce0
s32 HitObj::checkHeadBump(f32 floorY, const CTreeWiiU* tree, const CCollisionSceneWiiU* scene,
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
        base = center + probe.offset;
        // From the probe before the move (not below `floorY`) up the half height.
        math::Vec3 end;
        end = base + probe.dir * baseSize.get_y();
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
        if (startY >= end.get_y()) {
            continue;
        }
        FaceHit query;
        CFaceList list = {faces.data, faces.size};
        if (HitSegmentFaces(start, end, reinterpret_cast<CFaceHitQuery*>(&query), &list, nullptr, indices, 0, 0) &&
            query.m_Time < best) {
            found = true;
            SetFaceHit(&out->m_Hit, query);
            hitPos._v = out->m_Hit.m_Pos._v;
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
        if (static_cast<u8>(contact.part) == 0 || contact.group < 0) {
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

// The face the first hit of `list` came from, entered in `contacts` (with the hit's normal
// and where it was met), written straight into the buffer (main reads the hit after the count store).
static void AddFirstHit(ContactList<MapContact>* contacts, const HitFaceHitList& list) {
    const HitFaceHit& hit = list.m_Hits.data()[list.m_First];
    const CFaceHitQuery::Face* face = hit.m_Face;
    if (face == nullptr) {
        return;
    }
    if (contacts->count != static_cast<u64>(static_cast<s64>(contacts->capacity))) {
        MapContact& contact = contacts->data[contacts->count++];
        contact.info = face->m_Info;
        contact.pos = hit.m_Pos;
        contact.normal = hit.m_Normal;
    }
}

// Enters the face `hit` met in `contacts`.
static void AddFaceHit(ContactList<MapContact>* contacts, const FaceHit& hit) {
    MapContact contact;
    contact.info = hit.m_Info;
    contact.normal = math::Vec3(hit.m_Normal._v);
    contact.pos = math::Vec3(hit.m_Pos._v);
    contacts->add(contact);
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
    math::Vec3 target = pos;
    math::Vec3 from = nextPos;
    // The faces met this frame start empty.
    ceilings.data = ceilingBuffer;
    ceilings.capacity = 8;
    walls.data = wallBuffer;
    walls.capacity = 16;
    floors.data = floorBuffer;
    floors.capacity = 8;
    extras.data = extraBuffer;
    extras.capacity = 8;
    bumpInfo.m_Word10 = 0xfffe;
    headInfo.m_Word10 = 0xfffe;
    wallTouched = false;
    ceilings.count = 0;
    walls.count = 0;
    floors.count = 0;
    extras.count = 0;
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
            math::Vec3 next = wall + move;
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
    if (slopeWall && groundContact.part != 0 && move.get_y() < 0.0f) {
        math::Vec3 normal = groundContact.normal;
        f32 length = normal.get_x() * normal.get_x() + normal.get_y() * normal.get_y() +
                     normal.get_z() * normal.get_z();
        math::Vec3 into(0.0f, 0.0f, 0.0f);
        if (length != 0.0f) {
            f32 dot = move.get_x() * normal.get_x() + move.get_y() * normal.get_y() + move.get_z() * normal.get_z();
            into = normal * (dot / length);
        }
        move = move - into;
    }
    u64 slopeAttribute = slopeWallAttribute;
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
    f32 moveLength = move.Length();
    math::Vec3 flat(move.get_x(), 0.0f, move.get_z());
    f32 flatLength = flat.Length();
    if (flatLength > 0.0f) {
        moveDir = flat / flatLength;
    }
    if (!(dy > 0.0f)) {
        ceilingExclude |= 0x200000;
    }

    // The faces near the whole move, then the object goes back to where it started: the walls
    // pass moves it across, then the ground pass up or down.
    collectNearFaces(tree, scene, exclude, 0);
    pos = from;
    startPos = from;
    updateProbes();
    moveResult = 0;
    isResolved = false;
    if (!wasAirborne) {
        moveResult = HIT_OBJ_MOVE_ON_GROUND;
    }
    HitFaceSelection wallFaces;
    wallFaces.clear();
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
        all.selectWalls(this, scene, ceilingExclude, false, true);
        CeilingHit ceiling;
        ceiling.m_Depth = 0.0f;
        math::Vec3 sweepFrom = from;
        sweepMissed = true;
        if (SweepProbes(dy > 0.0f ? dy : 0.0f, &ceiling, this, scene, ceilingExclude, &all, sweepFrom)) {
            rising = dy > 0.0f;
            if (dy > 0.0f) {
                // The head meets the ceiling: noted, and the rise ends under it.
                bumpInfo = ceiling.m_Info;
                MapContact contact;
                contact.info = ceiling.m_Info;
                contact.normal = ceiling.m_Normal;
                f32 top = offsetY + (baseSize.get_y() + baseSize.get_y());
                contact.pos = math::Vec3(sweepFrom.get_x(), ceiling.m_Depth + (dy + (sweepFrom.get_y() + top)),
                                         sweepFrom.get_z());
                ceilings.add(contact);
                dy = dy + ceiling.m_Depth;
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
        floorFaces.selectFloors(this, scene, groundExclude, 1, false);
        bool found = false;
        bool slope = false;
        f32 down = dy > 0.0f ? 0.0f : dy;
        CFaceList list = {faces.data, faces.size};
        for (s32 i = 0; i < contactCount; i++) {
            math::Vec3 base = pos + contacts[i].offset;
            math::Vec3 start(base.get_x(), base.get_y() + 0.001f, base.get_z());
            math::Vec3 end(base.get_x(), down - offsetY + base.get_y(), base.get_z());
            CFaceHitQuery query;
            ClearQuery(&query);
            if (HitSegmentFaces(start, end, &query, &list, nullptr, floorFaces.m_Indices, 0, 0) &&
                floorY < vgetq_lane_f32(query.m_Pos._v, 1)) {
                found = true;
                slope = (query.m_Info.m_Attribute >> 23) & 1;
                floorY = vgetq_lane_f32(query.m_Pos._v, 1);
            }
        }
        if (!found) {
            floorY = -99999.0f;
            if (groundRingRadius > 0.0f) {
                GroundRing ring;
                std::memset(static_cast<void*>(&ring), 0, sizeof(ring));
                ring.m_Radius = groundRingRadius;
                ring.m_Obj = this;
                ring.m_Faces = list;
                ring.m_Indices = floorFaces.m_Indices;
                math::Vec3 center = matrix.get_axis_w();
                ring.m_Center = math::Vec3(center.get_x(), dy + center.get_y(), center.get_z());
                ring.m_Up = (-dy > 0.0f ? -dy : 0.0f) - baseSize.get_y();
                ring.m_Length = baseSize.get_y() + ((m_Airborne || m_Rising) ? offsetY : offsetY + offsetY);
                ring.m_Info.m_Word10 = 0xfffe;
                if (ring.check()) {
                    floorY = vgetq_lane_f32(ring.m_Pos._v, 1);
                    found = true;
                    slope = (ring.m_Info.m_Attribute >> 23) & 1;
                }
            }
        }
        if (found && !slope && (m_Airborne || m_Rising)) {
            floorY += offsetY;
        }
    }

    // The walls pass across the move (ResolveWalls), then the step pass and, standing still,
    // the body once more (ResolveStep).
    bool shrunk = false;
    math::Vec3 shrunkSize(0.0f, 0.0f, 0.0f);
    math::Vec3 flatMove(move.get_x(), 0.0f, move.get_z());
    bool moved = moveLength != 0.0f;
    ResolveWalls(flatLength, dy, fall, floorY, &shrunk, &shrunkSize, this, scene, &passExclude, &ceilingExclude,
                 &groundExclude, &slopeWall, &wallFaces, &waterOnly, &pushed, &cornered, slopeAttribute, from,
                 flatMove, moveDir, moved);
    ResolveStep(dy, fall, floorY, this, scene, &wallFaces, &pushed, passExclude, ceilingExclude, groundExclude,
                waterOnly, from, moved);

    // The vertical move.
    f32 newY = dy + pos.get_y();
    pos = math::Vec3(pos.get_x(), newY, pos.get_z());
    startPos = pos;
    nextPos = pos;
    updateProbes();

    GroundHit ground;
    std::memset(static_cast<void*>(&ground), 0, sizeof(ground));
    bool landed = false;
    bool foundGround = resolveGround(dy, tree, scene, moveDir, groundExclude, &ground);
    if (foundGround) {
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
                pos = math::Vec3(pos.get_x(), groundY, pos.get_z());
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
                f32 headStep = step > 1.4f ? 1.2f : step;
                offsetY = headStep;
                math::Vec3 grown = baseSize;
                size = baseSize;
                baseSize = math::Vec3(grown.get_x(), grown.get_y() + headStep * 0.49f, grown.get_z());
                matrix.set_axis_w(pos + math::Vec3(0.0f, grown.get_y() + headStep * 0.5f, 0.0f));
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
        } else if (m_Airborne || m_Rising) {
            // A slope of the kinds that only count as ground when flat: the object keeps to it
            // (no higher than it is) and notes it.
            f32 y = pos.get_y();
            if ((ground.m_Attribute >> 46) & 1) {
                y = groundY > y ? y : groundY;
            } else {
                y = groundY;
            }
            pos = math::Vec3(pos.get_x(), y, pos.get_z());
            nextPos = pos;
            startPos = pos;
            updateProbes();
            onSlopeWall = true;
            slopeWallAttribute = ground.m_Attribute;
        }
    }
    if (!landed) {
        // Airborne.
        isResolved = false;
        pushCount = 0;
        m_Airborne = true;
        for (s32 i = 0; i < 5; i++) {
            pushes[i] = math::Vec3(0.0f, 0.0f, 0.0f);
        }
        if (!foundGround && !sweepMissed) {
            // The head probes against the ceilings while rising.
            math::Vec3 grown = baseSize;
            size = baseSize;
            baseSize = math::Vec3(grown.get_x(), grown.get_y() + offsetY * 0.49f, grown.get_z());
            matrix.set_axis_w(pos + math::Vec3(0.0f, grown.get_y() + offsetY * 0.5f, 0.0f));
            HeadBumpHit bump;
            std::memset(static_cast<void*>(&bump), 0, sizeof(bump));
            math::Vec3 rose = pos - from;
            if (checkHeadBump(floorY, tree, scene, rose, ceilingExclude, &bump)) {
                // The head stops under the ceiling (2.1 half heights below it) and the rise
                // ends.
                AddFaceHit(&ceilings, bump.m_Hit);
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
            updateProbes();
            updateRidePos(scene);
            baseSize = size;
            updateProbes();
        }
    }

    if (!(pos == from)) {
        // The path once more, 0.05 above the start and the end (only straight up at the end
        // when the sides are not tested): a wall on it puts the object halfway back, on the
        // ground.
        WallSegmentHit hit;
        hit.m_SceneOnly = false;
        ClearQuery(&hit.m_Query);
        f32 startY = from.get_y() + 0.05f;
        math::Vec3 start(from.get_x(), startY, from.get_z());
        math::Vec3 end(pos.get_x(), pos.get_y() + 0.05f, pos.get_z());
        if (!checkSide) {
            start = math::Vec3(end.get_x(), startY, end.get_z());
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
        probeInfos[i].m_Word10 = 0xfffe;
    }
    for (s32 i = 0; i < contactCount; i++) {
        probeInfos[i].m_Attribute = contacts[i].attribute;
        probeInfos[i].m_Word08 = contacts[i].faceWord;
        probeInfos[i].m_Word10 = static_cast<u16>(contacts[i].group);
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

// 0x71009022a4
void HitFaceSelection::selectWalls(HitObj* obj, const CCollisionScene* scene, u64 exclude, bool slopeCheck,
                                   bool unused) {
    (void)unused;
    m_Count = 0;
    m_HasWater = false;
    m_Obj = obj;
    CFaceHitQuery::Face* faces = obj->faces.data;
    u32 faceMax = obj->faces.size;
    m_Faces = faces;
    m_FaceMax = faceMax;
    f32 floorY = g_CollisionParam.m_FloorNormalY;
    bool useWallMin = g_CollisionParam.m_UseWallMinNormalY;
    f32 wallMinY = g_CollisionParam.m_WallMinNormalY;
    for (u32 i = 0; i < obj->faceCount; i++) {
        m_Indices[m_Count] = -1;
        const CFaceHitQuery::Face& face = obj->faces.data[static_cast<s32>(i)];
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
            f32 normalY = vgetq_lane_f32(obj->faces.data[static_cast<s32>(i)].m_Normal._v, 1);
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
void HitFaceSelection::selectFloors(HitObj* obj, const CCollisionScene* scene, u64 exclude, u64 mask,
                                    bool meshesOnly) {
    (void)mask;
    m_Count = 0;
    m_HasWater = false;
    m_Obj = obj;
    CFaceHitQuery::Face* faces = obj->faces.data;
    u32 faceMax = obj->faces.size;
    m_Faces = faces;
    m_FaceMax = faceMax;
    f32 floorY = g_CollisionParam.m_WalkFloorNormalY;
    for (u32 i = 0; i < obj->faceCount; i++) {
        m_Indices[m_Count] = -1;
        const CFaceHitQuery::Face& face = obj->faces.data[static_cast<s32>(i)];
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
        HitFaceHitList list;
        list.m_Hits.reserve(0x900);
        list.m_Exclude = exclude;
        list.m_Height = height - bottom;
        SweepProbeFaces(radius, &list, center, selection);
        if (!list.m_Hits.empty() && list.m_FirstTime < 1.0f) {
            // The face met last is the one kept.
            const HitFaceHit& hitFace = list.m_Hits[list.m_First];
            out->m_Info = hitFace.m_Face->m_Info;
            const CFaceHitQuery::Face* face = hitFace.m_Face;
            out->m_Normal.set_x(vgetq_lane_f32(face->m_Normal._v, 0));
            out->m_Normal.set_y(vgetq_lane_f32(face->m_Normal._v, 1));
            out->m_Normal.set_z(vgetq_lane_f32(face->m_Normal._v, 2));
            blocked = height;
            if (i == 0) {
                met = true;
            }
        } else {
            if (i == 0) {
                return false;
            }
            clear = height;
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

// 0x7100903fb0
bool PushOutOfWalls(f32 dy, f32 fall, f32 floorY, HitObj* obj, const math::Vec3& moveDir,
                    const math::Vec3* prevPos, const HitFaceSelection* selection, const u64& exclude,
                    math::Vec3* push, bool* blocked, u32 pass) {
    *blocked = false;
    // Walking on the ground, tested where the object stands: pushes back against each other
    // within 10 degrees, or a start inside a face, block the walk.
    bool walking = false;
    if (prevPos == nullptr && !(moveDir.get_x() == 0.0f && moveDir.get_y() == 0.0f && moveDir.get_z() == 0.0f)) {
        walking = !(obj->m_Airborne | obj->m_Rising);
    }
    // The heights above the feet the sphere's centre runs between: from 0.45 to the step height
    // for the step pass, from the step height up the body (twice the half height) for the front
    // pass, up half of it for the others.
    f32 step = obj->offsetY;
    f32 half = obj->baseSize.get_y();
    f32 heights[7];
    heights[0] = g_CollisionParam.m_StepBottom;
    heights[1] = step;
    heights[2] = step;
    heights[3] = step + half;
    heights[4] = step;
    heights[5] = step + half;
    heights[6] = step + half + half;
    math::Vec3 center;
    u64 kinds = exclude;
    f32 radius = obj->maxRadius;
    f32 limit = obj->minRadius;
    f32* range;
    s32 top;
    if (pass == WALL_PASS_STEP) {
        // The step sphere grows with the time the object has stood still.
        f32 scale = g_CollisionParam.m_StepScaleMax;
        if (g_CollisionParam.m_StepGrowTime > 0.0f) {
            f32 t = obj->stayTime / g_CollisionParam.m_StepGrowTime;
            if (t > 1.0f) {
                t = 1.0f;
            }
            scale = g_CollisionParam.m_StepScaleMin +
                    (scale - g_CollisionParam.m_StepScaleMin) * t * (2.0f - t);
            scale = std::fmin(std::fmax(scale, 0.0f), 1.0f);
        }
        if (obj->noStepWalls) {
            return false;
        }
        radius *= scale;
        if (radius <= 0.0f) {
            return false;
        }
        limit *= scale;
        range = &heights[0];
        top = 1;
    } else if (pass == WALL_PASS_FRONT) {
        range = &heights[4];
        top = 2;
    } else {
        range = &heights[2];
        top = 1;
    }
    // In the air the body reaches down to a tenth of the step height; Bowser's hip attack in
    // the 2D stages keeps it 5.2 up.
    if ((obj->m_Airborne | obj->m_Rising) && !obj->fallFromWalk) {
        range[0] *= 0.1f;
    }
    if (obj->hipAttack && obj->koopa2D && range[1] > 5.2f) {
        range[0] = 5.2f;
    }
    // The capsule covers the vertical move too.
    f32 span = range[top] - range[0] - fall;
    f32 height = span <= 0.0f ? 0.0f : std::fabs(dy) + span;
    f32 cornerCos = nn::util::CosEst((nn::util::detail::FloatPi / nn::util::detail::FloatDegree180) * 10.0f);

    // The sweep where the object stands, then once more after a push across.
    math::Vec3 total(0.0f, 0.0f, 0.0f);
    bool hit = false;
    bool inside = false;
    bool first = true;
    bool again;
    do {
        HitFaceHitList list;
        list.m_Hits.reserve(0x900);
        list.m_Height = height;
        list.m_MinY = floorY;
        list.m_Exclude = kinds;
        math::Vec3 size = obj->size;
        list.m_SizeX = size.get_x();
        list.m_SizeZ = size.get_z();
        list.m_Angle = obj->slopeTime;
        list.m_Ellipse = obj->slopeSet;
        math::Vec3 pos = obj->pos;
        math::Vec3 sum = total + pos;
        math::Vec3 base(sum.get_x(), pos.get_y() + range[0], sum.get_z());
        center = dy < 0.0f ? math::Vec3(base.get_x(), base.get_y() + dy, base.get_z()) : base;
        SweepSphereFaces(radius, &list, center, !(obj->m_Airborne | obj->m_Rising), selection, 0);
        bool across = false;
        if (!list.m_Hits.empty() && list.m_FirstTime < 1.0f) {
            SortFaceHits(&list, moveDir, prevPos == nullptr);
            AddFirstHit(&obj->walls, list);
            if (!(kinds & 0x8000)) {
                obj->wallKind15 = HasHitOfKinds(list, 0x8000);
                obj->wallWater = HasHitOfKinds(list, 0x1000000440ull);
            }
            obj->wallTouched = true;
            math::Vec3 p = list.m_Push;
            math::Vec3 sum = total + p;
            math::Vec3 flat(p.get_x(), 0.0f, p.get_z());
            if (first || total.Dot(flat) >= 0.0f) {
                if (first) {
                    if (list.m_Inside) {
                        inside = true;
                        *blocked = true;
                    }
                } else if (list.m_Inside && walking) {
                    *blocked = true;
                }
                total = math::Vec3(sum.get_x(), 0.0f, sum.get_z());
                if (p.get_x() != 0.0f || p.get_z() != 0.0f) {
                    hit = true;
                    across = true;
                }
            } else {
                // The second push goes back against the first: a corner. Walking straight into
                // it (within 10 degrees) blocks the walk.
                math::Vec3 a = total;
                math::Vec3 b = flat;
                if (walking && a.Dot(b) / (a.Length() * b.Length()) <= -cornerCos) {
                    *blocked = true;
                }
                // The pushes taken back and forth onto each other (8 times, the last halved)
                // until both walls are left.
                math::Vec3 result = a + b;
                for (s32 i = 8; i != 0; i--) {
                    math::Vec3 back = math::Vec3(0.0f, 0.0f, 0.0f) - b;
                    f32 length = a.LengthSquared();
                    math::Vec3 onto = length == 0.0f ? back : a * (a.Dot(back) / length);
                    onto = i == 1 ? onto * 0.5f : onto;
                    result = result + onto;
                    a = b;
                    b = onto;
                }
                total = math::Vec3(result.get_x(), 0.0f, result.get_z());
            }
        }
        again = first && across;
        first = false;
    } while (again);

    if (inside && prevPos != nullptr) {
        // Started inside a face after a step: back to where the step started.
        math::Vec3 back = *prevPos - obj->pos;
        if (back.get_x() != 0.0f && back.get_z() != 0.0f) {
            total = math::Vec3(back.get_x(), 0.0f, back.get_z());
            hit = true;
        }
    }
    if (hit) {
        // A push is at most 0.95 of the smaller radius (from where the step started).
        f32 maxPush = limit * 0.95f;
        if (prevPos == nullptr) {
            f32 length = total.get_x() * total.get_x() + total.get_z() * total.get_z();
            if (maxPush * maxPush < length) {
                f32 scale = maxPush / std::sqrt(length);
                total = math::Vec3(total.get_x() * scale, 0.0f, total.get_z() * scale);
            }
        } else {
            math::Vec3 d = (obj->pos + total) - *prevPos;
            f32 length = d.LengthSquared();
            if (maxPush * maxPush < length) {
                f32 scale = maxPush / std::sqrt(length);
                total = (*prevPos + d * scale) - obj->pos;
            }
        }

        // Up to four settling sweeps against the water walls only, each push added, until one
        // does not push.
        math::Vec3 base = obj->pos;
        math::Vec3 settle(0.0f, 0.0f, 0.0f);
        bool settled = false;
        for (u32 i = 0;; i++) {
            HitFaceHitList list;
            list.m_Hits.reserve(0x900);
            list.m_Height = height;
            list.m_MinY = floorY;
            list.m_Exclude = kinds;
            list.m_Settle = true;
            math::Vec3 size = obj->size;
            list.m_SizeX = size.get_x();
            list.m_SizeZ = size.get_z();
            list.m_Angle = obj->slopeTime;
            list.m_Ellipse = obj->slopeSet;
            center = math::Vec3(total.get_x() + base.get_x() + settle.get_x(), obj->pos.get_y() + range[0],
                                total.get_z() + base.get_z() + settle.get_z());
            SweepSphereFaces(radius, &list, center, !(obj->m_Airborne | obj->m_Rising), selection, 0x1000000440ull);
            bool more = true;
            if (!list.m_Hits.empty() && list.m_FirstTime < 1.0f) {
                SortFaceHits(&list, moveDir, false);
                AddFirstHit(&obj->walls, list);
                settled = true;
                math::Vec3 p = list.m_Push;
                if (p.get_x() == 0.0f && p.get_z() == 0.0f) {
                    more = false;
                } else {
                    settle = math::Vec3(settle.get_x() + p.get_x(), 0.0f, settle.get_z() + p.get_z());
                }
            }
            if (!more || i >= 3) {
                break;
            }
        }
        if (settled) {
            f32 x = (total.get_x() + base.get_x() + settle.get_x()) - obj->pos.get_x();
            f32 z = (total.get_z() + base.get_z() + settle.get_z()) - obj->pos.get_z();
            f32 length = x * x + z * z;
            if (limit * limit < length) {
                f32 scale = limit / std::sqrt(length);
                x *= scale;
                z *= scale;
            }
            total = math::Vec3(x, 0.0f, z);
        }
    }
    *push = total;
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
        if (walls->m_Faces[index].m_Info.m_Attribute & 0x1000008440ull) {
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
    for (s32 i = 0; i < walls->m_Count; i++) {
        s32 index = walls->m_Indices[i];
        if (index < 0) {
            break;
        }
        if (walls->m_Faces[index].m_Info.m_Attribute & kinds) {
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

// 0x7100904c90
void ResolveWalls(f32 moveLength, f32 dy, f32 fall, f32 floorY, bool* shrunk, math::Vec3* shrunkSize, HitObj* obj,
                  const CCollisionSceneWiiU* scene, u64* passExclude, u64* ceilingExclude, u64* groundExclude,
                  bool* slopeWall, HitFaceSelection* walls, bool* waterOnly, bool* pushed, bool* cornered,
                  u64 slopeWallAttribute, const math::Vec3& from, const math::Vec3& flatMove,
                  const math::Vec3& moveDir, bool moved) {
    (void)scene;
    *shrunk = false;
    *shrunkSize = obj->size;
    // Each time the body is found inside the walls the walk first takes the stuck size (when
    // allowed), then leaves out the kinds of bit 14 for 60 frames, then keeps only the water
    // walls.
    bool escalated = false;
    if (!(obj->m_Rising | obj->m_Airborne) || *slopeWall) {
        // Up to three tries to get the body (the capsule from the step height up twice the half
        // height, of the larger radius) out of the walls it stands in.
        for (s32 i = 0; i < 3; i++) {
            // The hit list lives only until the inside test is known.
            bool inside = false;
            {
                f32 offsetY = obj->offsetY;
                f32 height = obj->baseSize.get_y() + obj->baseSize.get_y();
                u64 exclude = *passExclude;
                HitFaceHitList list;
                list.m_Hits.reserve(0x900);
                list.m_Height = height;
                list.m_Exclude = exclude;
                math::Vec3 size = obj->size;
                list.m_SizeX = size.get_x();
                list.m_SizeZ = size.get_z();
                list.m_Angle = obj->slopeTime;
                list.m_Ellipse = obj->slopeSet;
                math::Vec3 center = obj->pos;
                center.set_y(center.get_y() + offsetY);
                SweepSphereFaces(obj->maxRadius, &list, center, !(obj->m_Rising | obj->m_Airborne), walls, 0);
                if (!list.m_Hits.empty() && list.m_FirstTime < 1.0f) {
                    math::Vec3 none(0.0f, 0.0f, 0.0f);
                    SortFaceHits(&list, none, true);
                    inside = list.m_Inside;
                }
            }
            if (!inside) {
                break;
            }
            obj->stuck = true;
            if (obj->shrinkWhenStuck && !*shrunk) {
                ShrinkToStuckSize(obj);
                *shrunk = true;
            } else if (escalated || g_CollisionParam.m_StuckWaterOnly) {
                KeepWaterWalls(walls);
                *waterOnly = true;
                *passExclude &= ~0x8000ull;
            } else {
                *passExclude |= 0x4000;
                *ceilingExclude |= 0x4000;
                *groundExclude |= 0x4000;
                if (*slopeWall && (slopeWallAttribute & 0x4000)) {
                    *slopeWall = false;
                }
                obj->extraExcludeTime = 60.0f;
                escalated = true;
            }
        }
    }

    if (!obj->checkSide) {
        // The sides are not tested: the whole move at once.
        obj->pos = obj->pos + flatMove;
    } else {
        if (!moved) {
            g_CollisionParam.m_ExtraExcludeTime = obj->extraExcludeTime;
            return;
        }
        // The move across in 1 to 8 sub-steps of about a quarter of the smaller radius; after
        // each the front pass (PushOutOfWalls) pushes the body out of the walls. Step 0 tests
        // the start; a sub-step whose last push still points along the move is not taken and
        // one more is added.
        math::Vec3 start = obj->pos;
        f32 steps = std::floor(moveLength / (obj->minRadius * 0.25f));
        steps = std::fmin(std::fmax(steps, 1.0f), 8.0f);
        s32 count = static_cast<s32>(steps);
        if (count >= 0) {
            math::Vec3 subStep = flatMove / static_cast<f32>(static_cast<s32>(steps));
            math::Vec3 push(0.0f, 0.0f, 0.0f);
            bool pushedLast = false;
            bool clearAtStart = false;
            bool halved = false;
            s32 extra = 0;
            s32 i = 0;
            s32 next;
            do {
                math::Vec3 before = push;
                math::Vec3 prev(0.0f, 0.0f, 0.0f);
                const math::Vec3* prevPtr = nullptr;
                next = i;
                bool test = true;
                if (i == 0) {
                    if (!(obj->m_Rising || obj->m_Airborne) && *waterOnly) {
                        next = 0;
                        test = false;
                    }
                } else {
                    prev = obj->pos;
                    prevPtr = &prev;
                    if (pushedLast && subStep.Dot(push) > 0.0f) {
                        extra = 1;
                    } else {
                        obj->pos = obj->pos + subStep;
                    }
                }
                if (test) {
                    bool blocked = false;
                    if (!PushOutOfWalls(dy, fall, floorY, obj, moveDir, prevPtr, walls, *passExclude, &push, &blocked,
                                        WALL_PASS_FRONT)) {
                        pushedLast = false;
                    } else if (!blocked) {
                        NotePushSide(obj, push);
                        if (push.get_x() == 0.0f && push.get_y() == 0.0f && push.get_z() == 0.0f) {
                            pushedLast = false;
                            clearAtStart = clearAtStart || i == 0;
                        } else {
                            pushedLast = true;
                            obj->pos = obj->pos + push;
                            *pushed = true;
                        }
                    } else if (i == 0 && !(obj->m_Rising || obj->m_Airborne)) {
                        // Blocked where it stands on the ground: no push.
                        push = math::Vec3(0.0f, 0.0f, 0.0f);
                        pushedLast = false;
                        next = 0;
                    } else {
                        // Blocked: back to before the sub-step.
                        if (prevPtr != nullptr) {
                            obj->pos = prev;
                            push = math::Vec3(0.0f, 0.0f, 0.0f);
                        }
                        if ((i != 0 && !*slopeWall) || *waterOnly) {
                            if (!*slopeWall) {
                                if (clearAtStart && i == 1 && !halved) {
                                    // The first sub-step is tried again at half its length.
                                    halved = true;
                                    clearAtStart = true;
                                    subStep = subStep * 0.5f;
                                    push = before;
                                    next = 0;
                                    i = 1;
                                    continue;
                                }
                            } else {
                                *cornered = true;
                            }
                            *pushed = true;
                            break;
                        }
                        // Stuck: the stuck size, more kinds left out, or the water walls only,
                        // and the move starts over.
                        obj->stuck = true;
                        if (obj->shrinkWhenStuck && !*shrunk) {
                            ShrinkToStuckSize(obj);
                            *shrunk = true;
                            push = before;
                        } else if (!escalated && !g_CollisionParam.m_StuckWaterOnly) {
                            *passExclude |= 0x4000;
                            *ceilingExclude |= 0x4000;
                            *groundExclude |= 0x4000;
                            if (*slopeWall && (slopeWallAttribute & 0x4000)) {
                                *slopeWall = false;
                            }
                            obj->extraExcludeTime = 60.0f;
                            escalated = true;
                            push = before;
                        } else {
                            KeepWaterWalls(walls);
                            *waterOnly = true;
                            *passExclude &= ~0x8000ull;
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
                        next = i - 1;
                    }
                }
                i = next + 1;
            } while (next < extra + count);
        }
    }
    // The start position carried by the move as well.
    obj->pos = obj->nextPos + (obj->pos - from);
    obj->nextPos = obj->pos;
    obj->updateProbes();
    g_CollisionParam.m_ExtraExcludeTime = obj->extraExcludeTime;
}

// 0x71009060b0
void ResolveStep(f32 dy, f32 fall, f32 floorY, HitObj* obj, const CCollisionSceneWiiU* scene,
                 const HitFaceSelection* walls, bool* pushed, u64 passExclude, u64 ceilingExclude,
                 u64 groundExclude, bool waterOnly, const math::Vec3& from, bool moved) {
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
            if (PushOutOfWalls(dy, fall, floorY, obj, none, nullptr, walls, passExclude, &push, &stepBlocked,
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
            if (!PushOutOfWalls(dy, fall, floorY, obj, math::Vec3(0.0f, 0.0f, 0.0f), nullptr, walls, passExclude,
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

// 0x71009060c8
void CollectModelFaces(HitFaceCollect* collect, CFaceList* out, HitFaceBounds* bounds) {
    const CCollisionSceneWiiU* scene = collect->m_Scene;
    const HitObj* obj = collect->m_Obj;
    bool grounded = obj == nullptr || !(obj->m_Rising || obj->m_Airborne);
    const math::Vec3& center = collect->m_QueryCenter;
    const math::Vec3& half = collect->m_QueryHalf;
    math::Vec3 min = center - half;
    math::Vec3 max = center + half;
    const CMeshWiiU* skipMesh = collect->m_SkipMesh;
    u64 exclude = collect->m_Exclude;
    u64 mask = collect->m_Mask;
    bool useBounds = collect->m_UseBounds;
    // Which side of a face the object is on is taken from its start across, at the box's height.
    math::Vec3 sideFrom = center;
    if (obj != nullptr) {
        sideFrom = math::Vec3(obj->nextPos.get_x(), center.get_y(), obj->nextPos.get_z());
    }
    // The meshes the scene's grid lists for the box; all of them without a grid, or when it
    // lists none.
    CCollisionScene::FaceLists::List entries;
    bool all = true;
    u32 count = scene->GetMeshCount();
    if (scene->m_FaceLists != nullptr) {
        entries = scene->m_FaceLists->GetEntries(min, max);
        if (!entries.empty()) {
            all = false;
            count = entries.size();
        }
    }
    s32 total = scene->GetMeshCount();
    for (s32 i = 0; i != static_cast<s32>(count); i++) {
        s32 index = all ? i : static_cast<s32>(entries[i]);
        if (index >= total) {
            continue;
        }
        const CMeshWiiU* mesh = GetModelMesh(scene, index);
        // FIXME: main tests the whole word at 0x19c, not only its first bit.
        if (mesh->m_Disabled) {
            continue;
        }
        u64 attribute = mesh->m_Attribute;
        if (attribute & exclude) {
            continue;
        }
        if (mask != 0 && (attribute & mask) == 0) {
            continue;
        }
        if (skipMesh != nullptr && skipMesh == mesh) {
            continue;
        }
        // The box's centre in the mesh's space (its vertices are kept relative to m_Origin), and
        // from the mesh's centre.
        math::Vec3 local = center - mesh->m_Origin;
        math::Vec3 offset = local - mesh->m_WorldCenter;
        bool transformed = mesh->m_IsTransformed;
        bool scaled = mesh->m_IsScaled;
        if (transformed) {
            // A turned mesh: the box must reach the mesh's bounding sphere. The gap from the box
            // to the centre is taken through the normal matrix when the mesh is also scaled.
            math::Vec3 gap(std::fmax(std::fabs(offset.get_x()) - half.get_x(), 0.0f),
                           std::fmax(std::fabs(offset.get_y()) - half.get_y(), 0.0f),
                           std::fmax(std::fabs(offset.get_z()) - half.get_z(), 0.0f));
            if (scaled) {
                math::Mtx43 normalMatrix;
                mesh->GetNormalMatrix(&normalMatrix);
                gap = normalMatrix.Transform(gap);
            }
            if (gap.LengthSquared() > mesh->m_Radius * mesh->m_Radius) {
                continue;
            }
        } else {
            // Otherwise the box must meet the mesh's box grown by a tenth (its half size taken
            // through the matrix when the mesh is scaled).
            math::Vec3 meshHalf = mesh->m_HalfSize;
            if (scaled) {
                math::Vec3 size = mesh->m_Matrix.Transform(meshHalf);
                meshHalf = math::Vec3(std::fabs(size.get_x()), std::fabs(size.get_y()), std::fabs(size.get_z()));
            }
            math::Vec3 reach = meshHalf + half;
            f32 reachX = reach.get_x() * 1.1f;
            f32 reachY = reach.get_y() * 1.1f;
            f32 reachZ = reach.get_z() * 1.1f;
            if (offset.get_x() < -reachX || offset.get_x() > reachX || offset.get_y() < -reachY ||
                offset.get_y() > reachY || offset.get_z() < -reachZ || offset.get_z() > reachZ) {
                continue;
            }
        }
        bool moved = transformed || scaled;
        u32 word = mesh->m_Flags;
        for (u32 f = 0; f < mesh->m_FaceCount; f++) {
            const CMeshT::Face& tri = mesh->m_Faces[f];
            math::Vec3 a(mesh->m_Vertices[tri.m_Indices[0]].m_Pos);
            math::Vec3 b(mesh->m_Vertices[tri.m_Indices[1]].m_Pos);
            math::Vec3 c(mesh->m_Vertices[tri.m_Indices[2]].m_Pos);
            math::Vec3 normal(tri.m_Normal);
            if (moved) {
                a = mesh->m_Matrix.Transform(a);
                b = mesh->m_Matrix.Transform(b);
                c = mesh->m_Matrix.Transform(c);
                if (mesh->m_IsNonUniform) {
                    // A stretched mesh: the normal again from the triangle, straight up when it
                    // has no area.
                    normal = (b - a).Cross(c - a);
                    if (!normal.Normalize()) {
                        normal = math::Vec3(0.0f, 1.0f, 0.0f);
                    }
                } else if (transformed) {
                    // FIXME: main takes the normal through m_InvMatrix (0x110), its last row
                    // included.
                    normal = mesh->m_InvMatrix.Transform(normal);
                }
            }
            if (collect->m_SlopeTest) {
                f32 slope = GetSlopeAngle(normal);
                if (slope < g_CollisionParam.m_SlopeAngleMin || slope > g_CollisionParam.m_SlopeAngleMax) {
                    continue;
                }
            }
            // The triangle from the box's centre: its box must meet the box, then the triangle.
            math::Vec3 da = a - local;
            math::Vec3 db = b - local;
            math::Vec3 dc = c - local;
            if (Min3(da.get_x(), db.get_x(), dc.get_x()) > half.get_x() ||
                Max3(da.get_x(), db.get_x(), dc.get_x()) < -half.get_x() ||
                Min3(da.get_y(), db.get_y(), dc.get_y()) > half.get_y() ||
                Max3(da.get_y(), db.get_y(), dc.get_y()) < -half.get_y() ||
                Min3(da.get_z(), db.get_z(), dc.get_z()) > half.get_z() ||
                Max3(da.get_z(), db.get_z(), dc.get_z()) < -half.get_z()) {
                continue;
            }
            nn::util::Vector3fType ra = da;
            nn::util::Vector3fType rb = db;
            nn::util::Vector3fType rc = dc;
            f32 t;
            // FIXME: TestAABBTriangle's first argument is the half size and its sixth the
            // triangle's normal.
            if (!TestAABBTriangle(&half, nullptr, &ra, &rb, &rc, reinterpret_cast<f32*>(&normal), &t)) {
                continue;
            }
            // The triangle in the world.
            a = a + mesh->m_Origin;
            b = b + mesh->m_Origin;
            c = c + mesh->m_Origin;
            f32 side = (sideFrom - mesh->m_Origin - a).Dot(normal);
            bool behind = side < 0.0f;
            if (useBounds) {
                math::Vec3 faceMin(Min3(a.get_x(), b.get_x(), c.get_x()), Min3(a.get_y(), b.get_y(), c.get_y()),
                                   Min3(a.get_z(), b.get_z(), c.get_z()));
                math::Vec3 faceMax(Max3(a.get_x(), b.get_x(), c.get_x()), Max3(a.get_y(), b.get_y(), c.get_y()),
                                   Max3(a.get_z(), b.get_z(), c.get_z()));
                bounds->testBox(faceMin, faceMax);
                bounds->checkFace(normal, attribute, behind, grounded);
            }
            if (bounds->m_LeftOut) {
                collect->m_LeftOut++;
            } else {
                if (collect->m_Count < out->m_Count) {
                    CFaceHitQuery::Face* face = &out->m_Faces[collect->m_Count];
                    SetFaceTriangle(face, normal, a, b, c);
                    face->m_Info.m_Behind = behind;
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
            math::Vec3 back = math::Vec3(0.0f, 0.0f, 0.0f) - normal;
            behind = !(side < 0.0f);
            if (useBounds) {
                bounds->checkFace(back, attribute, behind, grounded);
            }
            if (bounds->m_LeftOut) {
                collect->m_LeftOut++;
                continue;
            }
            if (collect->m_Count < out->m_Count) {
                CFaceHitQuery::Face* face = &out->m_Faces[collect->m_Count];
                SetFaceTriangle(face, back, a, c, b);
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
    m_Above = min.get_y() > m_BoxMax.get_y();
    m_Below = max.get_y() < m_BoxMin.get_y();
    m_Outside = false;
    if (min.get_x() > m_Max.get_x() || max.get_x() < m_Min.get_x() || min.get_z() > m_Max.get_z() ||
        max.get_z() < m_Min.get_z()) {
        m_Outside = true;
    }
}

// 0x710090717c
void HitFaceBounds::checkFace(const math::Vec3& normal, u64 attribute, bool behind, bool grounded) {
    m_LeftOut = false;
    // Never the water kinds.
    if (attribute & 0x1000000440ull) {
        return;
    }
    // A face whose box lies outside the body's across, with the box's centre behind it, is left
    // out by its slope: on the ground when it is at least CollisionParam's lower slope angle, in
    // the air when it is between the two.
    if (m_Outside && behind) {
        f32 angle = GetSlopeAngle(normal);
        if (grounded ? angle >= g_CollisionParam.m_SlopeAngleMin
                     : (angle >= g_CollisionParam.m_SlopeAngleMin && angle <= g_CollisionParam.m_SlopeAngleMax)) {
            m_LeftOut = true;
            return;
        }
    }
    // One above the move's box is left out when it faces up more than m_UpperFaceNormalY, one
    // below it when it is too steep to stand on.
    if (m_Above && !(normal.get_y() <= g_CollisionParam.m_UpperFaceNormalY)) {
        m_LeftOut = true;
    } else if (m_Below && !(normal.get_y() >= g_CollisionParam.m_WalkFloorNormalY)) {
        m_LeftOut = true;
    }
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
    *reinterpret_cast<math::Vec3*>(&face->m_Normal) = normal;
    *reinterpret_cast<math::Vec3*>(&face->m_Vertices[0]) = a;
    *reinterpret_cast<math::Vec3*>(&face->m_Vertices[1]) = b;
    *reinterpret_cast<math::Vec3*>(&face->m_Vertices[2]) = c;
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
