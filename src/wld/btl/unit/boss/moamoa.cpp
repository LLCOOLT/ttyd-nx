// The battle unit data file boss/moamoa (the Smorg): fixed data for the battle data module, and the swarm of small
// moamoa the Smorg is made of.

#include <cmath>
#include <cstring>
#include <random>

#include "gfx/lct/locator.h"
#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/ext_obj.h"
#include "math/axis_rotation.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/os/os_Tick.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "sys/system.h"
#include "wld/base/model.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/boss/boss.h"
#include "wld/btl/unit/boss/moamoa.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/nannpc/constants.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT entry_boss_moamoa_tentacle_a = {"モアモアの触手Ａ", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                                math::Vec3(0.0f, -1000.0f, 0.0f)};

data::ENTRYUNIT entry_boss_moamoa_tentacle_b = {"モアモアの触手Ｂ", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                                math::Vec3(0.0f, -1000.0f, 0.0f)};

data::ENTRYUNIT entry_boss_moamoa_tentacle_c = {"モアモアの触手Ｃ", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                                math::Vec3(0.0f, -1000.0f, 0.0f)};

data::ENTRYUNIT entry_boss_moamoa_mouth = {"モアモアの口", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                           math::Vec3(0.0f, -1000.0f, 0.0f)};

std::random_device moamoa_random_device;
std::mt19937 moamoa_random_engine(moamoa_random_device());

ExtMoamoaWork* moamoa_work;

/** The models and motions of the moamoa types (after the GameCube release's group_tbl). */
static const char* const s_MoamoaGroups[][2] = {
    {"MOA", "N_WaitA1"},
    {"MOAB", "N_WaitA1"},
    {"c_kinodebu", "N_PanicA1"},
    {"c_puku_c", "N_SurpriseA1"},
    {"c_powan", "N_RunB1"},
    {"c_smoko", "N_WaitC1"},
    {"c_rose", "N_PanicA1"},
    {"c_papab", "N_RunB1"},
    {"c_mamab", "N_RunB1"},
    {"c_konari", "N_RunC1"},
    {"MOA", "N_WaitB1"},
};

/** The large crowd's entries of the swarm (the GameCube release's ext_moamoa_data). */
static fld::nannpc::Entry s_MoamoaEntries[] = {
    {"MOA", "N_WaitA1", 0.0f},
    {"MOA", "N_WaitA1", 2.0f},
    {"MOA", "N_WaitA1", 4.0f},
    {"MOA", "N_WaitA1", 6.0f},
    {"MOA", "N_WaitA1", 8.0f},
    {"MOA", "N_WaitA1", 10.0f},
    {"MOA", "N_WaitA1", 12.0f},
    {"MOA", "N_WaitA1", 14.0f},
    {"MOA", "N_WaitA1", 16.0f},
    {"MOA", "N_WaitA1", 18.0f},
    {"MOA", "N_WaitA1", 20.0f},
    {"MOA", "N_WaitA1", 22.0f},
    {"MOA", "N_WaitA1", 24.0f},
    {"MOA", "N_WaitA1", 26.0f},
    {"MOA", "N_WaitA1", 28.0f},
    {"MOA", "N_WaitA1", 30.0f},
    {"MOA", "N_WaitA1", 32.0f},
    {"MOA", "N_WaitA1", 34.0f},
    {"MOA", "N_WaitA1", 36.0f},
    {"MOA", "N_WaitA1", 38.0f},
    {"MOA", "N_DamageA1", 0.0f},
    {"MOA", "N_DamageA1", 2.0f},
    {"MOA", "N_DamageA1", 4.0f},
    {"MOA", "N_DamageA1", 6.0f},
    {"MOA", "N_DamageA1", 8.0f},
    {"MOA", "N_DamageA1", 10.0f},
    {"MOA", "N_WaitB1", 0.0f},
    {"MOA", "N_WaitB1", 2.0f},
    {"MOA", "N_WaitB1", 4.0f},
    {"MOA", "N_WaitB1", 6.0f},
    {"MOA", "N_WaitB1", 8.0f},
    {"MOA", "N_WaitB1", 10.0f},
    {"MOA", "N_WaitB1", 12.0f},
    {"MOA", "N_WaitB1", 14.0f},
    {"MOA", "N_WaitB1", 16.0f},
    {"MOA", "N_WaitB1", 18.0f},
    {"MOA", "N_WaitB1", 20.0f},
    {"MOA", "N_WaitB1", 22.0f},
    {"MOA", "N_WaitB1", 24.0f},
    {"MOA", "N_WaitB1", 26.0f},
    {"MOA", "N_WaitB1", 28.0f},
    {"MOA", "N_WaitB1", 30.0f},
    {"MOA", "N_WaitB1", 32.0f},
    {"MOA", "N_WaitB1", 34.0f},
    {"MOA", "N_WaitB1", 36.0f},
    {"MOA", "N_WaitB1", 38.0f},
    {"MOAB", "N_WaitA1", 0.0f},
    {"MOAB", "N_WaitA1", 2.0f},
    {"MOAB", "N_WaitA1", 4.0f},
    {"MOAB", "N_WaitA1", 6.0f},
    {"MOAB", "N_WaitA1", 8.0f},
    {"MOAB", "N_WaitA1", 10.0f},
    {"MOAB", "N_WaitA1", 12.0f},
    {"MOAB", "N_WaitA1", 14.0f},
    {"MOAB", "N_WaitA1", 16.0f},
    {"MOAB", "N_WaitA1", 18.0f},
    {"MOAB", "N_WaitA1", 20.0f},
    {"MOAB", "N_WaitA1", 22.0f},
    {"MOAB", "N_WaitA1", 24.0f},
    {"MOAB", "N_WaitA1", 26.0f},
    {"MOAB", "N_WaitA1", 28.0f},
    {"MOAB", "N_WaitA1", 30.0f},
    {"MOAB", "N_WaitA1", 32.0f},
    {"MOAB", "N_WaitA1", 34.0f},
    {"MOAB", "N_WaitA1", 36.0f},
    {"MOAB", "N_WaitA1", 38.0f},
    {"MOAB", "N_DamageA1", 0.0f},
    {"MOAB", "N_DamageA1", 2.0f},
    {"MOAB", "N_DamageA1", 4.0f},
    {"MOAB", "N_DamageA1", 6.0f},
    {"MOAB", "N_DamageA1", 8.0f},
    {"MOAB", "N_DamageA1", 10.0f},
    {"c_kinodebu", "N_PanicA1", 3.0f},
    {"c_kinodebu", "N_PanicA1", 11.0f},
    {"c_puku_c", "N_SurpriseA1", 1.0f},
    {"c_puku_c", "N_SurpriseA1", 6.0f},
    {"c_powan", "N_RunB1", 3.0f},
    {"c_powan", "N_RunB1", 6.0f},
    {"c_smoko", "N_WaitC1", 2.0f},
    {"c_smoko", "N_WaitC1", 6.0f},
    {"c_rose", "N_PanicA1", 4.0f},
    {"c_rose", "N_PanicA1", 8.0f},
    {"c_papab", "N_RunB1", 1.0f},
    {"c_papab", "N_RunB1", 5.0f},
    {"c_mamab", "N_RunB1", 1.0f},
    {"c_mamab", "N_RunB1", 5.0f},
    {"c_konari", "N_RunC1", 1.0f},
    {"c_konari", "N_RunC1", 5.0f},
    {nullptr, nullptr, 0.0f},
};

