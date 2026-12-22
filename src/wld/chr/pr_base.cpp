// wld::chr::PrBase::entry and calc: their own unit in main (0x71008df8ec-0x71008e1228, between the
// StyleChange state's unit, ended by its throw stub, and the throw stubs before HipAttack). Split from
// state/style_change.cpp.

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "math/interp.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/os/os_Tick.h"
#include "nn/util/util_MathEst.h"
#include "sys/time/manager.h"
#include "wld/chr/chr.h"
#include "wld/chr/pr_base.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"

namespace wld {
namespace chr {

static inline PrBase::Bone makeEmptyBone() {
    return {
        nullptr, nullptr, 0, {}, nullptr, {}, nullptr, math::Mtx43::Identity(), math::Mtx43::Identity(),
    };
}

// 0x71008e02dc
void PrBase::entry(Chr* chr) {
    gfx::models::DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj();
    if (model == nullptr) {
        return;
    }
    if (std::find(m_Models.begin(), m_Models.end(), model) != m_Models.end()) {
        return;
    }
    m_Models.push_back(model);

    int boneCount = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetSkeleton()->GetBoneCount();
    for (int i = 0; i < boneCount; ++i) {
        const nn::g3d::ResBone* resBone =
            static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetSkeleton()->GetBone(i);
        const char* name = resBone->GetName();
        std::string_view bone(name);
        if (bone.find("Lct_PrBase") != 0) {
            continue;
        }
        u8 axis = bone[10] == 'Z' ? 2 : (bone[10] == 'Y' ? 1 : 0);
        size_t start = bone.find("_", 9, 1);
        start = start == std::string_view::npos ? 0 : start + 1;
        std::vector<std::string> names;
        while (start < bone.size()) {
            size_t end = bone.find("_", start, 1);
            if (end == std::string_view::npos) {
                end = bone.size();
            }
            names.emplace_back(bone.substr(start, end - start));
            start = end + 1;
        }
        gfx::lct::Locator* locator = model->m_Locators->findLocator(name);
        if (locator == nullptr) {
            locator = model->m_Locators->find(name);
        }
        locator->m_IsEnabled = true;
        locator->update();

        Bone entry = makeEmptyBone();
        entry.model = model;
        entry.resBone = resBone;
        entry.axis = axis;
        entry.names = names;
        entry.locator = locator;
        entry.target = names[0];
        m_Bones.emplace_back(entry);
    }

    for (Bone& bone : m_Bones) {
        auto it = std::find_if(m_Bones.begin(), m_Bones.end(), [&](const Bone& other) {
            return other.names.size() > 1 && other.names[1] == bone.target;
        });
        if (it != m_Bones.end()) {
            bone.targetLocator = it->locator;
        }
    }
    for (Bone& bone : m_Bones) {
        if (bone.targetLocator != nullptr) {
            gfx::lct::Locator* targetLocator = bone.targetLocator;
            const nn::util::MatrixRowMajor4x3fType* targetArray = targetLocator->m_Skeleton->GetWorldMtxArray();
            gfx::lct::Locator* locator = bone.locator;
            math::Mtx43 baseMtx = *reinterpret_cast<const math::Mtx43*>(&targetArray[targetLocator->m_BoneIndex]);
            const nn::util::MatrixRowMajor4x3fType* ownArray = locator->m_Skeleton->GetWorldMtxArray();
            math::Mtx43 ownMtx = *reinterpret_cast<const math::Mtx43*>(&ownArray[locator->m_BoneIndex]);
            bone.baseMtx = baseMtx;
            bone.ownMtx = ownMtx;
        }
    }
}

// 0x71008e095c
void PrBase::calc(Chr* chr) {
    gfx::models::DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj();
    s64 delta = nn::os::ConvertToTimeSpan(sys::time::g_TimeManager->m_Timers[1].m_DeltaTicks).m_NanoSeconds / 1000;
    m_Time += static_cast<f32>(delta) / 16666.666f;
    f32 deg = m_Speed * m_Time;
    f32 power = intplGetValue(m_Curve, 1.0f, 0.0f, m_Time, m_Duration);
    m_Ended = m_Time > 10.0f;
    f32 powerX = m_PowerX;
    f32 powerZ = m_PowerZ;
    f32 angle = nn::util::DegreeToRadian(deg);
    f32 cos1 = nn::util::CosEst(angle);
    f32 cos2 = nn::util::CosEst(angle);
    f32 wave1 = m_UseCos ? cos1 : nn::util::SinEst(angle);
    f32 wave2 = m_UseCos ? cos2 : nn::util::SinEst(angle);
    if (std::fabs(power) < 0.01f) {
        power = 0.0f;
    }
    f32 scaledX = powerX * wave1;
    f32 scaledZ = powerZ * wave2;
    f32 turnZ = power * scaledZ;
    f32 turnX = power * scaledX;
    for (Bone& bone : m_Bones) {
        if (bone.model != model || bone.targetLocator != nullptr) {
            continue;
        }
        gfx::lct::Locator* locator = bone.locator;
        u8 boneAxis = bone.axis;
        s32 axis = m_OnlyX ? 2 : static_cast<s8>(boneAxis);
        switch (axis) {
        case 1: {
            gfx::SrtOrderVec3* rotate = locator->m_Rotate;
            rotate->setX(0.0f);
            rotate->setY(turnX);
            rotate->setZ(0.0f);
            break;
        }
        case 2: {
            gfx::SrtOrderVec3* rotate = locator->m_Rotate;
            rotate->setX(0.0f);
            rotate->setY(0.0f);
            rotate->setZ(turnZ);
            break;
        }
        }
    }
    for (Bone& bone : m_Bones) {
        if (bone.model == model) {
            bone.locator->update();
        }
    }
    for (Bone& bone : m_Bones) {
        if (bone.model != model) {
            continue;
        }
        gfx::lct::Locator* target = bone.targetLocator;
        if (target != nullptr) {
            gfx::lct::Locator* locator = bone.locator;
            locator->update();
            target->update();
            // The swing the target added since entry, carried over to this bone.
            math::Mtx43 invBase = bone.baseMtx;
            math::Mtx43 targetMtx = reinterpret_cast<const math::Mtx43*>(
                target->m_Skeleton->GetWorldMtxArray())[target->m_BoneIndex];
            invBase.Inverse();
            math::Mtx43 rel = bone.ownMtx * invBase;
            math::Mtx43 invRel = rel;
            invRel.Inverse();
            math::Mtx43 relTarget = targetMtx * invBase;
            math::Mtx43 moved = rel * relTarget;
            math::Mtx43 finalMtx = moved * invRel;
            // Inline Srt::setWorldMatrix's natural struct copy (Srt::setWorldMatrix uses a
            // word-copy fake for its out-of-line match).
            locator->m_IsDirty = true;
            locator->m_IsMatrixSet = true;
            locator->m_WorldMatrix = finalMtx;
            locator->m_IsIdentity = locator->isIdentity();
        }
    }
}

}  // namespace chr
}  // namespace wld
