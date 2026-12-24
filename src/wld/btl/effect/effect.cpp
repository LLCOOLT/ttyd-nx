// A battle effect (wld::btl::effect::Effect): one eft effect the battle places, names, makes
// follow a unit, a part, an item or a map object, and animates.

#include "wld/btl/effect.h"

#include <cmath>
#include <cstddef>
#include <cstring>

#include "eft/effect.h"
#include "eft/emitter.h"
#include "eft/manager.h"
#include "eft/sound_signal.h"
#include "fake.h"
#include "gfx/anim/anim_set.h"
#include "gfx/camera.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/effect_model_obj.h"
#include "math/angle.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "pouch/pouch.h"
#include "sys/time/manager.h"
#include "wld/base/model.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
#include "wld/btl/item/item.h"
#include "wld/btl/mobj/mobj.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/btl/unit/model.h"
#include "wld/btl/unit/parts.h"
#include "wld/chr/chr.h"

namespace eft {
/** Sets the draw view flags of every emitter of `effect`. */
void SetDrawViewFlag(Effect* effect, s32 flag);
}  // namespace eft

namespace wld {
namespace btl {
namespace effect {

static eft::ModelEmitter* FindModelEmitter(eft::Effect* effect);

namespace {

// The order the axes of an effect turn in (chr::ROTATE_ZXY).
const s32 ROTATE_ORDER_DEFAULT = 3;

/** The animation on channel `ch` of the model the effect shows, or null. */
gfx::ModelAnim* GetAnime(const Effect* effect, s32 ch) {
    if (!effect->m_Handle.isValid()) {
        return nullptr;
    }
    eft::ModelEmitter* emitter = FindModelEmitter(effect->m_Handle.m_Effect);
    if (emitter == nullptr) {
        return nullptr;
    }
    return emitter->m_Model->m_AnimSet->m_Anims[ch].get();
}

/** The handle of `object`, or an empty one when it is null or has no slot. */
util::HandleBase HandleOf(HandlePtr* object) {
    util::HandleBase handle;
    handle.assign(object);
    return handle;
}

/** The handle of `object`, which is not null (the item and mobj setters test it before). */
util::HandleBase HandleOfObject(HandlePtr* object) {
    HandlePtr* cached = nullptr;
    u64 serial = 0;
    u32 index = util::HANDLE_INDEX_NONE;
    u32 type = util::HANDLE_TYPE_NONE;
    u32 slotIndex = object->m_Index;
    if (slotIndex != util::HANDLE_INDEX_NONE) {
        util::HandleSlot& slot = util::g_HandleSlots[object->m_Type][slotIndex];
        if (slot.object == object) {
            index = slotIndex;
            serial = slot.serial;
            type = object->m_Type;
            cached = object;
        }
    }
    util::HandleBase handle;
    handle.m_Serial = serial;
    handle.m_Index = index;
    handle.m_Type = type;
    handle.m_Object = cached;
    return handle;
}

/** The handle of a unit's part (setFollowParts). */
util::HandleBase HandleOfParts(HandlePtr* object) {
    HandlePtr* cached = nullptr;
    u64 serial = 0;
    u32 type = util::HANDLE_TYPE_NONE;
    u32 index = util::HANDLE_INDEX_NONE;
    u32 slotIndex = object->m_Index;
    if (slotIndex != util::HANDLE_INDEX_NONE) {
        util::HandleSlot& slot = util::g_HandleSlots[object->m_Type][slotIndex];
        if (slot.object == object) {
            index = slotIndex;
            serial = slot.serial;
            type = object->m_Type;
            cached = object;
        }
    }
    util::HandleBase handle;
    handle.m_Serial = serial;
    handle.m_Index = index;
    handle.m_Type = type;
    handle.m_Object = cached;
    return handle;
}

}  // namespace

Effect::Effect(Manager* manager)
    : HandlePtr(HANDLE_TYPE_WORLD), m_BattleWork(manager->m_BattleWork), m_Manager(manager) {
    std::memset(m_Name, 0, sizeof(m_Name) + sizeof(m_Label) + sizeof(m_IsEnd));
    std::strcpy(m_Name, "noname");
    for (s32 i = 0; i < 16; i++) {
        m_AnimeNames[i][0] = '\0';
    }
}

Effect::~Effect() {
    eft::Effect* effect = m_Handle.m_Effect;
    if (effect != nullptr && effect->m_Id == m_Handle.m_Id) {
        eft::g_Manager->killEffect(effect);
        m_Handle.m_Effect = nullptr;
    }
}

const EffectType* Effect::getType() {
    return GetStaticType();
}

/** Ends the effect once it has played or what it follows is gone. */
void Effect::checkEnd() {
    if (m_IsEnd) {
        return;
    }
    // The effect ends with what it follows.
    if (m_FollowEffectOn && m_FollowEffect.util::HandleBase::get() == nullptr) {
        m_IsEnd = true;
    }
    if (m_FollowUnitOn && m_FollowUnit.util::HandleBase::get() == nullptr) {
        m_IsEnd = true;
    }
    if (m_FollowPartsOn && m_FollowParts.util::HandleBase::get() == nullptr) {
        m_IsEnd = true;
    }
    if (m_FollowUIOn && m_FollowUI.util::HandleBase::get() == nullptr) {
        m_IsEnd = true;
    }
    if (m_FollowMapOn && m_FollowMap.util::HandleBase::get() == nullptr) {
        m_IsEnd = true;
    }
    if (m_FollowItemOn && m_FollowItem.util::HandleBase::get() == nullptr) {
        m_IsEnd = true;
    }
    if (m_FollowMobjOn && m_FollowMobj.util::HandleBase::get() == nullptr) {
        m_IsEnd = true;
    }
    // Its time runs out at the field's pace, then the eft effect fades.
    if (m_LifeTime > 0.0f) {
        m_LifeTime -= sys::time::g_TimeManager->m_Timers[3].m_Rate;
        if (m_LifeTime <= 0.0f && m_Handle.isValid()) {
            eft::g_Manager->fadeEffect(m_Handle.m_Effect);
            m_Handle.m_Effect = nullptr;
        }
    }
    if (!m_Handle.isValid()) {
        m_IsEnd = true;
    }
}

void Effect::kill() {
    if (m_Handle.isValid()) {
        eft::g_Manager->fadeEffect(m_Handle.m_Effect);
        m_Handle.m_Effect = nullptr;
    }
}

static_assert(offsetof(Effect, m_FollowHidden) == 0x7e2, "m_FollowHidden offset");
static_assert(offsetof(Effect, m_Hidden) == 0xc02, "m_Hidden offset");
static_assert(offsetof(Effect, m_FollowMtx) == 0xc20, "m_FollowMtx offset");
static_assert(offsetof(Effect, m_UseFollowMtx) == 0xc60, "m_UseFollowMtx offset");
static_assert(offsetof(Effect, m_FollowEffectLocator) == 0xc90, "m_FollowEffectLocator offset");
static_assert(offsetof(Effect, m_FollowUnitDisable) == 0xcc4, "m_FollowUnitDisable offset");
static_assert(offsetof(Effect, m_FollowUILocator) == 0xd18, "m_FollowUILocator offset");
static_assert(offsetof(Effect, m_FollowMapLocator) == 0xd48, "m_FollowMapLocator offset");
static_assert(offsetof(Effect, m_FollowRotate) == 0xdf0, "m_FollowRotate offset");

/** The world matrix of the bone `locator` follows. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
inline math::Mtx43 __attribute__((always_inline)) LocatorWorldMtx(const gfx::lct::Locator* locator) {
    return math::Mtx43(locator->m_Skeleton->GetWorldMtxArray()[locator->m_BoneIndex]._m);
}

namespace {

/** Whether the locator and its bone are shown. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
inline bool __attribute__((always_inline)) IsLocatorVisible(const gfx::lct::Locator* locator) {
    if (!locator->m_IsVisible) {
        return false;
    }
    const nn::g3d::ModelObj* g3dModel =
        static_cast<const nn::g3d::ModelObj*>(locator->m_Manager->m_Model->getG3dModel());
    bool boneVisible = g3dModel->IsBoneVisible(locator->m_BoneIndex);
    bool shownByScale = locator->m_IsShownByScale;
    return boneVisible && shownByScale;
}

/** The identity matrix. */
// FAKE: flatten: the original inlines math::Mtx43::Identity where the effect follows a locator, and calls it where it
// follows a model.
__attribute__((always_inline, flatten)) inline const math::Mtx43& IdentityFlat() {
    return math::Mtx43::Identity();
}

/** The matrix of an effect that follows `world`: its offset, its scale and its turn on top. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
template <bool InlineIdentity>
inline math::Mtx43 __attribute__((always_inline)) CalcFollowMatrix(const Effect* self,
                                                                   math::Mtx43 world) {
    math::Mtx43 trans = InlineIdentity ? IdentityFlat() : math::Mtx43::Identity();
    trans.SetTranslate(self->m_FollowPos);
    math::Mtx43 scale = math::Mtx43::MakeScale(math::Vec3(self->m_FollowScaleRate.get_x(),
                                                          self->m_FollowScaleRate.get_y(),
                                                          self->m_FollowScaleRate.get_z()));
    math::Mtx43 rot = math::Mtx43::MakeRotation(
        math::Vec3(self->m_FollowRotate.get_x() * (math::PI / 180.0f),
                   self->m_FollowRotate.get_y() * (math::PI / 180.0f),
                   self->m_FollowRotate.get_z() * (math::PI / 180.0f)));
    return scale * rot * trans * world;
}

/** dst = src. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
inline void __attribute__((always_inline)) SetMtx43(math::Mtx43& dst, math::Mtx43 src) {
    dst = src;
}

/** Runs the model's animation unless it already ran this frame. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
inline void __attribute__((always_inline)) CalcAnimOnce(gfx::models::DefaultObj* obj) {
    if (!obj->m_SkipsAnim) {
        obj->calcAnim();
        obj->m_SkipsAnim = true;
    }
}

/** Where a locator is in the world. */
inline math::Vec3 LocatorWorldPos(const gfx::lct::Locator* locator) {
    return math::Vec3(reinterpret_cast<const nn::util::Vector3f&>(locator->m_WorldPos));
}

/** dst = src. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
inline void __attribute__((always_inline)) SetVec3(math::Vec3& dst, math::Vec3 src) {
    dst = src;
}

/** `deg` in 0 to 360. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
inline f32 __attribute__((always_inline)) WrapDeg360(f32 deg) {
    return 0.0f + std::fmod(std::fmod(deg, 360.0f) + 360.0f, 360.0f);
}

/** Whether the followed effect is neither behind the stage nor hidden. */
inline bool IsTargetNotHidden(const Effect* target) {
    bool isBehind = target->m_IsBehind;
    bool hidden = target->m_Hidden;
    return !isBehind && !hidden;
}

/** Whether the followed effect is shown and was not hidden by what it follows itself. */
inline bool IsTargetFollowVisible(const Effect* target) {
    bool visible = target->m_Visible;
    bool followHidden = target->m_FollowHidden;
    return visible && !followHidden;
}

}  // namespace

void Effect::update() {
    if (m_IsEnd) {
        return;
    }

    bool hiddenByFollow = false;

    if (m_FollowEffectOn) {
        Effect* target = static_cast<Effect*>(m_FollowEffect.util::HandleBase::get());
        const gfx::lct::Locator* locator;
        if (target != nullptr) {
            if (m_FollowEffectIgnoreVisible) {
                locator = m_FollowEffectLocator;
                if (locator == nullptr) {
                    goto fe_target_copy;
                }
                if (m_FollowEffectPosOnly) {
                    goto fe_loc_pos;
                }
                goto fe_loc_mtx;
            } else {
                bool targetVisible = IsTargetFollowVisible(target);
                bool notHidden = IsTargetNotHidden(target);
                if (notHidden && targetVisible) {
                    if (m_FollowEffectLocator == nullptr) {
                        goto fe_target_copy;
                    }
                    if (IsLocatorVisible(m_FollowEffectLocator)) {
                        locator = m_FollowEffectLocator;
                        if (m_FollowEffectPosOnly) {
                            goto fe_loc_pos;
                        }
                        goto fe_loc_mtx;
                    }
                }
                hiddenByFollow = true;
                goto after_follow_effect;
            }
        fe_loc_pos:
            SetVec3(m_Position, LocatorWorldPos(locator));
            m_UseFollowMtx = false;
            hiddenByFollow = false;
            goto after_follow_effect;
        fe_loc_mtx:
            m_FollowMtx = CalcFollowMatrix<true>(this, LocatorWorldMtx(locator));
            m_UseFollowMtx = true;
            hiddenByFollow = false;
            goto after_follow_effect;
        fe_target_copy:
            if (m_FollowEffectPosOnly) {
                SetVec3(m_Position, target->m_Position);
                m_UseFollowMtx = false;
                hiddenByFollow = false;
            } else {
                math::Vec3 pos = target->m_Position;
                math::Vec3 off = target->m_DispOffsetPos;
                math::Vec3 rot = target->m_Rot;
                math::Vec3 scale = target->m_Scale;
                SetVec3(m_Position, pos);
                SetVec3(m_DispOffsetPos, off);
                SetVec3(m_Rot, rot);
                SetVec3(m_Scale, scale);
                m_UseFollowMtx = false;
                hiddenByFollow = false;
            }
        }
    }
after_follow_effect:

    if (m_FollowUnitOn) {
        unit::BTLUNIT* unit = static_cast<unit::BTLUNIT*>(m_FollowUnit.util::HandleBase::get());
        if (unit != nullptr && !m_FollowUnitDisable) {
            bool hidden = hiddenByFollow;
            if (!m_FollowUnitIgnoreVisible && (unit->m_Attribute & unit::UNITATTR_DispOff)) {
                hidden = true;
            }
            if (hidden) {
                hiddenByFollow = true;
            } else {
                math::Vec3 unitPos;
                unitPos = unit->m_Position;
                math::Vec3 pos = m_FollowPos + unitPos * ui::g_DispScale;
                if (m_FollowUnitPosOnly) {
                    SetVec3(m_Position, pos);
                } else {
                    math::Vec3 scale(vmulq_f32(unit->m_Scale._v, m_FollowScaleRate._v));
                    math::Vec3 unitRot = unit->m_Rotate;
                    f32 rx = WrapDeg360(unitRot.get_x() + m_FollowRotate.get_x());
                    f32 dirY = unit->m_FaceDirection < 0    ? 90.0f
                               : unit->m_FaceDirection == 0 ? 360.0f
                                                            : 270.0f;
                    f32 ry = WrapDeg360(m_FollowRotate.get_y() + dirY);
                    f32 rz = WrapDeg360(unitRot.get_z() + m_FollowRotate.get_z());
                    SetVec3(m_Position, pos);
                    SetVec3(m_Rot, math::Vec3(rx, ry, rz));
                    // FAKE: (x, y, z, 0) put together from two vectors, as in the original (see UILevelUp::draw).
                    float32x4_t xw = vsetq_lane_f32(0.0f, __builtin_shufflevector(scale._v, scale._v, 0, -1, -1, -1), 3);
                    m_Scale._v = __builtin_shufflevector(xw, scale._v, 0, 5, 6, 3);
                }
                hiddenByFollow = false;
                m_UseFollowMtx = false;
            }
        }
    }

    if (m_FollowPartsOn) {
        unit::UNITPARTS* parts = static_cast<unit::UNITPARTS*>(m_FollowParts.util::HandleBase::get());
        if (parts != nullptr) {
            unit::BTLUNIT* unit = parts->m_Unit;
            if (m_FollowPartsIgnoreVisible
                    ? hiddenByFollow
                    : ((parts->m_Attribute & unit::PARTSATTR_DispOff) ||
                       ((unit->m_Attribute & unit::UNITATTR_DispOff) || hiddenByFollow))) {
                hiddenByFollow = true;
            } else if (m_FollowPartsLocator != nullptr) {
                if (!m_FollowPartsIgnoreVisible && !IsLocatorVisible(m_FollowPartsLocator)) {
                    hiddenByFollow = true;
                } else {
                    if (m_FollowPartsCalcAnim) {
                        CalcAnimOnce(parts->m_Model->m_ModelLoads.m_Model->getObj());
                    }
                    if (m_FollowPartsPosOnly) {
                        SetVec3(m_Position, LocatorWorldPos(m_FollowPartsLocator) + m_FollowPos);
                        hiddenByFollow = false;
                        m_UseFollowMtx = false;
                    } else {
                        m_FollowMtx =
                            CalcFollowMatrix<true>(this, LocatorWorldMtx(m_FollowPartsLocator));
                        hiddenByFollow = false;
                        m_UseFollowMtx = true;
                    }
                }
            } else if (m_FollowPartsPosOnly) {
                f32 x, y, z;
                if (parts->m_Attribute & unit::PARTSATTR_Independence) {
                    x = parts->m_Position.get_x();
                    y = parts->m_Position.get_y();
                    z = parts->m_Position.get_z();
                } else {
                    unit::BTLUNIT* owner = parts->m_Unit;
                    f32 ux = owner->m_Position.get_x();
                    f32 uy = owner->m_Position.get_y();
                    f32 uz = owner->m_Position.get_z();
                    f32 ox = parts->m_OffsetPos.get_x();
                    f32 oy = parts->m_OffsetPos.get_y();
                    f32 oz = parts->m_OffsetPos.get_z();
                    x = ux + ox * owner->m_FaceDirection;
                    y = uy + oy;
                    z = uz + oz;
                }
                SetVec3(m_Position, math::Vec3(x, y, z));
                hiddenByFollow = false;
                m_UseFollowMtx = false;
            } else {
                if (parts->m_Model.get()->m_ModelLoads.m_Model.get() != nullptr) {
                    gfx::Srt& srt = parts->m_Model->m_ModelLoads.m_Model->getSrt();
                    srt.update();
                    m_FollowMtx = CalcFollowMatrix<false>(
                        this,
                        math::Mtx43(parts->m_Model->m_ModelLoads.m_Model->getSrt().m_WorldMatrix._m));
                    hiddenByFollow = false;
                    m_UseFollowMtx = true;
                } else {
                    hiddenByFollow = false;
                }
            }
        }
    }

    if (m_FollowUIOn) {
        ui::UIModel* uiModel =
            ui::DynamicCast<ui::UIModel>(static_cast<ui::UIBase*>(m_FollowUI.util::HandleBase::get()));
        if (uiModel != nullptr) {
            bool hidden = hiddenByFollow;
            if (!m_FollowUIIgnoreVisible && !uiModel->isShow()) {
                hidden = true;
            }
            if (hidden) {
                hiddenByFollow = true;
            } else if (m_FollowUILocator != nullptr) {
                if (!m_FollowUIIgnoreVisible && !IsLocatorVisible(m_FollowUILocator)) {
                    hiddenByFollow = true;
                } else {
                    if (m_FollowUICalcAnim) {
                        if (!uiModel->getModel()->getObj()->m_SkipsAnim) {
                            gfx::models::DefaultObj* obj = uiModel->getModel()->getObj();
                            obj->calcAnim();
                            obj->m_SkipsAnim = true;
                        }
                    }
                    if (m_FollowUIPosOnly) {
                        SetVec3(m_Position, LocatorWorldPos(m_FollowUILocator));
                        hiddenByFollow = false;
                        m_UseFollowMtx = false;
                    } else {
                        m_FollowMtx =
                            CalcFollowMatrix<true>(this, LocatorWorldMtx(m_FollowUILocator));
                        hiddenByFollow = false;
                        m_UseFollowMtx = true;
                    }
                }
            } else if (m_FollowUIPosOnly) {
                SetVec3(m_Position, uiModel->m_Position);
                hiddenByFollow = false;
                m_UseFollowMtx = false;
            } else {
                if (uiModel->getModel() != nullptr) {
                    gfx::Srt& srt = uiModel->getModel()->getSrt();
                    srt.update();
                    m_FollowMtx = CalcFollowMatrix<false>(
                        this, math::Mtx43(uiModel->getModel()->getSrt().m_WorldMatrix._m));
                    hiddenByFollow = false;
                    m_UseFollowMtx = true;
                } else {
                    hiddenByFollow = false;
                }
            }
        }
    }

    if (m_FollowMapOn) {
        chr::Chr* chr = static_cast<chr::Chr*>(m_FollowMap.util::HandleBase::get());
        if (chr != nullptr) {
            bool hidden = hiddenByFollow;
            if (!m_FollowMapIgnoreVisible && !chr->isVisible()) {
                hidden = true;
            }
            if (hidden) {
                hiddenByFollow = true;
            } else {
                if (m_FollowMapLocator != nullptr) {
                    if (m_FollowMapPosOnly) {
                        SetVec3(m_Position, LocatorWorldPos(m_FollowMapLocator));
                        hiddenByFollow = false;
                        m_UseFollowMtx = false;
                    } else {
                        SetMtx43(m_FollowMtx, LocatorWorldMtx(m_FollowMapLocator));
                        hiddenByFollow = false;
                        m_UseFollowMtx = true;
                    }
                } else if (m_FollowMapPosOnly) {
                    SetVec3(m_Position, chr->m_Position);
                    hiddenByFollow = false;
                    m_UseFollowMtx = false;
                } else {
                    wld::base::Model* model = chr->m_ModelLoads.m_Model.get();
                    if (model != nullptr) {
                        SetMtx43(m_FollowMtx, math::Mtx43(model->getSrt().m_WorldMatrix._m));
                        hiddenByFollow = false;
                        m_UseFollowMtx = true;
                    } else {
                        hiddenByFollow = false;
                    }
                }
            }
        }
    }

    if (m_FollowItemOn) {
        item::Item* item = static_cast<item::Item*>(m_FollowItem.util::HandleBase::get());
        if (item != nullptr) {
            if (!m_FollowItemLocatorName.empty() || m_FollowItemLocatorName != "") {
                m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
                wld::base::Model* model = item->m_ModelLoads.m_Model.operator->();
                gfx::models::DefaultObj* obj = model->getCurrentObj();
                if (obj != nullptr) {
                    const char* name = m_FollowItemLocatorName.c_str();
                    m_FollowItemLocator = obj->m_Locators->find(name);
                    gfx::models::DefaultObj* cur = item->m_ModelLoads.m_Model->getObj();
                    cur->calcAnim();
                    cur->m_SkipsAnim = true;
                    m_FollowItemLocatorName = "";
                }
            } else {
                if (m_FollowItemLocator != nullptr) {
                    if (m_FollowItemPosOnly) {
                        SetVec3(m_Position, LocatorWorldPos(m_FollowItemLocator));
                        m_UseFollowMtx = false;
                    } else {
                        SetMtx43(m_FollowMtx, LocatorWorldMtx(m_FollowItemLocator));
                        m_UseFollowMtx = true;
                    }
                } else if (m_FollowItemPosOnly) {
                    SetVec3(m_Position, item->m_Position);
                    m_UseFollowMtx = false;
                } else {
                    wld::base::Model* model = item->m_ModelLoads.m_Model.get();
                    if (model != nullptr) {
                        SetMtx43(m_FollowMtx, math::Mtx43(model->getSrt().m_WorldMatrix._m));
                        m_UseFollowMtx = true;
                    }
                }
                if (!m_FollowItemIgnoreVisible) {
                    hiddenByFollow |= !item->isVisible();
                }
            }
        }
    }

    if (m_FollowMobjOn) {
        mobj::Mobj* mobj = static_cast<mobj::Mobj*>(m_FollowMobj.util::HandleBase::get());
        if (mobj != nullptr) {
            if (!m_FollowMobjLocatorName.empty() || m_FollowMobjLocatorName != "") {
                m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
                wld::base::Model* model = mobj->m_ModelLoads.m_Model.operator->();
                gfx::models::DefaultObj* obj = model->getCurrentObj();
                if (obj != nullptr) {
                    const char* name = m_FollowMobjLocatorName.c_str();
                    m_FollowMobjLocator = obj->m_Locators->find(name);
                    gfx::models::DefaultObj* cur = mobj->m_ModelLoads.m_Model->getObj();
                    cur->calcAnim();
                    cur->m_SkipsAnim = true;
                    m_FollowMobjLocatorName = "";
                }
            } else {
                if (m_FollowMobjLocator != nullptr) {
                    if (m_FollowMobjPosOnly) {
                        SetVec3(m_Position, LocatorWorldPos(m_FollowMobjLocator) + m_FollowPos);
                        m_UseFollowMtx = false;
                    } else {
                        SetMtx43(m_FollowMtx, LocatorWorldMtx(m_FollowMobjLocator));
                        m_UseFollowMtx = true;
                    }
                } else if (m_FollowMobjPosOnly) {
                    SetVec3(m_Position, mobj->m_Position);
                    m_UseFollowMtx = false;
                } else {
                    wld::base::Model* model = mobj->m_ModelLoads.m_Model.get();
                    if (model != nullptr) {
                        SetMtx43(m_FollowMtx, math::Mtx43(model->getSrt().m_WorldMatrix._m));
                        m_UseFollowMtx = true;
                    }
                }
                if (!m_FollowMobjIgnoreVisible) {
                    hiddenByFollow = !mobj->isVisible() || hiddenByFollow;
                }
            }
        }
    }

    m_FollowHidden = hiddenByFollow;
    if (!m_Handle.isValid()) {
        return;
    }

    eft::Effect* effect = m_Handle.m_Effect;
    bool visible = IsTargetFollowVisible(this) && !m_IsBehind;
    if (m_UseFollowMtx) {
        const math::Mtx43* followMtx = &m_FollowMtx;
        for (u32 i = 0; i < static_cast<u32>(effect->m_EmitterCount); i++) {
            eft::Emitter* emitter = effect->getEmitter(i);
            if (emitter != nullptr) {
                emitter->setWorldMatrix(*followMtx);
                // FAKE: hides the address, so that it is worked out once before the loop, as in the original.
                FAKE_VALUE(followMtx);
            }
        }
    } else {
        math::Vec3 rot = m_Rot;
        if (m_FaceCamera) {
            rot.set_y(360.0f - m_BattleWork->m_Camera->m_ViewAngle);
        }
        math::Vec3 pos = m_Position + m_DispOffsetPos;
        effect->setTranslate(pos);
        effect->setScale(m_Scale);
        effect->setRotate(rot);
    }

    updateBehind();
    if (visible != effect->isShown()) {
        if (m_Handle.isValid()) {
            s32 count = m_Handle.m_Effect->m_EmitterCount;
            for (s32 i = 0; i < count; i++) {
                eft::Emitter* emitter = m_Handle.m_Effect->getEmitter(i);
                if (emitter != nullptr) {
                    emitter->setVisible(visible);
                }
            }
        }
    }
    effect->m_IsVisible = visible;
}

/** Takes the effect out of the manager's list and gives its memory back. */
void Effect::destroy() {
    Manager* manager = m_Manager;
    manager->m_List.erase(manager->m_List.iterator_to(*this));
    this->~Effect();
    manager->m_Alloc.Free(this);
}

bool Effect::isReady() {
    return true;
}

/** Returns the first ModelEmitter in `effect`, or null when none exists. */
static eft::ModelEmitter* FindModelEmitter(eft::Effect* effect) {
    s32 count = effect->m_EmitterCount;
    for (s32 i = 0; i < count; i++) {
        eft::Emitter* emitter = effect->getEmitter(i);
        if (emitter == nullptr) {
            continue;
        }
        eft::ModelEmitter* model = dynamic_cast<eft::ModelEmitter*>(emitter);
        if (model != nullptr) {
            return model;
        }
    }
    return nullptr;
}

eft::ModelEmitter* Effect::getModelEmitter() const {
    if (!m_Handle.isValid()) {
        return nullptr;
    }
    return FindModelEmitter(m_Handle.m_Effect);
}

void Effect::setFaceCamera(bool hold) {
    m_FaceCamera = hold;
}

/** Gives all of the effect's emitters the default order of rotation axes. */
void Effect::setDefaultRotateOrder() {
    if (!m_Handle.isValid()) {
        return;
    }
    eft::Effect* effect = m_Handle.m_Effect;
    for (u32 i = 0; i < (u32)effect->m_EmitterCount; i++) {
        eft::Emitter* emitter = effect->getEmitter(i);
        if (emitter != nullptr) {
            auto* rotate = emitter->m_Rotate;
            if (rotate->m_AxisOrder != ROTATE_ORDER_DEFAULT) {
                rotate->m_AxisOrder = ROTATE_ORDER_DEFAULT;
                *rotate->m_OwnerDirty = true;
            }
        }
    }
    eft::ModelEmitter* model = FindModelEmitter(m_Handle.m_Effect);
    if (model != nullptr) {
        auto* rotate = model->m_Rotate;
        if (rotate->m_AxisOrder != ROTATE_ORDER_DEFAULT) {
            rotate->m_AxisOrder = ROTATE_ORDER_DEFAULT;
            *rotate->m_OwnerDirty = true;
        }
    }
}

/** Draws the effect's model in the layer pass, with the default order of rotation axes. */
void Effect::setDisplayTypeLayer() {
    if (!m_Handle.isValid()) {
        return;
    }
    // The rotation order of setDefaultRotateOrder, then the model's display type.
    eft::Effect* effect = m_Handle.m_Effect;
    for (u32 i = 0; i < (u32)effect->m_EmitterCount; i++) {
        eft::Emitter* emitter = effect->getEmitter(i);
        if (emitter != nullptr) {
            auto* rotate = emitter->m_Rotate;
            if (rotate->m_AxisOrder != ROTATE_ORDER_DEFAULT) {
                rotate->m_AxisOrder = ROTATE_ORDER_DEFAULT;
                *rotate->m_OwnerDirty = true;
            }
        }
    }
    eft::ModelEmitter* model = FindModelEmitter(m_Handle.m_Effect);
    if (model != nullptr) {
        model->m_Model->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_LAYER;
    }
}

void Effect::setDrawViewLayer() {
    if (m_Handle.isValid()) {
        eft::SetDrawViewFlag(m_Handle.m_Effect, 0x100);
    }
}

/**
 * Plays animation `name` on channel `ch` of the effect's model. Nothing happens if it is already playing,
 * unless `force` is set.
 */
void Effect::changeAnime(const char* name, s32 ch, bool force) {
    if (!force && std::strcmp(m_AnimeNames[ch], name) == 0) {
        return;
    }
    std::strcpy(m_AnimeNames[ch], name);
    eft::ModelEmitter* emitter = getModelEmitter();
    if (emitter != nullptr) {
        emitter->m_Model->m_AnimSet->play(name, ch, 0);
    }
}

/** Stops the animation on channel `ch` and removes it from the model. */
void Effect::deleteAnime(s32 ch) {
    m_AnimeNames[ch][0] = '\0';
    eft::ModelEmitter* emitter = getModelEmitter();
    if (emitter == nullptr) {
        return;
    }
    gfx::ModelAnimSet* set = emitter->m_Model->m_AnimSet;
    gfx::ModelAnim* anim = set->m_Anims[ch].get();
    if (anim == nullptr) {
        return;
    }
    anim->unbind();
    set->m_Anims[ch].reset();
}

/** Whether the animation on channel `ch` has ended; also true when there is none. */
bool Effect::isAnimeLooped(s32 ch) {
    gfx::ModelAnim* anim = GetAnime(this, ch);
    if (anim == nullptr) {
        return true;
    }
    return anim->isEnd();
}

/** Whether the animation on channel `ch` has just looped; also true when there is none. */
bool Effect::isAnimeLoopTiming(s32 ch) {
    gfx::ModelAnim* anim = GetAnime(this, ch);
    if (anim == nullptr) {
        return true;
    }
    return anim->m_IsLooped;
}

/** Sets the speed of the animation on channel `ch`. */
void Effect::setAnimeSpeed(f32 speed, s32 ch) {
    gfx::ModelAnim* anim = GetAnime(this, ch);
    if (anim != nullptr) {
        anim->m_Speed = speed;
    }
}

/** Moves the animation on channel `ch` to a frame. */
void Effect::setAnimeFrame(f32 frame, s32 ch) {
    gfx::ModelAnim* anim = GetAnime(this, ch);
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        anim->setFrame(frame);
    }
}

/** The frame the animation on channel `ch` is at, 0 when there is none. */
f32 Effect::getAnimeFrame(s32 ch) {
    gfx::ModelAnim* anim = GetAnime(this, ch);
    if (anim == nullptr || anim->m_FrameCtrl == nullptr) {
        return 0.0f;
    }
    return anim->m_FrameCtrl->m_Frame;
}

/** The last frame of the animation on channel `ch`, 0 when there is none. */
f32 Effect::getAnimeEndFrame(s32 ch) {
    gfx::ModelAnim* anim = GetAnime(this, ch);
    if (anim == nullptr || anim->m_FrameCtrl == nullptr) {
        return 0.0f;
    }
    return anim->m_FrameCtrl->m_EndFrame;
}

/** Sets how strongly channel `ch` is blended in, on every model of the effect. */
void Effect::setAnimeAlpha(f32 alpha, s32 ch) {
    if (!m_Handle.isValid()) {
        return;
    }
    // Every model emitter's channel takes the alpha, not only the first one's.
    s32 count = m_Handle.m_Effect->m_EmitterCount;
    for (s32 i = 0; i < count; i++) {
        eft::Emitter* emitter = m_Handle.m_Effect->getEmitter(i);
        eft::ModelEmitter* model = emitter != nullptr ? dynamic_cast<eft::ModelEmitter*>(emitter) : nullptr;
        if (model == nullptr) {
            continue;
        }
        gfx::ModelAnimSet* set = model->m_Model->m_AnimSet;
        if (set->m_Anims[ch] != nullptr) {
            set->m_Alphas[ch] = alpha;
        }
    }
}

void Effect::setFollowUnit(HandlePtr* unit, bool posOnly, bool ignoreVisible, bool unused) {
    static_cast<util::HandleBase&>(m_FollowUnit) = HandleOf(unit);
    m_FollowUnitOn = true;
    m_FollowUnitPosOnly = posOnly;
    m_FollowUnitIgnoreVisible = ignoreVisible;
    reserved_cc3 = unused;
}

void Effect::setFollowParts(unit::UNITPARTS* parts, const char* locator, bool posOnly, bool ignoreVisible, bool calcAnim) {
    if (parts == nullptr) {
        return;
    }
    if (parts->m_Model.get() == nullptr) {
        util::HandleBase handle = HandleOf(parts);
        static_cast<util::HandleBase&>(m_FollowParts) = handle;
        // FAKE: cleared with memset, so that the compiler does not join it with the store of the other case.
        std::memset(&m_FollowPartsLocator, 0, sizeof(m_FollowPartsLocator));
    } else {
        static_cast<util::HandleBase&>(m_FollowParts) = HandleOfParts(parts);
        m_FollowPartsLocator = parts->m_Model->m_ModelLoads.m_Model->getObj()->m_Locators->find(locator);
    }
    m_FollowPartsOn = true;
    m_FollowPartsPosOnly = posOnly;
    m_FollowPartsIgnoreVisible = ignoreVisible;
    m_FollowPartsCalcAnim = calcAnim;
}

/**
 * Has the effect follow the locator `locator` of a battle item: only its place with `posOnly`, and also while the item
 * is hidden with `ignoreVisible`.
 */
void Effect::setFollowItem(item::Item* item, const char* locator, bool posOnly, bool ignoreVisible) {
    if (item == nullptr) {
        return;
    }
    static_cast<util::HandleBase&>(m_FollowItem) = HandleOfObject(item);
    gfx::models::DefaultObj* obj = item->m_ModelLoads.m_Model->getCurrentObj();
    if (obj == nullptr) {
        // Looked up by name once the model is there.
        m_FollowItemLocatorName.assign(locator);
    } else {
        m_FollowItemLocator = obj->m_Locators->find(locator);
    }
    m_FollowItemPosOnly = posOnly;
    m_FollowItemIgnoreVisible = ignoreVisible;
    m_FollowItemOn = true;
}

/**
 * Has the effect follow the locator `locator` of a battle map object: only its place with `posOnly`, and also while the
 * object is hidden with `ignoreVisible`.
 */
void Effect::setFollowMobj(mobj::Mobj* mobj, const char* locator, bool posOnly, bool ignoreVisible) {
    if (mobj == nullptr) {
        return;
    }
    static_cast<util::HandleBase&>(m_FollowMobj) = HandleOfObject(mobj);
    gfx::models::DefaultObj* obj = mobj->m_ModelLoads.m_Model->getCurrentObj();
    if (obj == nullptr) {
        m_FollowMobjLocatorName.assign(locator);
    } else {
        m_FollowMobjLocator = obj->m_Locators->find(locator);
    }
    m_FollowMobjPosOnly = posOnly;
    m_FollowMobjIgnoreVisible = ignoreVisible;
    m_FollowMobjOn = true;
}

void Effect::enableSoundSignal() {
    if (!m_Handle.isValid()) {
        return;
    }
    eft::Effect* effect = m_Handle.m_Effect;
    if (effect->m_SoundSignalTarget != nullptr) {
        return;
    }
    eft::SoundSignalTarget* target = new eft::SoundSignalTarget(effect);
    effect->m_SoundSignalTarget = target;
    target->m_IsActive = true;
}

/** Stops the effect from asking for sounds. */
void Effect::disableSoundSignal() {
    if (!m_Handle.isValid()) {
        return;
    }
    eft::Effect* effect = m_Handle.m_Effect;
    if (effect->m_SoundSignalTarget != nullptr) {
        delete effect->m_SoundSignalTarget;
        effect->m_SoundSignalTarget = nullptr;
    }
}

void Effect::updateBehind() {
    if (!m_CheckBehind || !IsTargetFollowVisible(this) || m_NoCheckBehind) {
        return;
    }
    eft::Effect* effect = m_Handle.m_Effect;
    if (effect->m_EmitterCount <= 0 || effect->m_Emitters[0] == nullptr) {
        return;
    }
    math::Mtx43 view = g_Wld->m_GfxObj->getCamera3d()->m_ViewMtx;
    math::Vec3 pos(effect->m_Emitters[0]->m_WorldMatrix._m.val[3]);
    f32 depth = view.Transform(pos).get_z();
    if (depth < m_BehindDepth - 5.0f) {
        if (m_IsBehind) {
            m_IsBehind = false;
        }
    } else if (depth >= m_BehindDepth && !m_IsBehind) {
        m_IsBehind = true;
    }
}

// The functions an effect shares with ui::UIModel but does not need.

const char* Effect::getAnimeName(s32 ch) {
    return nullptr;
}

void* Effect::createLocator(const char* name) {
    return nullptr;
}

void* Effect::findLocator(const char* name) {
    return nullptr;
}

/** Does nothing for an effect. */
void Effect::showLocator(const char* name) {}

/** Does nothing for an effect. */
void Effect::hideLocator(const char* name) {}

bool Effect::isLocatorVisible(const char* name) {
    return false;
}

/** Does nothing for an effect. */
void Effect::showBone(const char* name) {}

/** Does nothing for an effect. */
void Effect::hideBone(const char* name) {}

bool Effect::isBoneVisible(const char* name) {
    return false;
}

math::Vec3 Effect::getLocatorWorldPos(const char* name) {
    return math::Vec3::Zero();
}

math::Vec3 Effect::getLocatorLocalPos(const char* name) {
    return math::Vec3::Zero();
}

/** Does nothing for an effect. */
void Effect::setLocatorScale(const char* name, const math::Vec3& scale) {}

/** Does nothing for an effect. */
void Effect::setLocatorScale(const char* name, f32 x, f32 y, f32 z) {}

math::Vec3 Effect::getLocatorScale(const char* name) {
    return math::Vec3::Zero();
}

/** Does nothing for an effect. */
void Effect::setLocatorTranslate(const char* name, const math::Vec3& pos) {}

/** Does nothing for an effect. */
void Effect::setLocatorTranslate(const char* name, f32 x, f32 y, f32 z) {}

math::Vec3 Effect::getLocatorTranslate(const char* name) {
    return math::Vec3::Zero();
}

/** Does nothing for an effect. */
void Effect::setLocatorRotate(const char* name, const math::Vec3& rot) {}

/** Does nothing for an effect. */
void Effect::setLocatorRotate(const char* name, f32 x, f32 y, f32 z) {}

/** BUG: returns nothing. */
math::Vec3 Effect::getLocatorRotate(const char* name) {
    // FAKE: the original returns at once, without a value; an uninitialised vector stands in.
    float32x4_t rotate;
    return math::Vec3(rotate);
}

/** Does nothing for an effect. */
void Effect::enableLocator(const char* name) {}

/** Does nothing for an effect. */
void Effect::setShaderParam(f32 value, const char* name) {}

/** Does nothing for an effect. */
void Effect::setShaderParam(const char* name, const math::Vec3& value) {}

/** Does nothing for an effect. */
void Effect::setBoundingTypeDynamic() {}

/** Does nothing for an effect. */
void Effect::setBoundingTypeDefault() {}

/** Does nothing for an effect. */
void Effect::setOpaque() {}

/** Does nothing for an effect. */
void Effect::disableShadow() {}

/** Does nothing for an effect. */
void Effect::enableShadow() {}

/** Does nothing for an effect. */
void Effect::calcAnimNow() {}

/** Does nothing for an effect. */
void Effect::enableUpdateOptimize() {}

/** Does nothing for an effect. */
void Effect::disableUpdateOptimize() {}

void Effect::resetUpdateOptimize() {}

/** Does nothing for an effect. */
void Effect::setSoundSignalAddName(const char* name) {}

}  // namespace effect
}  // namespace btl
}  // namespace wld