// The helpers below read a unit work that names a unit, -1 once that unit is gone. They differ in the width of the
// test and in what a value of an unknown type means, as the original's do.

/** Whether the unit work `work` names no unit any more. */
static inline bool IsGone(const UnitWork& work) {
    switch (work.m_Type) {
    case UNITWORK_POINTER:
        // FAKE: the pointer member, so that the compiler keeps this test apart from the string's below.
        return work.m_Value.pointer == reinterpret_cast<void*>(-1);
    case UNITWORK_STRING:
        return work.m_Value.i == -1;
    case UNITWORK_INT:
        return (s32)work.m_Value.i == -1;
    case UNITWORK_FLOAT:
        return (s32)work.m_Value.f == -1;
    default:
        return false;
    }
}

/** Whether the unit work `work` still names a limb; every value is read as 32 bits. */
static inline bool IsLimbThere(const UnitWork& work) {
    switch (work.m_Type) {
    case UNITWORK_POINTER:
        return (s32)work.m_Value.i != -1;
    case UNITWORK_STRING:
        return (s32)work.m_Value.i != -1;
    case UNITWORK_INT:
        return (s32)work.m_Value.i != -1;
    case UNITWORK_FLOAT:
        return (s32)work.m_Value.f != -1;
    default:
        return true;
    }
}

/** Whether the unit `elem` belongs to is still there. A value of an unknown type counts as gone, Same as there. */
static inline bool IsOwnerThere(const ExtMoamoa& elem) {
    const UnitWork& owner = *elem.owner;
    switch (owner.m_Type) {
    case UNITWORK_POINTER:
        return owner.m_Value.i != -1;
    case UNITWORK_STRING:
        return owner.m_Value.i != -1;
    case Same:
        return true;
    case UNITWORK_INT:
        return (s32)owner.m_Value.i != -1;
    case UNITWORK_FLOAT:
        return (s32)owner.m_Value.f != -1;
    default:
        return false;
    }
}

/** Whether the unit work `work` names a unit. A value of an unknown type counts as none, Same as one. */
static inline bool IsThere(const UnitWork& work) {
    switch (work.m_Type) {
    case UNITWORK_STRING:
        return work.m_Value.i != -1;
    case UNITWORK_INT:
        return (s32)work.m_Value.i != -1;
    case UNITWORK_FLOAT:
        return (s32)work.m_Value.f != -1;
    case UNITWORK_POINTER:
        return work.m_Value.i != -1;
    case Same:
        return true;
    default:
        return false;
    }
}

/** The unit the unit work `work` names, or null. */
static inline BTLUNIT* WorkUnit(const UnitWork& work) {
    return g_BattleWork->getUnit(work.getInt());
}

/**
 * Copies the handle fields of `model` into `slot` when `model` names a model (the vtable
 * pointer is not copied: the swarm's work is allocated raw).
 */
static inline void SetChainModel(ModelHandle& slot, const ModelHandle& model) {
    if (model.get() != nullptr) {
        static_cast<util::HandleBase&>(slot) = model;
    }
}

/**
 * Hides the model of `parts` by moving all its bones' world positions to y -1000, after its
 * locators are made.
 */
static inline void HidePartModel(UNITPARTS* parts) {
    parts->createLocator();
    Model* model = parts->m_Model.get();
    if (model == nullptr) {
        return;
    }
    s32 boneNum = model->m_BoneNum;
    math::Vec3* pos = *model->m_BoneWorldPos;
    for (s32 i = 0; i < boneNum; i++, pos++) {
        *pos = math::Vec3(0.0f, -1000.0f, 0.0f);
    }
}

/** The index of the limbs' root bone in the skeleton of `model`. */
static inline s32 FindRootBone(Model* model) {
    const nn::g3d::SkeletonObj* skeleton =
        static_cast<nn::g3d::ModelObj*>(model->m_ModelLoads.m_Model->getObj()->getG3dModel())->GetSkeleton();
    return gfx::lct::FindBoneIndex(skeleton, g_MoamoaRootBone);
}

/** A random number from `min` to `min` + `range` of the boss's engine. */
static inline f32 MoamoaRandf(f32 min, f32 range) {
    std::uniform_int_distribution<s32> dist(0, 0x7fff);
    return (dist(moamoa_random_engine) / 32767.0f) * range + min;
}

/**
 * Makes the driven moamoa circle their centre (the GameCube release's moamoa_guruguru): the centre of the ones
 * on screen, each one's start and its axis, turned 22.4375 degrees from the one before about z.
 */
