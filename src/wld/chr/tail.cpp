// wld::chr::Tail: the tail a character trails (Vivian's in a battle and on the field).

#include "wld/chr/chr.h"
#include "wld/chr/parts.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "fake.h"
#include "gfx/camera.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "math/angle.h"
#include "math/matrix.h"
#include "math/quat.h"
#include "math/vec3.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ResFile.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_Vector.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/base/model.h"
#include "wld/base/srt.h"
#include "wld/cam/manager.h"
#include "wld/fld/item/item.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/player/player.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
// Defined in src/wld/fld/manager.cpp: main inlines it only at the link.
bool IsGameoverNoCheck();
}  // namespace fld

namespace chr {

namespace {

// FIXME: Tail in include/wld/chr/chr.h only declares up to `enabled` (0x40) and types `points`
// as std::vector<math::Vec3> for callers that call clear(). Keep chr.h untouched and cast here
// until Chr::Chr / Chr::~Chr map the full 0x80-byte object.
struct TailImpl {
    explicit TailImpl(Chr* chr)
        : m_Chr(chr), m_Frame(0), m_Points(), m_HasPosY(false), m_HasFixPos(false), m_PosY(0.0f), m_FixPos(),
          m_Enabled(true), m_Quat(nn::util::Quaternion::ConstantIdentity), m_ModelName(), m_IsMobjOrItem(false),
          m_CheckedMobjOrItem(false) {}

