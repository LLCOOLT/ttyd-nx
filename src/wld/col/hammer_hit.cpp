// The hit test of the hammer's swing (0x7100563f68-0x71005678e0): the swept head against the
// map's faces and the other shapes. See wld/col/hammer_hit.h.

#include "wld/col/hammer_hit.h"

#include <math.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "collision/dbg/debug_flag.h"
#include "collision/dynamic_tuple.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "collision/shape/shape.h"
#include "fake.h"
#include "global/c_collision_scene.h"
#include "math/matrix.h"
#include "math/quat.h"
#include "math/vector.h"
#include "nn/util/util_MathEst.h"
#include "script/game.h"
#include "wld/chr/chr.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/hammer.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace col {

using collision::hit::GetMapTree;
using collision::hit::ShapeObj;
using collision::result::ResultMeshHit;
using collision::result::ResultPair;

// The head's path in the hammer's space (x forward, y up): its position and direction at each
// sample, and the same every quarter frame with the side direction.
static const math::Vec3 s_HeadPos[13] = {
    math::Vec3(-2.9114127f, 2.630854f, -0.2f),
    math::Vec3(-2.6412816f, 3.362545f, -0.2f),
    math::Vec3(-2.1953244f, 4.0118995f, -0.2f),
    math::Vec3(-0.6248166f, 4.8304477f, -0.2f),
    math::Vec3(1.1744603f, 4.12921f, -0.2f),
    math::Vec3(2.081867f, 3.4792879f, -0.2f),
    math::Vec3(2.7548246f, 2.5990214f, -0.2f),
    math::Vec3(2.91914f, 1.3203874f, -0.2f),
    math::Vec3(2.4433851f, 0.003063662f, -0.2f),
    math::Vec3(2.1604376f, -0.506808f, -0.2f),
    math::Vec3(1.7830324f, -0.93946713f, -0.2f),
    math::Vec3(1.5245513f, -1.0525122f, -0.2f),
    math::Vec3(1.2393693f, -1.1217959f, -0.2f),
};
static const math::Vec3 s_HeadDir[13] = {
    math::Vec3(-0.46895975f, 0.88321954f, 0.0f),
    math::Vec3(-0.2371f, 0.97148526f, 0.0f),
    math::Vec3(0.009353183f, 0.99995625f, 0.0f),
    math::Vec3(0.62514704f, 0.78050697f, 0.0f),
    math::Vec3(0.9999994f, 0.0010672308f, 0.0f),
    math::Vec3(0.94452393f, -0.3284426f, 0.0f),
    math::Vec3(0.7835883f, -0.62128043f, 0.0f),
    math::Vec3(0.43563527f, -0.9001233f, 0.0f),
    math::Vec3(0.0010672308f, -0.9999994f, 0.0f),
    math::Vec3(-0.2024746f, -0.9792875f, 0.0f),
    math::Vec3(-0.3975412f, -0.9175843f, 0.0f),
    math::Vec3(-0.5154694f, -0.856908f, 0.0f),
    math::Vec3(-0.62433106f, -0.7811598f, 0.0f),
};
static const math::Vec3 s_HeadPosFine[25] = {
    math::Vec3(-1.9783101f, 0.8734867f, -0.2f),
    math::Vec3(-2.0916207f, 1.144673f, -0.2f),
    math::Vec3(-2.169517f, 1.4295532f, -0.2f),
    math::Vec3(-2.2105737f, 1.7236283f, -0.2f),
    math::Vec3(-2.2139347f, 2.0222578f, -0.2f),
    math::Vec3(-2.1687295f, 2.6945133f, -0.2f),
    math::Vec3(-1.8686895f, 3.2774508f, -0.2f),
    math::Vec3(-1.3570075f, 3.69268f, -0.2f),
    math::Vec3(-0.8152671f, 4.127086f, -0.2f),
    math::Vec3(-0.3096977f, 4.168106f, -0.2f),
    math::Vec3(0.20252076f, 4.1327996f, -0.2f),
    math::Vec3(0.70854264f, 4.021128f, -0.2f),
    math::Vec3(1.1956965f, 3.8352008f, -0.2f),
    math::Vec3(1.6650715f, 3.5282552f, -0.2f),
    math::Vec3(2.052344f, 3.1113882f, -0.2f),
    math::Vec3(2.3350742f, 2.6056716f, -0.2f),
    math::Vec3(2.4412618f, 1.992791f, -0.2f),
    math::Vec3(2.5161073f, 1.7192191f, -0.2f),
    math::Vec3(2.563307f, 1.4417083f, -0.2f),
    math::Vec3(2.5826037f, 1.1631074f, -0.2f),
    math::Vec3(2.5740316f, 0.88627654f, -0.2f),
    math::Vec3(2.567814f, 0.76804096f, -0.2f),
    math::Vec3(2.5501952f, 0.6525021f, -0.2f),
    math::Vec3(2.521379f, 0.5404102f, -0.2f),
    math::Vec3(2.4816186f, 0.43250015f, -0.2f),
};
static const math::Vec3 s_HeadDirFine[25] = {
    math::Vec3(-0.46895975f, 0.88321954f, 0.0f),
    math::Vec3(-0.35577774f, 0.9345706f, 0.0f),
    math::Vec3(-0.2371f, 0.97148526f, 0.0f),
    math::Vec3(-0.114759766f, 0.9933933f, 0.0f),
    math::Vec3(0.009353183f, 0.99995625f, 0.0f),
    math::Vec3(0.33568904f, 0.94197285f, 0.0f),
    math::Vec3(0.62514704f, 0.78050697f, 0.0f),
    math::Vec3(0.8459282f, 0.5332968f, 0.0f),
    math::Vec3(0.9999994f, 0.0010672308f, 0.0f),
    math::Vec3(0.9861222f, -0.16602121f, 0.0f),
    math::Vec3(0.94452393f, -0.3284426f, 0.0f),
    math::Vec3(0.87637407f, -0.4816311f, 0.0f),
    math::Vec3(0.7835883f, -0.62128043f, 0.0f),
    math::Vec3(0.6253518f, -0.78034294f, 0.0f),
    math::Vec3(0.43563527f, -0.9001233f, 0.0f),
    math::Vec3(0.22398902f, -0.9745917f, 0.0f),
    math::Vec3(0.0010672308f, -0.9999994f, 0.0f),
    math::Vec3(-0.101234764f, -0.99486256f, 0.0f),
    math::Vec3(-0.2024746f, -0.9792875f, 0.0f),
    math::Vec3(-0.30159006f, -0.9534377f, 0.0f),
    math::Vec3(-0.3975412f, -0.9175843f, 0.0f),
    math::Vec3(-0.45751226f, -0.8892033f, 0.0f),
    math::Vec3(-0.5154694f, -0.856908f, 0.0f),
    math::Vec3(-0.57115734f, -0.8208406f, 0.0f),
    math::Vec3(-0.62433106f, -0.7811598f, 0.0f),
};
static const math::Vec3 s_HeadSideFine[25] = {
    math::Vec3(-0.88321954f, -0.46895975f, 0.0f),
    math::Vec3(-0.9345706f, -0.35577774f, 0.0f),
    math::Vec3(-0.97148526f, -0.2371f, 0.0f),
    math::Vec3(-0.9933933f, -0.114759766f, 0.0f),
    math::Vec3(-0.99995625f, 0.009353183f, 0.0f),
    math::Vec3(-0.94197285f, 0.33568904f, 0.0f),
    math::Vec3(-0.78050697f, 0.62514704f, 0.0f),
    math::Vec3(-0.5332968f, 0.8459282f, 0.0f),
    math::Vec3(-0.0010672308f, 0.9999994f, 0.0f),
    math::Vec3(0.16602121f, 0.9861222f, 0.0f),
    math::Vec3(0.3284426f, 0.94452393f, 0.0f),
    math::Vec3(0.4816311f, 0.87637407f, 0.0f),
    math::Vec3(0.62128043f, 0.7835883f, 0.0f),
    math::Vec3(0.78034294f, 0.6253518f, 0.0f),
    math::Vec3(0.9001233f, 0.43563527f, 0.0f),
    math::Vec3(0.9745917f, 0.22398902f, 0.0f),
    math::Vec3(0.9999994f, 0.0010672308f, 0.0f),
    math::Vec3(0.99486256f, -0.101234764f, 0.0f),
    math::Vec3(0.9792875f, -0.2024746f, 0.0f),
    math::Vec3(0.9534377f, -0.30159006f, 0.0f),
    math::Vec3(0.9175843f, -0.3975412f, 0.0f),
    math::Vec3(0.8892033f, -0.45751226f, 0.0f),
    math::Vec3(0.856908f, -0.5154694f, 0.0f),
    math::Vec3(0.8208406f, -0.57115734f, 0.0f),
    math::Vec3(0.7811598f, -0.62433106f, 0.0f),
};