void MoamoaGuruguru() {
    ExtMoamoaWork* work = moamoa_work;
    work->center = math::Vec3(0.0f, 0.0f, 0.0f);
    if (work->count <= 0) {
        return;
    }
    f32 count = 0.0f;
    ExtMoamoa* elem = work->elems;
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
    for (s32 i = 0; i < moamoa_work->count; i++, pose++, elem++) {
        if (!IsOwnerThere(*elem)) {
            continue;
        }
        f32 scale = btl::ui::g_DispScale;
        math::Vec3 pos(pose->pos.get_x() / scale, pose->pos.get_y() / scale, pose->pos.get_z() / scale);
        if (pos.get_y() >= 0.0f) {
            count += 1.0f;
            elem->flags |= EXT_MOAMOA_FLAG_DRIVEN;
            moamoa_work->center = moamoa_work->center + pos;
        }
    }
    work = moamoa_work;
    if (count == 0.0f) {
        return;
    }
    work->angle = 0.0f;
    work->radius = 2.0f;
    work->center = work->center * (1.0f / count);
    pose = fld::nannpc::GetMassWork().table.get();
    elem = work->elems;
    f32 angle = 0.0f;
    for (s32 i = 0; i < work->count; i++, pose++, elem++) {
        if (!(elem->flags & EXT_MOAMOA_FLAG_DRIVEN)) {
            continue;
        }
        f32 x = pose->pos.get_x();
        f32 scale = btl::ui::g_DispScale;
        elem->vel.set_x(x / scale);
        elem->vel.set_y(pose->pos.get_y() / scale);
        elem->vel.set_z(pose->pos.get_z() / scale);
        elem->pos2 = math::Vec3(0.0f, 1.0f, 0.0f);
        math::Mtx43 rot;
        rot.SetRotateAxis('Z', angle);
        angle += 22.4375f;
        if (angle >= 360.0f) {
            angle -= 360.0f;
        }
        elem->pos2 = rot.Transform(elem->pos2);
        work = moamoa_work;
    }
}

/** The number of the first `count` moamoa still at or above y -200. */
static u32 CountAbove(s32 count) {
    u32 above = 0;
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
    for (s32 i = 0; i < count; i++, pose++) {
        if (pose->pos.get_y() >= -200.0f) {
            above++;
        }
    }
    return above;
}

/**
 * Scatters the swarm at the Smorg's death (the GameCube release's moamoa_bomb): every other frame up to ten
 * more moamoa on screen fly off outward and up, under gravity; 2 once at most 199 are left above -200 or after
 * 240 frames, else 0.
 */
s32 MoamoaBomb(bool isFirstCall) {
    ExtMoamoaWork* work = moamoa_work;
    work->center = math::Vec3(0.0f, 0.0f, 0.0f);
    if (isFirstCall) {
        ExtMoamoa* elem = work->elems;
        for (s32 i = 0; i < work->count; i++, elem++) {
            if (IsOwnerThere(*elem)) {
                elem->flags &= ~EXT_MOAMOA_FLAG_DRIVEN;
            }
        }
        work->bombTime = 240.0f;
    }
    if (!(sys::g_Counter & 1)) {
        ExtMoamoa* elem = moamoa_work->elems;
        fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
        s32 i = 0;
        s32 launched = 0;
        for (; i < moamoa_work->count; i++, pose++, elem++) {
            if (!(pose->pos.get_y() >= -20.0f) || (elem->flags & EXT_MOAMOA_FLAG_DRIVEN)) {
                continue;
            }
            elem->flags |= EXT_MOAMOA_FLAG_DRIVEN;
            elem->vel.set_x(MoamoaRandf(0.0f, 60.0f) - 30.0f);
            elem->vel.set_y(MoamoaRandf(0.0f, 35.0f));
            elem->vel.set_z(MoamoaRandf(0.0f, 30.0f) + 60.0f);
            elem->pos2.set_x(pose->pos.get_x() / btl::ui::g_DispScale);
            elem->pos2.set_y(pose->pos.get_y() / btl::ui::g_DispScale);
            elem->pos2.set_z(pose->pos.get_z() / btl::ui::g_DispScale);
            if (launched > 8) {
                break;
            }
            launched++;
        }
    }
    work = moamoa_work;
    bool left = false;
    if (work->count > 0) {
        fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
        ExtMoamoa* elem = work->elems;
        f32 scale = btl::ui::g_DispScale;
        s32 i = 0;
        do {
            if (!(elem->flags & EXT_MOAMOA_FLAG_DRIVEN)) {
                continue;
            }
            f32 step = pouch::g_PouchData->fieldTimeStep;
            while (step > 0.0f) {
                f32 dt = std::fmin(step, 1.0f);
                if (elem->pos2.get_y() >= -500.0f) {
                    elem->pos2 = math::Vec3(elem->pos2.get_x() + elem->vel.get_x(),
                                            elem->pos2.get_y() + elem->vel.get_y(),
                                            elem->pos2.get_z() + elem->vel.get_z());
                    elem->vel.set_y(elem->vel.get_y() - dt);
                }
                step -= dt;
            }
            pose->pos.set_x(scale * elem->pos2.get_x());
            pose->pos.set_y(scale * elem->pos2.get_y());
            pose->pos.set_z(scale * elem->pos2.get_z());
        } while (i++, pose++, elem++, i < work->count);
        left = CountAbove(work->count) > 199;
    }
    work->bombTime -= pouch::g_PouchData->fieldTimeStep;
    if (!left || work->bombTime <= 0.0f) {
        work->center = math::Vec3(0.0f, -1000.0f, 0.0f);
        return 2;
    }
    return 0;
}

/**
 * Attaches the swarm to the Smorg's three tentacles (the GameCube release's moamoa1_on): each tentacle unit's
 * model kept as the chains' model and hidden, the mouth's slot emptied, and each moamoa given its chain's
 * model and unit work (tentacles A, B and C for chains 0-5, 6-11 and 12-17; the mouth's unit work for 18-35 on
 * the body's model; the body's for the rest). The swarm's stage becomes
 * EXT_MOAMOA_STAGE_TENTACLES.
 */
