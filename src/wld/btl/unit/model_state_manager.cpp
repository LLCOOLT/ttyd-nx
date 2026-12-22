// The state machine of a unit's model (wld::btl::unit::ModelStateManager), and the members of
// wld::btl::unit::UNITPARTS that reach the part's model.

#include <string.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>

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

// FAKE: wld::Handle::get() with the handle's serial read into a local, as in the natives of
// src/script/btl/unit_2.cpp that reach a part's model (docs/FAKES.md).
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

// The locator called `name` on the current render object of the part's model, created if there
// is none yet; null without a model, a render object or such a bone.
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

// The statuses whose poses a unit plays, first found first (GameCube TTYD's _status_pose_table).
const s32 s_StatusPoseTable[] = {0x1b, 2, 9, 1, 4, 5, 3};
// The status of no pose (POSETYPE_NORMAL's).
const s32 STATUS_POSE_NONE = 0x21;

// Starts `pose` on the part with its unit's automatic blend if one is running: from the blend's
// frame and with bit 10 of the anime flags.
inline void ChangePoseBlended(UNITPARTS* p, const char* pose, bool loop) {
    BTLUNIT* unit = p->m_Unit;
    if (!unit->m_AnimeAutoBlendEnabled || unit->m_AnimeAutoBlendFirst) {
        ChangePose(p, pose, 0.0f, 3, false, loop);
        p->m_Unit->m_AnimeAutoBlendFirst = false;
    } else {
        ChangePose(p, pose, unit->m_AnimeAutoBlendFrame, 0x403, false, loop);
    }
}

}  // namespace

