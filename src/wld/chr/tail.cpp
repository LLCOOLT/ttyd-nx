// wld::chr::Tail: the tail a character trails (Vivian's in a battle and on the field).

#include "wld/chr/chr.h"
#include "wld/chr/parts.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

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

// Mirrors inlined SDK MatrixSetRotateXyz (see Mtx43::SetRotate(const Vec3&) in src/math/matrix.cpp).
inline void SetRotateXyz(math::Mtx43& m, const math::Vec3& v) {
    float32x4_t s, c;
    nn::util::neon::VectorSinCosEst(&s, &c, v._v);
    f32 sx = vgetq_lane_f32(s, 0);
    f32 sy = vgetq_lane_f32(s, 1);
    f32 sz = vgetq_lane_f32(s, 2);
    f32 cx = vgetq_lane_f32(c, 0);
    f32 cy = vgetq_lane_f32(c, 1);
    f32 cz = vgetq_lane_f32(c, 2);
    m._m.val[0] = nn::util::neon::VectorSet(cy * cz, cy * sz, -sy);
    m._m.val[1] = nn::util::neon::VectorSet(sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy);
    m._m.val[2] = nn::util::neon::VectorSet(cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy);
}

}  // namespace

// The tail of `chr` (Chr's constructor, which takes it from this unit at the link; provisional name).
Tail* CreateTail(Chr* chr) {
    return reinterpret_cast<Tail*>(new TailImpl(chr));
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

    base::Model* model = self->m_Chr->m_ModelLoads.m_Model.get();
    if (model == nullptr || model->getCurrentObj() == nullptr) {
        self->m_Frame = 0;
        return;
    }
    const char* name = model->getCurrentObj()->m_G3dFile->GetName();
    if (name[0] == 'V') {
        if (std::strcmp(name, "VVA") != 0 && std::strcmp(name, "VVA_Back") != 0 &&
            std::strcmp(name, "VVA_E") != 0) {
            self->m_Frame = 0;
            return;
        }
    } else if (name[0] == 'M') {
        if (std::strcmp(name, "MJR") != 0 && std::strcmp(name, "MRR") != 0) {
            self->m_Frame = 0;
            return;
        }
    } else {
        self->m_Frame = 0;
        return;
    }

    self->m_Frame++;

    std::vector<gfx::lct::Locator*> locators;
    {
        gfx::models::DefaultObj* lctObj = self->m_Chr->m_ModelLoads.m_Model.get()->getCurrentObj();
        char lctName[0x100];
        s32 bodyIdx = 1;
        std::snprintf(lctName, sizeof(lctName), "Lct_Body%d_Jnt", bodyIdx);
        s32 boneIdx = gfx::lct::FindBoneIndex(lctObj->m_Locators->m_Skeleton, lctName);
        if (boneIdx >= 0) {
            bool added = false;
            do {
                gfx::lct::Locator* locator = lctObj->m_Locators->findLocator(boneIdx);
                if (locator == nullptr) {
                    locator = lctObj->m_Locators->add(boneIdx);
                    added = true;
                }
                locators.push_back(locator);
                bodyIdx++;
                std::snprintf(lctName, sizeof(lctName), "Lct_Body%d_Jnt", bodyIdx);
                boneIdx = gfx::lct::FindBoneIndex(lctObj->m_Locators->m_Skeleton, lctName);
            } while (boneIdx >= 0);
            if (added) {
                return;
            }
        }
    }

    Chr* chr = self->m_Chr;
    GroundInfoEx* ground = reinterpret_cast<GroundInfoEx*>(chr->m_GroundInfo);
    bool hasGround = ground != nullptr && ground->isResolved;

    base::Srt& srt = self->m_Chr->m_ModelLoads.m_Model.get()->getSrt();
    math::Vec3 modelPos(srt.m_Pos->m_Vec);

    math::Vec3 botPos(nn::util::Vector3f::ConstantZero._v);
    math::Vec3 topPos(botPos);
    if (g_Wld != nullptr && g_Wld->m_GfxObj != nullptr) {
        if (gfx::Camera* camera = g_Wld->m_GfxObj->getCamera3d()) {
            const nn::g3d::Plane* planes = reinterpret_cast<const nn::g3d::Plane*>(
                reinterpret_cast<const u8*>(&camera->m_RenderView) + 0x20);
            const nn::g3d::Plane& topPlane = planes[4];
            const nn::g3d::Plane& botPlane = planes[5];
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
    bool resolvedPos = false;
    if (!fld::g_Manager->m_InBattle) {
        f32 dist = math::Vec3(modelPos - botPos).Length() + 5.0f;
        math::Vec3 rayStart = modelPos + math::Vec3(0.0f, 0.5f, 0.0f);
        math::Vec3 rayEnd(rayStart._v - vmulq_n_f32(upNormal._v, dist));
        rayEnd._v = vsetq_lane_f32(0.0f, rayEnd._v, 3);

        if (!pouch::g_PouchData->gameoverNoCheck) {
            math::Vec3 lateral(chr->m_HitWidth * 0.5f * 0.5f, 0.0f, 0.0f);
            if (g_Wld != nullptr && g_Wld->m_GfxObj != nullptr) {
                if (gfx::Camera* camera = g_Wld->m_GfxObj->getCamera3d()) {
                    lateral = camera->m_InvViewMtx.TransformNormal(lateral);
                }
            }

            f32 bestDist = 3.4028235e+38f;
            bool found = false;
            math::Vec3 bestPos(0.0f, 0.0f, 0.0f);
            math::Vec3 bestNormal(0.0f, 0.0f, 0.0f);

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

            if (found && bestPos.get_y() <= rayStart.get_y()) {
                if (hasGround) {
                    bestPos.set_y(bestPos.get_y() + ground->delta.get_y());
                }
                targetPos = bestPos;
                upNormal = bestNormal;
                resolvedPos = true;
            }
        }

        if (!resolvedPos && !fld::g_Manager->m_InBattle && !pouch::g_PouchData->gameoverNoCheck) {
            if (DynamicCast<fld::player::Player>(self->m_Chr) != nullptr) {
                targetPos = rayEnd;
            }
            resolvedPos = true;
        }
    }

    if (!resolvedPos) {
        if (self->m_HasPosY) {
            targetPos.set_y(self->m_PosY);
            self->m_Points.clear();
        } else if (self->m_HasFixPos) {
            targetPos = self->m_FixPos;
            self->m_Points.clear();
        } else {
            targetPos.set_y(modelPos.get_z() > 10.0f ? -5.0f : 0.0f);
        }
    }

    for (size_t k = 0; k < locators.size(); k++) {
        locators[k]->m_IsEnabled = false;
        locators[k]->setWorldMatrix(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
    }

    bool stopTail = false;
    if (!self->m_Enabled) {
        stopTail = true;
    } else if (!fld::g_Manager->m_InBattle &&
               static_cast<s32>(fld::g_Manager->m_NpcManager->m_BattleEntries.size()) <= 0 &&
               !fld::g_Manager->m_BattleStarting && !pouch::g_PouchData->gameoverNoCheck) {
        Ride* ride = self->m_Chr->m_Ride;
        if (ride != nullptr && ride->chr.get() != nullptr) {
            stopTail = true;
        }
    }

    if (stopTail) {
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

    f32 moveRate = self->m_Chr->m_MoveSpeed + self->m_Chr->m_MoveSpeed;
    f32 swayWeight = 1.0f;
    if (moveRate >= 0.0f) {
        if (moveRate > 1.0f) {
            moveRate = 1.0f;
        }
        swayWeight = 1.0f - moveRate;
    }

    std::vector<nn::util::MatrixRowMajor4x3fType> targets;
    math::Quat targetQuat(1.0f, 1.0f, 1.0f, 1.0f);

    if (count != 0) {
        const auto& bone2 = locators[count - 2]->m_Skeleton->GetWorldMtxArray()[locators[count - 2]->m_BoneIndex];
        const auto& boneLast = locators[lastIdx]->m_Skeleton->GetWorldMtxArray()[locators[lastIdx]->m_BoneIndex];
        math::Vec3 basePos(targetPos._v + vsubq_f32(bone2._m.val[3], boneLast._m.val[3]));

        if (targetPos.get_y() < topPos.get_y() && topPos.get_y() < curBonePos.get_y()) {
            curBonePos.set_y(topPos.get_y());
        }
        math::Vec3 span = curBonePos - basePos;
        math::Vec3 third1 = span * (1.0f / 3.0f);
        math::Vec3 third2 = (span + span) * (1.0f / 3.0f);

        for (size_t k = 0; k < count; k++) {
            const nn::util::MatrixRowMajor4x3fType& wm =
                locators[k]->m_Skeleton->GetWorldMtxArray()[locators[k]->m_BoneIndex];
            nn::util::MatrixRowMajor4x3fType m = wm;

            f32 swayAmt = swayWeight * std::sin(static_cast<f32>(self->m_Frame) * 0.1f) * 0.1f *
                          std::sin(nn::util::FloatPi * (static_cast<f32>(k) / static_cast<f32>(lastIdx)));
            math::Vec3 sway(0.0f, 0.0f, 0.0f);
            if (g_Wld != nullptr && g_Wld->m_GfxObj != nullptr) {
                if (gfx::Camera* camera = g_Wld->m_GfxObj->getCamera3d()) {
                    sway = camera->m_InvViewMtx.TransformNormal(math::Vec3(swayAmt, 0.0f, 0.0f));
                }
            }

            math::Vec3 pt = math::Vec3(wm._m.val[3]);
            if (k == lastIdx) {
                targetQuat = math::Quat(nn::util::neon::QuaternionMakeVectorRotation(
                    nn::util::Vector3f::ConstantUnitY._v, upNormal._v));
            }
            if (k == count - 1) {
                pt = targetPos;
            }
            if (k == count - 2) {
                pt = basePos;
            }
            if (k == count - 3) {
                pt = basePos + third1;
            }
            if (k == count - 4) {
                pt = basePos + third2;
            }

            m._m.val[3] = vaddq_f32(sway._v, pt._v);
            targets.push_back(m);
        }

        if (self->m_Points.empty()) {
            for (const nn::util::MatrixRowMajor4x3fType& m : targets) {
                self->m_Points.push_back(m);
            }
        }
    }

    if (count != 0) {
        for (size_t k = 0; k < count; k++) {
            nn::util::MatrixRowMajor4x3fType out = targets[k];
            if (k == lastIdx) {
                self->m_Quat = math::Quat::Lerp(self->m_Quat, targetQuat, 0.5f);
                math::Mtx43 qMtx;
                qMtx.SetRotate(self->m_Quat);
                out._m = nn::util::neon::MatrixMultiply4x3(targets[k]._m, qMtx._m);
                out._m.val[3] = targets[k]._m.val[3];
            }

            base::Model* curModel = self->m_Chr->m_ModelLoads.m_Model.get();
            f32 camAngle = curModel->getCamAngle();

            math::Mtx43 camRot;
            SetRotateXyz(camRot, math::Vec3(0.0f, nn::util::DegreeToRadian(-camAngle), 0.0f));
            math::Vec3 dirZ = camRot.TransformNormal(math::Vec3(nn::util::Vector3f::ConstantUnitZ._v));

            f32 ax = std::fabs(dirZ.get_x());
            f32 ay = std::fabs(dirZ.get_y());
            f32 az = std::fabs(dirZ.get_z());

            math::Vec3 prevPos(self->m_Points[k]._m.val[3]);
            math::Vec3 nextPos(out._m.val[3]);
            math::Vec3 pos;
            f32 dampX = std::pow(0.82f, static_cast<f32>(k + 1));
            pos.set_x(prevPos.get_x() + (nextPos.get_x() - prevPos.get_x()) * (ax + dampX * (1.0f - ax)));
            pos.set_y(prevPos.get_y() + (nextPos.get_y() - prevPos.get_y()) * (ay + 1.0f * (1.0f - ay)));
            f32 dampZ = std::pow(0.82f, static_cast<f32>(k + 1));
            pos.set_z(prevPos.get_z() + (nextPos.get_z() - prevPos.get_z()) * (az + dampZ * (1.0f - az)));
            out._m.val[3] = pos._v;

            locators[k]->setWorldMatrix(out);
            locators[k]->m_SetsWorldMatrix = true;
            locators[k]->m_SetsTranslation = false;
            locators[k]->m_AddsTranslation = false;
            locators[k]->m_IsEnabled = true;
        }

        self->m_Points.clear();
        for (gfx::lct::Locator* lct : locators) {
            self->m_Points.push_back(lct->m_WorldMatrix);
        }
    } else {
        self->m_Points.clear();
    }

    self->m_IsFront = self->m_Chr->m_Direction.isFrontFace();
}

}  // namespace chr
}  // namespace wld