void Moamoa1On() {
    ExtMoamoaWork* work = moamoa_work;
    work->stage = EXT_MOAMOA_STAGE_TENTACLES;
    BTLUNIT* body = WorkUnit(work->bodyWork);
    for (s32 i = EXT_MOAMOA_MODEL_TENTACLE_C; i <= EXT_MOAMOA_MODEL_TENTACLE_A; i++) {
        BTLUNIT* unit = nullptr;
        s32 unitId = 0;
        bool hasUnit = true;
        switch (i) {
        case EXT_MOAMOA_MODEL_TENTACLE_C:
            unitId = body->m_UnitWork[MOAMOA_WORK_TENTACLE_C].getInt();
            break;
        case EXT_MOAMOA_MODEL_TENTACLE_B:
            unitId = body->m_UnitWork[MOAMOA_WORK_TENTACLE_B].getInt();
            break;
        case EXT_MOAMOA_MODEL_TENTACLE_A:
            unitId = body->m_UnitWork[MOAMOA_WORK_TENTACLE_A].getInt();
            break;
        default:
            hasUnit = false;
            break;
        }
        if (hasUnit) {
            unit = g_BattleWork->getUnit(unitId);
        }
        UNITPARTS* parts = unit != nullptr ? unit->getParts(1) : nullptr;
        SetChainModel(moamoa_work->chainModels[i], parts->m_Model);
        HidePartModel(parts);
    }
    work = moamoa_work;
    work->chainModels[EXT_MOAMOA_MODEL_MOUTH].reset();
    ExtMoamoa* elem = work->elems;
    for (s32 i = 0; i < work->count; i++, elem++) {
        if (elem->chain < EXT_MOAMOA_CHAIN_END_TENTACLE_A) {
            static_cast<util::HandleBase&>(elem->model) = work->chainModels[EXT_MOAMOA_MODEL_TENTACLE_A];
            elem->owner = &body->m_UnitWork[MOAMOA_WORK_TENTACLE_A];
        } else if (elem->chain < EXT_MOAMOA_CHAIN_END_TENTACLE_B) {
            static_cast<util::HandleBase&>(elem->model) = work->chainModels[EXT_MOAMOA_MODEL_TENTACLE_B];
            elem->owner = &body->m_UnitWork[MOAMOA_WORK_TENTACLE_B];
        } else if (elem->chain < EXT_MOAMOA_CHAIN_END_TENTACLE_C) {
            static_cast<util::HandleBase&>(elem->model) = work->chainModels[EXT_MOAMOA_MODEL_TENTACLE_C];
            elem->owner = &body->m_UnitWork[MOAMOA_WORK_TENTACLE_C];
        } else {
            static_cast<util::HandleBase&>(elem->model) = work->chainModels[EXT_MOAMOA_MODEL_BODY];
            if (elem->chain < EXT_MOAMOA_CHAIN_END_MOUTH) {
                elem->owner = &body->m_UnitWork[MOAMOA_WORK_MOUTH];
            } else {
                elem->owner = &work->bodyWork;
            }
        }
    }
}

/**
 * Attaches the swarm's chains 18 to 35 to the Smorg's mouth (the GameCube release's moamoa2_on): the mouth
 * unit's (unit work 6) model kept as the mouth's slot and hidden, those chains given it and the mouth's unit
 * work, the others the body's model with the unit works of Moamoa1On. The swarm's stage becomes
 * EXT_MOAMOA_STAGE_MOUTH.
 */
void Moamoa2On() {
    ExtMoamoaWork* work = moamoa_work;
    work->stage = EXT_MOAMOA_STAGE_MOUTH;
    BTLUNIT* body = WorkUnit(work->bodyWork);
    BTLUNIT* mouth = WorkUnit(body->m_UnitWork[MOAMOA_WORK_MOUTH]);
    UNITPARTS* parts = mouth != nullptr ? mouth->getParts(1) : nullptr;
    SetChainModel(work->chainModels[EXT_MOAMOA_MODEL_MOUTH], parts->m_Model);
    HidePartModel(parts);
    work = moamoa_work;
    ExtMoamoa* elem = work->elems;
    for (s32 i = 0; i < work->count; i++, elem++) {
        if (elem->chain < EXT_MOAMOA_CHAIN_END_TENTACLE_A) {
            static_cast<util::HandleBase&>(elem->model) = work->chainModels[EXT_MOAMOA_MODEL_BODY];
            elem->owner = &body->m_UnitWork[MOAMOA_WORK_TENTACLE_A];
        } else if (elem->chain < EXT_MOAMOA_CHAIN_END_TENTACLE_B) {
            static_cast<util::HandleBase&>(elem->model) = work->chainModels[EXT_MOAMOA_MODEL_BODY];
            elem->owner = &body->m_UnitWork[MOAMOA_WORK_TENTACLE_B];
        } else if (elem->chain < EXT_MOAMOA_CHAIN_END_TENTACLE_C) {
            static_cast<util::HandleBase&>(elem->model) = work->chainModels[EXT_MOAMOA_MODEL_BODY];
            elem->owner = &body->m_UnitWork[MOAMOA_WORK_TENTACLE_C];
        } else if (elem->chain < EXT_MOAMOA_CHAIN_END_MOUTH) {
            static_cast<util::HandleBase&>(elem->model) = work->chainModels[EXT_MOAMOA_MODEL_MOUTH];
            elem->owner = &body->m_UnitWork[MOAMOA_WORK_MOUTH];
        } else {
            static_cast<util::HandleBase&>(elem->model) = work->chainModels[EXT_MOAMOA_MODEL_BODY];
            elem->owner = &work->bodyWork;
        }
    }
}

/**
 * Creates the swarm of 750 for the unit `unitId` (the GameCube release's moamoa_on): the work and the moamoa
 * with small random offsets, the body's chains and the animation groups, then the large crowd
 * (fld::nannpc::SetupWithCount with MoamoaExtInit and MoamoaExtMain) and the tentacles (Moamoa1On).
 */