// Builds the head's pose at each sample (the axis across the swing, the side, the direction and
// the position in the swing's plane) and the swept head from them.
// FAKE: g_HammerSweepReady is `used` below; nothing reads it (docs/FAKES.md).
static void BuildHammerSweep() {
    g_HammerSweepReady = false;
    std::vector<math::Mtx43> poses;
    math::Vec3 axis(0.0f, 0.0f, -1.0f);
    for (s32 i = 0; i < HAMMER_SAMPLES; i++) {
        math::Vec3 dir = s_HeadDir[i];
        // side = dir x axis: with the axis (0,0,-1) it is the same as axis x dir, and the form main compiles.
        math::Vec3 side = dir.Cross(axis);
        side.Normalize();
        dir.Normalize();
        // The unit axis is normalised in the loop (hoisted after the cross product's shuffles).
        math::Vec3 unit = axis;
        unit.Normalize();
        math::Vec3 pos = s_HeadPos[i];
        pos.set_z(0.0f);
        // A named pose: push_back(const&) tests end != cap as main.
        math::Mtx43 pose(unit, side, dir, pos);
        poses.push_back(pose);
    }
    g_HammerSweep.init(poses);
    g_HammerSweepReady = true;
}

// 0x71005671b0: the static initialiser of the path tables above and of these.
HammerSweep g_HammerSweep;
// FAKE: `used`; nothing reads the flag, main keeps it (stored 0 first, 1 once built).
__attribute__((used)) bool g_HammerSweepReady;
static bool s_HammerSweepBuilt = (BuildHammerSweep(), true);
std::unique_ptr<FaceHitList, FaceHitListDeleter> g_HammerFaces;

// The sample of the head's path that `frame` lies in and the fraction past it.
struct HeadSample {
    f32 fraction;
    s32 sample;
};

