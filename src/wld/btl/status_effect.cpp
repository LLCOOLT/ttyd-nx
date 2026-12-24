// The effects of the units' statuses and the status change messages (after the GameCube release's
// battle_status_effect.c).

#include "wld/btl/status_effect.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "eft/manager.h"
#include "fake.h"
#include "msg/manager.h"
#include "nn/util/util_CharacterEncoding.h"
#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/effect.h"
#include "wld/btl/event.h"
#include "wld/btl/seq_command.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/model.h"

namespace wld {
namespace btl {

using unit::BTLUNIT;
using unit::UNITPARTS;

namespace {

// The attributes that keep the status effects hidden.
const u32 STATUS_EFFECT_HIDE_ATTR =
    unit::UNITATTR_DispOff | unit::UNITATTR_NoStatusEffect | unit::UNITATTR_KouraGuardEnable | unit::UNITATTR_Hide;

/**
 * Fades out the effect `handle` names (or, with `kill`, destroys it at once) and empties the
 * handle; nothing if it names none.
 */
inline void DeleteEffect(effect::EffectHandle& handle, bool kill) {
    effect::Effect* effect = handle.get();
    if (effect == nullptr) {
        return;
    }
    if (effect->m_Handle.isValid()) {
        if (kill) {
            eft::g_Manager->killEffect(effect->m_Handle.m_Effect);
        } else {
            eft::g_Manager->fadeEffect(effect->m_Handle.m_Effect);
        }
        effect->m_Handle.m_Effect = nullptr;
    }
    handle.reset();
}

/** Starts the effect `label` under the name `name` out of sight, unless `handle` names one. */
inline void EntryEffect(effect::EffectHandle& handle, const char* name, const char* label) {
    if (handle.get() == nullptr) {
        handle = effect::Entry(g_BattleWork->m_EffectManager, name, label,
                               math::Vec3(0.0f, -1000.0f, 0.0f), 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
    }
}

/**
 * BTLUNIT::findBodyParts without its null test on the way (the caller drops the result; only the search
 * through the parts is left of it). Name invented.
 */
inline UNITPARTS* LookUpBodyParts(BTLUNIT* unit) {
    s32 id = -1;
    for (UNITPARTS* body = unit->m_Parts; body != nullptr; body = body->m_Next) {
        if (body->m_Attribute & unit::PARTSATTR_Body) {
            id = body->getId();
            break;
        }
    }
    UNITPARTS* parts = unit->m_Parts;
    if (id < 0 || parts->m_Next == nullptr) {
        return parts;
    }
    while (parts->getId() != id) {
        parts = parts->m_Next;
    }
    return parts;
}

/**
 * The position of the unit's body: its model's while the model is placed, else the body part's (read even
 * when there is no body part).
 */
inline void GetBodyPartsModelPos(BTLUNIT* unit, f32* x, f32* y, f32* z) {
    UNITPARTS* body = unit->findBodyParts();
    if (body == nullptr || !body->getModelPosition(x, y, z)) {
        unit::LoadPartsPosition(body, x, y, z);
    }
}

/** The position of the unit's body: its model's while the model is placed, else the unit's. */
inline void GetBodyModelPos(BTLUNIT* unit, f32* x, f32* y, f32* z) {
    UNITPARTS* body = unit->findBodyParts();
    if (body == nullptr || !body->getModelPosition(x, y, z)) {
        *x = unit->m_Position.get_x();
        *y = unit->m_Position.get_y();
        *z = unit->m_Position.get_z();
    }
}

/** Places the effect at `pos` (battle units), shown unless the unit's attributes hide it. */
inline void PlaceEffect(BTLUNIT* unit, effect::EffectHandle& handle, f32 x, f32 y, f32 z) {
    effect::Effect* effect = handle.get();
    if (effect == nullptr) {
        return;
    }
    effect->m_Position = math::Vec3(x * ui::g_DispScale, y * ui::g_DispScale, z * ui::g_DispScale);
    u32 hide = unit->m_Attribute & STATUS_EFFECT_HIDE_ATTR;
    effect = handle.get();
    if (hide != 0) {
        effect->m_Visible = false;
    } else {
        effect->m_Visible = true;
        // FAKE: emits nothing; it keeps one store in each arm, as in the original.
        FAKE_BARRIER();
    }
}

/**
 * Places the flames at `pos` (battle units) in their own size, shown unless the unit's attributes hide them.
 */
inline void PlaceFireEffect(BTLUNIT* unit, effect::EffectHandle& handle, f32 x, f32 y, f32 z) {
    effect::Effect* effect = handle.get();
    if (effect == nullptr) {
        return;
    }
    effect->m_Position = math::Vec3(x * ui::g_DispScale, y * ui::g_DispScale, z * ui::g_DispScale);
    handle->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    u32 hide = unit->m_Attribute & STATUS_EFFECT_HIDE_ATTR;
    effect = handle.get();
    if (hide != 0) {
        effect->m_Visible = false;
    } else {
        effect->m_Visible = true;
        // FAKE: emits nothing; it keeps one store in each arm, as in the original.
        FAKE_BARRIER();
    }
}

/**
 * Places the ice block at `pos` (battle units), scaled by `scale`, and shows it unless the unit's attributes
 * hide it; a hidden one does not break with an effect.
 */
inline void PlaceFreezeEffect(BTLUNIT* unit, effect::EffectHandle& handle, f32 x, f32 y, f32 z, f32 scale) {
    effect::Effect* effect = handle.get();
    if (effect == nullptr) {
        return;
    }
    scale *= unit->m_StatusMg;
    effect->m_Position = math::Vec3(x * ui::g_DispScale, y * ui::g_DispScale, z * ui::g_DispScale);
    effect = handle.operator->();
    effect->m_Scale =
        math::Vec3(scale * unit->m_FreezeEffectScale.get_x(), scale * unit->m_FreezeEffectScale.get_y(),
                   scale * unit->m_FreezeEffectScale.get_z());
    unit->m_FreezeBreak = true;
    u32 hide = unit->m_Attribute & STATUS_EFFECT_HIDE_ATTR;
    effect = handle.get();
    if (hide != 0) {
        effect->m_Visible = false;
        unit->m_FreezeBreak = false;
    } else {
        effect->m_Visible = true;
    }
}

/** The turns left of the status `type`. */
inline s32 GetStatusTurn(BTLUNIT* unit, s32 type) {
    s32 turn, power;
    unit->getStatus(type, &turn, &power);
    return turn;
}

/** True for the bat enemies, whose sparks sit lower. */
inline bool IsBasabasa(const std::string& kind) {
    return kind == "UNITKIND_ENEMY_BASABASA" || kind == "UNITKIND_ENEMY_BASABASA_CHURURU" ||
           kind == "UNITKIND_ENEMY_BASABASA_GREEN";
}

/** The smoke of a size change, at the unit's feet. */
inline effect::Effect* EntrySizeSmoke(BTLUNIT* unit, effect::EffectHandle& handle, const char* name) {
    handle = effect::Entry(g_BattleWork->m_EffectManager, name, "Eff_CMN_BTL_kpa_Smoke",
                           math::Vec3(nn::util::neon::VectorClearW(unit->m_Position._v)) * ui::g_DispScale,
                           1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
    return handle.get();
}

/** A handle to `object` (empty when it is null or has no slot). */
inline util::HandleBase HandleOf(util::HandlePtr* object) {
    util::HandleBase handle;
    handle.assign(object);
    return handle;
}

/** A row of the handle table as this file reads it. */
// FAKE: the serial as a pointer, so that the compiler reads the row again for each of the three look-ups of a
// frame.
struct HandleRow {
    const void* m_Serial;
    effect::Effect* m_Effect;
};

/** `handle`'s effect, which is known to be there (EffectHandle::operator-> through HandleRow). */
inline effect::Effect* GetPlacedEffect(const effect::EffectHandle& handle) {
    u32 index = handle.m_Index;
    util::HandleSlot* slots = util::g_HandleSlots[handle.m_Type];
    HandleRow& row = reinterpret_cast<HandleRow&>(slots[index]);
    effect::Effect* effect = row.m_Effect;
    return row.m_Serial == reinterpret_cast<const void*>(handle.m_Serial) ? effect : nullptr;
}

/** Whether `handle` names an effect that is still there. */
// FAKE: HandleBase::isValid written out, with the slot's serial through an empty asm.
inline bool IsEffectPlaced(const effect::EffectHandle& handle) {
    if (handle.m_Index == util::HANDLE_INDEX_NONE) {
        return false;
    }
    util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][handle.m_Index];
    if (slot.object == nullptr) {
        return false;
    }
    u64 slotSerial = slot.serial;
    u64 serial = handle.m_Serial;
    // FAKE: hides the number from the compiler.
    FAKE_VALUE(slotSerial);
    return slotSerial == serial;
}

/**
 * True when the attack change effect is there. Its timer starts again at 60 frames whenever it has run
 * out with no effect there.
 */
inline bool CheckAttackEffect(const effect::EffectHandle& handle, f32& time) {
    if (time <= 0.0f) {
        if (handle.isValid()) {
            return true;
        }
        time = 60.0f;
    }
    return IsEffectPlaced(handle);
}

/**
 * Places one of the attack change effects (started elsewhere) a little in front of the middle of the
 * unit, and counts its timer down.
 */
inline void PlaceAttackEffect(BTLUNIT* unit, effect::EffectHandle& handle, f32& time) {
    if (CheckAttackEffect(handle, time)) {
        f32 x = unit->m_Position.get_x();
        f32 y = unit->m_Position.get_y();
        f32 z = unit->m_Position.get_z();
        f32 oy = unit->m_Height * unit->m_StatusMg * 0.5f;
        x += 0.0f;
        y += oy;
        z += -2.0f;
        effect::Effect* effect = GetPlacedEffect(handle);
        effect->m_Position = math::Vec3(x * ui::g_DispScale, y * ui::g_DispScale, z * ui::g_DispScale);
    }
    time -= pouch::g_PouchData->fieldTimeStep;
}

}  // namespace

/** The ice block breaks: its effect and sound where the block was, then the block is removed. */
static void BSE_FreezeDelete(BTLUNIT* unit) {
    if (unit->m_FreezeBreak) {
        unit->m_FreezeBreak = false;
        effect::EffectHandle brk =
            effect::Entry(g_BattleWork->m_EffectManager, "IceBreak", "Eff_CMN_BTL_Condition_Ice_Break",
                          math::Vec3(0.0f, -1000.0f, 0.0f), 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
        UNITPARTS* body = unit->findBodyParts();
        f32 pz, py, px;
        if (body->m_Attribute & unit::PARTSATTR_Independence) {
            px = body->m_Position.get_x();
            py = body->m_Position.get_y();
            pz = body->m_Position.get_z();
        } else {
            BTLUNIT* owner = body->m_Unit;
            f32 ux = owner->m_Position.get_x();
            f32 uy = owner->m_Position.get_y();
            f32 uz = owner->m_Position.get_z();
            f32 ox = body->m_OffsetPos.get_x();
            f32 oy = body->m_OffsetPos.get_y();
            f32 oz = body->m_OffsetPos.get_z();
            px = ux + ox * owner->m_FaceDirection;
            py = uy + oy;
            pz = uz + oz;
        }
        f32 scaleX = unit->m_Width / 20.0f;
        f32 scaleY = unit->m_Height / 36.0f;
        f32 scale = scaleX <= scaleY ? scaleX : scaleY;
        effect::Effect* brkEff = brk.get();
        f32 x = px + unit->m_FreezeEffectOffset.get_x();
        f32 y = py + unit->m_FreezeEffectOffset.get_y();
        f32 z = pz + (unit->m_FreezeEffectOffset.get_z() - 5.0f);
        // FAKE: hides the number from the compiler.
        scale = unit->m_StatusMg *
                __builtin_bit_cast(f32, __builtin_annotation(__builtin_bit_cast(u32, scale), "fake"));
        // FAKE: hides the value from the optimizer.
        brkEff->m_Position = math::Vec3(
            x * ui::g_DispScale, y * ui::g_DispScale,
            z * __builtin_bit_cast(f32, __builtin_annotation(__builtin_bit_cast(u32, ui::g_DispScale), "fake")));
        f32 sx = scale * unit->m_FreezeEffectScale.get_x();
        f32 sy = scale * unit->m_FreezeEffectScale.get_y();
        effect::Effect* brkEff2 = brk.get();
        brkEff2->m_Scale = math::Vec3(sx, sy, scale * unit->m_FreezeEffectScale.get_z());
        snd::se::PlayPos("", "SE_EFF_Ice_Break", x * ui::g_DispScale, y * ui::g_DispScale, z * ui::g_DispScale,
                         snd::Fade(0.0f), 0.0f, 1.0f);
        if (unit->m_Status.m_KindId == UNITKIND_MARIO || unit->m_Status.m_KindId == UNITKIND_PARTY) {
            snd::se::PlayPos("", "VIB_EFF_Ice_Break", x * ui::g_DispScale, y * ui::g_DispScale,
                             z * ui::g_DispScale, snd::Fade(0.0f), 0.0f, 1.0f);
        }
    }
    if (unit->m_FreezeEffect.get() != nullptr) {
        DeleteEffect(unit->m_FreezeEffect, false);
        unit->m_FreezeBreak = false;
    }
    unit->m_FreezeStarted = false;
}

void BattleStatusEffectMain(BTLUNIT* unit) {
    // Sleep: the Zs above the body.
    if (GetStatusTurn(unit, STATUS_SLEEP) != 0) {
        EntryEffect(unit->m_SleepEffect, "Zzz", "Eff_CMN_BTL_Condition_Zzz");
        f32 px, py, pz;
        GetBodyModelPos(unit, &px, &py, &pz);
        float32x4_t offset = unit->m_SleepEffectOffset._v;
        // FAKE: emits nothing; it has the offset read as one vector, as in the original.
        FAKE_KEEP_VECTOR(offset);
        f32 ox = offset[0];
        f32 oy = (unit->m_Height + offset[1]) * unit->m_StatusMg * 1.4f;
        f32 oz = offset[2];
        PlaceEffect(unit, unit->m_SleepEffect, px + ox, py + (oy + unit->getBodyParts()->m_EffectOffsetY), pz + oz);
    } else {
        DeleteEffect(unit->m_SleepEffect, true);
    }

    // Electrified (or a badge's electricity): the sparks, hidden while the unit attacks.
    bool biribiri;
    if (GetStatusTurn(unit, STATUS_BIRIBIRI) != 0) {
        biribiri = true;
    } else {
        biribiri = unit->m_BadgeBiribiri != 0;
    }
    if (unit::IsRunningEvent(unit->m_AttackEventContext)) {
        biribiri = false;
    }
    if (biribiri == true) {
        EntryEffect(unit->m_BiribiriEffect, "Biribiri", "Eff_CMN_BTL_Condition_Spark");
        f32 px, py, pz;
        GetBodyModelPos(unit, &px, &py, &pz);
        f32 ox = unit->m_BiribiriEffectOffset.get_x();
        f32 oy = (unit->m_Height + unit->m_BiribiriEffectOffset.get_y() - 32.0f) * 0.03125f * 32.0f * 0.5f *
                 unit->m_StatusMg;
        if ((unit->m_Attribute & unit::UNITATTR_Ceil) && IsBasabasa(unit->m_Kind)) {
            oy = -30.0f;
        }
        f32 oz = unit->m_BiribiriEffectOffset.get_z();
        PlaceEffect(unit, unit->m_BiribiriEffect, px + ox, py + (oy + unit->getBodyParts()->m_EffectOffsetY),
                    pz + oz);
    } else {
        DeleteEffect(unit->m_BiribiriEffect, false);
    }

    // Burn: the flames, also hidden while the unit attacks.
    s32 fireTurn = GetStatusTurn(unit, STATUS_FIRE);
    if (!unit::IsRunningEvent(unit->m_AttackEventContext) && fireTurn != 0) {
        EntryEffect(unit->m_FireEffect, "Fire", "Eff_CMN_BTL_Condition_Burn");
        f32 px, py, pz;
        GetBodyPartsModelPos(unit, &px, &py, &pz);
        const math::Vec3& offset = unit->m_UnitData->m_FireEffectOffset;
        PlaceFireEffect(unit, unit->m_FireEffect, px + offset.get_x() * unit->m_StatusMg,
                        py + (offset.get_y() * unit->m_StatusMg + unit->getBodyParts()->m_EffectOffsetY),
                        pz + offset.get_z() * unit->m_StatusMg);
    } else {
        DeleteEffect(unit->m_FireEffect, false);
    }

    // Frozen: the ice block, after a delay of 30 frames.
    s32 freezeTurn = GetStatusTurn(unit, STATUS_FREEZE);
    if (unit->m_Attribute & unit::UNITATTR_NoStatusEffect) {
        unit->m_FreezeBreak = false;
        BSE_FreezeDelete(unit);
    } else if (freezeTurn == 0) {
        BSE_FreezeDelete(unit);
    } else if (!unit->m_FreezeStarted) {
        unit->m_FreezeStarted = true;
        unit->m_FreezeDelay = 30.0f;
    } else if (unit->m_FreezeDelay > 0.0f) {
        unit->m_FreezeDelay -= pouch::g_PouchData->fieldTimeStep;
    } else {
        EntryEffect(unit->m_FreezeEffect, "Ice", "Eff_CMN_BTL_Condition_Ice_Loop");
        f32 px, py, pz;
        unit::LoadPartsPosition(unit->findBodyParts(), &px, &py, &pz);
        px += unit->m_DispOffset.get_x();
        py += unit->m_DispOffset.get_y();
        f32 scaleX = unit->m_Width / 20.0f;
        f32 scaleY = unit->m_Height / 36.0f;
        f32 scale = scaleX <= scaleY ? scaleX : scaleY;
        PlaceFreezeEffect(unit, unit->m_FreezeEffect, px + unit->m_FreezeEffectOffset.get_x(),
                          py + (unit->m_FreezeEffectOffset.get_y() + unit->getBodyParts()->m_EffectOffsetY),
                          pz + (unit->m_FreezeEffectOffset.get_z() - 5.0f), scale);
    }

    // Hidden (Vivian's shadow): only removed here, when the battle does not hide the unit.
    if ((g_BattleWork->m_BattleFlags2 & BATTLEFLAG2_STATUS_DISP) && (unit->m_Attribute & unit::UNITATTR_Hide)) {
        // The original looks the body up here and does nothing with it.
        LookUpBodyParts(unit);
    } else {
        DeleteEffect(unit->m_HideEffect, false);
    }

    // Huge and tiny: smoke when the unit becomes big or small and when it is back to normal.
    if (GetStatusTurn(unit, STATUS_BIG) != 0) {
        if (!unit->m_Big) {
            unit->m_Big = true;
            if (!(unit->m_Attribute & unit::UNITATTR_NoStatusEffect)) {
                if (effect::Effect* smoke = EntrySizeSmoke(unit, unit->m_BigSmokeEffect, "big_smoke")) {
                    smoke->setFollowUnit(unit, true, false, false);
                }
            }
        }
    } else {
        if (unit->m_Big && !(unit->m_Attribute & unit::UNITATTR_NoStatusEffect)) {
            if (effect::Effect* smoke = EntrySizeSmoke(unit, unit->m_BigSmokeEffect, "big_smoke")) {
                static_cast<util::HandleBase&>(smoke->m_FollowUnit) = HandleOf(unit);
                smoke->m_FollowUnitOn = true;
                smoke->m_FollowUnitPosOnly = true;
                smoke->m_FollowUnitIgnoreVisible = false;
                smoke->reserved_cc3 = false;
            }
            // The sound of the change back only while the unit lives and the battle goes on.
            if (unit->m_Hp > 0 && !(unit->m_UnitFlags & unit::UNITFLAG_PreDead) &&
                !g_BattleWork->m_Command->checkConcluded(true) && unit->m_BaseStatusMg == 1.0f) {
                unit->playSe("SE_EFF_Dekadeka_to_Normal", 0.0f, 1.0f, 0.0f);
            }
        }
        unit->m_Big = false;
    }
    if (GetStatusTurn(unit, STATUS_SMALL) != 0) {
        if (!unit->m_Small) {
            unit->m_Small = true;
            if (!(unit->m_Attribute & unit::UNITATTR_NoStatusEffect)) {
                if (effect::Effect* smoke = EntrySizeSmoke(unit, unit->m_SmallSmokeEffect, "small_smoke")) {
                    smoke->setFollowUnit(unit, true, false, false);
                }
            }
        }
    } else {
        if (unit->m_Small && !(unit->m_Attribute & unit::UNITATTR_NoStatusEffect)) {
            if (effect::Effect* smoke = EntrySizeSmoke(unit, unit->m_SmallSmokeEffect, "small_smoke")) {
                static_cast<util::HandleBase&>(smoke->m_FollowUnit) = HandleOf(unit);
                smoke->m_FollowUnitOn = true;
                smoke->m_FollowUnitPosOnly = true;
                smoke->m_FollowUnitIgnoreVisible = false;
                smoke->reserved_cc3 = false;
            }
            // The sound of the change back only while the unit lives and the battle goes on.
            if (unit->m_Hp > 0 && !(unit->m_UnitFlags & unit::UNITFLAG_PreDead) &&
                !g_BattleWork->m_Command->checkConcluded(true) && unit->m_BaseStatusMg == 1.0f) {
                unit->playSe("SE_EFF_Minimini_to_Normal", 0.0f, 1.0f, 0.0f);
            }
        }
        unit->m_Small = false;
    }

    // Attack up and down: placed while the status lasts, removed with it.
    if (GetStatusTurn(unit, STATUS_TUYOTUYO) != 0) {
        PlaceAttackEffect(unit, unit->m_TuyotuyoEffect, unit->m_TuyotuyoEffectTime);
    } else if (unit->m_TuyotuyoEffect.get() != nullptr) {
        DeleteEffect(unit->m_TuyotuyoEffect, false);
        unit->m_TuyotuyoEffectTime = 0.0f;
    }
    if (GetStatusTurn(unit, STATUS_YOWAYOWA) != 0) {
        PlaceAttackEffect(unit, unit->m_YowayowaEffect, unit->m_YowayowaEffectTime);
    } else if (unit->m_YowayowaEffect.get() != nullptr) {
        DeleteEffect(unit->m_YowayowaEffect, false);
        unit->m_YowayowaEffectTime = 0.0f;
    }
}

void BattleStatusEffectDelete(BTLUNIT* unit) {
    DeleteEffect(unit->m_SleepEffect, true);
    DeleteEffect(unit->m_BiribiriEffect, false);
    DeleteEffect(unit->m_FireEffect, false);
    BSE_FreezeDelete(unit);
    DeleteEffect(unit->m_HideEffect, false);
    if (unit->m_TuyotuyoEffect.get() != nullptr) {
        DeleteEffect(unit->m_TuyotuyoEffect, false);
        unit->m_TuyotuyoEffectTime = 0.0f;
    }
    if (unit->m_YowayowaEffect.get() != nullptr) {
        DeleteEffect(unit->m_YowayowaEffect, false);
        unit->m_YowayowaEffectTime = 0.0f;
    }
}

// BTLUNIT::m_BurnDamageFlameState while the burn damage of a turn's start is shown.
const s32 BURN_FLAME_NONE = 0;
const s32 BURN_FLAME_START = 1;  // lights the flame (set by CommandWork::seqTurn)
const s32 BURN_FLAME_BURN = 2;   // it grows and shrinks for 60 frames
const s32 BURN_FLAME_DAMAGE = 3; // it goes out and the damage is dealt

bool BSE_TurnFirstProcessEffectMain(BTLUNIT* unit) {
    s32 state = unit->m_BurnDamageFlameState;
    if (state == BURN_FLAME_NONE || unit->m_BurnDamageFlameActive != 1) {
        return false;
    }
    switch (state) {
    case BURN_FLAME_START: {
        unit->m_BurnDamageFlameState = BURN_FLAME_BURN;
        unit->m_BurnDamageFlameScale = 1.0f;
        unit->m_BurnDamageFlameEffect =
            effect::Entry(g_BattleWork->m_EffectManager, "Burn", "Eff_CMN_BTL_Condition_Burn",
                          math::Vec3(0.0f, -1000.0f, 0.0f), 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
        unit->m_BurnDamageFlameTime = 0.0f;
        unit->m_BurnDamageSound =
            snd::se::PlayPos("", "SE_EFF_Fire_Damage", 0.0f, -1000.0f, 0.0f, snd::Fade(0.0f), 0.0f, 1.0f);
        break;
    }
    case BURN_FLAME_BURN: {
        f32 time = pouch::g_PouchData->fieldTimeStep + unit->m_BurnDamageFlameTime;
        unit->m_BurnDamageFlameTime = time;
        unit->m_BurnDamageFlameScale = nn::util::SinEst(nn::util::DegreeToRadian(time * 3.0f)) + 1.0f;
        if (time >= 60.0f) {
            unit->m_BurnDamageFlameState = BURN_FLAME_DAMAGE;
        }
        break;
    }
    case BURN_FLAME_DAMAGE: {
        if (effect::Effect* flame = unit->m_BurnDamageFlameEffect.get()) {
            flame->kill();
        }
        unit->m_BurnDamageFlameEffect.reset();
        unit->m_BurnDamageFlameState = BURN_FLAME_NONE;
        s32 damage = data::GetParamData("STATUS_FIRE_DAMAGE", 0)->m_Value;
        if (unit->m_Attribute & unit::UNITATTR_Hide) {
            return false;
        }
        // Vivian keeping the party in the shadows takes no damage.
        if (unit->m_Kind == "UNITKIND_PARTY_VIVIAN" && unit->m_UnitWork[4].getInt() > 0) {
            return false;
        }
        unit->m_DamageWeaponId = "Direct";
        unit->m_DamageUnitId = unit::BTLID_SYSTEM;
        unit->m_PrevStatus = unit->m_Status;
        BattleDamageDirect(unit::BTLID_SYSTEM, unit, nullptr, damage, 0, 0, BTL_CODE_FLAG_LASTATTACK | BTL_CODE_DMG_FIRE,
                           0, 0, 0, true, unit::BTLID_SYSTEM, 0);
        if (unit->m_Status.m_KindId == UNITKIND_MARIO) {
            g_BattleWork->m_MarioFireDamageCount++;
            unit->m_BurnDamageVib = snd::se::PlayPos("", "VIB_EFF_Fire_Damage", 0.0f, -1000.0f, 0.0f,
                                                     snd::Fade(0.0f), 0.0f, 1.0f);
        } else if (unit->m_Status.m_KindId == UNITKIND_PARTY) {
            unit->m_BurnDamageVib = snd::se::PlayPos("", "VIB_EFF_Fire_Damage", 0.0f, -1000.0f, 0.0f,
                                                     snd::Fade(0.0f), 0.0f, 1.0f);
        }
        return false;
    }
    default:
        return false;
    }
    // The flame follows the body, with its sound and vibration.
    if (unit->m_BurnDamageFlameEffect.get() == nullptr) {
        return true;
    }
    f32 x;
    f32 y;
    f32 z;
    UNITPARTS* parts = unit->getBodyParts();
    if (!parts->getModelPosition(&x, &y, &z)) {
        parts->getPosition(&x, &y, &z);
    }
    math::Vec3 offset = unit->m_UnitData->m_FireEffectOffset;
    x += unit->m_StatusMg * offset.get_x();
    y += unit->m_StatusMg * offset.get_y() + unit->getBodyParts()->m_EffectOffsetY;
    z += unit->m_StatusMg * offset.get_z();
    unit->m_BurnDamageFlameEffect.get()->m_Position =
        math::Vec3(x * ui::g_DispScale, y * ui::g_DispScale, z * ui::g_DispScale);
    f32 scale = unit->m_BurnDamageFlameScale;
    math::Vec3 flameScale;
    flameScale.set_x(scale);
    flameScale.set_y(scale);
    flameScale.set_z(scale);
    unit->m_BurnDamageFlameEffect.get()->m_Scale = flameScale;
    if (unit->m_BurnDamageSound.isValid()) {
        snd::se::SetPos(unit->m_BurnDamageSound, x * ui::g_DispScale, y * ui::g_DispScale, z * ui::g_DispScale);
    }
    if (unit->m_BurnDamageVib.isValid()) {
        snd::se::SetPos(unit->m_BurnDamageVib, x * ui::g_DispScale, y * ui::g_DispScale, z * ui::g_DispScale);
    }
    return true;
}

namespace {

/** The priority of a status change in the queues, -1 for a status without a message. */
inline s8 GetStatusChangePriority(s32 type) {
    switch (type) {
    case STATUS_CHARGE:
        return 32;
    case STATUS_ALLERGY:
        return 16;
    case STATUS_SLEEP:
        return 30;
    case STATUS_STAN:
        return 29;
    case STATUS_GURUGURU:
        return 28;
    case STATUS_POISON:
        return 31;
    case STATUS_CONFUSION:
        return 27;
    case STATUS_BIRIBIRI:
        return 26;
    case STATUS_DODGE:
        return 25;
    case STATUS_FIRE:
        return 24;
    case STATUS_FREEZE:
        return 23;
    case STATUS_BIG:
        return 22;
    case STATUS_SMALL:
        return 21;
    case STATUS_TUYOTUYO:
        return 20;
    case STATUS_YOWAYOWA:
        return 19;
    case STATUS_HARD:
        return 18;
    case STATUS_SOFT:
        return 17;
    case STATUS_TRANS:
        return 15;
    case STATUS_QUICK:
        return 14;
    case STATUS_SLOW:
        return 13;
    case STATUS_COUNTER:
        return 12;
    case STATUS_BOMB_COUNTER:
        return 11;
    case STATUS_REGENERATION_HP:
        return 10;
    case STATUS_REGENERATION_FP:
        return 9;
    default:
        return -1;
    }
}

const s32 STATUS_CHANGE_INFO_MAX = 6;

/** The statuses whose messages show, by priority (BattleStatusChangeMsgMain sorts them by age). */
const s32 s_StatusChangeMsgPriority[] = {
    STATUS_CHARGE,
    STATUS_POISON,
    STATUS_SLEEP,
    STATUS_STAN,
    STATUS_GURUGURU,
    STATUS_CONFUSION,
    STATUS_BIRIBIRI,
    STATUS_DODGE,
    STATUS_FIRE,
    STATUS_FREEZE,
    STATUS_BIG,
    STATUS_SMALL,
    STATUS_TUYOTUYO,
    STATUS_YOWAYOWA,
    STATUS_HARD,
    STATUS_SOFT,
    STATUS_ALLERGY,
    STATUS_TRANS,
    STATUS_QUICK,
    STATUS_SLOW,
    STATUS_COUNTER,
    STATUS_BOMB_COUNTER,
    STATUS_REGENERATION_HP,
    STATUS_REGENERATION_FP,
};
const s32 STATUS_CHANGE_MSG_SHOWN = sizeof(s_StatusChangeMsgPriority) / sizeof(s_StatusChangeMsgPriority[0]);

}  // namespace

/** The order BattleStatusChangeMsgMain shows the waiting messages in. */
static s32 s_StatusChangeMsgOrder[STATUS_CHANGE_MSG_MAX];
/** The text of the message, as UTF-8. */
static char s_StatusChangeMsgText[0xa00];
/** The messages of each status: its Japanese name and the labels of its change and its recovery. */
struct StatusChangeMsgDef {
    s32 m_Status;  // -1: the end
    const char* m_Name;
    const char* m_ChangeLabel;
    const char* m_RecoverLabel;
};
/** The messages of each status change. */
static const StatusChangeMsgDef s_StatusChangeMsgDefs[] = {
    {STATUS_POISON, "どく", "msg_st_chg_poison", "msg_st_chg_poison"},
    {STATUS_CHARGE, "チャージ", "msg_st_chg_charge", "msg_st_chg_charge3"},
    {STATUS_SLEEP, "ねむり", "msg_st_chg_sleep", "msg_st_chg_sleep"},
    {STATUS_STAN, "ストップ", "msg_st_chg_stan", "msg_st_chg_stan"},
    {STATUS_GURUGURU, "グルグル", "msg_st_chg_guruguru", "msg_st_chg_guruguru"},
    {STATUS_CONFUSION, "こんらん", "msg_st_chg_confusion", "msg_st_chg_confusion"},
    {STATUS_BIRIBIRI, "ビリビリ", "msg_st_chg_biribiri", "msg_st_chg_biribiri"},
    {STATUS_DODGE, "ヨケヨケ", "msg_st_chg_dodge", "msg_st_chg_dodge"},
    {STATUS_FIRE, "ひだるま", "msg_st_chg_fire", "msg_st_chg_fire"},
    {STATUS_FREEZE, "こおりづけ", "msg_st_chg_freeze", "msg_st_chg_freeze"},
    {STATUS_BIG, "デカデカ", "msg_st_chg_big", "msg_st_chg_big"},
    {STATUS_SMALL, "ミニミニ", "msg_st_chg_small", "msg_st_chg_small"},
    {STATUS_TUYOTUYO, "つよつよ", "msg_st_chg_tuyotuyo", "msg_st_chg_tuyotuyo"},
    {STATUS_YOWAYOWA, "よわよわ", "msg_st_chg_yowayowa", "msg_st_chg_yowayowa"},
    {STATUS_HARD, "カチカチ", "msg_st_chg_hard", "msg_st_chg_hard"},
    {STATUS_SOFT, "フニャフニャ", "msg_st_chg_soft", "msg_st_chg_soft"},
    {STATUS_ALLERGY, "アレルギー", "msg_st_chg_allergy", "msg_st_chg_allergy"},
    {STATUS_TRANS, "とうめい", "msg_st_chg_trans", "msg_st_chg_trans"},
    {STATUS_QUICK, "はやい", "msg_st_chg_quick", "msg_st_chg_quick"},
    {STATUS_SLOW, "のろい", "msg_st_chg_slow", "msg_st_chg_slow"},
    {STATUS_COUNTER, "しかえし", "msg_st_chg_counter", "msg_st_chg_counter"},
    {STATUS_BOMB_COUNTER, "ボムカウンター", "msg_st_chg_bombcounter", "msg_st_chg_bombcounter"},
    {STATUS_REGENERATION_HP, "じわじわＨＰ", "msg_st_chg_reg_hp", "msg_st_chg_reg_hp"},
    {STATUS_REGENERATION_FP, "じわじわＦＰ", "msg_st_chg_reg_fp", "msg_st_chg_reg_fp"},
    {-1, "", "", ""},
};

void BattleStatusChangeInfoSetAnnouce(BTLUNIT* unit, s32 type, s32 strength, s32 changed) {
    unit::StatusChangeInfo* e = unit->m_StatusChangeInfo;
    s32 pri = GetStatusChangePriority(type);
    s32 i;
    for (i = 0; i < STATUS_CHANGE_INFO_MAX; i++) {
        if (pri >= GetStatusChangePriority(e[i].m_Status)) {
            break;
        }
    }
    if (i >= STATUS_CHANGE_INFO_MAX) {
        return;
    }
    s32 serial = ++unit->m_StatusChangeSerial;
    if (e[i].m_Status == type) {
        e[i].m_Strength = strength;
        e[i].m_Changed = changed;
        e[i].m_Serial = serial;
        e[i].m_Status = type;
    } else {
        unit::StatusChangeInfo tmp;
        unit::StatusChangeInfo swap;
        tmp.m_Status = type;
        tmp.m_Strength = strength;
        tmp.m_Changed = changed;
        tmp.m_Serial = serial;
        for (; i < STATUS_CHANGE_INFO_MAX; i++) {
            swap = e[i];
            e[i] = tmp;
            tmp = swap;
        }
    }
    s32 n = 0;
    for (i = 0; i < STATUS_CHANGE_INFO_MAX; i++) {
        if (e[i].m_Status == -1) {
            break;
        }
        e[i].m_Stagger = i * 10;
        e[i].reserved_10[0] = 0;
        e[i].reserved_10[1] = 0;
        n++;
    }
    s32 offset = n == 0 ? 0x3c : 0x50;
    for (s32 j = n; j >= 0; j--) {
        if (e[j].m_Status != -1) {
            e[j].m_StackOffset = offset;
            offset += 10;
        }
    }
}

void BattleStatusChangeMsgSetAnnouce(BTLUNIT* unit, s32 index, s32 changed, s32 strength, s32 serial) {
    StatusChangeMsg* msg = &g_BattleWork->m_StatusChangeMsgs[index];
    msg->m_UnitId = unit->m_Id;
    msg->m_Type = index;
    msg->m_Timer = 0.0f;
    msg->m_Strength = strength;
    msg->m_Changed = changed;
    msg->m_Serial = serial;
    u32 flag;
    if (unit->m_KindId == UNITKIND_MARIO) {
        flag = STATUS_CHANGE_MSG_MARIO;
    } else if (unit->m_KindId == UNITKIND_PARTY && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
        flag = STATUS_CHANGE_MSG_PARTY;
    } else {
        flag = STATUS_CHANGE_MSG_OTHER;
    }
    msg->m_Flags |= flag;
}

void BattleStatusChangeMsgAdjust() {
    BattleWork* wp = g_BattleWork;
    for (u32 i = 0; i < STATUS_CHANGE_MSG_MAX; i++) {
        StatusChangeMsg* msg = &wp->m_StatusChangeMsgs[i];
        if (msg->m_Type == -1) {
            continue;
        }
        wp->m_StatusChangeMsgs[i].m_Flags = 0;
        for (s32 j = 0; j < UNIT_MAX; j++) {
            BTLUNIT* unit = g_BattleWork->m_Units[j];
            if (unit == nullptr || GetStatusTurn(unit, STATUS_DEAD) != 0) {
                continue;
            }
            for (s32 k = 0; k < STATUS_CHANGE_INFO_MAX; k++) {
                unit::StatusChangeInfo& info = unit->m_StatusChangeInfo[k];
                if (static_cast<u32>(info.m_Status) == i) {
                    BattleStatusChangeMsgSetAnnouce(unit, i, info.m_Changed, info.m_Strength, info.m_Serial);
                    break;
                }
            }
        }
        if (wp->m_StatusChangeMsgs[i].m_Flags == 0 || (wp->m_StatusChangeMsgMask >> i & 1)) {
            msg->m_Type = -1;
            wp->m_StatusChangeMsgs[i].m_UnitId = -1;
        }
    }
}

/** Empties announcement `work` (as ui::Manager::clearWork does each). */
static inline void ClearAnnounce(ui::Manager::Work& work) {
    work.m_Id = 0;
    for (s32 i = 0; i < 4; i++) {
        work.m_Values[i].m_Type = unit::UNITWORK_INT;
        work.m_Values[i].m_Value = 0;
    }
    memset(work.m_Text, 0, sizeof(work.m_Text) + sizeof(f32) * 3);
}

bool BattleStatusChangeMsgMain() {
    BattleWork* wp = g_BattleWork;
    s32 count = 0;
    for (s32 i = 0; i < STATUS_CHANGE_MSG_SHOWN; i++) {
        s32 type = s_StatusChangeMsgPriority[i];
        if (wp->m_StatusChangeMsgs[type].m_Type != -1) {
            s_StatusChangeMsgOrder[count++] = type;
        }
    }
    // Oldest first.
    for (s32 i = 0; i < count - 1; i++) {
        for (s32 j = i + 1; j < count; j++) {
            s32 first = s_StatusChangeMsgOrder[i];
            s32 second = s_StatusChangeMsgOrder[j];
            if (wp->m_StatusChangeMsgs[first].m_Serial > wp->m_StatusChangeMsgs[second].m_Serial) {
                s_StatusChangeMsgOrder[i] = second;
                s_StatusChangeMsgOrder[j] = first;
            }
        }
    }
    s32 type;
    StatusChangeMsg* msg;
    s32 n;
    for (n = 0; n < count; n++) {
        type = s_StatusChangeMsgOrder[n];
        msg = &wp->m_StatusChangeMsgs[type];
        if (msg->m_Type != -1) {
            break;
        }
    }
    bool ret = n < count;
    if (!ret) {
        return false;
    }
    if (wp->m_StatusChangeMsgs[type].m_Timer > 0.0f) {
        wp->m_StatusChangeMsgs[type].m_Timer = std::max(wp->m_StatusChangeMsgs[type].m_Timer - pouch::g_PouchData->fieldTimeStep, 0.0f);
        if (g_BattleWork->m_UIManager->getUI<ui::UIMessage>()->m_Explains[0].m_State == ui::UIMessage::EXPLAIN_STATE_CLOSED) {
            wp->m_StatusChangeMsgs[type].m_Timer = 0.0f;
        }
        if (wp->m_StatusChangeMsgs[type].m_Timer == 0.0f) {
            msg->m_Type = -1;
            g_BattleWork->m_UIManager->getUI<ui::UIMessage>()->closeExplain(0);
        }
    } else {
        wp->m_StatusChangeText[0] = '\0';
        s32 index = 0;
        while (s_StatusChangeMsgDefs[index].m_Status != -1 && s_StatusChangeMsgDefs[index].m_Status != msg->m_Type) {
            index++;
        }
        const char* label = wp->m_StatusChangeMsgs[type].m_Changed != 0 ? s_StatusChangeMsgDefs[index].m_ChangeLabel
                                                                        : s_StatusChangeMsgDefs[index].m_RecoverLabel;
        if (label != nullptr) {
            u16 text[0x400];
            msg::g_Manager->copyLabelText(text, sizeof(text), label, false, false, false);
            nn::util::ConvertStringUtf16NativeToUtf8(s_StatusChangeMsgText, sizeof(s_StatusChangeMsgText), text);
        } else {
            s_StatusChangeMsgText[0] = '\0';
        }
        strcpy(wp->m_StatusChangeText, s_StatusChangeMsgText);
        wp->m_StatusChangeMsgs[type].m_Timer = data::GetParamData("SYS_MSG_STATUS_CHANGE_DISP_FRAME", 0)->m_Value;
        if (label != nullptr) {
            ui::Manager* manager = g_BattleWork->m_UIManager;
            ui::Manager::Work& work = manager->m_Works[0];
            ClearAnnounce(work);
            bool hasStrength = wp->m_StatusChangeMsgs[type].m_Strength > 0;
            work.m_Place.m_Window = 0;
            s64 value = hasStrength ? wp->m_StatusChangeMsgs[type].m_Strength : 0;
            work.m_Values[0].m_Type = unit::UNITWORK_INT;
            work.m_Values[0].m_Value = value;
            work.m_Frames = wp->m_StatusChangeMsgs[type].m_Timer;
            wp->m_StatusChangeMsgs[type].m_Timer += 6.0f;
            strcpy(work.m_Text, label);
            g_BattleWork->m_UIManager->getUI<ui::UIMessage>()->announce();
        }
    }
    for (s32 i = 0; i < UNIT_MAX; i++) {
        BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr) {
            continue;
        }
        for (s32 k = 0; k < STATUS_CHANGE_INFO_MAX; k++) {
            unit::StatusChangeInfo& info = unit->m_StatusChangeInfo[k];
            info.m_Status = -1;
            info.m_Strength = 0;
            info.m_Stagger = 0;
            info.m_StackOffset = 0;
            info.reserved_10[0] = 0;
            info.reserved_10[1] = 0;
        }
        unit->m_StatusChangeSerial = 0;
    }
    return ret;
}

bool BattleStatusChangeMsgCheck() {
    BattleWork* wp = g_BattleWork;
    if (wp->m_BattleFlags2 & BATTLEFLAG2_ACT_END) {
        return false;
    }
    for (s32 i = 0; i < STATUS_CHANGE_MSG_SHOWN; i++) {
        if (wp->m_StatusChangeMsgs[s_StatusChangeMsgPriority[i]].m_Type != -1) {
            return true;
        }
    }
    return false;
}

namespace ui {

template <>
UIMessage* Manager::getUI<UIMessage>() {
    return DynamicCast<UIMessage>(m_UIs[UI_INDEX_MESSAGE].get());
}

}  // namespace ui

}  // namespace btl
}  // namespace wld