void MoamoaOn(s32 unitId) {
    moamoa_random_engine.seed(31);
    ExtMoamoaWork* work = static_cast<ExtMoamoaWork*>(g_BattleAllocator.Allocate(sizeof(ExtMoamoaWork), 0x20));
    moamoa_work = work;
    work->flags = 0;
    work->count = 0;
    work->elems = nullptr;
    work->numGroups = 0;
    for (s32 i = 0; i < 32; i++) {
        ExtMoamoaGroup& group = work->groups[i];
        group.anim[0] = '\0';
        group.pose[0] = '\0';
        group.speed = 0.0f;
        group.start = 0;
        group.num = 0;
    }
    std::memset(work->chainNum, 0, sizeof(work->chainNum) + sizeof(work->chainJoints));
    work->chainModels[EXT_MOAMOA_MODEL_BODY].reset();
    work->bodyWork.m_Type = UNITWORK_INT;
    work->bodyWork.m_Value.i = 0;
    work->center = math::Vec3(0.0f, 0.0f, 0.0f);
    work->angle = 0.0f;
    work->radius = 0.0f;
    work->targetScale = 0.0f;
    work->scale = 0.0f;
    work->bombTime = 0.0f;
    work->stage = EXT_MOAMOA_STAGE_NONE;
    work->count = EXT_MOAMOA_NUM;

    ExtMoamoa* elems = static_cast<ExtMoamoa*>(g_BattleAllocator.Allocate(work->count * sizeof(ExtMoamoa), 0x20));
    work = moamoa_work;
    work->elems = elems;
    for (s32 i = 0; i < work->count; i++) {
        ExtMoamoa& elem = work->elems[i];
        elem.flags = 0;
        elem.flags2 = 0;
        elem.pos = math::Vec3(0.0f, 0.0f, 0.0f);
        elem.group = 0;
        elem.shownGroup = -1;
        elem.time = 0;
        elem.chain = 0;
        elem.order = 0;
        elem.ratio = 0.0f;
        elem.model.reset();
        elem.type = EXT_MOAMOA_TYPE_MOA;
        elem.owner = nullptr;
        elem.vel = math::Vec3(0.0f, 0.0f, 0.0f);
        elem.pos2 = math::Vec3(0.0f, 0.0f, 0.0f);
        elem.blinkStarted = false;
        elem.blinkFlip = false;
        elem.blinkTime = 0.0f;
    }

    // Each moamoa's offset from its place on its chain: none for a passenger, small at the tentacles' tips.
    // BUG: the types and chains are only set below, so every moamoa takes the large offset.
    ExtMoamoa* elem = work->elems;
    for (s32 i = 0; i < work->count; i++, elem++, work = moamoa_work) {
        elem->flags = 0;
        if ((u32)(elem->type - EXT_MOAMOA_TYPE_KINODEBU) < EXT_MOAMOA_TYPE_KONARI + 1 - EXT_MOAMOA_TYPE_KINODEBU) {
            elem->pos = math::Vec3(0.0f, 0.0f, 0.0f);
            continue;
        }
        u16 pair = elem->chain & ~1;
        if (pair == 4) {
            f32 x = MoamoaRandf(-2.5f, 5.0f);
            f32 y = MoamoaRandf(-2.5f, 5.0f);
            f32 z = MoamoaRandf(0.0f, 5.0f);
            elem->pos = math::Vec3(x, y, z);
        } else if (pair == 10) {
            f32 x = MoamoaRandf(-2.5f, 5.0f);
            f32 y = MoamoaRandf(-2.5f, 5.0f);
            f32 z = MoamoaRandf(0.0f, 5.0f);
            elem->pos = math::Vec3(x, y, z);
        } else if (pair == 16) {
            f32 x = MoamoaRandf(-2.5f, 5.0f);
            f32 y = MoamoaRandf(-2.5f, 5.0f);
            f32 z = MoamoaRandf(0.0f, 5.0f);
            elem->pos = math::Vec3(x, y, z);
        } else {
            f32 x = MoamoaRandf(-10.0f, 20.0f);
            f32 y = MoamoaRandf(-10.0f, 20.0f);
            f32 z = MoamoaRandf(-10.0f, 20.0f);
            elem->pos = math::Vec3(x, y, z);
        }
    }

    // The body's model, hidden, and the joints of each chain on it.
    work->bodyWork.m_Type = UNITWORK_INT;
    work->bodyWork.m_Value.i = unitId;
    BTLUNIT* body = WorkUnit(moamoa_work->bodyWork);
    UNITPARTS* parts = body != nullptr ? body->getParts(1) : nullptr;
    SetChainModel(moamoa_work->chainModels[EXT_MOAMOA_MODEL_BODY], parts->m_Model);
    HidePartModel(parts);
    work = moamoa_work;
    if (work->chainModels[EXT_MOAMOA_MODEL_BODY].m_Index != util::HANDLE_INDEX_NONE) {
        for (s32 i = 0; i < EXT_MOAMOA_CHAIN_NUM; i++) {
            Model* model = work->chainModels[EXT_MOAMOA_MODEL_BODY].get();
            if (model == nullptr) {
                continue;
            }
            nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(model->m_ModelLoads.m_Model->getObj()->getG3dModel());
            moamoa_work->chainJoints[i * 2] = gfx::lct::FindBoneIndex(g3d->GetSkeleton(), g_MoamoaChainBones[i][0]);
            s16 to = gfx::lct::FindBoneIndex(g3d->GetSkeleton(), g_MoamoaChainBones[i][1]);
            work = moamoa_work;
            work->chainJoints[i * 2 + 1] = to;
        }
    }

    // The moamoa are dealt round the chains in turn.
    elem = work->elems;
    for (s32 i = 0; i < work->count; elem++) {
        s32 chain = (u32)i++ % EXT_MOAMOA_CHAIN_NUM;
        elem->chain = chain;
        elem->order = work->chainNum[chain]++;
    }
    Moamoa1On();

    work = moamoa_work;
    elem = work->elems;
    for (s32 i = 0; i < work->count; i++, elem++) {
        elem->ratio = (f32)elem->order / (f32)work->chainNum[elem->chain];
    }
    elem = work->elems;
    for (s32 i = 0; i < work->count; i++, elem++) {
        // The chains whose moamoa take the MOAB look.
        switch (static_cast<u16>(elem->chain)) {
        case 0:
        case 1:
        case 6:
        case 7:
        case 12:
        case 13:
        case 18:
        case 19:
        case 42:
        case 48:
        case 54:
        case 60:
            elem->type = EXT_MOAMOA_TYPE_MOAB;
            elem->blinkStarted = true;
            elem->blinkFlip = false;
            break;
        }
        // The chains whose first moamoa is a passenger.
        if (elem->order == 0) {
            switch (static_cast<u16>(elem->chain)) {
            case 4:
                elem->type = EXT_MOAMOA_TYPE_KINODEBU;
                break;
            case 5:
                elem->type = EXT_MOAMOA_TYPE_PUKU;
                break;
            case 9:
                elem->type = EXT_MOAMOA_TYPE_POWAN;
                break;
            case 10:
                elem->type = EXT_MOAMOA_TYPE_SMOKO;
                break;
            case 11:
                elem->type = EXT_MOAMOA_TYPE_ROSE;
                break;
            case 15:
                elem->type = EXT_MOAMOA_TYPE_PAPAB;
                break;
            case 16:
                elem->type = EXT_MOAMOA_TYPE_MAMAB;
                break;
            case 17:
                elem->type = EXT_MOAMOA_TYPE_KONARI;
                break;
            }
        }
    }

    // The animation groups: one per run of entries with the same character and motion. BUG: the type tested
    // is that of the moamoa one past the last (the loop's pointer above).
    char anim[0x20];
    char pose[0x20];
    const fld::nannpc::Entry* entry = s_MoamoaEntries;
    const char* chr = entry->chr;
    anim[0] = '\0';
    pose[0] = '\0';
    work->numGroups = -1;
    s32 start;
    s32 i = 1;
    do {
        if (std::strcmp(chr, anim) != 0) {
            std::strcpy(anim, chr);
            pose[0] = '\0';
        }
        if (std::strcmp(entry->anime, pose) != 0) {
            start = i - 1;
            std::strcpy(pose, entry->anime);
            work->numGroups++;
        }
        std::strcpy(work->groups[work->numGroups].anim, anim);
        std::strcpy(work->groups[work->numGroups].pose, pose);
        work->groups[work->numGroups].start = start;
        work->groups[work->numGroups].num = i - start;
        work->groups[work->numGroups].speed = (elem->type < EXT_MOAMOA_TYPE_KINODEBU ||
                                               elem->type == EXT_MOAMOA_TYPE_MOA_WAIT_B)
                                                  ? entry->frame
                                                  : 12.0f;
        i++;
        entry++;
        chr = entry->chr;
    } while (chr != nullptr);
    work->numGroups++;
    fld::nannpc::SetupWithCount(EXT_MOAMOA_NUM, s_MoamoaEntries, MoamoaExtInit, MoamoaExtMain, nullptr);

    // The crowd's models that have no pera shadow yet cast one of the field kind on channel 1
    // (chr::EnablePeraShadow's set-up, with the darkness fade on).
    fld::nannpc::MassWork& mass = fld::nannpc::GetMassWork();
    auto it = mass.models.begin();
    auto end = mass.models.end();
    for (; it != end; ++it) {
        gfx::models::ExtObj* obj = it->second;
        if (obj == nullptr || gfx::FindComponent<gfx::PeraShadowComponent>(obj) != nullptr) {
            continue;
        }
        gfx::PeraShadowComponent* component = new gfx::PeraShadowComponent;
        obj->m_Components.emplace(gfx::PeraShadowComponent::KIND, component);
        component->m_Model = obj;
        component->m_CastShadow = true;
        component->m_Kind = gfx::PeraShadowComponent::CASTER_SCRIPT;
        component->m_FitsCircle = false;
        component->m_Channel = 1;
        component->m_CastsAfterReflection = false;
        component->m_UsesDarknessFade = true;
    }
}