static HeadSample GetSample(f32 frame) {
    f32 at = frame + frame;
    s32 sample;
    f32 fraction;
    if (at < 0.0f) {
        sample = 0;
        fraction = 0.0f;
    } else if (at > 13.0f) {
        sample = HAMMER_SAMPLES;
        fraction = 0.0f;
    } else {
        sample = static_cast<s32>(std::floor(at));
        fraction = at - static_cast<f32>(static_cast<s32>(std::floor(at)));
    }
    return {fraction, sample};
}

// Between two samples of the head's path.
static math::Vec3 LerpHead(const math::Vec3& a, const math::Vec3& b, f32 t) {
    return math::Vec3(vfmaq_f32(a._v, vdupq_n_f32(t), vsubq_f32(b._v, a._v)));
}

// `v` turned by `angle` (radians) about the Y axis.
static math::Vec3 TurnY(const math::Vec3& v, f32 yaw) {
    f32 angle = nn::util::DegreeToRadian(yaw - 90.0f);
    f32 s = sinf(angle);
    f32 c = cosf(angle);
    math::Vec3 turned = v;
    turned.set_x(c * v.get_x() - s * v.get_z());
    turned.set_z(s * v.get_x() + c * v.get_z());
    return turned;
}

static void SetFloat3(math::Vec3& out, const math::Vec3& v) {
    out.set_x(v.get_x());
    out.set_y(v.get_y());
    out.set_z(v.get_z());
}

// The head's position (scaled, from the character) and direction at `frame`, turned to the
// character's yaw.
static void GetHead(const HammerHitCheck& check, f32 frame, math::Vec3* pos, math::Vec3* dir) {
    HeadSample at = GetSample(frame);
    math::Vec3 headPos = LerpHead(s_HeadPos[at.sample], s_HeadPos[at.sample + 1], at.fraction);
    math::Vec3 headDir = LerpHead(s_HeadDir[at.sample], s_HeadDir[at.sample + 1], at.fraction);
    math::Vec3 turnedPos = TurnY(headPos * check.m_Scale, check.m_Yaw);
    math::Vec3 turnedDir = TurnY(headDir, check.m_Yaw);
    *pos = turnedPos + check.m_Pos;
    *dir = turnedDir;
}

// The mesh masks of the faces the swing collects; with the shape's m_PassThrough, those of the
// kind 0x80000000 as well.
const u64 HAMMER_FACE_MASK = 0x0211b6f000118b1bull;
const u64 HAMMER_FACE_MASK_PASS = 0x0211b6f080118b1bull;

// ResultPair::m_Pos holds a position as a math::Vec3's bytes (as in collision_step.cpp).
static void SetPairPos(ResultPair& pair, const math::Vec3& pos) {
    std::memcpy(&pair.m_Pos, &pos, sizeof(pos));
}

// `v` turned by the rows of `m`, w cleared.
static math::Vec3 TurnNormal(const math::Vec3& v, const math::Mtx43& m) {
    float32x4_t vec = v._v;
    float32x4x4_t rows = m._m;
    return math::Vec3(vsetq_lane_f32(0.0f, nn::util::neon::VectorTransformNormal(vec, rows), 3));
}

// The swept head turned to the character and scaled.
static void TurnHammerSweep(HammerHitCheck& check) {
    f32 scale = check.m_Scale;
    f32 angle = check.m_Yaw * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    float32x4_t scales = vdupq_n_f32(scale);
    // FAKE: main fills the four lanes before the turn and clears w after it. The first assume keeps the
    // load of the scale scalar, the second the filled vector whole.
    FAKE_KEEP_VECTOR(scales);
    float32x4_t least = vdupq_n_f32(vminvq_f32(scales));
    FAKE_KEEP_VECTOR(least);
    f32 yaw = nn::util::FloatPi * 0.5f - angle;
    math::Mtx43 turn = math::Mtx43::MakeRotation(math::Vec3(0.0f, yaw, 0.0f));
    math::Vec3 scaling(vreinterpretq_f32_u32(vsetq_lane_u32(0, vreinterpretq_u32_f32(scales), 3)));
    turn = math::Mtx43::MakeScale(scaling) * turn;
    for (s32 i = 0; i < HAMMER_SAMPLES; i++) {
        const HammerSweepFrame& frame = g_HammerSweep.m_Frames[i];
        for (s32 k = 0; k < HAMMER_HEAD_POINTS; k++) {
            check.m_Head[i][k] = TurnNormal(frame.m_Head[k], turn);
        }
        for (s32 k = 0; k < HAMMER_EDGE_POINTS; k++) {
            check.m_Edge[i][k] = TurnNormal(frame.m_Edge[k], turn);
        }
        check.m_Dir[i] = TurnNormal(frame.m_Dir, turn);
    }
}

// The faces around the swing at `pos`, at most `max`.
static std::unique_ptr<FaceHitList, FaceHitListDeleter> CollectHammerFaces(const math::Vec3& pos, u64 mask,
                                                                           s32 max) {
    std::shared_ptr<collision::hit::CheckCTree> tree = GetMapTree();
    return tree->collectFaces(g_HammerSweep.m_Center + pos, g_HammerSweep.m_Extent, mask, max);
}