    Chr* m_Chr;                       // 0x00
    u32 m_Frame;                      // 0x08
    u8 pad_0c[4];
    std::vector<nn::util::MatrixRowMajor4x3fType> m_Points; // 0x10
    bool m_IsFront;                   // 0x28
    bool m_HasPosY;                   // 0x29
    bool m_HasFixPos;                 // 0x2a
    u8 pad_2b;
    f32 m_PosY;                       // 0x2c
    math::Vec3 m_FixPos;              // 0x30
    bool m_Enabled;                   // 0x40
    u8 pad_41[0x50 - 0x41];
    math::Quat m_Quat;                // 0x50
    std::string m_ModelName;          // 0x60
    bool m_IsMobjOrItem;              // 0x78
    bool m_CheckedMobjOrItem;         // 0x79
    u8 pad_7a[0x80 - 0x7a];
};
static_assert(offsetof(TailImpl, m_Points) == 0x10, "TailImpl layout");
static_assert(offsetof(TailImpl, m_Enabled) == 0x40, "TailImpl layout");
static_assert(offsetof(TailImpl, m_Quat) == 0x50, "TailImpl layout");
static_assert(offsetof(TailImpl, m_ModelName) == 0x60, "TailImpl layout");
static_assert(offsetof(TailImpl, m_CheckedMobjOrItem) == 0x79, "TailImpl layout");
static_assert(sizeof(TailImpl) == 0x80, "TailImpl layout");

struct GroundInfoEx {
    bool isResolved;
    bool moving;
    u8 pad_2[2];
    s32 part;
    u8 pad_8[0x10 - 0x8];
    math::Vec3 pos;
    math::Vec3 delta;
    u8 pad_30[0xa0 - 0x30];
};

// gfx::Srt::setWorldMatrix with the matrix copied whole.
inline void SetWorldMatrix(gfx::lct::Locator* locator, const nn::util::MatrixRowMajor4x3fType& matrix) {
    locator->m_IsDirty = true;
    locator->m_IsMatrixSet = true;
    locator->m_WorldMatrix = matrix;
    float32x4_t r0 = locator->m_WorldMatrix._m.val[0];
    float32x4_t r1 = locator->m_WorldMatrix._m.val[1];
    float32x4_t r2 = locator->m_WorldMatrix._m.val[2];
    float32x4_t r3 = locator->m_WorldMatrix._m.val[3];
    FAKE_KEEP_VECTOR(r0);  // FAKE: the rows stay whole loads (docs/FAKES.md)
    locator->m_IsIdentity = r0[0] == 1.0f && r0[1] == 0.0f && r0[2] == 0.0f &&
                            r1[0] == 0.0f && r1[1] == 1.0f && r1[2] == 0.0f &&
                            r2[0] == 0.0f && r2[1] == 0.0f && r2[2] == 1.0f &&
                            r3[0] == 0.0f && r3[1] == 0.0f && r3[2] == 0.0f;
}

// The SDK's MatrixSetRotateXyz (angles in radians about x, then y, then z) as main has it inlined: the whole
// sine before the cosine, and the (cy, 0) pair multiplied by (1, 0) as well.
inline float32x4x4_t RotateXyz(float32x4_t radian) {
    using namespace ::nn::util::detail;
    float32x4_t turnsFloat = vmulq_n_f32(radian, Float1Divided2Pi);
    uint32x4_t isNonNeg = vcgeq_f32(turnsFloat, vdupq_n_f32(0.0f));
    float32x4_t rounding = vbslq_f32(isNonNeg, vdupq_n_f32(0.5f), vdupq_n_f32(-0.5f));
    int32x4_t turns = vcvtq_s32_f32(vaddq_f32(turnsFloat, rounding));
    float32x4_t x = vfmsq_f32(radian, vcvtq_f32_s32(turns), vdupq_n_f32(Float2Pi));
    uint32x4_t gtPi2 = vcgtq_f32(x, vdupq_n_f32(FloatPiDivided2));
    x = vbslq_f32(gtPi2, vsubq_f32(vdupq_n_f32(FloatPi), x), x);
    uint32x4_t ltNegPi2 = vcgtq_f32(vdupq_n_f32(-FloatPiDivided2), x);
    x = vbslq_f32(ltNegPi2, vsubq_f32(vdupq_n_f32(-FloatPi), x), x);
    uint32x4_t notReflected = vbicq_u32(vmvnq_u32(ltNegPi2), gtPi2);
    float32x4_t x2 = vmulq_f32(x, x);
    float32x4_t s = vdupq_n_f32(-SinCoefficients[0]);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[1]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[2]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[3]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[4]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(1.0f), s, x2);
    s = vmulq_f32(x, s);
    float32x4_t c = vdupq_n_f32(-CosCoefficients[0]);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[1]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[2]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[3]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[4]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(1.0f), c, x2);
    c = vbslq_f32(notReflected, c, vnegq_f32(c));
    float32x4x4_t m;
    float32x2_t cy = vdup_n_f32(vgetq_lane_f32(c, 1));
    float32x2_t cy_cy = vset_lane_f32(vgetq_lane_f32(c, 1), cy, 1);
    float32x2_t c_hi = vget_high_f32(c);
    float32x2_t czsz = vget_low_f32(vzip2q_f32(c, s));
    float32x2_t s_hi = vget_high_f32(s);
    float32x2_t row0_lo = vmul_f32(czsz, cy_cy);
    float32x2_t sy = vdup_n_f32(vgetq_lane_f32(s, 1));
    float32x2_t sy_0 = vset_lane_f32(0.0f, sy, 1);
    float32x2_t cy_0 = vset_lane_f32(0.0f, cy, 1);
    float32x2_t sy_sy = vset_lane_f32(vgetq_lane_f32(s, 1), sy, 1);
    float32x2_t row0_hi = vmul_f32(sy_0, float32x2_t{-1.0f, 0.0f});
    float32x2_t q_lo = vmul_f32(sy_sy, czsz);
    float32x2_t q_hi = vmul_f32(cy_0, float32x2_t{1.0f, 0.0f});
    m.val[0] = vcombine_f32(row0_lo, row0_hi);
    float32x2_t szcz2 = vzip1_f32(s_hi, c_hi);
    float32x4_t q = vcombine_f32(q_lo, q_hi);
    float32x4_t szcz = vcombine_f32(szcz2, vdup_n_f32(0.0f));
    float32x4_t q_sx = vmulq_laneq_f32(q, s, 0);
    float32x4_t szcz_cx = vmulq_laneq_f32(szcz, c, 0);
    float32x4_t szcz_cx_n = vmulq_f32(szcz_cx, float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f});
    m.val[1] = vaddq_f32(szcz_cx_n, q_sx);
    float32x4_t szcz_sx = vmulq_laneq_f32(szcz, s, 0);
    float32x4_t szcz_sx_n = vmulq_f32(szcz_sx, float32x4_t{1.0f, -1.0f, 0.0f, 0.0f});
    float32x4_t q_cx = vmulq_laneq_f32(q, c, 0);
    m.val[2] = vaddq_f32(szcz_sx_n, q_cx);
    m.val[3] = vdupq_n_f32(0.0f);
    return m;
}

}  // namespace