/**
 * The swarm's set-up hook (the GameCube release's ext_moamoa_init): the scale 1, and each pose shown with the
 * identity matrix and its moamoa's animation group (the GameCube release's moamoa_pose).
 */
void MoamoaExtInit() {
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
    ExtMoamoaWork* work = moamoa_work;
    ExtMoamoa* elem = work->elems;
    work->targetScale = 1.0f;
    work->scale = 1.0f;
    for (s32 i = 0; i < moamoa_work->count; i++, pose++, elem++) {
        pose->flags |= fld::nannpc::EXTPOSE_FLAG_DispOn | fld::nannpc::EXTPOSE_FLAG_ShadowOff;
        pose->mtx = math::Mtx43::Identity();
        const char* anim = s_MoamoaGroups[elem->type][0];
        const char* motion = s_MoamoaGroups[elem->type][1];
        ExtMoamoaGroup* group = moamoa_work->groups;
        for (s32 j = 0; j < moamoa_work->numGroups; j++, group++) {
            if (std::strcmp(group->anim, anim) == 0 && std::strcmp(group->pose, motion) == 0) {
                if (elem->group != j) {
                    elem->group = j;
                    elem->time = pouch::g_PouchData->fieldTime;
                }
                break;
            }
        }
    }
}

/** The point half way from `from` to `to`, component by component. */
static inline math::Vec3 HalfWay(const math::Vec3& from, const math::Vec3& to) {
    math::Vec3 d = to - from;
    return math::Vec3(from.get_x() + 0.5f * d.get_x(), from.get_y() + 0.5f * d.get_y(), from.get_z() + 0.5f * d.get_z());
}

/**
 * The swarm's frame hook (the GameCube release's ext_moamoa_main): the body's scale eased, each pose's texture
 * stepped through its group, then each moamoa placed between two points of its chain (hidden once its unit is
 * gone), or the driven ones circling the centre once the body is gone.
 */