// 0x7100564020
void HitHammerMesh(user::HammerShape& shape, ShapeObj* self, const std::vector<ShapeObj*>& others,
                   std::vector<ResultPair>& results) {
    // FIXME: main looks the player up and does not use it.
    fld::g_Manager->m_PlayerManager->find("mario");

    math::Vec3 pos = self->m_Owner->m_Matrix.get_axis_w();
    HammerHitCheck check;
    check.m_Yaw = shape.m_Yaw;
    check.m_Scale = shape.m_Scale;
    check.m_Pos = pos;
    check.m_Others = &others;
    check.m_Self = self;
    check.m_PassThrough = shape.m_PassThrough;
    f32 start = shape.m_StartFrame;
    f32 end = std::min(shape.m_EndFrame, 6.0f);
    u64 mask = shape.m_PassThrough ? HAMMER_FACE_MASK_PASS : HAMMER_FACE_MASK;

    FaceHitList* faces =
        CollectHammerFaces(check.m_Pos, mask, collision::dbg::g_DebugFlag.m_HammerFaceMax * 2).release();
    check.m_Faces.reset(faces);

    TurnHammerSweep(check);

    check.m_Hits.clear();
    check.m_HitFrame = __FLT_MAX__;
    check.m_Passed.clear();
    if (check.m_Faces == nullptr) {
        collision::dbg::g_DebugFlag.m_HammerFaceCount = 0;
        g_HammerFaces = nullptr;
        return;
    }
    collision::dbg::g_DebugFlag.m_HammerFaceCount = check.m_Faces->m_Found;
    collision::dbg::g_DebugFlag.m_HammerFacePeak = check.m_Faces->m_Found;
    collision::dbg::g_DebugFlag.m_HammerFaceTested = 0;

    // The first time, where the swing starts to meet walls: right at the start, or half a
    // frame after the frame 1.5.
    if (shape.m_ReachedFrame == 0.0f) {
        f32 reached = fld::player::g_ActionParam.hammerReachFrame;
        if (check.sweep(0.0f, 0.5f, true)) {
            if (check.sweep(reached - 0.5f, reached, true)) {
                reached = reached + 0.5f;
            }
        }
        start = std::max(reached, start);
        shape.m_ReachedFrame = start;
        check.m_Hits.clear();
        check.m_HitFrame = __FLT_MAX__;
        check.m_Passed.clear();
    }

    if (check.sweep(std::max(start, shape.m_ReachedFrame), end, false)) {
        std::vector<HammerHit>::iterator first =
            std::min_element(check.m_Hits.begin(), check.m_Hits.end(), [](const HammerHit& a, const HammerHit& b) {
                return a.m_Result.frame < b.m_Result.frame;
            });
        if (first != check.m_Hits.end()) {
            ResultPair pair;
            pair.m_Self = check.m_Self;
            pair.m_Other = first->m_Other;
            SetPairPos(pair, math::Vec3());
            pair.m_Result.reset(
                new util::DynamicTuple::DynamicTupleCore<hammerHitResult, ResultMeshHit>(first->m_Result, first->m_Mesh));
            results.push_back(pair);
        }
    }
    // The shapes the head passed through before the hit.
    f32 hitFrame = check.m_HitFrame;
    for (const HammerPassHit& passed : check.m_Passed) {
        if (passed.m_Frame < hitFrame) {
            ResultPair pair;
            pair.m_Self = check.m_Self;
            pair.m_Other = passed.m_Other;
            SetPairPos(pair, math::Vec3());
            results.push_back(pair);
        }
    }
    g_HammerFaces = std::move(check.m_Faces);
}

// How far apart the head's points are at the sample after `frame`, in steps of 0.2: the number
// of steps a sample is split into (1 to 20).
static f32 GetSweepStep(s32 frame) {
    const HammerSweepFrame& next = g_HammerSweep.m_Frames[frame + 1];
    f32 moveSq = 0.0f;
    for (s32 k = 0; k < HAMMER_HEAD_POINTS; k++) {
        // FIXME: main measures each point against itself (fsub v, v, v), so this is always 0 and a
        // sample takes one step.
        math::Vec3 move = next.m_Head[k] - next.m_Head[k];
        moveSq = std::max(moveSq, move.LengthSquared());
    }
    f32 steps = std::fmin(std::fmax(std::sqrt(moveSq) / 0.2f + 1.0f, 1.0f), 20.0f);
    return 1.0f / std::floor(steps);
}

// Between two of the head's points, w cleared by the assignment.
static math::Vec3 LerpPoint(const math::Vec3& a, const math::Vec3& b, f32 t) {
    math::Vec3 pos;
    pos = a + (b - a) * t;
    return pos;
}

// The segments the head's points sweep in the step of `cursor`.
inline void HammerHitCheck::testSegments(const SweepCursor& cursor, bool sceneOnly) {
    if (collision::dbg::g_DebugFlag.m_HammerNoSegments) {
        return;
    }
    for (s32 k = 0; k < HAMMER_HEAD_POINTS; k++) {
        const math::Vec3& a = m_Head[cursor.m_Frame][k];
        const math::Vec3& b = m_Head[cursor.m_Frame + 1][k];
        CollisionSegment segment;
        segment.m_Start = LerpPoint(a, b, cursor.m_From);
        segment.m_End = LerpPoint(a, b, cursor.m_To);
        segment.m_Start += m_Pos;
        segment.m_End += m_Pos;
        checkScene(segment, m_Faces, cursor, false);
        if (!sceneOnly) {
            checkShapes(segment, cursor);
        }
    }
}