// The tail of `chr` (Chr's constructor, which takes it from this unit at the link; provisional name).
Tail* CreateTail(Chr* chr) {
    return reinterpret_cast<Tail*>(new TailImpl(chr));
}

// The model `chr` shows is one that has a tail (inlined in update at the link; provisional name).
bool HasTailModel(Chr* chr) {
    base::Model* model = chr->m_ModelLoads.m_Model.get();
    if (model == nullptr || model->getCurrentObj() == nullptr) {
        return false;
    }
    const char* name = model->getCurrentObj()->m_G3dFile->GetName();
    if (name[0] == 'V') {
        return std::strcmp(name, "VVA") == 0 || std::strcmp(name, "VVA_Back") == 0 || std::strcmp(name, "VVA_E") == 0;
    }
    if (name[0] == 'M') {
        return std::strcmp(name, "MJR") == 0 || std::strcmp(name, "MRR") == 0;
    }
    return false;
}

// (x, y, z, 0) from a row of floats: x and y as one pair (provisional name).
inline float32x4_t LoadRow(const nn::util::Float3& row) {
    return vcombine_f32(vld1_f32(&row.x), float32x2_t{row.z, 0.0f});
}

// Moves `targetPos` (the model's position) and `upNormal` to the ground below the character, or to the position the
// tail is kept at (inlined in update when it is compiled: TailImpl makes it local to this file; provisional name).
void CalcGround(TailImpl* self, const math::Vec3& modelPos, const math::Vec3& botPos, const GroundInfoEx* ground,
                bool hasGround, math::Vec3* targetPos, math::Vec3* upNormal) {
    if (!fld::g_Manager->m_InBattle) {
        math::Vec3 top(modelPos + math::Vec3(0.0f, 0.5f, 0.0f));
        f32 dist = math::Vec3(modelPos - botPos).Length() + 5.0f;
        math::Vec3 rayStart;
        math::Vec3 rayEnd;
        rayStart = top;
        rayEnd = top - *upNormal * dist;

        bool found = false;
        math::Vec3 bestNormal;
        math::Vec3 bestPos;
        if (!fld::IsGameoverNoCheck()) {
            f32 width = self->m_Chr->m_HitWidth * 0.5f;
            math::Vec3 lateral(width * 0.5f, 0.0f, 0.0f);
            if (g_Wld != nullptr && g_Wld->m_GfxObj != nullptr) {
                if (gfx::Camera* camera = g_Wld->m_GfxObj->getCamera3d()) {
                    lateral._v = camera->m_InvViewMtx.TransformNormal(lateral)._v;
                }
            }

            f32 bestDist = 3.4028235e+38f;

            for (s32 i = 0; i < 4; i++) {
                f32 ratio = static_cast<f32>(i) / -3.0f + 1.0f;
                math::Vec3 offset = lateral * ratio;

                {
                    CollisionResult res;
                    CollisionSegment seg1(rayStart + offset, math::Vec3(rayEnd._v + offset._v));
                    if (g_CollisionScene->checkSegment(&res, seg1, nullptr, 0x210b6e080110b0full) &&
                        (res.m_Distance <= bestDist || std::fabs(res.m_Distance - bestDist) <= 0.25f)) {
                        found = true;
                        bestDist = res.m_Distance;
                        bestPos = res.m_Hit.m_Pos;
                        bestNormal = res.m_Hit.m_Normal;
                    }
                }

                {
                    CollisionResult res;
                    CollisionSegment seg2(rayStart - offset, math::Vec3(rayEnd._v - offset._v));
                    if (g_CollisionScene->checkSegment(&res, seg2, nullptr, 0x210b6e080110b0full) &&
                        (res.m_Distance <= bestDist || std::fabs(res.m_Distance - bestDist) <= 0.25f)) {
                        found = true;
                        bestDist = res.m_Distance;
                        bestPos = res.m_Hit.m_Pos;
                        bestNormal = res.m_Hit.m_Normal;
                    }
                }
            }

            // FAKE: two empty barriers, the registers of `found` and `targetPos` (docs/FAKES.md).
            FAKE_BARRIER();
            FAKE_BARRIER();
            found = !(bestPos.get_y() > top.get_y()) && found;
        }
        if (!found && !fld::g_Manager->m_InBattle && !fld::IsGameoverNoCheck()) {
            if (DynamicCast<fld::player::Player>(self->m_Chr) != nullptr) {
                // FAKE: a variable nothing uses, so that this block stays one block (docs/FAKES.md)
                for (s32 i = 0; i < 2; i++) {
                    __attribute__((annotate(""))) char unused;
                }
                targetPos->_v = rayEnd._v;
            }
            return;
        }
        if (found) {
            if (hasGround) {
                bestPos.set_y(bestPos.get_y() + ground->delta.get_y());
            }
            targetPos->_v = bestPos._v;
            upNormal->_v = bestNormal._v;
            return;
        }
    }

    if (self->m_HasPosY) {
        targetPos->set_y(self->m_PosY);
        self->m_Points.clear();
    } else if (self->m_HasFixPos) {
        targetPos->_v = self->m_FixPos._v;
        self->m_Points.clear();
    } else {
        targetPos->set_y(modelPos.get_z() > 10.0f ? -5.0f : 0.0f);
    }
}

