// The style change (wld::fld::player::state::StyleChange), and the swing of the characters'
// "Lct_PrBase" bones (wld::chr::PrBase), which the link placed after it.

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
namespace fld {
namespace player {
namespace state {

namespace {

// The first animation of the player's model has reached its end (or there is none).
bool IsAnimeAtEnd(Player* player) {
    gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    if (anim == nullptr || anim->m_FrameCtrl == nullptr) {
        return true;
    }
    return anim->m_FrameCtrl->m_EndFrame == anim->m_FrameCtrl->m_Frame;
}

// Sets the player's motion when it has a motion source and the motion differs (Chr::changeMotion
// inlined).
inline __attribute__((always_inline)) void ChangeMotion(Player* player, const char* name) {
    if (player->m_ModelLoads.m_MotionSource == nullptr) {
        return;
    }
    if (std::strcmp(player->m_ModelLoads.m_MotionName.c_str(), name) == 0) {
        return;
    }
    player->m_ModelLoads.m_MotionName.assign(name);
    player->m_ModelLoads.reload();
}

}  // namespace

StyleChange::StyleChange(const char* name, s32 id) : StyleChangeState(name, id) {}

// 0x71008df4ac
StyleChange::~StyleChange() {}

// 0x71008df6a0
void StyleChange::enter(Player* player) {
    ChangeMotion(player, m_StartStyle.c_str());
    player->changeAnime(m_Anime.c_str(), 0.0f, 0, false, false);
}

// 0x71008df748
void StyleChange::update(Player* player) {
    if (!IsAnimeAtEnd(player)) {
        return;
    }
    ChangeMotion(player, m_EndStyle.c_str());
    m_OnEnd();
    player->changeAnime("静止", 0.0f, 0, false, false);
    player->m_StateManager->change(static_cast<PlayerStateId>(getNextId()));
}

// 0x71008df8cc
void StyleChange::postCollision(Player* player) {}

// 0x71008df8d0
void StyleChange::exit(Player* player) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace chr {

// 0x71008df8ec
void PrBase::entry(Chr* chr) {
    gfx::models::DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj();
    if (model == nullptr) {
        return;
    }
    for (gfx::models::DefaultObj* known : m_Models) {
        if (known == model) {
            return;
        }
    }
    m_Models.push_back(model);

    // Every bone "Lct_PrBase<axis>_<target>_<more>..." of the skeleton becomes a Bone.
    const nn::g3d::ResModel* resModel = static_cast<const nn::g3d::ResModel*>(model->getResFile());
    const nn::g3d::ResSkeleton* resSkeleton = resModel->GetSkeleton();
    for (int i = 0; i < resSkeleton->GetBoneCount(); ++i) {
        const nn::g3d::ResBone* resBone = resSkeleton->GetBone(i);
        const char* name = resBone->GetName();
        std::string_view bone(name);
        if (bone.size() < 10 || bone.find("Lct_PrBase") != 0) {
            continue;
        }
        Bone entry;
        entry.model = model;
        entry.resBone = resBone;
        entry.axis = bone[10] == 'Z' ? 2 : (bone[10] == 'Y' ? 1 : 0);
        // The parts after the axis, split at '_'.
        size_t start = bone.find('_', 9);
        start = start == std::string_view::npos ? 0 : start + 1;
        while (start < bone.size()) {
            size_t end = bone.find('_', start);
            if (end == std::string_view::npos) {
                end = bone.size();
            }
            entry.names.emplace_back(bone.substr(start, end - start));
            start = end + 1;
        }
        gfx::lct::Manager* locators = model->m_Locators;
        gfx::lct::Locator* locator = locators->find(name);
        locator->m_IsEnabled = true;
        locator->update();
        entry.locator = locator;
        if (!entry.names.empty()) {
            entry.target = entry.names[0];
        }
        entry.targetLocator = nullptr;
        entry.baseMtx = math::Mtx43::Identity();
        entry.ownMtx = math::Mtx43::Identity();
        m_Bones.push_back(entry);
    }

    // Each bone's target: the bone whose second name is the target's name.
    for (Bone& bone : m_Bones) {
        for (Bone& other : m_Bones) {
            if (other.names.size() > 1 && other.names[1] == bone.target) {
                if (&other != &bone) {
                    bone.targetLocator = other.locator;
                }
                break;
            }
        }
    }
    // The transforms the targets start from.
    for (Bone& bone : m_Bones) {
        if (bone.targetLocator != nullptr) {
            bone.baseMtx = *reinterpret_cast<const math::Mtx43*>(
                &bone.targetLocator->m_Skeleton->GetWorldMtxArray()[bone.targetLocator->m_BoneIndex]);
            bone.ownMtx = *reinterpret_cast<const math::Mtx43*>(
                &bone.locator->m_Skeleton->GetWorldMtxArray()[bone.locator->m_BoneIndex]);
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
    f32 angle = nn::util::DegreeToRadian(deg);
    f32 wave1 = m_UseCos ? nn::util::CosEst(angle) : nn::util::SinEst(angle);
    f32 wave2 = m_UseCos ? nn::util::CosEst(angle) : nn::util::SinEst(angle);
    if (std::fabs(power) < 0.01f) {
        power = 0.0f;
    }
    f32 turnX = power * (m_PowerX * wave1);
    f32 turnZ = power * (m_PowerZ * wave2);
    for (Bone& bone : m_Bones) {
        if (bone.model != model || bone.targetLocator != nullptr) {
            continue;
        }
        s8 axis = m_OnlyX ? 2 : static_cast<s8>(bone.axis);
        gfx::SrtOrderVec3* rotate = bone.locator->m_Rotate;
        if (axis == 2) {
            rotate->setX(0.0f);
            rotate->setY(0.0f);
            rotate->setZ(turnZ);
        } else if (axis == 1) {
            rotate->setX(0.0f);
            rotate->setY(turnX);
            rotate->setZ(0.0f);
        }
    }
    for (Bone& bone : m_Bones) {
        if (bone.model == model) {
            bone.locator->update();
        }
    }
    for (Bone& bone : m_Bones) {
        if (bone.model == model && bone.targetLocator != nullptr) {
            bone.locator->update();
            bone.targetLocator->update();
            math::Mtx43 invBase = bone.baseMtx;
            invBase.Inverse();
            math::Mtx43 invRel = bone.ownMtx * invBase;
            invRel.Inverse();
            const math::Mtx43& targetMtx = reinterpret_cast<const math::Mtx43*>(
                bone.targetLocator->m_Skeleton->GetWorldMtxArray())[bone.targetLocator->m_BoneIndex];
            math::Mtx43 relTarget = targetMtx * invBase;
            math::Mtx43 finalMtx = invRel * relTarget;
            bone.locator->setWorldMatrix(finalMtx);
        }
    }
}

}  // namespace chr
}  // namespace wld