// A CFaceHitQuery that starts without a hit or faces, as main clears it (a type of its own: many units
// include CFaceHitQuery's header).
struct CapsuleQuery : CFaceHitQuery {
    CapsuleQuery() {
        m_Normal._v = nn::util::neon::VectorZero();
        m_Pos._v = nn::util::neon::VectorZero();
        reinterpret_cast<nn::util::Vector3fType*>(m_Work)->_v = nn::util::neon::VectorZero();
        m_Info.m_Mesh = -2;
        m_Faces = nullptr;
        m_FaceCount = 0;
        m_Mask = 0;
    }
    void setFaces(Face* faces, u32 count) {
        m_Faces = faces;
        m_FaceCount = count;
    }
};

// The capsule of the head's last point against the collected faces.
inline void HammerHitCheck::testCapsule(const SweepCursor& cursor) {
    if (collision::dbg::g_DebugFlag.m_HammerNoCapsule) {
        return;
    }
    const math::Vec3& a = m_Head[cursor.m_Frame][HAMMER_HEAD_POINTS - 1];
    const math::Vec3& b = m_Head[cursor.m_Frame + 1][HAMMER_HEAD_POINTS - 1];
    CapsuleQuery query;
    query.setFaces(m_Faces->m_Faces, m_Faces->m_FaceCount);
    math::Vec3 start = LerpPoint(a, b, cursor.m_From);
    math::Vec3 end = LerpPoint(a, b, cursor.m_To);
    start += m_Pos;
    end += m_Pos;
    // FAKE: a spare copy for HitCapsule's reference (docs/FAKES.md): main keeps `start` itself in a register
    // across the test.
    math::Vec3 capsulePos = start;
    math::Vec3 delta = end - start;
    math::Vec3 swing = delta;
    swing.Normalize();
    math::Vec3 dir0 = m_Dir[cursor.m_Frame];
    math::Vec3 dir1 = m_Dir[cursor.m_Frame + 1];
    // Along the head's direction, or with the debug flag along the way it moves.
    math::Vec3 axis = dir0 + (dir1 - dir0) * cursor.m_From;
    axis.Normalize();
    if (collision::dbg::g_DebugFlag.m_HammerCapsuleAlongSwing) {
        axis = swing;
    }
    f32 height = axis.get_y() < 0.0f ? delta.Length() : 0.0f;
    math::Vec3 up = axis.get_y() < 0.0f ? axis * -1.0f : axis;
    // The debug flag 0x27c turns the capsule the other way.
    math::Vec3 dir = collision::dbg::g_DebugFlag.pad_27c != 0 ? up * -1.0f : up;
    math::Quat rot(nn::util::neon::QuaternionMakeVectorRotation(math::Vec3(0.0f, 1.0f, 0.0f)._v, dir._v));
    rot.Normalize();
    math::Mtx43 mtx = math::Mtx43::MakeRotation(rot);
    if (!query.HitCapsule(m_Scale * 0.9f, height, capsulePos, mtx, 0)) {
        return;
    }
    math::Vec3 tip;
    tip = start + dir * height;
    math::Vec3 offset = math::Vec3(query.m_Pos._v) - start;
    math::Vec3 segDir = tip - start;
    f32 len = segDir.Length();
    if (len > __FLT_EPSILON__) {
        segDir /= len;
        offset /= len;
    }
    f32 along = offset.Dot(segDir);
    f32 from = cursor.m_From;
    f32 to = cursor.m_To;
    f32 base = static_cast<f32>(cursor.m_Frame);
    f32 range = to - from;
    f32 stepFrom = (from + base) * 0.5f;
    f32 frame = std::fmin(std::fmax(range * along * 0.5f + stepFrom, stepFrom), (to + base) * 0.5f);
    if (!(frame < m_HitFrame)) {
        return;
    }
    // The hit as CheckCTree::checkSegmentScene fills it.
    CollisionResult result;
    CCollisionScene* scene = GetMapTree()->m_MeshData->m_Scene.get();
    CMeshT* sceneMesh = &scene->m_Mesh;
    f32 distance = (math::Vec3(query.m_Pos._v) - start).Length();
    const char* object = sceneMesh->GetName();
    const char* shape;
    // FAKE: the cast (docs/FAKES.md): -1, compared as main does, with 0xffff.
    if (static_cast<u16>(query.m_Info.m_Mesh) == 0xffff) {
        shape = scene->GetFacePartName(query.m_Info.m_Face);
    } else if (query.m_Info.m_Mesh < 0) {
        shape = nullptr;
    } else {
        shape = scene->GetMesh(query.m_Info.m_Mesh)->GetName();
    }
    if (query.m_Info.m_Mesh >= 0) {
        CMeshWiiU* mesh = scene->GetMesh(query.m_Info.m_Mesh);
        object = reinterpret_cast<const std::string*>(reinterpret_cast<const u8*>(mesh) + 0x1b0)->c_str();
    }
    std::memcpy(&result.m_Hit.m_Attribute, &query.m_Info, sizeof(CFaceHitQuery::FaceInfo));
    result.m_Hit.m_HitDistance = query.m_Time;
    result.m_Hit.m_Normal = math::Vec3(query.m_Normal._v);
    result.m_Hit.m_Pos = math::Vec3(query.m_Pos._v);
    result.m_Hit.m_Contact = *reinterpret_cast<const math::Vec3*>(query.m_Work);
    result.m_Shape = shape;
    result.m_Object = object;
    result.m_Distance = distance;
    entryMeshHit(result, frame);
}