// Moves the tail's joints from where they were towards `targets`, writes them to the locators and keeps them for the
// next frame (inlined in update at the link; provisional name).
void PlaceLocators(Tail* tail, std::vector<gfx::lct::Locator*>::iterator locators,
                   std::vector<gfx::lct::Locator*>::iterator locatorsEnd,
                   std::vector<nn::util::MatrixRowMajor4x3fType> targets,
                   const nn::util::Quaternion& targetQuat) {
    TailImpl* self = reinterpret_cast<TailImpl*>(tail);
    size_t count = locatorsEnd - locators;
    size_t lastIdx = count - 1;

    if (self->m_Points.empty()) {
        for (size_t k = 0; k < count; k++) {
            self->m_Points.emplace_back(targets[k]);
        }
    }

    for (size_t k = 0; k < count; k++) {
        const nn::util::MatrixRowMajor4x3fType& target = targets[k];
        const float32x4_t* in = target._m.val;
        const float32x4_t prevRow = self->m_Points[k]._m.val[3];
        FAKE_USE_VOLATILE(in);  // FAKE: the address is formed before the last-row test (docs/FAKES.md)
        nn::util::Float3 rows[4];
        // Every joint starts from its target's rows; the last one is turned as well.
        const float32x4_t row0 = in[0];
        const float32x4_t row1 = in[1];
        const float32x4_t row2 = in[2];
        const float32x4_t row3 = in[3];
        nn::util::VectorStore(&rows[0], nn::util::Vector3fType{row0});
        nn::util::VectorStore(&rows[1], nn::util::Vector3fType{row1});
        nn::util::VectorStore(&rows[2], nn::util::Vector3fType{row2});
        nn::util::VectorStore(&rows[3], nn::util::Vector3fType{row3});
        if (k == lastIdx) {
            self->m_Quat = math::Quat::Lerp(self->m_Quat, targetQuat, 0.5f);
            math::Mtx43 turn;
            turn.SetRotate(self->m_Quat);
            // The rows are read again after m_Quat is stored: the x row through `in`, the others through targets[k]
            // (FAKE, docs/FAKES.md), whose address main forms before the loop.
            const float32x4_t* own = targets[k]._m.val;
            const float32x4_t pos = own[3];
            float32x4x4_t out = nn::util::neon::MatrixMultiply4x3(float32x4x4_t{in[0], own[1], own[2], pos}, turn._m);
            nn::util::VectorStore(&rows[0], nn::util::Vector3fType{out.val[0]});
            nn::util::VectorStore(&rows[1], nn::util::Vector3fType{out.val[1]});
            nn::util::VectorStore(&rows[2], nn::util::Vector3fType{out.val[2]});
            nn::util::VectorStore(&rows[3], nn::util::Vector3fType{pos});
        }
        nn::util::Float3 prevPos;
        nn::util::VectorStore(&prevPos, nn::util::Vector3fType{prevRow});
        f32 camAngle = self->m_Chr->m_ModelLoads.m_Model->getCamAngle();
        math::Mtx43 camRot(RotateXyz(math::Vec3(0.0f, -nn::util::DegreeToRadian(camAngle), 0.0f)._v));
        math::Vec3 dirZ = camRot.Transform(math::Vec3(nn::util::Vector3f::ConstantUnitZ));
        nn::util::Float3 dir;
        nn::util::VectorStore(&dir, nn::util::Vector3fType{dirZ._v});
        f32 ax = std::fabs(dir.x);
        f32 ay = std::fabs(dir.y);
        f32 az = std::fabs(dir.z);

        f32 step = static_cast<f32>(k + 1);
        rows[3].x = (rows[3].x - prevPos.x) * (ax + std::pow(0.82f, step) * (1.0f - ax)) + prevPos.x;
        rows[3].y = (rows[3].y - prevPos.y) * (ay + (1.0f - ay)) + prevPos.y;
        rows[3].z = (rows[3].z - prevPos.z) * (az + std::pow(0.82f, step) * (1.0f - az)) + prevPos.z;

        nn::util::MatrixRowMajor4x3fType world;
        world._m.val[0] = LoadRow(rows[0]);
        world._m.val[1] = LoadRow(rows[1]);
        world._m.val[2] = LoadRow(rows[2]);
        world._m.val[3] = LoadRow(rows[3]);
        SetWorldMatrix(locators[k], world);
        gfx::lct::Locator* locator = locators[k];
        locator->m_SetsWorldMatrix = true;
        locator->m_SetsTranslation = false;
        locator->m_AddsTranslation = false;
        locators[k]->m_IsEnabled = true;
    }

    self->m_Points.clear();
    for (size_t k = 0; k < count; k++) {
        self->m_Points.emplace_back(locators[k]->m_WorldMatrix);
    }

    self->m_IsFront = self->m_Chr->m_Direction.isFrontFace();
}

