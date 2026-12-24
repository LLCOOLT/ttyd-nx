// The state machine of a unit's model (wld::btl::unit::ModelStateManager), the members of wld::btl::unit::UNITPARTS
// that reach the part's model, and how a unit is shown each frame (BTLUNIT::disp): its poses, places, colours,
// motion blur and the item over it.

#include <string.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>

#include "collision/hit/hit_place.h"
#include "fake.h"
#include "fs/elf_file.h"
#include "gfx/lct/locator.h"
#include "gfx/model_translucent_renderer.h"
#include "gfx/models/default_obj.h"
#include "math/angle.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "wld/base/model.h"
#include "wld/btl/battle.h"
#include "wld/btl/disp/constants.h"
#include "wld/btl/event.h"
#include "wld/btl/item/item.h"
#include "wld/btl/item/manager.h"
#include "wld/btl/status_effect.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/unit/state.h"
#include "wld/chr/handle.h"
#include "wld/chr/pera_model.h"
#include "wld/manager.h"
#include "wld/res/res.h"

namespace wld {
namespace btl {
namespace unit {

ModelStateManager::ModelStateManager(Model* model)
    : StateManager(model, MODEL_STATE_NUM), m_Model(model) {
    m_States[MODEL_STATE_IDLE] = std::make_unique<state::Idle>("Idle", MODEL_STATE_IDLE);
    m_States[MODEL_STATE_INIT] = std::make_unique<state::Init>("Init", MODEL_STATE_INIT);
    m_States[MODEL_STATE_MAIN] = std::make_unique<state::Main>("Main", MODEL_STATE_MAIN);
    change(MODEL_STATE_IDLE);
}

ModelStateManager::~ModelStateManager() {}

/** The object `handle` names, or null. */
// FAKE: wld::Handle::get() with the handle's serial read into a local, as in the script functions of
// src/script/btl/unit_parts.cpp that reach a part's model.
template <class T>
static T* GetObject(const util::Handle<T>& handle) {
    if (handle.m_Index == util::HANDLE_INDEX_NONE) {
        return nullptr;
    }
    util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][handle.m_Index];
    if (slot.object == nullptr) {
        return nullptr;
    }
    u64 serial = handle.m_Serial;
    return slot.serial == serial ? static_cast<T*>(slot.object) : nullptr;
}

/**
 * The locator called `name` on the current render object of the part's model, created if there
 * is none yet; null without a model, a render object or such a bone.
 */
static gfx::lct::Locator* FindLocator(UNITPARTS* p, const char* name) {
    if (Model* model = p->m_Model.get()) {
        if (wld::base::Model* base = GetObject(model->m_ModelLoads.m_Model)) {
            if (gfx::models::DefaultObj* obj = base->getCurrentObj()) {
                return obj->m_Locators->find(name);
            }
        }
    }
    return nullptr;
}

const char* UNITPARTS::getAnimeName() {
    if (Model* model = GetObject(m_Model)) {
        return model->m_ModelLoads.m_AnimeNames[0].c_str();
    }
    return "";
}

math::Vec3 UNITPARTS::getLocatorPos(const char* name) {
    math::Vec3 pos;
    if (gfx::lct::Locator* locator = FindLocator(this, name)) {
        pos = math::Vec3(locator->m_Translate->m_Vec);
    }
    return pos;
}

math::Vec3 UNITPARTS::getLocatorScale(const char* name) {
    math::Vec3 scale;
    if (gfx::lct::Locator* locator = FindLocator(this, name)) {
        scale = math::Vec3(locator->m_Scale->m_Vec);
    }
    return scale;
}

/** The rotation of the locator `name` of the part's model. */
math::Vec3 UNITPARTS::getLocatorRotate(const char* name) {
    math::Vec3 rotate;
    if (gfx::lct::Locator* locator = FindLocator(this, name)) {
        rotate = math::Vec3(locator->m_Rotate->m_Vec);
    }
    return rotate;
}

namespace {

// The BattleWork::m_BattleFlags2 bit that shows a held item even when the unit cannot use it
// (GameCube TTYD's BATTLE_FLAG_FORCE_ITEM_ICONS).
const u32 BATTLE_FLAG2_FORCE_ITEM_ICONS = 0x20000;

/** The statuses whose poses a unit plays, first found first (GameCube TTYD's _status_pose_table). */
const s32 s_StatusPoseTable[] = {
    STATUS_DEAD, STATUS_STAN, STATUS_FREEZE, STATUS_SLEEP, STATUS_POISON, STATUS_CONFUSION, STATUS_GURUGURU,
};

// The effects of a paper model (gfx::models::PeraChara::EffectType) a status or a hit gives a part. Names invented.
const gfx::models::PeraChara::EffectType EFFECT_TYPE_POISON = static_cast<gfx::models::PeraChara::EffectType>(1);
const gfx::models::PeraChara::EffectType EFFECT_TYPE_CHARGE = static_cast<gfx::models::PeraChara::EffectType>(2);
const gfx::models::PeraChara::EffectType EFFECT_TYPE_DODGE = static_cast<gfx::models::PeraChara::EffectType>(4);
const gfx::models::PeraChara::EffectType EFFECT_TYPE_BLACK = static_cast<gfx::models::PeraChara::EffectType>(9);

// How Mario's shell follows the unit it guards: its unit work 2 (unit work 0 is the unit's id). 0: it does not. Names
// invented.
const s32 KOURA_FOLLOW_ON = 1;    // it stays in front of the unit
const s32 KOURA_FOLLOW_NEAR = 2;  // it stays within 10 of the unit
const s32 KOURA_FOLLOW_BACK = 3;  // it slides back in front of the unit

/** Starts `pose` on the part, blended in over the unit's m_AnimeAutoBlendFrame if its automatic blend is on. */
inline void ChangePoseBlended(UNITPARTS* p, const char* pose, bool loop) {
    BTLUNIT* unit = p->m_Unit;
    if (!unit->m_AnimeAutoBlendEnabled || unit->m_AnimeAutoBlendFirst) {
        ChangePose(p, pose, 0.0f, ANIME_FLAGS_SET_POSE, false, loop);
        p->m_Unit->m_AnimeAutoBlendFirst = false;
    } else {
        ChangePose(p, pose, unit->m_AnimeAutoBlendFrame, ANIME_FLAGS_SET_POSE | ANIME_FLAG_BLEND, false, loop);
    }
}

}  // namespace

const fld::data::ModelSet* FindModelBattle(const char* id) {
    fs::ElfFile* file = g_Wld->m_ModelBattleData.getAs<res::ResElf>()->m_File;
    if (file == nullptr) {
        return nullptr;
    }
    const std::unordered_map<std::string_view, void*>& lookup = file->m_Lookup;
    auto it = lookup.find(std::string_view(id));
    if (it != lookup.end() && it->second != nullptr) {
        return static_cast<const fld::data::ModelSet*>(it->second);
    }
    const fld::data::ModelSet* record =
        static_cast<const fld::data::ModelSet*>(file->getSymbol("wld::fld::data::s_modelBattle"));
    if (record == nullptr) {
        return nullptr;
    }
    for (; record->id != nullptr; record++) {
        if (strcmp(record->id, id) == 0) {
            return record;
        }
    }
    return nullptr;
}

/** Names nothing again, the index first (the blur models' handles). */
static inline void InvalidateHandle(util::HandleBase& handle) {
    handle.m_Index = util::HANDLE_INDEX_NONE;
    handle.m_Serial = 0;
    handle.m_Type = util::HANDLE_TYPE_NONE;
    handle.m_Object = nullptr;
}

void DispEntAnime(BTLUNIT* unit) {
    for (UNITPARTS* p = unit->m_Parts; p != nullptr; p = p->m_Next) {
        if (p->m_PoseTable == nullptr || p->m_Data->m_ModelName == nullptr) {
            p->m_Model.assign(nullptr);
            continue;
        }
        const char* model = p->m_Data->m_ModelName;
        strcpy(p->m_PoseName, SearchPoseTable(p->m_PoseTable, POSETYPE_NORMAL));
        if (Model* old = p->m_Model.get()) {
            old->remove();
            p->m_Model.assign(nullptr);
        }
        if (FindModelBattle(model) == nullptr) {
            continue;
        }
        p->m_Model = g_BattleWork->m_UnitModelManager->entry(nullptr, model);
        if (p->m_Data->m_BaseAlpha == 0) {
            continue;
        }
        // The blur entries' models: copies without a shadow.
        for (s32 i = 0; i < PARTS_BLUR_MAX; i++) {
            if (Model* old = p->m_BlurModels[i].get()) {
                old->remove();
                InvalidateHandle(p->m_BlurModels[i]);
            }
            p->m_BlurModels[i] = g_BattleWork->m_UnitModelManager->entry(nullptr, model);
            if (Model* copy = p->m_BlurModels[i].get()) {
                copy->m_ShadowDisabled = true;
            }
        }
    }
}

s32 GetStatusPoseType(BTLUNIT* unit) {
    if (unit->m_Attribute & UNITATTR_Corpse) {
        return STATUS_DEAD;
    }
    s32 turn;
    s32 power;
    for (s32 type : s_StatusPoseTable) {
        unit->getStatus(type, &turn, &power);
        if (turn != 0) {
            return type;
        }
    }
    return STATUS_NORMAL;
}

/** The pose for the status type `type` of the part's unit, or its pose at low HP. */
static inline const char* SelectPose(BTLUNIT* unit, UNITPARTS* parts, s32 type) {
    s32 poseType = STATUS_NORMAL;
    if (type != STATUS_NORMAL) {
        poseType = type;
    } else {
        if (unit->m_StatusFlags & STATUSFLAG_DANGER) {
            if (const char* pose = FindPoseEntry(parts, POSETYPE_DANGER)) {
                return pose;
            }
        } else if (unit->m_StatusFlags & STATUSFLAG_PINCH) {
            if (const char* pose = FindPoseEntry(parts, POSETYPE_PINCH)) {
                return pose;
            }
        }
    }
    return SearchPoseTable(parts->m_PoseTable, poseType);
}

/** Defined in model.cpp. */
void SetOpacity(Model* model, f32 opacity);
void SetBlendColor(Model* model, const math::Vec3& color);

/** Whether the unit has the status `type`. */
static inline bool HasStatus(BTLUNIT* unit, s32 type) {
    s32 turn;
    s32 power;
    unit->getStatus(type, &turn, &power);
    return turn != 0;
}

/** Chooses how the part is drawn (m_DispMode) and whether its pose changes to paper. */
void SetPartsDispMode(BTLUNIT* unit, UNITPARTS* parts) {
    bool hasPaper = false;
    if (!(parts->m_AnimeFlags & disp::BTL_ANMFLG_PERA_DIRECT)) {
        parts->m_DispMode = PARTS_DISP_MODE_NORMAL;
        if (HasStatus(unit, STATUS_TRANS)) {
            parts->m_DispMode = PARTS_DISP_MODE_TRANS;
            hasPaper = true;
        } else if (parts->m_Alpha != 0xff) {
            parts->m_DispMode = PARTS_DISP_MODE_TRANS;
            hasPaper = true;
        }
    } else {
        parts->m_DispMode = PARTS_DISP_MODE_DIRECT;
    }
    if ((parts->m_AnimeFlags & (disp::BTL_ANMFLG_DIRECT | disp::BTL_ANMFLG_DAMAGE | disp::BTL_ANMFLG_COMMAND)) !=
        disp::BTL_ANMFLG_DIRECT) {
        s32 turn;
        s32 power;
        parts->m_DispMode = PARTS_DISP_MODE_NORMAL;
        unit->getStatus(STATUS_TRANS, &turn, &power);
        if (turn != 0 || parts->m_Alpha != 0xff) {
            parts->m_DispMode = PARTS_DISP_MODE_TRANS;
            hasPaper = true;
        }
        unit->getStatus(STATUS_DODGE, &turn, &power);
        if (turn != 0) {
            parts->m_DispMode = PARTS_DISP_MODE_DODGE;
            hasPaper = true;
        }
    }
    // FAKE: the assumption makes no code; it keeps the compiler from testing the flags above a third
    // time.
    __builtin_assume(reinterpret_cast<void*>(unit) != parts);
    if (hasPaper) {
        if (parts->m_Attribute & PARTSATTR_DisablePaperAnim) {
            parts->m_DispMode = PARTS_DISP_MODE_DIRECT;
            hasPaper = false;
        }
    }
    if (!(parts->m_AnimeFlags & disp::BTL_ANMFLG_PERA_DIRECT)) {
        if (hasPaper && !(parts->m_AnimeFlags & disp::BTL_ANMFLG_STATUS_PAPER)) {
            parts->m_AnimeFlags |= disp::BTL_ANMFLG_STATUS_PAPER;
        } else if (!hasPaper && (parts->m_AnimeFlags & disp::BTL_ANMFLG_STATUS_PAPER)) {
            parts->m_AnimeFlags &= ~disp::BTL_ANMFLG_STATUS_PAPER;
        }
    }
}

/** A handle whose copy looks its context up again, as Handle's assignment does. */
// FAKE: the copy constructor of as::ContextHandle does not look it up.
struct EventHandle : as::ContextHandle {
    EventHandle(const as::ContextHandle& handle) { as::ContextHandle::operator=(handle); }
};

/** Whether the event script behind `handle` runs (IsRunningEvent, with the handle passed by value). */
static inline bool IsRunningCopy(EventHandle handle) {
    return IsRunningEvent(handle);
}

/** Srt::setWorldMatrix with a plain copy of the matrix. */
// FAKE: written out here, because src/gfx/srt.cpp copies the matrix in another way.
static inline void SetWorldMatrix(gfx::Srt& srt, const nn::util::MatrixRowMajor4x3fType& matrix) {
    srt.m_IsDirty = true;
    srt.m_IsMatrixSet = true;
    srt.m_WorldMatrix = matrix;
    srt.m_IsIdentity = srt.isIdentity();
}

/** Sets the effects of the part's paper models and keeps its place this frame in its blur history. */
// FAKE: not static, like the two below: so each is compiled on its own before it is inlined.
void DispPartsEffect(UNITPARTS* parts, Model* model, bool turnGray, bool isBurned, bool isBlack,
                   BTLUNIT* unit) {
    bool isPoison = HasStatus(unit, STATUS_POISON);
    bool isCharge = HasStatus(unit, STATUS_CHARGE);

    bool isDodgeEffect = false;
    if (parts->m_DispMode == PARTS_DISP_MODE_DODGE) {
        if (!HasStatus(unit, STATUS_SLEEP)) {
            if (!HasStatus(unit, STATUS_STAN)) {
                isDodgeEffect = !HasStatus(unit, STATUS_FREEZE);
            }
        }
    }

    f32 opacity = parts->m_DispMode == PARTS_DISP_MODE_TRANS ? 0.5f : 1.0f;
    if (parts->m_DrawAlpha != 0xff) {
        opacity = static_cast<f32>(parts->m_DrawAlpha) / 255.0f;
    }

    if (model->m_Direction.m_PeraType != chr::PeraType_3D) {
        wld::chr::pera_model::SetEffectEnable(&parts->m_Model.get()->m_ModelLoads,
                                              gfx::models::PeraChara::EFFECT_TYPE_GRAY, turnGray);
        wld::chr::pera_model::SetEffectEnable(&parts->m_Model.get()->m_ModelLoads,
                                              EFFECT_TYPE_CHARGE, isCharge);
        if (model->m_ModelLoads.m_Model.get() != nullptr) {
            model->m_ModelLoads.m_Model.get()->getObj()->setTranslucentOpacity(opacity);
        }
        wld::chr::pera_model::SetEffectEnable(
            &parts->m_Model.get()->m_ModelLoads, EFFECT_TYPE_DODGE, isDodgeEffect);
        wld::chr::pera_model::SetEffectEnable(&parts->m_Model.get()->m_ModelLoads,
                                              EFFECT_TYPE_POISON, isPoison);
        wld::chr::pera_model::SetEffectEnable(&parts->m_Model.get()->m_ModelLoads,
                                              EFFECT_TYPE_BLACK, isBurned);
        if (!isBurned) {
            wld::chr::pera_model::SetEffectEnable(
                &parts->m_Model.get()->m_ModelLoads, EFFECT_TYPE_BLACK, isBlack);
        }
    }

    const nn::util::MatrixRowMajor4x3fType& worldMtx =
        model->m_ModelLoads.m_Model.get()->getSrt().m_WorldMatrix;
    nn::util::Color4u8 color = parts->m_DrawColor;
    if (parts->m_Attribute & PARTSATTR_BlurOn) {
        math::Mtx43 mtx;
        std::memcpy(&mtx, &worldMtx, sizeof(mtx));
        PartsBlurControl(parts, BLUR_ENTRY_DRAWN, mtx, color);
    } else {
        math::Mtx43 mtx;
        std::memcpy(&mtx, &worldMtx, sizeof(mtx));
        PartsBlurControl(parts, 0, mtx, color);
    }
}

/**
 * Colours the part's model for this frame and sets its effects. A function of its own: the event handle
 * it copies then lives only as long as this one.
 */
void DispPartsColor(UNITPARTS* parts, Model* model, BTLUNIT* unit) {
    u32 drawColor;
    std::memcpy(&drawColor, &parts->m_Red, sizeof(u32));
    std::memcpy(&parts->m_DrawColor, &drawColor, sizeof(u32));

    bool isBurned = false;
    bool isBlack = false;
    bool turnGray = false;
    // FAKE: the annotation hides that the 60 is a constant, so that it is made before the two values below are stored.
    f32 flashTimer;
    if (parts->m_AnimeFlags & disp::BTL_ANMFLG_BURNED) {
        flashTimer = static_cast<f32>(__builtin_annotation(60, "fake"));
        parts->m_DamageFlashTimer = 60.0f;
        parts->m_AnimeFlags &= ~disp::BTL_ANMFLG_BURNED;
    } else {
        flashTimer = parts->m_DamageFlashTimer;
    }
    if (parts->m_DamageFlashTimer > 0.0f) {
        parts->m_DamageFlashTimer = flashTimer - pouch::g_PouchData->fieldTimeStep;
        parts->m_DrawColor.r = 0;
        parts->m_DrawColor.g = 0;
        parts->m_DrawColor.b = 0;
        isBurned = true;
    }
    if (parts->m_AnimeFlags & disp::BTL_ANMFLG_BLACK) {
        parts->m_DrawColor.r = 0;
        parts->m_DrawColor.g = 0;
        parts->m_DrawColor.b = 0;
        isBlack = true;
    }
    if (!isBurned && !isBlack && parts->m_DrawColor.r == 0xff && parts->m_DrawColor.g == 0xff &&
        parts->m_DrawColor.b == 0xff) {
        parts->m_DrawColor.r = static_cast<u8>(static_cast<s32>(unit->m_MoveColorLv * 255.0f / 255.0f));
        parts->m_DrawColor.g = static_cast<u8>(static_cast<s32>(unit->m_MoveColorLv * 255.0f / 255.0f));
        parts->m_DrawColor.b = static_cast<u8>(static_cast<s32>(unit->m_MoveColorLv * 255.0f / 255.0f));
        if ((unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY) &&
            unit->m_MoveColorLv <= 96.0f) {
            turnGray = !IsRunningCopy(unit->m_ActEndEventContext);
        }
    }

    DispPartsEffect(parts, model, turnGray, isBurned, isBlack, unit);
}

/** Places the part's model for this frame, then colours it. */
void DispParts(UNITPARTS* parts) {
    Model* model = parts->m_Model.get();
    if (model == nullptr || parts->m_DrawAlpha == 0) {
        return;
    }
    BTLUNIT* unit = parts->m_Unit;
    model->show();

    if (!(parts->m_Attribute & PARTSATTR_Independence)) {
        f32 dirAngle = unit->m_FaceDirection >= 0 ? 90.0f : 270.0f;
        f32 faceSign;
        if (parts->m_FaceDirection > 0) {
            faceSign = 1.0f;
        } else if (parts->m_FaceDirection < 0) {
            faceSign = -1.0f;
        } else {
            faceSign = static_cast<f32>(g_BattleWork->m_Alliances[unit->m_Belong].m_FaceDirection);
        }
        f32 floatOffsetY =
            2.0f * nn::util::SinEst(nn::util::DegreeToRadian(
                       static_cast<f32>((static_cast<s32>(parts->m_FloatTimer) * 4 + 270) % 360))) +
            2.0f;
        parts->m_EffectOffsetY = floatOffsetY;
        math::Vec3 unitPos = unit->m_Position;
        math::Vec3 offsetPos = parts->m_OffsetPos;
        math::Vec3 rot = unit->m_Rotate + unit->m_BaseRotate + parts->m_Rotate + parts->m_BaseRotate;
        f32 rotY = rot.get_y() + 0.0f;
        f32 dispScale = ui::g_DispScale;
        math::Vec3 unitRotOff = unit->m_RotateOffset;
        math::Vec3 partsRotOff = parts->m_RotateOffset;
        math::Vec3 unitDisp = unit->m_DispOffset;
        math::Vec3 dispOffset = parts->m_DispOffset;
        math::Vec3 unitScale(vmulq_f32(unit->m_BaseScale._v, unit->m_Scale._v));
        math::Vec3 partsScale(vmulq_f32(unitScale._v, parts->m_BaseScale._v));
        math::Vec3 scale(vmulq_f32(partsScale._v, parts->m_Scale._v));
        f32 statusMg = unit->m_StatusMg;
        f32 scaleZ = scale.get_z();

        if (model->m_Direction.m_PeraType == chr::PeraType_3D) {
            dirAngle += -90.0f;
            f32 angle = 0.0f + std::fmodf(std::fmodf(unit->m_RotDir + parts->m_RotDir, 360.0f) + 360.0f,
                                          360.0f);
            if (angle != 0.0f) {
                rotY = math::CorrectDeg(rotY + angle);
            }
        } else {
            f32 rotDir =
                0.0f + std::fmodf(std::fmodf(unit->m_RotDir + parts->m_RotDir, 360.0f) + 360.0f, 360.0f);
            rotY = 0.0f + std::fmodf(std::fmodf(rotY + rotDir, 360.0f) + 360.0f, 360.0f);
            if (rotY <= 270.0f && rotY >= 90.0f) {
                scaleZ *= -1.0f;
            }
        }

        f32 scaleY = scale.get_y() * statusMg;
        f32 rotCenterX = (unitRotOff.get_x() + partsRotOff.get_x()) * dispScale;
        f32 rotCenterY = (unitRotOff.get_y() + partsRotOff.get_y()) * dispScale;
        f32 rotCenterZ = (unitRotOff.get_z() + partsRotOff.get_z()) * dispScale;
        f32 scaleX = statusMg * scale.get_x();

        if (model->m_Ride != nullptr && model->m_Ride->chr.get() != nullptr) {
            if (model->m_Ride->moveOnly) {
                model->m_RotCenter._v = nn::util::neon::VectorSetLanes(rotCenterX, rotCenterY, rotCenterZ);
                model->m_Dir = dirAngle;
                model->m_2ndRot._v = nn::util::neon::VectorSetLanes(rot.get_x(), rotY, rot.get_z());
                model->m_Scale._v = nn::util::neon::VectorSetLanes(scaleX, scaleY, scaleZ);
                if (parts->m_FirstDisp) {
                    parts->m_FirstDisp = false;
                    model->applyDir(true, false);
                }
            }
        } else {
            f32 posX = unitPos.get_x() + offsetPos.get_x() * faceSign;
            math::Vec3 sumPos = unitPos + offsetPos;
            math::Vec3 diffDisp = unitDisp - dispOffset;
            model->m_Position._v = nn::util::neon::VectorSetLanes(
                dispScale * posX + dispScale * diffDisp.get_x(),
                dispScale * (sumPos.get_y() + floatOffsetY) + dispScale * diffDisp.get_y(),
                dispScale * sumPos.get_z() + dispScale * diffDisp.get_z());
            model->m_2ndRot._v = nn::util::neon::VectorSetLanes(rot.get_x(), rotY, rot.get_z());
            model->m_RotCenter._v = nn::util::neon::VectorSetLanes(rotCenterX, rotCenterY, rotCenterZ);
            model->m_Dir = dirAngle;
            model->m_Scale._v = nn::util::neon::VectorSetLanes(scaleX, scaleY, scaleZ);
            if (parts->m_FirstDisp) {
                parts->m_FirstDisp = false;
                model->applyDir(true, false);
            }
        }
    } else {
        f32 dirAngle = parts->m_FaceDirection >= 0 ? 90.0f : 270.0f;
        f32 floatOffsetY =
            2.0f * nn::util::SinEst(nn::util::DegreeToRadian(
                       static_cast<f32>((static_cast<s32>(parts->m_FloatTimer) * 4 + 270) % 360))) +
            2.0f;
        parts->m_EffectOffsetY = floatOffsetY;
        math::Vec3 rot = parts->m_Rotate + parts->m_BaseRotate;
        f32 rotY = rot.get_y();
        math::Vec3 partsPos = parts->m_Position;
        math::Vec3 offsetPos = parts->m_OffsetPos;
        f32 dispScale = ui::g_DispScale;
        f32 rotOffX = parts->m_RotateOffset.get_x();
        f32 rotOffY = parts->m_RotateOffset.get_y();
        f32 rotOffZ = parts->m_RotateOffset.get_z();
        f32 dispOffX = parts->m_DispOffset.get_x();
        f32 dispOffY = parts->m_DispOffset.get_y();
        f32 dispOffZ = parts->m_DispOffset.get_z();
        math::Vec3 scale(vmulq_f32(parts->m_BaseScale._v, parts->m_Scale._v));
        f32 scaleZ = scale.get_z();
        f32 scaleX;
        f32 scaleY;
        if (!(parts->m_Attribute & PARTSATTR_ScaleIndependence)) {
            scaleX = scale.get_x() * unit->m_StatusMg;
            scaleY = unit->m_StatusMg * scale.get_y();
        } else {
            scaleX = scale.get_x();
            scaleY = scale.get_y();
        }

        if (model->m_Direction.m_PeraType == chr::PeraType_3D) {
            dirAngle += -90.0f;
            f32 angle = 0.0f + std::fmodf(std::fmodf(parts->m_RotDir, 360.0f) + 360.0f, 360.0f);
            if (angle != 0.0f) {
                rotY = math::CorrectDeg(rotY + angle);
            }
        } else {
            f32 rotDir = 0.0f + std::fmodf(std::fmodf(parts->m_RotDir, 360.0f) + 360.0f, 360.0f);
            rotY = 0.0f + std::fmodf(std::fmodf(rotY + rotDir, 360.0f) + 360.0f, 360.0f);
            if (rotY <= 270.0f && rotY >= 90.0f) {
                scaleZ *= -1.0f;
            }
        }

        f32 rotCenterX = dispScale * rotOffX;
        f32 rotCenterY = dispScale * rotOffY;
        f32 rotCenterZ = dispScale * rotOffZ;

        if (model->m_Ride != nullptr && model->m_Ride->chr.get() != nullptr) {
            if (model->m_Ride->moveOnly) {
                model->m_2ndRot._v = nn::util::neon::VectorSetLanes(rot.get_x(), rotY, rot.get_z());
                model->m_RotCenter._v = nn::util::neon::VectorSetLanes(rotCenterX, rotCenterY, rotCenterZ);
                model->m_Dir = dirAngle;
                model->m_Scale._v = nn::util::neon::VectorSetLanes(scaleX, scaleY, scaleZ);
                if (parts->m_FirstDisp) {
                    parts->m_FirstDisp = false;
                    model->applyDir(true, false);
                }
            }
        } else {
            math::Vec3 sumPos = offsetPos + partsPos;
            f32 posY = dispScale * (sumPos.get_y() + floatOffsetY) - dispScale * dispOffY;
            f32 posX = dispScale * sumPos.get_x() - dispScale * dispOffX;
            f32 posZ = dispScale * sumPos.get_z() - dispScale * dispOffZ;
            model->m_Position._v = nn::util::neon::VectorSetLanes(posX, posY, posZ);
            model->m_2ndRot._v = nn::util::neon::VectorSetLanes(rot.get_x(), rotY, rot.get_z());
            model->m_RotCenter._v = nn::util::neon::VectorSetLanes(rotCenterX, rotCenterY, rotCenterZ);
            model->m_Dir = dirAngle;
            model->m_Scale._v = nn::util::neon::VectorSetLanes(scaleX, scaleY, scaleZ);
            if (parts->m_FirstDisp) {
                parts->m_FirstDisp = false;
                model->applyDir(true, false);
            }
        }
    }

    DispPartsColor(parts, model, unit);
}

/**
 * `out` is the colour of the frame `i` of the blur: from the entry's first colour to its second over
 * five frames, times the part's colour then.
 */
static inline void GetBlurColor(nn::util::Color4u8* out, const UNITPARTS::BlurEntry& entry, s32 i) {
    u8 a = ((PARTS_BLUR_MAX - i) * entry.blurColor[0][3] / PARTS_BLUR_MAX + i * entry.blurColor[1][3] / PARTS_BLUR_MAX);
    out->a = a * out->a / 255;
    u8 r = (i * entry.blurColor[1][0] / PARTS_BLUR_MAX + (PARTS_BLUR_MAX - i) * entry.blurColor[0][0] / PARTS_BLUR_MAX);
    out->r = r * out->r / 255;
    u8 g = (i * entry.blurColor[1][1] / PARTS_BLUR_MAX + (PARTS_BLUR_MAX - i) * entry.blurColor[0][1] / PARTS_BLUR_MAX);
    out->g = g * out->g / 255;
    u8 b = (i * entry.blurColor[1][2] / PARTS_BLUR_MAX + (PARTS_BLUR_MAX - i) * entry.blurColor[0][2] / PARTS_BLUR_MAX);
    out->b = b * out->b / 255;
}

/** Draws the part's motion blur: its last five frames. */
void DispPartsBlur(UNITPARTS* parts) {
    bool blurPoison = HasStatus(parts->m_Unit, STATUS_POISON);
    for (s32 i = 0; i < PARTS_BLUR_MAX; i++) {
        Model* blurModel = parts->m_BlurModels[i].get();
        if (blurModel == nullptr) {
            continue;
        }
        blurModel->hide();
        UNITPARTS::BlurEntry& blurWork = parts->m_Disp.m_BlurWork[i];
        if (blurWork.pose2 != blurWork.anime2) {
            const char* pose2 = blurWork.pose2.c_str();
            if (blurModel->m_ModelLoads.m_MotionSource != nullptr &&
                std::strcmp(blurModel->m_ModelLoads.m_MotionName.c_str(), pose2) != 0) {
                blurModel->m_ModelLoads.m_MotionName.assign(pose2);
                blurModel->m_ModelLoads.reload(false);
            }
        }
        if (blurWork.pose != blurWork.anime) {
            blurModel->changeAnime(blurWork.pose.c_str(), 0, 0.0f, false, false);
            blurModel->m_ModelLoads.m_Model.get()->disableSoundSignal(true, true);
        }
        f32 frame = blurWork.frame;
        blurModel->m_ModelLoads.m_Model.get()->setAnimeFrame(frame, 0);
        if (gfx::ModelAnim* blurAnim =
                blurModel->m_ModelLoads.m_Model.get()->getObj()->m_AnimSet->m_Anims[0].get()) {
            blurAnim->m_Speed = 0.0f;
        }
        blurModel->disableShadow();

        nn::util::Color4u8 color = blurWork.color;
        if (!(blurWork.flags & BLUR_ENTRY_DRAWN)) {
            continue;
        }
        GetBlurColor(&color, blurWork, i);
        if (color.a == 0) {
            continue;
        }
        wld::chr::pera_model::SetEffectEnable(
            &blurModel->m_ModelLoads, EFFECT_TYPE_POISON, blurPoison);
        blurModel->show();
        SetOpacity(blurModel, static_cast<f32>(color.a) / 255.0f);
        SetBlendColor(blurModel, math::Vec3(nn::util::neon::VectorSetLanes(
                                     static_cast<f32>(color.r) / 255.0f, static_cast<f32>(color.g) / 255.0f,
                                     static_cast<f32>(color.b) / 255.0f)));
        math::Mtx43 mtx = blurWork.mtx;
        mtx._m.val[3] = vaddq_f32(float32x4_t{0.0f, 0.0f, static_cast<f32>(i + 1) * -0.1f, 0.0f},
                                  blurWork.mtx._m.val[3]);
        SetWorldMatrix(blurModel->m_ModelLoads.m_Model->getSrt(), mtx);
        blurModel->m_ModelLoads.m_Model->getSrt().m_KeepMatrix = true;
    }
}

void BTLUNIT::disp() {
    // Mario's shell follows the unit it guards while that does not attack and is not hit.
    if (m_KindId == UNITKIND_MARIO_ETC) {
        bool follows = true;
        switch (m_UnitWork[2].m_Type) {
        case UNITWORK_POINTER:
        case UNITWORK_STRING:
            follows = m_UnitWork[2].m_Value.i != 0;
            break;
        case UNITWORK_INT:
            follows = static_cast<s32>(m_UnitWork[2].m_Value.i) != 0;
            break;
        case UNITWORK_FLOAT:
            follows = static_cast<s32>(m_UnitWork[2].m_Value.f) != 0;
            break;
        default:
            break;
        }
        if (follows) {
            s32 unitId = m_UnitWork[0].getInt();
            if (BTLUNIT* ref = g_BattleWork->getUnit(unitId)) {
                if ((!IsEventRunning(ref->m_AttackEventContext) || (ref->m_AttackEventMode & 4) != 0) &&
                    !IsEventRunning(ref->m_DamageEventContext)) {
                    math::Vec3 refPos = ref->m_Position;
                    math::Vec3 pos = m_Position;
                    f32 posX = pos.get_x();
                    f32 z = refPos.get_z() + 3.0f;
                    f32 y = g_BattleWork->m_StageData->m_Depth >= z ? 0.0f : g_BattleWork->m_StageData->m_AudienceAreaHeight;
                    y += ref->m_DispOffset.get_y();
                    switch (m_UnitWork[2].getInt()) {
                    case KOURA_FOLLOW_NEAR: {
                        math::Vec3 p2;
                        p2 = pos;
                        if (std::fabsf(posX - refPos.get_x()) > 10.0f) {
                            if (refPos.get_x() > posX) {
                                p2.set_x(posX + ((refPos.get_x() - posX) - 10.0f));
                            } else {
                                p2.set_x(posX - ((posX - refPos.get_x()) - 10.0f));
                            }
                        }
                        m_Position._v = nn::util::neon::VectorSetLanes(p2.get_x(), refPos.get_y(), z);
                        break;
                    }
                    case KOURA_FOLLOW_BACK:
                        if (std::fabsf(posX - refPos.get_x()) < 1.0f) {
                            m_UnitWork[2] = KOURA_FOLLOW_ON;
                            m_Position = math::Vec3(refPos.get_x(), y, z);
                        } else if (refPos.get_x() > posX) {
                            m_Position = math::Vec3(posX + 1.0f, y, z);
                        } else {
                            m_Position = math::Vec3(posX - 1.0f, y, z);
                        }
                        break;
                    default:
                        m_Position = math::Vec3(refPos.get_x(), y, z);
                        break;
                    }
                }
            }
        }
    }

    m_UnitFlags &= ~UNITFLAG_ColorLvChange;
    f32 lv = m_MoveColorLv;
    if (lv != m_MoveColorLvTarget) {
        m_UnitFlags |= UNITFLAG_ColorLvChange;
        if (m_MoveColorLvTarget > lv) {
            lv += 12.0f * pouch::g_PouchData->fieldTimeStep;
            if (lv > m_MoveColorLvTarget) {
                lv = m_MoveColorLvTarget;
            }
        } else {
            lv -= 12.0f * pouch::g_PouchData->fieldTimeStep;
            if (lv < m_MoveColorLvTarget) {
                lv = m_MoveColorLvTarget;
            }
        }
    }
    m_MoveColorLv = lv;

    hpGaugeMain();

    m_BaseStatusMg = 1.0f;
    {
        s32 turn;
        s32 power;
        getStatus(STATUS_SMALL, &turn, &power);
        if (turn >= 1 && power < 0) {
            f32 mg = std::max(power * 0.5f + 1.0f, 0.5f);
            m_BaseStatusMg *= mg;
        }
        getStatus(STATUS_BIG, &turn, &power);
        if (turn >= 1 && power > 0) {
            f32 mg = std::min(power + 1.0f, 2.0f);
            m_BaseStatusMg *= mg;
        }
    }
    if (std::fabsf(m_BaseStatusMg - m_StatusMg) > 0.1f) {
        m_StatusMg += (m_BaseStatusMg - m_StatusMg) / 3.0f;
    } else {
        m_StatusMg = m_BaseStatusMg;
    }

    BattleStatusEffectMain(this);
    g_BattleWork->m_UIManager->getUI<ui::UIStatusIcon>()->updateIcons(this);

    for (UNITPARTS* parts = m_Parts; parts != nullptr; parts = parts->m_Next) {
        if (parts->m_Model.get() != nullptr) {
            parts->isSetupReady();
            Model* model = parts->m_Model.get();
            if (!model->m_StateReady) {
                // FAKE: a jump instead of `continue`, which gives other code.
                goto next;
            }

            const char* poseName = nullptr;
            if (!(parts->m_AnimeFlags & disp::BTL_ANMFLG_DIRECT)) {
                s32 type = GetStatusPoseType(this);
                if (m_KindId == UNITKIND_ENEMY) {
                    poseName = SearchPoseTable(parts->m_PoseTable, type);
                } else {
                    poseName = SelectPose(this, parts, type);
                    if ((m_StatusFlags & STATUSFLAG_DEFEND) && m_Status.m_SleepTurn == 0 &&
                        m_Status.m_StopTurn == 0 &&
                        m_Status.m_FreezeTurn == 0 && m_Status.m_KoTurn == 0 && !(m_StatusFlags & STATUSFLAG_TURN)) {
                        poseName = FindPoseEntry(parts, POSETYPE_GUARD);
                    }
                }
                if (HasStatus(this, STATUS_QUICK)) {
                    parts->m_PoseFrameRate = 2.0f;
                } else {
                    if (HasStatus(this, STATUS_SLOW)) {
                        parts->m_PoseFrameRate = 0.5f;
                    } else {
                        parts->m_PoseFrameRate = 1.0f;
                    }
                }
            } else {
                poseName = parts->m_PoseName;
                parts->m_PoseFrameRate = 1.0f;
            }

            if (parts->m_AnimeFlags & disp::BTL_ANMFLG_CHANGE_TRG) {
                if (parts->m_SoundSignalDisabled || (parts->m_AnimeFlags & ANIME_FLAG_NO_SOUND_SIGNAL)) {
                    model->m_ModelLoads.m_Model.get()->disableSoundSignal(true, true);
                } else {
                    model->m_ModelLoads.m_Model.get()->enableSoundSignal(true, true);
                }
                u32 oldFlags = parts->m_AnimeFlags;
                parts->m_AnimeFlags = oldFlags & ~(disp::BTL_ANMFLG_CHANGE_TRG | ANIME_FLAG_NO_SOUND_SIGNAL);
                if (oldFlags & ANIME_FLAG_BLEND) {
                    if (oldFlags & disp::BTL_ANMFLG_FORCE_POSE_CHANGE) {
                        model->changeAnime(poseName, 0, parts->m_PoseBlend, true, false);
                    } else {
                        model->changeAnime(poseName, 0, parts->m_PoseBlend, false, false);
                    }
                } else {
                    if (oldFlags & disp::BTL_ANMFLG_FORCE_POSE_CHANGE) {
                        if (!model->changeAnime(poseName, 0, 0.0f, true, false)) {
                            if (gfx::ModelAnim* anim =
                                    model->m_ModelLoads.m_Model.get()->getObj()->m_AnimSet->m_Anims[0].get()) {
                                if (anim->m_FrameCtrl != nullptr) {
                                    anim->setFrame(0.0f);
                                }
                            }
                        }
                        if (gfx::ModelAnim* anim =
                                model->m_ModelLoads.m_Model.get()->getObj()->m_AnimSet->m_Anims[0].get()) {
                            anim->m_Speed = 1.0f;
                        }
                    } else {
                        if (!model->changeAnime(poseName, 0, 0.0f, false, false)) {
                            if (gfx::ModelAnim* anim =
                                    model->m_ModelLoads.m_Model.get()->getObj()->m_AnimSet->m_Anims[0].get()) {
                                if (anim->m_FrameCtrl != nullptr) {
                                    anim->setFrame(0.0f);
                                }
                            }
                        }
                        if (gfx::ModelAnim* anim =
                                model->m_ModelLoads.m_Model.get()->getObj()->m_AnimSet->m_Anims[0].get()) {
                            anim->m_Speed = 1.0f;
                        }
                    }
                }
                parts->reserved_4d0 = 0;
                parts->m_AnimeFlags &= ~(ANIME_FLAG_BLEND | disp::BTL_ANMFLG_FORCE_POSE_CHANGE);

                SetPartsDispMode(this, parts);
            }

            BTLUNIT* unit = parts->m_Unit;
            if ((unit->m_UnitFlags & (UNITFLAG_Float | UNITFLAG_FloatControl)) ==
                    (UNITFLAG_Float | UNITFLAG_FloatControl) &&
                !HasStatus(unit, STATUS_DEAD) &&
                !HasStatus(unit, STATUS_FREEZE) &&
                !HasStatus(unit, STATUS_STAN)) {
                parts->m_FloatTimer += pouch::g_PouchData->fieldTimeStep;
            } else if (parts->m_FloatTimer != 0.0f) {
                s32 t = static_cast<s32>(parts->m_FloatTimer) % 90;
                parts->m_FloatTimer = static_cast<f32>(t);
                if (t >= 45) {
                    parts->m_FloatTimer += pouch::g_PouchData->fieldTimeStep;
                    if (parts->m_FloatTimer > 90.0f) {
                        parts->m_FloatTimer -= 90.0f;
                    }
                } else if (t >= 1) {
                    parts->m_FloatTimer -= pouch::g_PouchData->fieldTimeStep;
                    if (parts->m_FloatTimer < 0.0f) {
                        parts->m_FloatTimer += 90.0f;
                    }
                }
            }

            parts->m_DrawAlpha = 0xff;
            if (HasStatus(this, STATUS_TRANS) || (m_Attribute & UNITATTR_Trans)) {
                parts->m_DrawAlpha = (parts->m_DrawAlpha * 128) / 255;
            }
            parts->m_DrawAlpha = (parts->m_Alpha * parts->m_DrawAlpha) / 255;
            parts->m_Red = parts->m_BaseRed;
            parts->m_Green = parts->m_BaseGreen;
            parts->m_Blue = parts->m_BaseBlue;

            if (gfx::ModelAnim* anim = model->m_ModelLoads.m_Model.get()->getObj()->m_AnimSet->m_Anims[0].get()) {
                f32 speed = parts->m_PoseSpeedRate * parts->m_PoseFrameRate * parts->m_MotionSpeed;
                anim->m_Speed = speed;
            }
            if (parts->m_MotionFrame >= 0.0f) {
                model->m_ModelLoads.m_Model.get()->setAnimeFrame(parts->m_MotionFrame, 0);
                parts->m_MotionFrame = -1.0f;
            }

            model->hide();
            for (s32 i = 0; i < PARTS_BLUR_MAX; i++) {
                if (Model* blur = parts->m_BlurModels[i].get()) {
                    blur->hide();
                }
            }

            if (!(m_Attribute & UNITATTR_DispOff) && !(parts->m_Attribute & PARTSATTR_DispOff)) {
                if (!((parts->m_Attribute & PARTSATTR_Body) && (m_Attribute & UNITATTR_Hide)) &&
                    !(parts->m_AnimeFlags & disp::BTL_ANMFLG_CAPTURE_OUT)) {
                    DispParts(parts);
                }

                // FAKE: a new block between the read and the test: without it the compiler looks up the table of
                // handles more often than the original.
                u32 attribute = parts->m_Attribute;
                FAKE_NEW_BLOCK();
                if (attribute & PARTSATTR_BlurOn) {
                    DispPartsBlur(parts);
                }
            }

            if (m_Attribute & UNITATTR_NoShadow) {
                // FAKE: nomerge keeps this call and the next one apart, as in the original.
                [[clang::nomerge]] model->disableShadow();
            } else if (parts->m_Attribute & PARTSATTR_ShadowOff) {
                // FAKE: nomerge: a call of its own for each of the two reasons, as in the original.
                [[clang::nomerge]] model->disableShadow();
            } else {
                model->enableShadow();
            }
        }
        parts->soundSignalMain();
    next:;
    }

    if (m_StolenItem != "ITEM_NULL") {
        if ((m_UnitFlags & UNITFLAG_ItemStolen)) {
            if ((m_UnitFlags & UNITFLAG_Dead_ItemNoDisp)) {
                if (item::Item* icon = m_StolenItemIcon.get()) {
                    icon->hide();
                }
            } else {
                const char* stolenItem = m_StolenItem.c_str();
                if (m_StolenItemIcon.get() == nullptr) {
                    item::Manager* manager = static_cast<item::Manager*>(g_BattleWork->m_ItemManager);
                    m_StolenItemIcon = manager->entry(0.0f, m_UnitData->m_ScriptName, stolenItem);
                }
                UNITPARTS* body = m_Parts != nullptr ? findBodyParts() : nullptr;
                math::Vec3 pos;
                if (body != nullptr && body->m_Model.get() != nullptr && body->m_Model.get()->m_Placement != nullptr) {
                    pos = body->m_Model.get()->m_Placement->m_Position;
                    pos /= ui::g_DispScale;
                } else {
                    pos = m_Position;
                }
                f32 height = m_StatusMg * static_cast<f32>(m_Height) + 5.0f;
                pos.set_y(pos.get_y() + height);
                pos.set_z(pos.get_z() - 10.0f);
                m_StolenItemIcon.get()->m_Position = pos * ui::g_DispScale;
                m_StolenItemIcon.get()->show();
            }
        }
    } else {
        if (item::Item* icon = m_StolenItemIcon.get()) {
            icon->remove();
            InvalidateHandle(m_StolenItemIcon);
        }
    }

    if (m_PossessionItem != "ITEM_NULL") {
        if ((m_UnitFlags & (UNITFLAG_ItemForceDisp | UNITFLAG_Act_ItemNoDisp)) == UNITFLAG_Act_ItemNoDisp ||
            (m_UnitFlags & UNITFLAG_Dead_ItemNoDisp)) {
            if (item::Item* icon = m_PossessionItemIcon.get()) {
                icon->hide();
            }
        } else {
            UnitItemDisp(this);
        }
    } else if (g_BattleWork->m_BattleFlags2 & BATTLE_FLAG2_FORCE_ITEM_ICONS) {
        switch (m_KindId) {
        case UNITKIND_ENEMY:
        case UNITKIND_MARIO:
        case UNITKIND_PARTY:
            UnitItemDisp(this);
            break;
        default:
            break;
        }
    } else {
        if (item::Item* icon = m_PossessionItemIcon.get()) {
            icon->remove();
            InvalidateHandle(m_PossessionItemIcon);
        }
    }
}

void UnitItemDisp(BTLUNIT* unit) {
    const char* item = GetUsableItem(unit->m_PossessionItem.c_str());
    BattleWork* battle = g_BattleWork;
    if ((battle->m_BattleFlags2 & BATTLE_FLAG2_FORCE_ITEM_ICONS) && strcmp(item, "ITEM_NULL") == 0) {
        item = "ITEM_USE_KINOKO";
    }
    if (strcmp(item, "ITEM_NULL") == 0) {
        return;
    }
    if (unit->m_PossessionItemIcon.get() == nullptr) {
        item::Manager* manager = static_cast<item::Manager*>(battle->m_ItemManager);
        unit->m_PossessionItemIcon = manager->entry(0.0f, unit->m_UnitData->m_ScriptName, item);
    }
    // Over the body's model's "Lct_Float" locator when it has one, else over the unit's
    // position, plus the held item's offsets.
    UNITPARTS* body = unit->m_Parts != nullptr ? unit->findBodyParts() : nullptr;
    math::Vec3 pos;
    if (body != nullptr && body->m_Model.get() != nullptr && body->m_Model.get()->m_Placement != nullptr) {
        gfx::models::DefaultObj* obj = body->m_Model.get()->m_ModelLoads.m_Model->getObj();
        obj->calcAnim();
        obj->m_SkipsAnim = true;
        pos = body->m_Model->m_Placement->m_Position;
        // `pos /= ui::g_DispScale` written out: the operator gives other code.
        pos._v = nn::util::neon::VectorMaskW(vmulq_n_f32(pos._v, 1.0f / ui::g_DispScale));
    } else {
        pos = unit->m_Position;
    }
    pos += unit->m_PositionItemBaseOffset;
    pos += unit->m_PositionItemOffset;
    // FAKE: (x, y, z, 0) put together from two vectors, because the original rebuilds the sum before it scales it.
    float32x4_t lanes = pos._v;
    float32x4_t xyz0 = vsetq_lane_f32(0.0f, lanes, 3);
    math::Vec3 disp(__builtin_shufflevector(xyz0, lanes, 0, 5, 6, 3));
    unit->m_PossessionItemIcon.get()->m_Position = disp * ui::g_DispScale;
    unit->m_PossessionItemIcon.get()->show();
}

void UNITPARTS::changeGroup(const char* group) {
    Model* model = m_Model.get();
    if (model == nullptr || model->m_ModelLoads.m_Model.get() == nullptr || model->m_ModelLoads.m_MotionSource == nullptr) {
        return;
    }
    if (strcmp(model->m_ModelLoads.m_MotionName.c_str(), group) != 0) {
        model->m_ModelLoads.m_MotionName.assign(group);
        model->m_ModelLoads.reload();
    }
}

/** Plays pose `pose` on channel `ch` of the part's model; with `force` also when it plays already. */
void UNITPARTS::changePoseCh(s32 ch, const char* pose, bool force) {
    if (ch == 0) {
        ChangePose(this, pose, 0.0f, ANIME_FLAGS_SET_POSE, false, force);
        return;
    }
    Model* model = m_Model.get();
    if (model == nullptr) {
        return;
    }
    if (strcmp(model->m_ModelLoads.m_AnimeNames[ch].c_str(), pose) == 0) {
        return;
    }
    model->changeAnime(pose, ch, 0.0f, false, false);
    model->m_ModelLoads.m_Model.get()->setAnimeFrame(0.0f, ch);
    gfx::models::DefaultObj* obj = model->m_ModelLoads.m_Model.get()->getCurrentObj();
    if (gfx::ModelAnim* anim = obj->m_AnimSet->m_Anims[ch].get()) {
        anim->m_Speed = 1.0f;
    }
}

/** Ends the pose on channel `ch` of the part's model. */
void UNITPARTS::deletePoseCh(s32 ch) {
    if (ch == 0) {
        return;
    }
    Model* model = m_Model.get();
    if (model == nullptr) {
        return;
    }
    std::string& anime = model->m_ModelLoads.m_AnimeNames[ch];
    if (anime.empty()) {
        return;
    }
    anime.assign("");
    model->m_ModelLoads.m_Model.get()->destroyAnime(ch);
}

void UNITPARTS::changePoseAutoBlend(const char* pose, bool keepMotion) {
    if (pose == nullptr || pose[0] == '\0') {
        return;
    }
    m_Unit->m_AnimeAutoBlend = false;
    m_Unit->m_AnimeAutoBlendCount = 0;
    ChangePoseBlended(this, pose, keepMotion);
}

void UNITPARTS::changeTalkPose(const char* pose, bool loop, bool immediate) {
    if (pose == nullptr || pose[0] == '\0') {
        return;
    }
    if (!immediate) {
        // A talk pose waits for the end of the current loop of the part's animation once.
        Model* model = m_Model.get();
        if (model != nullptr && model->m_StateReady &&
            (model->m_ModelLoads.m_Model.get() == nullptr || model->isAnimeLoopTiming(0))) {
            m_Unit->m_AnimeAutoBlendCount++;
            if (Model* again = m_Model.get()) {
                if (again->m_ModelLoads.m_Model.get() != nullptr) {
                    again->setAnimeFrame(0.0f, 0);
                }
            }
        }
        BTLUNIT* unit = m_Unit;
        if (unit->m_AnimeAutoBlendCount < 2) {
            unit->m_AnimeAutoBlend = true;
            strcpy(m_Unit->m_AnimeAutoBlendPoseName, pose);
            m_Unit->m_AnimeAutoBlendPose = m_Unit->m_AnimeAutoBlendPoseName;
            return;
        }
    }
    ChangePoseBlended(this, pose, loop);
    m_MotionFrame = -1.0f;
}

extern "C" const void* const _ZTVN3wld3chr9ChrHandleE[];

void SetFollowTarget(UNITPARTS* parts, UNITPARTS* target, const char* locator, bool moveOnly) {
    Model* model = parts->m_Model.get();
    if (model == nullptr) {
        return;
    }
    Model* followed = target->m_Model.get();
    if (followed == nullptr || model->m_ModelLoads.m_Model.get() == nullptr || followed->m_ModelLoads.m_Model.get() == nullptr) {
        return;
    }
    chr::FollowParam param;
    union FakeChrHandle {
        util::Handle<chr::Chr> base;
        chr::ChrHandle handle;
        explicit FakeChrHandle(chr::Chr* chr) : base(chr) {}
        ~FakeChrHandle() {}
    } fh(followed);
    // FAKE: clears two flags at once with a volatile access and sets the handle's class by hand, so that the parameters
    // are filled in the original's order.
    *reinterpret_cast<volatile u16*>(&param.keepRelative) = 0;
    *reinterpret_cast<const void**>(&fh) = &_ZTVN3wld3chr9ChrHandleE[2];
    chr::ChrHandle* hp = &fh.handle;
    FAKE_VALUE2(hp, locator);
    param.locator = locator;
    param.keepRelative = false;
    bool only = moveOnly;
    // FAKE: hides the value, so that it is stored after the others.
    FAKE_VALUE(only);
    param.moveOnly = only;
    model->setFollow(*hp, param);
}

// FAKE: noinline: keeps it a function of its own, as in the original.
__attribute__((noinline)) void ClearFollowTarget(UNITPARTS* parts) {
    Model* model = parts->m_Model.get();
    if (model == nullptr || model->m_ModelLoads.m_Model.get() == nullptr || model->m_Ride == nullptr) {
        return;
    }
    model->m_Ride->detach();
    model->m_FollowFlags &= ~chr::FOLLOW_FLAG_HIDDEN;
    // The model is placed by its own position, turn and scale again.
    gfx::Srt& srt = model->m_ModelLoads.m_Model->getSrt();
    srt.m_IsMatrixSet = false;
    srt.m_KeepMatrix = false;
    model->updateRide();
    model->m_HitResultFlags &= ~collision::hit::HIT_MAP_FLOOR_TESTED;
}

void PartsBlurControl(UNITPARTS* parts, u32 flags, const math::Mtx43& mtx, nn::util::Color4u8 color) {
    for (s32 i = PARTS_BLUR_MAX - 1; i > 0; i--) {
        parts->m_Disp.m_BlurWork[i] = parts->m_Disp.m_BlurWork[i - 1];
    }
    UNITPARTS::BlurEntry& entry = parts->m_Disp.m_BlurWork[0];
    entry.flags = flags;
    entry.mtx = mtx;
    entry.alpha = 0.0f;
    entry.color = color;
    memcpy(entry.blurColor[0], parts->m_Disp.m_BlurColor[0], sizeof(entry.blurColor[0]));
    memcpy(entry.blurColor[1], parts->m_Disp.m_BlurColor[1], sizeof(entry.blurColor[1]));
    if ((parts->m_Disp.m_BlurFlags & PARTS_BLUR_FLAG_SKIP_FRAME) &&
        (parts->m_Disp.m_BlurWork[1].flags & BLUR_ENTRY_DRAWN)) {
        entry.flags = flags & ~BLUR_ENTRY_DRAWN;
    }
    Model* model = GetObject(parts->m_Model);
    if (flags & BLUR_ENTRY_DRAWN) {
        // A drawn entry keeps the pose and the motion it was drawn with, and the ones before them.
        entry.anime = entry.pose;
        entry.pose = model->m_ModelLoads.m_AnimeNames[0].c_str();
        gfx::ModelAnim* anim = model->m_ModelLoads.m_Model.get()->getCurrentObj()->m_AnimSet->m_Anims[0].get();
        entry.frame = anim != nullptr && anim->m_FrameCtrl != nullptr ? anim->m_FrameCtrl->m_Frame : 0.0f;
        entry.anime2 = entry.pose2;
        entry.pose2 = model->getMotionName();
    } else {
        gfx::ModelAnim* anim = model->m_ModelLoads.m_Model.get()->getCurrentObj()->m_AnimSet->m_Anims[0].get();
        entry.frame = anim != nullptr && anim->m_FrameCtrl != nullptr ? anim->m_FrameCtrl->m_Frame : 0.0f;
    }
    // Entries that did not move are not drawn.
    math::Vec3 pos0 = parts->m_Disp.m_BlurWork[0].mtx.get_axis_w();
    math::Vec3 pos1 = parts->m_Disp.m_BlurWork[1].mtx.get_axis_w();
    if (math::Vec3Static::Distance(pos0, pos1) < 0.1f) {
        parts->m_Disp.m_BlurWork[0].flags &= ~BLUR_ENTRY_DRAWN;
        parts->m_Disp.m_BlurWork[1].flags &= ~BLUR_ENTRY_DRAWN;
    }
    for (s32 i = 1; i < PARTS_BLUR_MAX - 1; i++) {
        math::Vec3 a = parts->m_Disp.m_BlurWork[i].mtx.get_axis_w();
        math::Vec3 b = parts->m_Disp.m_BlurWork[i + 1].mtx.get_axis_w();
        if (math::Vec3Static::Distance(a, b) < 0.1f) {
            parts->m_Disp.m_BlurWork[i + 1].flags &= ~BLUR_ENTRY_DRAWN;
        }
    }
}

}  // namespace unit
}  // namespace btl
}  // namespace wld