// Moves `cursor` on by `step`, into the next sample once the last step reached it.
static void NextStep(SweepCursor& cursor, f32 step) {
    cursor.m_From = cursor.m_To;
    cursor.m_To = std::min(cursor.m_From + step, 1.0f);
    if (cursor.m_From >= 1.0f) {
        cursor.m_Frame++;
        cursor.m_From = 0.0f;
        cursor.m_To = step;
    }
    if (cursor.m_EndFrame == cursor.m_Frame && cursor.m_To > cursor.m_End) {
        cursor.m_To = cursor.m_End;
    }
}

// 0x7100564864
bool HammerHitCheck::sweep(f32 from, f32 to, bool sceneOnly) {
    m_From = from;
    m_To = to;
    SweepCursor cursor;
    cursor.m_From = remquof(from + from, 1.0f, &cursor.m_Frame);
    cursor.m_To = cursor.m_From;
    cursor.m_End = remquof(to + to, 1.0f, &cursor.m_EndFrame);
    if (cursor.m_EndFrame == cursor.m_Frame && cursor.m_To > cursor.m_End) {
        cursor.m_To = cursor.m_End;
    }
    f32 step = GetSweepStep(cursor.m_Frame);
    NextStep(cursor, step);

    for (f32 at = from; at < m_To; at = (static_cast<f32>(cursor.m_Frame) + cursor.m_From) * 0.5f) {
        testSegments(cursor, sceneOnly);
        testCapsule(cursor);
        if (!m_Hits.empty()) {
            return true;
        }

        // The segment across the head's edge, from its first point to its second.
        if (!collision::dbg::g_DebugFlag.m_HammerNoEdge) {
            math::Vec3 edgeStart = LerpPoint(m_Edge[cursor.m_Frame][0], m_Edge[cursor.m_Frame + 1][0], cursor.m_From);
            math::Vec3 edgeEnd = LerpPoint(m_Edge[cursor.m_Frame][1], m_Edge[cursor.m_Frame + 1][1], cursor.m_To);
            CollisionSegment segment(m_Pos + edgeStart, m_Pos + edgeEnd);
            checkScene(segment, m_Faces, cursor, true);
            if (!sceneOnly) {
                checkShapes(segment, cursor);
            }
            if (!m_Hits.empty()) {
                return true;
            }
        }

        // The next step.
        NextStep(cursor, step);
        step = GetSweepStep(cursor.m_Frame);
    }
    return false;
}

// 0x71005656fc
void HammerHitCheck::checkScene(const CollisionSegment& segment,
                                const std::unique_ptr<FaceHitList, FaceHitListDeleter>& faces, const SweepCursor& cursor,
                                bool wide) {
    u64 mask = wide ? 0x20000 : 0;
    CollisionResult result;
    result = CollisionResult();
    {
        std::shared_ptr<collision::hit::CheckCTree> tree = GetMapTree();
        // The address of `faces` is the filter (its FaceHitList, or null for the whole map).
        tree->checkSegmentScene(segment, &result, reinterpret_cast<const u64*>(&faces), nullptr, mask, 0);
    }
    if (result.m_Object == nullptr) {
        return;
    }
    // How far along the segment the hit lies gives the frame within the step.
    math::Vec3 offset = result.m_Hit.m_Pos - segment.m_Start;
    math::Vec3 dir = segment.m_End - segment.m_Start;
    f32 length = dir.Length();
    if (length > __FLT_EPSILON__) {
        dir /= length;
        offset /= length;
    }
    f32 along = offset.Dot(dir);
    f32 from = cursor.m_From;
    f32 to = cursor.m_To;
    f32 base = static_cast<f32>(cursor.m_Frame);
    f32 range = to - from;
    f32 stepFrom = (from + base) * 0.5f;
    f32 frame = std::fmin(std::fmax(range * along * 0.5f + stepFrom, stepFrom), (to + base) * 0.5f);
    if (frame < m_HitFrame) {
        entryMeshHit(result, frame);
    }
}

// Whether the objects of `a` and `b` can meet: two different enabled objects with shapes whose
// world spheres (one unit apart at most) overlap, `b`'s groups in `a`'s mask (CollisionStep's test).
inline bool CanObjectsMeet(const ShapeObj* a, const ShapeObj* b) {
    const collision::object::ObjRoot* oa = a->m_Owner;
    const collision::object::ObjRoot* ob = b->m_Owner;
    if (oa == ob) {
        return false;
    }
    u32 hit = oa->m_CollideMask & ob->m_Group;
    if (hit == 0 && (ob->m_CollideMask & oa->m_Group) == 0) {
        return false;
    }
    if (!oa->m_Enabled || !oa->m_Active || !ob->m_Enabled || !ob->m_Active) {
        return false;
    }
    if (oa->m_Shapes.empty() || ob->m_Shapes.empty()) {
        return false;
    }
    math::Vec3 centerA = oa->m_PrevBoundsCenter;
    f32 radiusA = oa->m_PrevBoundsRadius;
    math::Vec3 centerB = ob->m_PrevBoundsCenter;
    f32 reach = radiusA + (ob->m_PrevBoundsRadius + 1.0f);
    math::Vec3 d = centerB - centerA;
    return d.LengthSquared() < reach * reach && hit != 0;
}