// 0x7100943984
void Tail::update() {
    TailImpl* self = reinterpret_cast<TailImpl*>(this);

    if (!self->m_CheckedMobjOrItem) {
        if (DynamicCast<fld::mobj::Mobj>(self->m_Chr) != nullptr ||
            DynamicCast<fld::item::Item>(self->m_Chr) != nullptr) {
            self->m_IsMobjOrItem = true;
        }
        self->m_CheckedMobjOrItem = true;
    }
    if (self->m_IsMobjOrItem) {
        return;
    }

    bool modelChanged = false;
    if (base::Model* model = self->m_Chr->m_ModelLoads.m_Model.get()) {
        if (gfx::models::DefaultObj* obj = model->getCurrentObj()) {
            modelChanged = self->m_ModelName.compare(obj->m_G3dFile->GetName()) != 0;
            self->m_ModelName.assign(obj->m_G3dFile->GetName());
        }
    }

    if (!HasTailModel(self->m_Chr)) {
        self->m_Frame = 0;
        return;
    }

    std::vector<gfx::lct::Locator*> locators;
    {
        char lctName[0x100];
        self->m_Frame++;
        gfx::models::DefaultObj* lctObj = self->m_Chr->m_ModelLoads.m_Model->getCurrentObj();
        bool added = false;
        for (s32 i = 1;; i++) {
            std::snprintf(lctName, sizeof(lctName), "Lct_Body%d_Jnt", i);
            gfx::lct::Manager* manager = lctObj->m_Locators;
            s32 boneIdx = gfx::lct::FindBoneIndex(manager->m_Skeleton, lctName);
            if (boneIdx < 0) {
                if (added) {
                    return;
                }
                break;
            }
            gfx::lct::Locator* locator = manager->findLocator(boneIdx);
            if (locator == nullptr) {
                locator = lctObj->m_Locators->add(boneIdx);
                added = true;
            }
            locators.emplace_back(locator);
        }
    }

    Chr* chr = self->m_Chr;
    GroundInfoEx* ground = reinterpret_cast<GroundInfoEx*>(chr->m_GroundInfo);
    bool hasGround = ground != nullptr && ground->isResolved;

    base::Srt& srt = self->m_Chr->m_ModelLoads.m_Model->getSrt();
    math::Vec3 modelPos(srt.m_Pos->m_Vec);

    math::Vec3 topPos(nn::util::Vector3f::ConstantZero._v);
    math::Vec3 botPos(topPos);
    if (g_Wld != nullptr && g_Wld->m_GfxObj != nullptr) {
        if (gfx::Camera* camera = g_Wld->m_GfxObj->getCamera3d()) {
            const nn::g3d::Plane* planes = reinterpret_cast<const nn::g3d::Plane*>(
                reinterpret_cast<const u8*>(&camera->m_RenderView) + 0x20);
            nn::g3d::Plane topPlane = planes[4];
            nn::g3d::Plane botPlane = planes[5];
            float32x4_t unitY = nn::util::Vector3f::ConstantUnitY._v;

            f32 denomTop = vget_lane_f32(nn::util::neon::VectorDot(topPlane.normal._v, unitY), 0);
            f32 numTop = -topPlane.distance -
                         vget_lane_f32(nn::util::neon::VectorDot(modelPos._v, topPlane.normal._v), 0);
            topPos._v = vaddq_f32(modelPos._v, vmulq_n_f32(unitY, numTop / denomTop));

            f32 denomBot = vget_lane_f32(nn::util::neon::VectorDot(botPlane.normal._v, vnegq_f32(unitY)), 0);
            f32 numBot = -botPlane.distance -
                         vget_lane_f32(nn::util::neon::VectorDot(modelPos._v, botPlane.normal._v), 0);
            botPos._v = vsubq_f32(modelPos._v, vmulq_n_f32(unitY, numBot / denomBot));
        }
    }

    math::Vec3 upNormal(nn::util::Vector3f::ConstantUnitY._v);
    math::Vec3 targetPos = modelPos;
    CalcGround(self, modelPos, botPos, ground, hasGround, &targetPos, &upNormal);

    for (size_t k = 0; k < locators.size(); k++) {
        locators[k]->m_IsEnabled = false;
        SetWorldMatrix(locators[k], nn::util::MatrixRowMajor4x3f::ConstantIdentity);
    }

    bool stopTail = false;
    if (!self->m_Enabled) {
        stopTail = true;
    } else if (!fld::g_Manager->isBattle()) {
        Ride* ride = self->m_Chr->m_Ride;
        if (ride != nullptr && ride->chr.get() != nullptr) {
            stopTail = true;
        }
    }

    if (stopTail) {
        // FAKE: 4 empty barriers, the locators' begin is reloaded first after CalcGround (docs/FAKES.md).
        FAKE_BARRIER();
        FAKE_BARRIER();
        FAKE_BARRIER();
        FAKE_BARRIER();
        self->m_Points.clear();
        return;
    }

    if (modelChanged) {
        self->m_Points.clear();
    }

    if (base::Model* m = self->m_Chr->m_ModelLoads.m_Model.get()) {
        m->getSrt().update();
        for (base::ModelUnit* unit : m->m_Objs) {
            if (unit != nullptr) {
                unit->obj->setMatrix(m->getSrt().m_WorldMatrix);
            }
        }
        m->getCurrentObj()->calcLocators();
    }

    size_t count = locators.size();
    size_t lastIdx = count - 1;
    gfx::lct::Locator* firstLct = locators[0];
    math::Vec3 curBonePos(firstLct->m_Skeleton->GetWorldMtxArray()[firstLct->m_BoneIndex]._m.val[3]);

    if (targetPos.get_y() < topPos.get_y() && topPos.get_y() < curBonePos.get_y()) {
        curBonePos.set_y(topPos.get_y());
    }

    std::vector<nn::util::MatrixRowMajor4x3fType> targets;
    nn::util::Quaternion targetQuat;

    float32x4_t bone2 = locators[count - 2]->m_Skeleton->GetWorldMtxArray()[locators[count - 2]->m_BoneIndex]._m.val[3];
    float32x4_t boneLast = locators[lastIdx]->m_Skeleton->GetWorldMtxArray()[locators[lastIdx]->m_BoneIndex]._m.val[3];
    math::Vec3 basePos(targetPos._v + vsubq_f32(bone2, boneLast));
    // The third and fourth joints from the end stand between the foot of the tail and the first joint.
    math::Vec3 joint3 = basePos + (curBonePos - basePos) / 3.0f;
    math::Vec3 joint4 = basePos + (curBonePos - basePos) * 2.0f / 3.0f;

    f32 moveRate = self->m_Chr->m_MoveSpeed * 2.0f;
    f32 swayWeight = 1.0f - (moveRate < 0.0f ? 0.0f : moveRate > 1.0f ? 1.0f : moveRate);

    size_t k = 0;
    gfx::lct::Locator** locator = locators.data();
    for (; k < count; k++, locator++) {
        f32 rate = static_cast<f32>(k) / static_cast<f32>(lastIdx);
        const nn::util::MatrixRowMajor4x3fType& wm =
            (*locator)->m_Skeleton->GetWorldMtxArray()[(*locator)->m_BoneIndex];
        nn::util::MatrixRowMajor4x3fType m = wm;
        math::Vec3 pt(wm._m.val[3]);

        math::Vec3 sway(swayWeight * (std::sin(static_cast<f32>(self->m_Frame) * 0.1f) * 0.1f *
                                      std::sin(nn::util::FloatPi * rate)),
                        0.0f, 0.0f);
        if (g_Wld != nullptr && g_Wld->m_GfxObj != nullptr) {
            if (gfx::Camera* camera = g_Wld->m_GfxObj->getCamera3d()) {
                sway._v = camera->m_InvViewMtx.TransformNormal(sway)._v;
            }
        }

        if (k == lastIdx) {
            pt._v = targetPos._v;
            targetQuat = math::Quat(nn::util::neon::QuaternionMakeVectorRotation(
                math::Vec3(0.0f, 1.0f, 0.0f)._v, upNormal._v));
        }
        if (k == count - 2) {
            pt._v = basePos._v;
        }
        if (k == count - 3) {
            pt._v = joint3._v;
        }
        if (k == count - 4) {
            pt._v = joint4._v;
        }

        m._m.val[3] = vaddq_f32(sway._v, pt._v);
        targets.emplace_back(m);
    }

    PlaceLocators(this, locators.begin(), locators.end(), std::move(targets), targetQuat);
}

}  // namespace chr
}  // namespace wld