// 0x71007a3660
const fld::data::ModelData* FindModelBattle(const char* id) {
    fs::ElfFile* file = g_Wld->m_ModelBattleData.getAs<res::ResElf>()->m_File;
    if (file == nullptr) {
        return nullptr;
    }
    const std::unordered_map<std::string_view, void*>& lookup = file->m_Lookup;
    auto it = lookup.find(std::string_view(id));
    if (it != lookup.end() && it->second != nullptr) {
        return static_cast<const fld::data::ModelData*>(it->second);
    }
    const fld::data::ModelData* record =
        static_cast<const fld::data::ModelData*>(file->getSymbol("wld::fld::data::s_modelBattle"));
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

// Names nothing again, the index first (the blur models' handles).
static inline void InvalidateHandle(util::HandleBase& handle) {
    handle.m_Index = util::HANDLE_INDEX_NONE;
    handle.m_Serial = 0;
    handle.m_Type = util::HANDLE_TYPE_NONE;
    handle.m_Object = nullptr;
}

// 0x71007a370c
void DispEntAnime(BTLUNIT* unit) {
    for (UNITPARTS* p = unit->m_Parts; p != nullptr; p = p->m_Next) {
        if (p->m_PoseTable == nullptr || p->m_Data->m_ModelName == nullptr) {
            p->m_Model.assign(nullptr);
            continue;
        }
        const char* model = p->m_Data->m_ModelName;
        strcpy(p->m_PoseName, SearchPoseTable(p->m_PoseTable, POSETYPE_NORMAL));
        if (Model* old = p->m_Model.get()) {
            old->attach();  // slot 2: hands the old model back to its owner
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
        for (s32 i = 0; i < 5; i++) {
            if (Model* old = p->m_BlurModels[i].get()) {
                old->attach();  // slot 2: hands the old model back to its owner
                InvalidateHandle(p->m_BlurModels[i]);
            }
            p->m_BlurModels[i] = g_BattleWork->m_UnitModelManager->entry(nullptr, model);
            if (Model* copy = p->m_BlurModels[i].get()) {
                copy->m_ShadowDisabled = true;
            }
        }
    }
}

// 0x71007a3930
s32 GetStatusPoseType(BTLUNIT* unit) {
    if (unit->m_Attribute & UNITATTR_Corpse) {
        return 0x1b;
    }
    s32 turn;
    s32 power;
    for (s32 type : s_StatusPoseTable) {
        unit->getStatus(type, &turn, &power);
        if (turn != 0) {
            return type;
        }
    }
    return STATUS_POSE_NONE;
}

// 0x71007a3ca4
void BTLUNIT::disp() {
    if (m_KindId == UNITKIND_MARIO_ETC) {
        bool work2NonZero = true;
        switch (m_UnitWork[2].m_Type) {
        case UNITWORK_POINTER:
        case UNITWORK_STRING:
            work2NonZero = m_UnitWork[2].m_Value.i != 0;
            break;
        case UNITWORK_INT:
            work2NonZero = static_cast<s32>(m_UnitWork[2].m_Value.i) != 0;
            break;
        case UNITWORK_FLOAT:
            work2NonZero = static_cast<s32>(m_UnitWork[2].m_Value.f) != 0;
            break;
        default:
            break;
        }
        if (work2NonZero) {
            s32 unitId = m_UnitWork[0].getInt();
            if (BTLUNIT* ref = g_BattleWork->getUnit(unitId)) {
                if ((!IsEventRunning(ref->m_AttackEventContext) || (ref->m_AttackEventMode & 4) != 0) &&
                    !IsEventRunning(ref->m_DamageEventContext)) {
                    math::Vec3 refPos = ref->m_Position;
                    math::Vec3 pos = m_Position;
                    f32 z = refPos.get_z() + 3.0f;
                    f32 y = z > g_BattleWork->m_StageData->m_Depth ? g_BattleWork->m_StageData->m_AudienceAreaHeight : 0.0f;
                    y += ref->m_DispOffset.get_y();
                    switch (m_UnitWork[2].getInt()) {
                    case 2: {
                        math::Vec3 p2;
                        p2 = pos;
                        if (std::fabsf(pos.get_x() - refPos.get_x()) > 10.0f) {
                            if (refPos.get_x() > pos.get_x()) {
                                p2.set_x(pos.get_x() + ((refPos.get_x() - pos.get_x()) - 10.0f));
                            } else {
                                p2.set_x(pos.get_x() - ((pos.get_x() - refPos.get_x()) - 10.0f));
                            }
                        }
                        pos = math::Vec3(p2.get_x(), refPos.get_y(), z);
                        break;
                    }
                    case 3:
                        if (std::fabsf(pos.get_x() - refPos.get_x()) < 1.0f) {
                            m_UnitWork[2] = 1;
                            pos = math::Vec3(refPos.get_x(), y, z);
                        } else if (refPos.get_x() > pos.get_x()) {
                            pos = math::Vec3(pos.get_x() + 1.0f, y, z);
                        } else {
                            pos = math::Vec3(pos.get_x() - 1.0f, y, z);
                        }
                        break;
                    default:
                        pos = math::Vec3(refPos.get_x(), y, z);
                        break;
                    }
                    m_Position = pos;
                }
            }
        }
    }

    m_UnitFlags &= ~UNITFLAG_ColorLvChange;
    f32 lv = m_MoveColorLv;
    f32 target = m_MoveColorLvTarget;
    if (lv != target) {
        m_UnitFlags |= UNITFLAG_ColorLvChange;
        f32 step = 12.0f * pouch::g_PouchData->fieldTimeStep;
        if (target > lv) {
            lv += step;
            if (lv > target) {
                lv = target;
            }
        } else {
            lv -= step;
            if (lv < target) {
                lv = target;
            }
        }
        m_MoveColorLv = lv;
    }

    hpGaugeMain();

    m_BaseStatusMg = 1.0f;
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
                continue;
            }

            const char* poseName = nullptr;
        if (!(parts->m_AnimeFlags & disp::BTL_ANMFLG_DIRECT)) {
            s32 type = GetStatusPoseType(this);
            if (m_KindId == UNITKIND_ENEMY) {
                poseName = SearchPoseTable(parts->m_PoseTable, type);
            } else {
                if (type == STATUS_NORMAL) {
                    if (m_StatusFlags & STATUSFLAG_DANGER) {
                        poseName = FindPose(parts, POSETYPE_DANGER);
                    } else if (m_StatusFlags & STATUSFLAG_PINCH) {
                        poseName = FindPose(parts, POSETYPE_PINCH);
                    }
                }
                if (poseName == nullptr) {
                    poseName = SearchPoseTable(parts->m_PoseTable, type);
                }
                if ((m_StatusFlags & STATUSFLAG_DEFEND) && m_Status.m_SleepTurn == 0 && m_Status.m_StopTurn == 0 &&
                    m_Status.m_FreezeTurn == 0 && m_Status.m_KoTurn == 0 && !(m_StatusFlags & STATUSFLAG_TURN)) {
                    poseName = FindPose(parts, POSETYPE_GUARD);
                }
            }
            getStatus(STATUS_QUICK, &turn, &power);
            if (turn != 0) {
                parts->m_PoseFrameRate = 2.0f;
            } else {
                getStatus(STATUS_SLOW, &turn, &power);
                if (turn != 0) {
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
            if (parts->m_SoundSignalDisabled || (parts->m_AnimeFlags & 0x800)) {
                model->m_ModelLoads.m_Model.get()->disableSoundSignal(true, true);
            } else {
                model->m_ModelLoads.m_Model.get()->enableSoundSignal(true, true);
            }
            u32 oldFlags = parts->m_AnimeFlags;
            parts->m_AnimeFlags = oldFlags & ~(disp::BTL_ANMFLG_CHANGE_TRG | 0x800u);
            if (oldFlags & 0x400u) {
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
            parts->m_Unknown4d0 = 0;
            parts->m_AnimeFlags &= ~(0x400u | disp::BTL_ANMFLG_FORCE_POSE_CHANGE);

            bool hasPaper = false;
            if (!(parts->m_AnimeFlags & disp::BTL_ANMFLG_PERA_DIRECT)) {
                parts->m_DispMode = 1;
                getStatus(STATUS_TRANS, &turn, &power);
                if (turn != 0 || parts->m_Alpha != 0xff) {
                    parts->m_DispMode = 7;
                    hasPaper = true;
                }
            } else {
                parts->m_DispMode = 0;
            }
            if ((parts->m_AnimeFlags &
                 (disp::BTL_ANMFLG_DIRECT | disp::BTL_ANMFLG_DAMAGE | disp::BTL_ANMFLG_COMMAND)) !=
                disp::BTL_ANMFLG_DIRECT) {
                parts->m_DispMode = 1;
                getStatus(STATUS_TRANS, &turn, &power);
                if (turn != 0 || parts->m_Alpha != 0xff) {
                    parts->m_DispMode = 7;
                    hasPaper = true;
                }
                getStatus(STATUS_DODGE, &turn, &power);
                if (turn != 0) {
                    parts->m_DispMode = 4;
                    hasPaper = true;
                }
            }
            if (hasPaper) {
                if (parts->m_Attribute & PARTSATTR_DisablePaperAnim) {
                    parts->m_DispMode = 0;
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

        BTLUNIT* unit = parts->m_Unit;
        if ((unit->m_UnitFlags & (UNITFLAG_Float | UNITFLAG_FloatControl)) ==
                (UNITFLAG_Float | UNITFLAG_FloatControl) &&
            (unit->getStatus(STATUS_DEAD, &turn, &power), turn == 0) &&
            (unit->getStatus(STATUS_FREEZE, &turn, &power), turn == 0) &&
            (unit->getStatus(STATUS_STAN, &turn, &power), turn == 0)) {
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
        getStatus(STATUS_TRANS, &turn, &power);
        if (turn != 0 || (m_Attribute & UNITATTR_Trans)) {
            parts->m_DrawAlpha = (parts->m_DrawAlpha * 128) / 255;
        }
        parts->m_DrawAlpha = (parts->m_Alpha * parts->m_DrawAlpha) / 255;
        parts->m_Red = parts->m_BaseRed;
        parts->m_Green = parts->m_BaseGreen;
        parts->m_Blue = parts->m_BaseBlue;

        if (gfx::ModelAnim* anim = model->m_ModelLoads.m_Model.get()->getObj()->m_AnimSet->m_Anims[0].get()) {
            anim->m_Speed = parts->m_PoseSpeedRate * parts->m_PoseFrameRate * parts->m_MotionSpeed;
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
            if (!(m_Attribute & UNITATTR_Hide) && !(parts->m_AnimeFlags & disp::BTL_ANMFLG_CAPTURE_OUT) &&
                parts->m_Model.get() != nullptr && parts->m_DrawAlpha != 0) {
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

                    math::Vec3 rot = unit->m_Rotate + unit->m_BaseRotate + parts->m_Rotate + parts->m_BaseRotate;
                    f32 rotY = rot.get_y() + 0.0f;
                    math::Vec3 unitScale(vmulq_f32(unit->m_BaseScale._v, unit->m_Scale._v));
                    math::Vec3 unitDisp = unit->m_DispOffset;
                    math::Vec3 unitRotOff = unit->m_RotateOffset;
                    math::Vec3 unitPos = unit->m_Position;
                    math::Vec3 partsScale(vmulq_f32(unitScale._v, parts->m_BaseScale._v));
                    math::Vec3 offsetPos = parts->m_OffsetPos;
                    math::Vec3 partsRotOff = parts->m_RotateOffset;
                    math::Vec3 scale(vmulq_f32(partsScale._v, parts->m_Scale._v));
                    math::Vec3 dispOffset = parts->m_DispOffset;
                    f32 statusMg = unit->m_StatusMg;
                    f32 scaleX = statusMg * scale.get_x();
                    f32 scaleY = statusMg * scale.get_y();
                    f32 scaleZ = scale.get_z();
                    f32 dispScale = ui::g_DispScale;

                    if (model->m_Direction.m_PeraType == 5) {
                        dirAngle -= 90.0f;
                        f32 angle = 0.0f + std::fmodf(std::fmodf(unit->m_RotDir + parts->m_RotDir, 360.0f) + 360.0f,
                                                      360.0f);
                        if (angle != 0.0f) {
                            rotY = math::CorrectDeg(rotY + angle);
                        }
                    } else {
                        f32 rotDir =
                            0.0f + std::fmodf(std::fmodf(unit->m_RotDir + parts->m_RotDir, 360.0f) + 360.0f, 360.0f);
                        f32 rotAngle = 0.0f + std::fmodf(std::fmodf(rotY + rotDir, 360.0f) + 360.0f, 360.0f);
                        if (rotAngle >= 90.0f && rotAngle <= 270.0f) {
                            scaleZ = -scaleZ;
                        }
                    }

                    f32 rotCenterX = (unitRotOff.get_x() + partsRotOff.get_x()) * dispScale;
                    f32 rotCenterY = (unitRotOff.get_y() + partsRotOff.get_y()) * dispScale;
                    f32 rotCenterZ = (unitRotOff.get_z() + partsRotOff.get_z()) * dispScale;

                    if (model->m_Ride != nullptr && model->m_Ride->chr.get() != nullptr) {
                        if (model->m_Ride->moveOnly) {
                            model->m_2ndRot._v = nn::util::neon::VectorSetLanes(rot.get_x(), rotY, rot.get_z());
                            model->m_RotCenter._v = nn::util::neon::VectorSetLanes(rotCenterX, rotCenterY, rotCenterZ);
                            model->m_Scale._v = nn::util::neon::VectorSetLanes(scaleX, scaleY, scaleZ);
                            model->m_Dir = dirAngle;
                            if (parts->m_FirstDisp) {
                                parts->m_FirstDisp = false;
                                model->applyDir(true, false);
                            }
                        }
                    } else {
                        math::Vec3 sumPos = unitPos + offsetPos;
                        math::Vec3 diffDisp = unitDisp - dispOffset;
                        model->m_2ndRot._v = nn::util::neon::VectorSetLanes(rot.get_x(), rotY, rot.get_z());
                        model->m_RotCenter._v = nn::util::neon::VectorSetLanes(rotCenterX, rotCenterY, rotCenterZ);
                        model->m_Position._v = nn::util::neon::VectorSetLanes(
                            dispScale * (unitPos.get_x() + faceSign * offsetPos.get_x()) + dispScale * diffDisp.get_x(),
                            dispScale * (sumPos.get_y() + floatOffsetY) + dispScale * diffDisp.get_y(),
                            dispScale * sumPos.get_z() + dispScale * diffDisp.get_z());
                        model->m_Scale._v = nn::util::neon::VectorSetLanes(scaleX, scaleY, scaleZ);
                        model->m_Dir = dirAngle;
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

                    math::Vec3 scale(vmulq_f32(parts->m_Scale._v, parts->m_BaseScale._v));
                    f32 scaleX;
                    f32 scaleY;
                    if (!(parts->m_Attribute & PARTSATTR_ScaleIndependence)) {
                        scaleX = scale.get_x() * unit->m_StatusMg;
                        scaleY = scale.get_y() * unit->m_StatusMg;
                    } else {
                        scaleX = scale.get_x();
                        scaleY = scale.get_y();
                    }
                    f32 scaleZ = scale.get_z();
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

                    if (model->m_Direction.m_PeraType == 5) {
                        dirAngle -= 90.0f;
                        f32 angle = 0.0f + std::fmodf(std::fmodf(parts->m_RotDir, 360.0f) + 360.0f, 360.0f);
                        if (angle != 0.0f) {
                            rotY = math::CorrectDeg(rotY + angle);
                        }
                    } else {
                        f32 rotDir = 0.0f + std::fmodf(std::fmodf(parts->m_RotDir, 360.0f) + 360.0f, 360.0f);
                        f32 rotAngle = 0.0f + std::fmodf(std::fmodf(rotY + rotDir, 360.0f) + 360.0f, 360.0f);
                        if (rotAngle >= 90.0f && rotAngle <= 270.0f) {
                            scaleZ = -scaleZ;
                        }
                    }

                    f32 rotCenterX = rotOffX * dispScale;
                    f32 rotCenterY = rotOffY * dispScale;
                    f32 rotCenterZ = rotOffZ * dispScale;

                    if (model->m_Ride != nullptr && model->m_Ride->chr.get() != nullptr) {
                        if (model->m_Ride->moveOnly) {
                            model->m_2ndRot._v = nn::util::neon::VectorSetLanes(rot.get_x(), rotY, rot.get_z());
                            model->m_RotCenter._v = nn::util::neon::VectorSetLanes(rotCenterX, rotCenterY, rotCenterZ);
                            model->m_Scale._v = nn::util::neon::VectorSetLanes(scaleX, scaleY, scaleZ);
                            model->m_Dir = dirAngle;
                            if (parts->m_FirstDisp) {
                                parts->m_FirstDisp = false;
                                model->applyDir(true, false);
                            }
                        }
                    } else {
                        math::Vec3 sumPos = partsPos + offsetPos;
                        model->m_2ndRot._v = nn::util::neon::VectorSetLanes(rot.get_x(), rotY, rot.get_z());
                        model->m_RotCenter._v = nn::util::neon::VectorSetLanes(rotCenterX, rotCenterY, rotCenterZ);
                        model->m_Position._v = nn::util::neon::VectorSetLanes(
                            dispScale * sumPos.get_x() - dispScale * dispOffX,
                            dispScale * (sumPos.get_y() + floatOffsetY) - dispScale * dispOffY,
                            dispScale * sumPos.get_z() - dispScale * dispOffZ);
                        model->m_Scale._v = nn::util::neon::VectorSetLanes(scaleX, scaleY, scaleZ);
                        model->m_Dir = dirAngle;
                        if (parts->m_FirstDisp) {
                            parts->m_FirstDisp = false;
                            model->applyDir(true, false);
                        }
                    }
                }

                u32 drawColor;
                std::memcpy(&drawColor, &parts->m_Red, sizeof(u32));
                std::memcpy(&parts->m_DrawColor, &drawColor, sizeof(u32));

                bool isFlash = false;
                bool turnGray = false;
                if (parts->m_AnimeFlags & disp::BTL_ANMFLG_BURNED) {
                    parts->m_AnimeFlags &= ~disp::BTL_ANMFLG_BURNED;
                    parts->m_DamageFlashTimer = 60.0f;
                }
                if (parts->m_DamageFlashTimer > 0.0f) {
                    parts->m_DamageFlashTimer -= pouch::g_PouchData->fieldTimeStep;
                    parts->m_DrawColor.r = 0;
                    parts->m_DrawColor.g = 0;
                    parts->m_DrawColor.b = 0;
                    isFlash = true;
                } else if (!(parts->m_AnimeFlags & disp::BTL_ANMFLG_BLACK)) {
                    if ((~drawColor & 0xffffffu) == 0u) {
                        parts->m_DrawColor.r = static_cast<u8>(static_cast<s32>(unit->m_MoveColorLv * 255.0f / 255.0f));
                        parts->m_DrawColor.g = static_cast<u8>(static_cast<s32>(unit->m_MoveColorLv * 255.0f / 255.0f));
                        parts->m_DrawColor.b = static_cast<u8>(static_cast<s32>(unit->m_MoveColorLv * 255.0f / 255.0f));
                        if ((unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY) &&
                            unit->m_MoveColorLv <= 96.0f) {
                            as::ContextHandle actEndEvent;
                            actEndEvent = unit->m_ActEndEventContext;
                            turnGray = !IsRunningEvent(actEndEvent);
                        }
                    }
                }
                bool isBlack = false;
                if (parts->m_AnimeFlags & disp::BTL_ANMFLG_BLACK) {
                    parts->m_DrawColor.r = 0;
                    parts->m_DrawColor.g = 0;
                    parts->m_DrawColor.b = 0;
                    isBlack = true;
                }

                unit->getStatus(STATUS_POISON, &turn, &power);
                bool isPoison = turn != 0;
                unit->getStatus(STATUS_CHARGE, &turn, &power);
                bool isCharge = turn != 0;

                bool isDodgeEffect = false;
                if (parts->m_DispMode == 4) {
                    unit->getStatus(STATUS_SLEEP, &turn, &power);
                    if (turn == 0) {
                        unit->getStatus(STATUS_STAN, &turn, &power);
                        if (turn == 0) {
                            unit->getStatus(STATUS_FREEZE, &turn, &power);
                            isDodgeEffect = turn == 0;
                        }
                    }
                }

                f32 opacity = parts->m_DispMode == 7 ? 0.5f : 1.0f;
                if (parts->m_DrawAlpha != 0xff) {
                    opacity = static_cast<f32>(parts->m_DrawAlpha) / 255.0f;
                }

                if (model->m_Direction.m_PeraType != 5) {
                    wld::chr::pera_model::SetEffectEnable(&parts->m_Model.get()->m_ModelLoads,
                                                          gfx::models::PeraChara::EFFECT_TYPE_GRAY, turnGray);
                    wld::chr::pera_model::SetEffectEnable(&parts->m_Model.get()->m_ModelLoads,
                                                          static_cast<gfx::models::PeraChara::EffectType>(2), isCharge);
                    if (model->m_ModelLoads.m_Model.get() != nullptr) {
                        model->m_ModelLoads.m_Model.get()->getObj()->setTranslucentOpacity(opacity);
                    }
                    wld::chr::pera_model::SetEffectEnable(
                        &parts->m_Model.get()->m_ModelLoads, static_cast<gfx::models::PeraChara::EffectType>(4),
                        isDodgeEffect);
                    wld::chr::pera_model::SetEffectEnable(&parts->m_Model.get()->m_ModelLoads,
                                                          static_cast<gfx::models::PeraChara::EffectType>(1), isPoison);
                    wld::chr::pera_model::SetEffectEnable(&parts->m_Model.get()->m_ModelLoads,
                                                          static_cast<gfx::models::PeraChara::EffectType>(9), isFlash);
                    if (!isFlash) {
                        wld::chr::pera_model::SetEffectEnable(
                            &parts->m_Model.get()->m_ModelLoads, static_cast<gfx::models::PeraChara::EffectType>(9),
                            isBlack);
                    }
                }

                const nn::util::MatrixRowMajor4x3fType& worldMtx =
                    model->m_ModelLoads.m_Model.get()->getSrt().m_WorldMatrix;
                if (parts->m_Attribute & PARTSATTR_BlurOn) {
                    math::Mtx43 mtx;
                    std::memcpy(&mtx, &worldMtx, sizeof(mtx));
                    PartsBlurControl(parts, 1, mtx, parts->m_DrawColor);
                } else {
                    math::Mtx43 mtx;
                    std::memcpy(&mtx, &worldMtx, sizeof(mtx));
                    PartsBlurControl(parts, 0, mtx, parts->m_DrawColor);
                }
            }

            if (parts->m_Attribute & PARTSATTR_BlurOn) {
                parts->m_Unit->getStatus(STATUS_POISON, &turn, &power);
                bool blurPoison = turn != 0;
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
                    blurModel->m_ModelLoads.m_Model.get()->setAnimeFrame(blurWork.frame, 0);
                    if (gfx::ModelAnim* blurAnim =
                            blurModel->m_ModelLoads.m_Model.get()->getObj()->m_AnimSet->m_Anims[0].get()) {
                        blurAnim->m_Speed = 0.0f;
                    }
                    blurModel->disableShadow();

                    if (!(blurWork.flags & 1)) {
                        continue;
                    }
                    u32 rgba;
                    std::memcpy(&rgba, &blurWork.color, sizeof(u32));
                    u8 rgbaR = rgba & 0xff;
                    u8 rgbaG = (rgba >> 8) & 0xff;
                    u8 rgbaB = (rgba >> 16) & 0xff;
                    u8 rgbaA = (rgba >> 24) & 0xff;
                    u8 alpha = (((5 - i) * blurWork.blurColor[0][3] / 5 +
                                 static_cast<u32>(i) * blurWork.blurColor[1][3] / 5) &
                                0xff) *
                               rgbaA / 255;
                    if (alpha == 0) {
                        continue;
                    }
                    u8 c0b = blurWork.blurColor[0][2];
                    u8 c0g = blurWork.blurColor[0][1];
                    u8 c1b = blurWork.blurColor[1][2];
                    u8 c1g = blurWork.blurColor[1][1];
                    u8 c0r = blurWork.blurColor[0][0];
                    u8 c1r = blurWork.blurColor[1][0];
                    wld::chr::pera_model::SetEffectEnable(
                        &blurModel->m_ModelLoads, static_cast<gfx::models::PeraChara::EffectType>(1), blurPoison);
                    blurModel->show();
                    if (blurModel->m_ModelLoads.m_Model.get() != nullptr) {
                        blurModel->m_ModelLoads.m_Model.get()->getObj()->setTranslucentOpacity(
                            static_cast<f32>(alpha) / 255.0f);
                    }
                    if (blurModel->m_ModelLoads.m_Model.get() != nullptr) {
                        s32 b0 = (5 - i) * c0b;
                        u32 b1 = static_cast<u32>(i) * c1b;
                        s32 g0 = (5 - i) * c0g;
                        s32 r0 = (5 - i) * c0r;
                        u32 g1 = static_cast<u32>(i) * c1g;
                        u32 r1 = static_cast<u32>(i) * c1r;
                        s32 bd0 = b0 / 5;
                        u32 bd1 = b1 / 5;
                        s32 gd0 = g0 / 5;
                        s32 rd0 = r0 / 5;
                        u32 gd1 = g1 / 5;
                        u32 rd1 = r1 / 5;
                        u8 b = ((bd0 + bd1) & 0xff) * rgbaB / 255;
                        u8 g = ((gd0 + gd1) & 0xff) * rgbaG / 255;
                        u8 r = ((rd0 + rd1) & 0xff) * rgbaR / 255;
                        math::Vec3 blendColor(nn::util::neon::VectorSetLanes(
                            static_cast<f32>(r) / 255.0f, static_cast<f32>(g) / 255.0f,
                            static_cast<f32>(b) / 255.0f));
                        if (gfx::ModelTranslucentComponent* translucent =
                                gfx::FindComponent<gfx::ModelTranslucentComponent>(
                                    blurModel->m_ModelLoads.m_Model.get()->getObj())) {
                            translucent->m_Ctrl->m_BlendColor = blendColor;
                        }
                    }
                    math::Mtx43 mtx;
                    std::memcpy(&mtx._m.val[1], &blurWork.mtx._m.val[1], sizeof(float32x4_t));
                    std::memcpy(&mtx._m.val[2], &blurWork.mtx._m.val[2], sizeof(float32x4_t));
                    std::memcpy(&mtx._m.val[0], &blurWork.mtx._m.val[0], sizeof(float32x4_t));
                    mtx._m.val[3] = vaddq_f32(float32x4_t{0.0f, 0.0f, static_cast<f32>(i + 1) * -0.1f, 0.0f},
                                              blurWork.mtx._m.val[3]);
                    blurModel->m_ModelLoads.m_Model.get()->getSrt().setWorldMatrix(mtx);
                    blurModel->m_ModelLoads.m_Model.get()->getSrt().m_KeepMatrix = true;
                }
            }
        }

            if (m_Attribute & UNITATTR_NoShadow) {
                // FAKE: [[clang::nomerge]] (docs/FAKES.md): keeps both disableShadow() calls separate
                // as in main (0x7a6380, 0x7a6394); SimplifyCFG merges them otherwise.
                [[clang::nomerge]] model->disableShadow();
            } else if (parts->m_Attribute & PARTSATTR_ShadowOff) {
                // FAKE: [[clang::nomerge]] (docs/FAKES.md)
                [[clang::nomerge]] model->disableShadow();
            } else {
                model->enableShadow();
            }
        }
        parts->soundSignalMain();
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
                    pos = body->m_Model.get()->m_Placement->m_Position / ui::g_DispScale;
                } else {
                    pos = m_Position;
                }
                pos.set_y(pos.get_y() + (m_StatusMg * static_cast<f32>(m_Height) + 5.0f));
                pos.set_z(pos.get_z() - 10.0f);
                m_StolenItemIcon.get()->m_Position = pos * ui::g_DispScale;
                m_StolenItemIcon.get()->show();
            }
        }
    } else {
        if (item::Item* icon = m_StolenItemIcon.get()) {
            icon->attach();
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
            icon->attach();
            InvalidateHandle(m_PossessionItemIcon);
        }
    }
}

// 0x71007a6650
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
        // FIXME: m_ItemManager is declared a chr::Manager in BattleWork.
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
        // The mask written out, not `pos /= ui::g_DispScale`: through the member operator the masked
        // lanes reach the merge as integers and the base offset becomes the add's first operand.
        pos._v = nn::util::neon::VectorMaskW(vmulq_n_f32(pos._v, 1.0f / ui::g_DispScale));
    } else {
        pos = unit->m_Position;
    }
    pos += unit->m_PositionItemBaseOffset;
    pos += unit->m_PositionItemOffset;
    // FAKE: (docs/FAKES.md) main rebuilds (x, y, z, 0) from the sum before the scale with four `ext`s:
    // a shuffle taking x and w from the w-cleared sum and y, z from the sum itself.
    float32x4_t lanes = pos._v;
    float32x4_t xyz0 = vsetq_lane_f32(0.0f, lanes, 3);
    math::Vec3 disp(__builtin_shufflevector(xyz0, lanes, 0, 5, 6, 3));
    unit->m_PossessionItemIcon.get()->m_Position = disp * ui::g_DispScale;
    unit->m_PossessionItemIcon.get()->show();
}