// Whether `a` stops at `b` (else it passes through).
// FIXME: main reads ShapeObj + 0xa0 and + 0xa4 (m_HitIndices[2] and [3]) as group masks here.
inline bool StopsAt(const ShapeObj& a, const ShapeObj& b) {
    return (static_cast<u32>(a.m_HitIndices[2]) & b.m_Group) != 0 &&
           (static_cast<u32>(b.m_HitIndices[3]) & a.m_Group) != 0;
}

// Records a first pass of the head through `other`.
static void AddPassHit(std::vector<HammerPassHit>& passed, f32 frame, ShapeObj* other) {
    HammerPassHit pass = {hammerHitResult(), frame, other};
    passed.push_back(pass);
}

// 0x71005658bc
void HammerHitCheck::checkShapes(const CollisionSegment& segment, const SweepCursor& cursor) {
    // Only a head that comes down meets the shapes.
    if (!(segment.m_End.get_y() - segment.m_Start.get_y() < 0.0f)) {
        return;
    }
    ShapeObj* self = m_Self;
    ShapeObj probe;
    probe.m_CollideMask = 0x4455a;
    collision::shape::Segment line = {segment.m_Start, segment.m_End};
    // A new entry holds no shape to clear, so the segment is put in as SetShape would.
    new (probe.m_Shape) collision::shape::Segment(line);
    probe.m_ShapeKind = collision::hit::SHAPE_KIND_SEGMENT;
    probe.m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<collision::shape::Segment>::s_Instance;
    const std::vector<ShapeObj*>& others = *m_Others;
    // FAKE: the assume reads through `self` between the two stores of the group (docs/FAKES.md): main keeps
    // the constructor's clear group, stored with the mask as one word, and stores the group 0x20 after it.
    FAKE_ASSUME_NONNEG(self->m_ShapeKind);
    probe.m_Group = 0x20;
    std::vector<ShapeObj*>::const_iterator it = others.begin();
    std::vector<ShapeObj*>::const_iterator end = others.end();
    for (; it != end; ++it) {
        ShapeObj* other = *it;
        if (self == other) {
            continue;
        }
        // FAKE: the branch probability (docs/FAKES.md) gives the loop's block frequencies main's spills and
        // split ranges need.
        if (__builtin_expect_with_probability(!CanObjectsMeet(self, other), 0, 0.64)) {
            continue;
        }
        collision::object::ObjRoot* theirs = other->m_Owner;
        if (!collision::hit::HitShapeObj(probe, *other, math::Mtx43::Identity(), theirs->m_Matrix, nullptr)) {
            continue;
        }
        f32 frame = (static_cast<f32>(cursor.m_Frame) + cursor.m_From) * 0.5f;
        if (!StopsAt(*self, *other)) {
            std::vector<HammerPassHit>::iterator passed =
                std::find_if(m_Passed.begin(), m_Passed.end(),
                             [&other](const HammerPassHit& pass) { return pass.m_Other == other; });
            if (passed != m_Passed.end()) {
                if (passed->m_Frame < frame) {
                    passed->m_Frame = frame;
                    passed->m_Other = other;
                }
            } else {
                AddPassHit(m_Passed, frame, other);
            }
        } else if (frame < m_HitFrame) {
            entryShapeHit(frame, other);
        }
    }
}

// 0x7100565e14
void HammerHitCheck::entryMeshHit(const CollisionResult& result, f32 frame) {
    ShapeObj* mesh;
    {
        std::string name(static_cast<const char*>(result.m_Object));
        // The shape "mesh" of the object the face belongs to, else the first mesh shape that is on.
        const std::vector<ShapeObj*>& others = *m_Others;
        std::vector<ShapeObj*>::const_iterator it =
            std::find_if(others.begin(), others.end(), [&name](ShapeObj* shape) {
                if (std::string_view(shape->m_Name) != std::string_view("mesh")) {
                    return false;
                }
                std::string_view object = name;
                return std::string_view(shape->m_Owner->m_Name) == object;
            });
        if (it != others.end()) {
            mesh = *it;
        } else {
            it = std::find_if(others.begin(), others.end(), [](ShapeObj* shape) {
                if (shape->m_ShapeKind != collision::hit::SHAPE_KIND_SMESH) {
                    return false;
                }
                shape->MarkChanged();
                // FIXME: main reads the byte at ShapeObj + 0x54 (in m_Shape) as "on".
                return shape->m_Shape[0x24] != 0;
            });
            mesh = it == others.end() ? nullptr : *it;
        }
    }
    if (mesh == nullptr) {
        return;
    }

    HammerHit hit;
    hit.m_Mesh.face = 0;
    hit.m_Mesh.flags = 0;
    hit.m_Mesh.attribute = 0;
    SetFloat3(hit.m_Result.pos, result.m_Hit.m_Pos);
    SetFloat3(hit.m_Result.normal, result.m_Hit.m_Normal);
    hit.m_Result.frame = frame;
    hit.m_Result.pad_44 = 0;
    hit.m_Result.isDamage = false;
    hit.m_Result.isShake = false;
    hit.m_Result.passes = (result.m_Hit.m_Attribute & 0x80001000) != 0;
    math::Vec3 headPos;
    math::Vec3 headDir;
    GetHead(*this, frame, &headPos, &headDir);
    SetFloat3(hit.m_Result.from, headPos);
    SetFloat3(hit.m_Result.to, headDir);
    hit.m_Other = mesh;
    hit.m_Mesh.node.assign(result.m_Shape);
    hit.m_Mesh.pos = result.m_Hit.m_Pos;
    hit.m_Mesh.normal = result.m_Hit.m_Normal;
    hit.m_Mesh.flags = result.m_Hit.m_Attribute;
    hit.m_Mesh.attribute = result.m_Hit.m_Word28;
    m_Hits.push_back(hit);
    m_HitFrame = frame;
}