void MoamoaExtMain() {
    BattleWork* battle = g_BattleWork;
    ExtMoamoaWork* work = moamoa_work;

    // How the MOAB-looking moamoa blink: every `blink`-th one shows MOAB while the body has
    // limbs (2 for a single one), all of them in turn once it has none (0).
    u32 blink = 0;
    BTLUNIT* body = battle->getUnit(work->bodyWork.getInt());
    if (body != nullptr && (u32)(work->stage - EXT_MOAMOA_STAGE_TENTACLES) < 2) {
        u32 alive = (u32)IsLimbThere(body->m_UnitWork[MOAMOA_WORK_TENTACLE_A]) +
                    (u32)IsLimbThere(body->m_UnitWork[MOAMOA_WORK_TENTACLE_C]);
        // FAKE: the same choice in both arms, so that the code tests the count before it adds the last limb.
        if (IsLimbThere(body->m_UnitWork[MOAMOA_WORK_TENTACLE_B])) {
            alive++;
            blink = alive == 1 ? 2 : alive;
        } else {
            blink = alive == 1 ? 2 : alive;
        }
    }

    pouch::PouchData* pouch = pouch::g_PouchData;
    f32 step = pouch->fieldTimeStep;
    if (step > 0.0f) {
        f32 scale = work->scale;
        f32 target = work->targetScale;
        do {
            f32 dt = std::fmin(step, 1.0f);
            scale += (target - scale) * 0.1f * dt;
            step -= dt;
        } while (step > 0.0f);
        work->scale = scale;
    }

    // Each pose's texture: its group's first, or for the two looks the entry the moamoa's index
    // falls on; the group's clock restarts once a run of it is over.
    if (work->count > 0) {
        fld::nannpc::MassNpc* npc = fld::nannpc::GetMassWork().table.get();
        ExtMoamoa* elem = work->elems;
        for (u32 i = 0; (s32)i < work->count; i++, npc++, elem++) {
            if ((u32)(work->stage - EXT_MOAMOA_STAGE_TENTACLES) < 2 && elem->type == EXT_MOAMOA_TYPE_MOAB) {
                if (blink == 0) {
                    f32 time;
                    if (elem->blinkStarted) {
                        time = elem->blinkTime;
                    } else {
                        time = 12.0f;
                        elem->blinkStarted = true;
                    }
                    time = std::max(time - 1.0f, 0.0f);
                    elem->blinkTime = time;
                    if ((((s32)time >> 1) & 1) == 0) {
                        elem->group = EXT_MOAMOA_GROUP_MOAB;
                    } else {
                        elem->group = EXT_MOAMOA_GROUP_MOA;
                    }
                } else if (i % blink == 0) {
                    elem->group = EXT_MOAMOA_GROUP_MOAB;
                    elem->blinkFlip = true;
                } else {
                    elem->group = EXT_MOAMOA_GROUP_MOA;
                    elem->blinkStarted = false;
                    elem->blinkFlip = false;
                }
            }
            if (elem->shownGroup != elem->group) {
                s32 g = elem->group;
                nn::os::Tick elapsed = {pouch->fieldTime - elem->time};
                u32 ms = (u32)nn::os::ConvertToTimeSpan(elapsed).GetMilliSeconds();
                f32 elapsedMs = (f32)ms;
                pouch = pouch::g_PouchData;
                // The frames shown so far; statusBlinkTime (60) serves as the frame rate.
                if (elapsedMs * (f32)pouch->statusBlinkTime / 1000.0f / work->groups[g].speed >= 1.0f) {
                    elem->time = pouch->fieldTime;
                }
                ExtMoamoaGroup& group = work->groups[g];
                if (elem->group == EXT_MOAMOA_GROUP_MOAB || elem->group == EXT_MOAMOA_GROUP_MOA) {
                    npc->texId = (s32)i % (group.num - group.start) + group.start;
                } else {
                    npc->texId = group.start;
                }
                elem->shownGroup = elem->group;
                work = moamoa_work;
            }
        }
    }

    if (IsThere(work->bodyWork)) {
        // The root bone of the body and of each limb, and each limb's offset from the body's.
        math::Vec3 roots[EXT_MOAMOA_MODEL_NUM] = {};
        math::Vec3 offsets[EXT_MOAMOA_MODEL_NUM] = {};
        body = WorkUnit(work->bodyWork);
        if (body == nullptr) {
            return;
        }
        if (Model* model = work->chainModels[EXT_MOAMOA_MODEL_BODY].get()) {
            math::Vec3* bones = *model->m_BoneWorldPos;
            roots[0] = bones[FindRootBone(model)];
        }
        offsets[0] = roots[0] - roots[0];
        for (s32 k = 0; k < 4; k++) {
            if (IsGone(body->m_UnitWork[MOAMOA_WORK_TENTACLE_C + k])) {
                continue;
            }
            if (Model* model = moamoa_work->chainModels[k + 1].get()) {
                math::Vec3* bones = *model->m_BoneWorldPos;
                roots[k + 1] = bones[FindRootBone(model)];
            }
            offsets[k + 1] = roots[0] - roots[k + 1];
        }

        work = moamoa_work;
        if (work->count <= 0) {
            return;
        }
        ExtMoamoa* elem = work->elems;
        fld::nannpc::MassNpc* npc = fld::nannpc::GetMassWork().table.get();
        for (s32 i = 0; i < work->count; i++, npc++, elem++) {
            if (IsGone(*elem->owner)) {
                npc->pos = math::Vec3(0.0f, -1000.0f, 0.0f);
                continue;
            }
            Model* model = elem->model.get();
            if (model == nullptr) {
                continue;
            }
            // Between the chain's two joints, hidden while either is.
            math::Vec3* bones = *model->m_BoneWorldPos;
            s32 chain = elem->chain;
            f32 r = elem->ratio;
            f32 q = 1.0f - r;
            math::Vec3 from = bones[work->chainJoints[chain * 2]];
            math::Vec3 to;
            bool hidden = from.get_y() == -1000.0f;
            if (!hidden) {
                to._v = bones[work->chainJoints[chain * 2 + 1]]._v;
                hidden = to.get_y() == -1000.0f;
            }
            math::Vec3 pos;
            if (hidden) {
                npc->flags &= ~fld::nannpc::EXTPOSE_FLAG_DispOn;
                pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            } else {
                from = from * r;
                to = to * q;
                pos = from + to;
                pos = pos + elem->pos * btl::ui::g_DispScale;
                npc->flags |= fld::nannpc::EXTPOSE_FLAG_DispOn;
                work = moamoa_work;
            }
            // A limb's moamoa follow the limb's offset.
            if (elem->owner != &work->bodyWork) {
                s32 k = -1;
                if (&body->m_UnitWork[MOAMOA_WORK_TENTACLE_C] == elem->owner) {
                    k = EXT_MOAMOA_MODEL_TENTACLE_C;
                } else if (&body->m_UnitWork[MOAMOA_WORK_TENTACLE_B] == elem->owner) {
                    k = EXT_MOAMOA_MODEL_TENTACLE_B;
                } else if (&body->m_UnitWork[MOAMOA_WORK_TENTACLE_A] == elem->owner) {
                    k = EXT_MOAMOA_MODEL_TENTACLE_A;
                } else if (&body->m_UnitWork[MOAMOA_WORK_MOUTH] == elem->owner) {
                    k = EXT_MOAMOA_MODEL_MOUTH;
                }
                if (k >= 0) {
                    pos = pos + offsets[k];
                }
            }
            // The centre's moamoa take the body's scale.
            if (elem->chain >= EXT_MOAMOA_CHAIN_NUM - 1) {
                npc->scale.set_x(moamoa_work->scale);
                npc->scale.set_y(moamoa_work->scale);
            }
            npc->pos = HalfWay(npc->pos, pos);
            // Each passenger's own place on its tip.
            switch (elem->type) {
            case EXT_MOAMOA_TYPE_KINODEBU:
                npc->pos.set_x(npc->pos.get_x() + 1.0f);
                break;
            case EXT_MOAMOA_TYPE_PUKU:
                npc->pos.set_x(npc->pos.get_x() + 0.15f);
                npc->pos.set_y(npc->pos.get_y() + -1.3f);
                npc->pos.set_z(npc->pos.get_z() + 0.1f);
                break;
            case EXT_MOAMOA_TYPE_POWAN:
                npc->rotZ = -60.0f;
                npc->pos.set_x(npc->pos.get_x() + 0.25f);
                npc->pos.set_z(npc->pos.get_z() + 0.0f);
                break;
            case EXT_MOAMOA_TYPE_SMOKO:
            case EXT_MOAMOA_TYPE_PAPAB:
                npc->pos.set_x(npc->pos.get_x() + 0.6f);
                break;
            case EXT_MOAMOA_TYPE_ROSE:
                npc->rotZ = 160.0f;
                npc->pos.set_x(npc->pos.get_x() + 0.5f);
                npc->pos.set_y(npc->pos.get_y() + 0.0f);
                npc->pos.set_z(npc->pos.get_z() + -0.5f);
                break;
            case EXT_MOAMOA_TYPE_MAMAB:
                npc->pos.set_x(npc->pos.get_x() + 0.8f);
                break;
            case EXT_MOAMOA_TYPE_KONARI:
                npc->pos.set_x(npc->pos.get_x() + 0.1f);
                npc->pos.set_y(npc->pos.get_y() + -0.5f);
                npc->pos.set_z(npc->pos.get_z() + 0.1f);
                break;
            default:
                break;
            }
            work = moamoa_work;
            if ((u32)(work->stage - EXT_MOAMOA_STAGE_TENTACLES) < 2 && elem->type == EXT_MOAMOA_TYPE_MOAB) {
                npc->pos.set_z(npc->pos.get_z() + (elem->blinkFlip ? -1.0f : 1.0f));
            }
            // Kept in front of the stage's back: squeezed past 9.85 and again past 10.5, and pulled
            // up towards 0 while below the floor.
            if (npc->pos.get_z() > 9.85f && npc->pos.get_z() <= 10.5f) {
                npc->pos.set_z((9.85f - npc->pos.get_z()) * -0.25f + 9.85f);
            }
            if (npc->pos.get_z() > 9.85f) {
                f32 z = (10.5f - npc->pos.get_z()) * -0.25f + 10.5f;
                npc->pos.set_z((f32)i * 0.0005f + z);
            }
            if (npc->pos.get_z() <= 9.85f && npc->pos.get_y() < 0.0f) {
                npc->pos.set_y((0.0f - npc->pos.get_y()) * -0.25f + 0.0f);
            }
        }
    } else {
        // The body is gone: the driven moamoa circle the centre, the circle shrinking to 0.8.
        f32 step2 = pouch->fieldTimeStep;
        if (step2 > 0.0f) {
            f32 angle = work->angle;
            f32 radius = work->radius;
            do {
                f32 dt = std::fmin(step2, 1.0f);
                angle += dt * 8.571428f;
                radius = std::max(radius + dt * -0.0044444446f, 0.8f);
                if (angle >= 360.0f) {
                    angle -= 360.0f;
                }
                step2 -= dt;
            } while (step2 > 0.0f);
            work->angle = angle;
            work->radius = radius;
        }
        if (work->count <= 0) {
            return;
        }
        ExtMoamoa* elem = work->elems;
        fld::nannpc::MassNpc* npc = fld::nannpc::GetMassWork().table.get();
        for (s32 i = 0; i < work->count; i++, npc++, elem++) {
            if (!(elem->flags & EXT_MOAMOA_FLAG_DRIVEN)) {
                continue;
            }
            math::Vec3 d = elem->vel - work->center * btl::ui::g_DispScale;
            math::Mtx43 rot;
            math::SetRotateAxisAngle(rot, elem->pos2, work->angle);
            work = moamoa_work;
            math::Vec3 rotated = rot.Transform(d) * work->radius;
            math::Vec3 target = work->center * btl::ui::g_DispScale + rotated;
            npc->pos = HalfWay(npc->pos, target);
        }
    }
}