// 0x71007a6908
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

// 0x71007a69e8
void UNITPARTS::changePoseCh(s32 ch, const char* pose, bool force) {
    if (ch == 0) {
        ChangePose(this, pose, 0.0f, 3, false, force);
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

// 0x71007a6b80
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

// 0x71007a6c48
void UNITPARTS::changePoseAutoBlend(const char* pose, bool keepMotion) {
    if (pose == nullptr || pose[0] == '\0') {
        return;
    }
    m_Unit->m_AnimeAutoBlend = false;
    m_Unit->m_AnimeAutoBlendCount = 0;
    ChangePoseBlended(this, pose, keepMotion);
}

// 0x71007a6d78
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

// 0x71007a6ff8
void SetFollowTarget(UNITPARTS* parts, UNITPARTS* target, const char* locator, bool ignoreHit) {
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
    *reinterpret_cast<volatile u16*>(&param.keepRelative) = 0;
    *reinterpret_cast<const void**>(&fh) = &_ZTVN3wld3chr9ChrHandleE[2];
    chr::ChrHandle* hp = &fh.handle;
    asm("" : "+r"(hp), "+r"(locator));
    param.locator = locator;
    param.keepRelative = false;
    bool ign = ignoreHit;
    asm("" : "+r"(ign));
    param.ignoreHit = ign;
    model->setFollow(*hp, param);
}

// 0x71007a7178
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void ClearFollowTarget(UNITPARTS* parts) {
    Model* model = parts->m_Model.get();
    if (model == nullptr || model->m_ModelLoads.m_Model.get() == nullptr || model->m_Ride == nullptr) {
        return;
    }
    model->m_Ride->detach();
    model->m_FollowFlags &= ~0x4000000u;
    // The model's transform is built from its orders again.
    gfx::Srt& srt = model->m_ModelLoads.m_Model->getSrt();
    srt.m_IsMatrixSet = false;
    srt.m_KeepMatrix = false;
    model->updateRide();
    model->m_HitResultFlags &= ~0x1000000u;
}

// 0x71007a7250
void PartsBlurControl(UNITPARTS* parts, u32 flags, const math::Mtx43& mtx, nn::util::Color4u8 color) {
    for (s32 i = 4; i > 0; i--) {
        parts->m_Disp.m_BlurWork[i] = parts->m_Disp.m_BlurWork[i - 1];
    }
    UNITPARTS::BlurEntry& entry = parts->m_Disp.m_BlurWork[0];
    entry.flags = flags;
    entry.mtx = mtx;
    entry.alpha = 0.0f;
    entry.color = color;
    memcpy(entry.blurColor[0], parts->m_Disp.m_BlurColor[0], sizeof(entry.blurColor[0]));
    memcpy(entry.blurColor[1], parts->m_Disp.m_BlurColor[1], sizeof(entry.blurColor[1]));
    if ((parts->m_Disp.m_BlurFlags & 1) && (parts->m_Disp.m_BlurWork[1].flags & 1)) {
        entry.flags = flags & ~1u;
    }
    Model* model = GetObject(parts->m_Model);
    if (flags & 1) {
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
        parts->m_Disp.m_BlurWork[0].flags &= ~1u;
        parts->m_Disp.m_BlurWork[1].flags &= ~1u;
    }
    for (s32 i = 1; i < 4; i++) {
        math::Vec3 a = parts->m_Disp.m_BlurWork[i].mtx.get_axis_w();
        math::Vec3 b = parts->m_Disp.m_BlurWork[i + 1].mtx.get_axis_w();
        if (math::Vec3Static::Distance(a, b) < 0.1f) {
            parts->m_Disp.m_BlurWork[i + 1].flags &= ~1u;
        }
    }
}

}  // namespace unit
}  // namespace btl
}  // namespace wld