// 0x7100566638
void HammerHitCheck::entryShapeHit(f32 frame, ShapeObj* other) {
    f32 hitFrame = frame;
    math::Vec3 firstPos;
    math::Vec3 firstDir;
    GetHead(*this, frame, &firstPos, &firstDir);
    if ((other->m_Owner->m_Group & 0xc002) != 0) {
        // A character: where the head's last point comes down to the character's top is the frame of
        // the hit, and the player is shaken by how far the character's top lies above him.
        fld::player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
        chr::Chr* chr = static_cast<chr::Chr*>(other->m_Owner->m_User);
        bool hidden = chr->isHidden();
        // 0x10000000 of the attribute flags: the character keeps its own height.
        bool limited = !hidden && (chr->m_AttributeFlags & 0x10000000) == 0;
        f32 marioHeight = mario->m_HitHeight;
        f32 scale = collision::dbg::g_DebugFlag.m_HammerHeightScale;
        f32 chrHeight = chr->m_HitHeight;
        f32 height = marioHeight * scale < scale * chrHeight ? marioHeight * scale : scale * chrHeight;
        f32 chrBottom = chr->m_Position.get_y();
        if (hidden || !limited) {
            height = chrHeight;
        }
        f32 chrTop = chrBottom + height;
        f32 marioY = mario->m_Position.get_y();
        f32 marioHead = marioY + mario->m_HitObj->offsetY;
        f32 bottom = chrTop < marioHead ? chrTop : marioHead;
        if (!limited) {
            bottom = marioY;
        }
        f32 rise = bottom - marioY;
        f32 range = chrTop - bottom;
        if (hidden || !(chrBottom > marioHead)) {
            f32 headY = firstPos.get_y();
            if (!(headY - marioY < range)) {
                s32 i = static_cast<s32>(frame + frame);
                f32 y0 = m_Head[i][HAMMER_HEAD_POINTS - 1].get_y();
                // The first sample lower than the one before it and than the character.
                bool found = false;
                for (s32 j = i + 1; j < HAMMER_SAMPLES - 1; j++) {
                    f32 y = m_Head[j][HAMMER_HEAD_POINTS - 1].get_y();
                    if (y < y0 && y < range) {
                        f32 part = (range - y0) / (y - y0);
                        f32 at = static_cast<f32>(j);
                        f32 lo = (at + -1.0f) * 0.5f;
                        hitFrame = lo + (at * 0.5f - lo) * part;
                        found = true;
                        break;
                    }
                    y0 = y;
                }
                if (!found) {
                    hitFrame = 6.0f;
                    rise = rise - (y0 - range);
                    if (!(rise > 0.0f)) {
                        rise = 0.0f;
                    }
                }
            }
            rise = rise > 0.0f ? rise : 0.0f;
            if (rise > 0.0f) {
                mario->m_Hammer->m_ShakeHeight = rise;
                mario->m_SystemCtrl->dispOffsetMove = mario->m_SystemCtrl->dispOffsetPos + math::Vec3(0.0f, rise, 0.0f);
                mario->m_SystemCtrl->dispOffsetTime = 4.0f;
                if (mario->m_SystemCtrl->dispOffsetTime > 0.0f) {
                    f32 t = 2.0f / mario->m_SystemCtrl->dispOffsetTime;
                    if (t >= 1.0f) {
                        mario->m_SystemCtrl->dispOffsetPos = mario->m_SystemCtrl->dispOffsetMove;
                        mario->m_SystemCtrl->dispOffsetMove = math::Vec3::Zero();
                        mario->m_SystemCtrl->dispOffsetTime = 0.0f;
                    } else {
                        math::Vec3 pos = mario->m_SystemCtrl->dispOffsetPos;
                        mario->m_SystemCtrl->dispOffsetPos = pos + (mario->m_SystemCtrl->dispOffsetMove - pos) * t;
                        mario->m_SystemCtrl->dispOffsetTime -= 2.0f;
                    }
                }
            }
        }
    }

    HammerHit hit = {};
    // FAKE: the frame is stored before the result is cleared again (docs/FAKES.md): main clears the result
    // after the mesh part.
    hit.m_Result.frame = hitFrame;
    hit.m_Result = hammerHitResult();
    SetFloat3(hit.m_Result.normal, math::Vec3(0.0f, 1.0f, 0.0f));
    hit.m_Result.frame = hitFrame;
    hit.m_Result.pad_44 = 0;
    hit.m_Result.passes = false;
    math::Vec3 headPos;
    math::Vec3 headDir;
    GetHead(*this, hitFrame, &headPos, &headDir);
    SetFloat3(hit.m_Result.from, headPos);
    SetFloat3(hit.m_Result.to, headDir);
    hit.m_Other = other;
    m_Hits.push_back(hit);
    m_HitFrame = frame;
}

}  // namespace col
}  // namespace wld