/**
 * The body's scale after the parts the unit `unitId` lost (the GameCube release's moamoa_set_bodyScale): the
 * mouth counts 3 and each tentacle 1, the scale 0.333 a part from 1 at 3. Without the unit, the swarm is
 * released.
 */
s32 MoamoaSetBodyScale(s32 unitId) {
    BTLUNIT* unit = g_BattleWork->getUnit(unitId);
    if (unit == nullptr) {
        fld::nannpc::ReleaseWithCount();
        return 2;
    }
    s32 n = IsGone(unit->m_UnitWork[MOAMOA_WORK_MOUTH]) ? 3 : 0;
    if (IsGone(unit->m_UnitWork[MOAMOA_WORK_TENTACLE_A])) {
        n++;
    }
    if (IsGone(unit->m_UnitWork[MOAMOA_WORK_TENTACLE_B])) {
        n++;
    }
    if (IsGone(unit->m_UnitWork[MOAMOA_WORK_TENTACLE_C])) {
        n++;
    }
    moamoa_work->targetScale = (n - 3) * 0.333f + 1.0f;
    return 0;
}

/** The unit's events by index. */
data::BATTLEDATA moamoa_data_table[] = {
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_moamoa("ENEMY_MOAMOA_BASIC_PARAM", UNITATTR_NoSpin, "ENEMY_MOAMOA_REGIST_STATUS", 1,
                              "bossMoamoa_parts", "bossMoamoa_init_event", moamoa_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
