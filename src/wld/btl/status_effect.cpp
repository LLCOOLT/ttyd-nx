// The effects of the units' statuses and the status change messages (unit ui/hud_3, from
// 0x71004bb5c0; the GameCube's battle_status_effect.c).

#include "wld/btl/status_effect.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "eft/manager.h"
#include "msg/manager.h"
#include "nn/util/util_CharacterEncoding.h"
#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/effect.h"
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

// Fades out the effect `handle` names (or, with `kill`, destroys it at once) and empties the
// handle; nothing if it names none.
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

// Starts the effect `label` under the name `name` out of sight, unless `handle` names one.
inline void EntryEffect(effect::EffectHandle& handle, const char* name, const char* label) {
    if (handle.get() == nullptr) {
        handle = effect::Entry(g_BattleWork->m_EffectManager, name, label,
                               math::Vec3(0.0f, -1000.0f, 0.0f), 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
    }
}

// The world position of a part (UNITPARTS::getPosition inlined).
inline math::Vec3 GetPartsPos(UNITPARTS* parts) {
    if (!(parts->m_Attribute & unit::PARTSATTR_Independence)) {
        BTLUNIT* unit = parts->m_Unit;
        return math::Vec3(unit->m_Position.get_x() + parts->m_OffsetPos.get_x() * unit->m_FaceDirection,
                          unit->m_Position.get_y() + parts->m_OffsetPos.get_y(),
                          unit->m_Position.get_z() + parts->m_OffsetPos.get_z());
    }
    return parts->m_Position;
}

// The position of the unit's body: its model's while the model is placed, else the body part's.
inline math::Vec3 GetBodyPartsModelPos(BTLUNIT* unit) {
    UNITPARTS* body = unit->getBodyParts();
    if (body != nullptr) {
        if (unit::Model* model = body->m_Model.get()) {
            if (unit::ModelPlacement* placement = model->m_Placement) {
                return math::Vec3(placement->m_Position.get_x() / ui::g_DispScale,
                                  placement->m_Position.get_y() / ui::g_DispScale,
                                  placement->m_Position.get_z() / ui::g_DispScale);
            }
        }
    }
    return GetPartsPos(body);
}

// The position of the unit's body: its model's while the model is placed, else the unit's.
inline math::Vec3 GetBodyModelPos(BTLUNIT* unit) {
    UNITPARTS* body = unit->getBodyParts();
    if (body != nullptr) {
        if (unit::Model* model = body->m_Model.get()) {
            if (unit::ModelPlacement* placement = model->m_Placement) {
                return math::Vec3(placement->m_Position.get_x() / ui::g_DispScale,
                                  placement->m_Position.get_y() / ui::g_DispScale,
                                  placement->m_Position.get_z() / ui::g_DispScale);
            }
        }
    }
    return unit->m_Position;
}


// Places the effect at `pos` (battle units), shown unless the unit's attributes hide it.
inline void PlaceEffect(BTLUNIT* unit, effect::EffectHandle& handle, f32 x, f32 y, f32 z) {
    effect::Effect* effect = handle.get();
    if (effect == nullptr) {
        return;
    }
    effect->m_Position = math::Vec3(x * ui::g_DispScale, y * ui::g_DispScale, z * ui::g_DispScale);
    handle.get()->m_Visible = !(unit->m_Attribute & STATUS_EFFECT_HIDE_ATTR);
}

// The turns left of the status `type`.
inline s32 GetStatusTurn(BTLUNIT* unit, s32 type) {
    s32 turn, power;
    unit->getStatus(type, &turn, &power);
    return turn;
}

// True for the bat enemies, whose sparks sit lower.
inline bool IsBasabasa(const std::string& kind) {
    return kind == "UNITKIND_ENEMY_BASABASA" || kind == "UNITKIND_ENEMY_BASABASA_CHURURU" ||
           kind == "UNITKIND_ENEMY_BASABASA_GREEN";
}

// The smoke of a size change, at the unit's feet and following it.
inline void SizeSmoke(BTLUNIT* unit, effect::EffectHandle& handle, const char* name) {
    math::Vec3 pos = unit->m_Position * ui::g_DispScale;
    handle = effect::Entry(g_BattleWork->m_EffectManager, name, "Eff_CMN_BTL_kpa_Smoke", pos, 1.0f,
                           math::Vec3(0.0f, 0.0f, 0.0f));
    if (effect::Effect* smoke = handle.get()) {
        smoke->setFollowUnit(unit, true, 0, 0);
    }
}

// Places one of the attack change effects (started elsewhere) a little below the middle of the
// unit, once 60 frames have passed since it appeared.
inline void PlaceAttackEffect(BTLUNIT* unit, effect::EffectHandle& handle, f32& time) {
    if (time <= 0.0f && handle.get() == nullptr) {
        time = 60.0f;
    }
    if (time <= 0.0f || handle.get() == nullptr) {
        // keep counting
    } else {
        handle.get()->m_Position = math::Vec3(
            (unit->m_Position.get_x() + 0.0f) * ui::g_DispScale,
            (unit->m_Position.get_y() + unit->m_StatusMg * unit->m_Height * 0.5f) * ui::g_DispScale,
            (unit->m_Position.get_z() - 2.0f) * ui::g_DispScale);
    }
    time -= pouch::g_PouchData->fieldTimeStep;
}

}  // namespace

// The ice block breaks: its effect and sound where the block was, then the block is removed.
// 0x71004bd240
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
        scale = unit->m_StatusMg *
                __builtin_bit_cast(f32, __builtin_annotation(__builtin_bit_cast(u32, scale), "fake"));
        brkEff->m_Position = math::Vec3(
            x * ui::g_DispScale, y * ui::g_DispScale,
            z * __builtin_bit_cast(f32, __builtin_annotation(__builtin_bit_cast(u32, ui::g_DispScale), "fake")));
        f32 sx = scale * unit->m_FreezeEffectScale.get_x();
        f32 sy = scale * unit->m_FreezeEffectScale.get_y();
        effect::Effect* brkEff2 = brk.get();
        brkEff2->m_Scale = math::Vec3(sx, sy, scale * unit->m_FreezeEffectScale.get_z());
        snd::se::PlayPos("", "SE_EFF_Ice_Break", x * ui::g_DispScale, y * ui::g_DispScale, z * ui::g_DispScale,
                         snd::Fade(0.0f), 0.0f, 1.0f);
        if (unit->m_Status.m_KindId == unit::KIND_ID_MARIO || unit->m_Status.m_KindId == unit::KIND_ID_PARTY) {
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

// 0x71004bb5c0
void BattleStatusEffectMain(BTLUNIT* unit) {
    // Sleep: the Zs above the body.
    if (GetStatusTurn(unit, STATUS_SLEEP) == 0) {
        DeleteEffect(unit->m_SleepEffect, true);
    } else {
        EntryEffect(unit->m_SleepEffect, "Zzz", "Eff_CMN_BTL_Condition_Zzz");
        math::Vec3 pos = GetBodyModelPos(unit);
        UNITPARTS* body = unit->getBodyParts();
        PlaceEffect(unit, unit->m_SleepEffect, pos.get_x() + unit->m_SleepEffectOffset.get_x(),
                    pos.get_y() + (unit->m_StatusMg * (unit->m_SleepEffectOffset.get_y() + unit->m_Height) * 1.4f +
                                   body->m_EffectOffsetY),
                    pos.get_z() + unit->m_SleepEffectOffset.get_z());
    }

    // Electrified (or a badge's electricity): the sparks, hidden while the unit attacks.
    bool biribiri = GetStatusTurn(unit, STATUS_BIRIBIRI) != 0 || unit->m_BadgeBiribiri != 0;
    bool attacking = unit::IsEventRunning(unit->m_AttackEventContext);
    if (biribiri && !attacking) {
        EntryEffect(unit->m_BiribiriEffect, "Biribiri", "Eff_CMN_BTL_Condition_Spark");
        math::Vec3 pos = GetBodyModelPos(unit);
        f32 dy = unit->m_StatusMg * ((unit->m_BiribiriEffectOffset.get_y() + unit->m_Height - 32.0f) * 0.03125f *
                                     32.0f * 0.5f);
        if ((unit->m_Attribute & unit::UNITATTR_Ceil) && IsBasabasa(unit->m_Kind)) {
            dy = -30.0f;
        }
        UNITPARTS* body = unit->getBodyParts();
        PlaceEffect(unit, unit->m_BiribiriEffect, pos.get_x() + unit->m_BiribiriEffectOffset.get_x(),
                    pos.get_y() + (dy + body->m_EffectOffsetY),
                    pos.get_z() + unit->m_BiribiriEffectOffset.get_z());
    } else {
        DeleteEffect(unit->m_BiribiriEffect, false);
    }

    // Burn: the flames, also hidden while the unit attacks.
    s32 fireTurn = GetStatusTurn(unit, STATUS_FIRE);
    if (unit::IsEventRunning(unit->m_AttackEventContext) || fireTurn == 0) {
        DeleteEffect(unit->m_FireEffect, false);
    } else {
        EntryEffect(unit->m_FireEffect, "Fire", "Eff_CMN_BTL_Condition_Burn");
        math::Vec3 pos = GetBodyPartsModelPos(unit);
        const math::Vec3& offset = unit->m_UnitData->m_FireEffectOffset;
        UNITPARTS* body = unit->getBodyParts();
        f32 x = pos.get_x() + unit->m_StatusMg * offset.get_x();
        f32 y = pos.get_y() + (unit->m_StatusMg * offset.get_y() + body->m_EffectOffsetY);
        f32 z = pos.get_z() + unit->m_StatusMg * offset.get_z();
        // The flames' size is set before their visibility, through the unchecked handle.
        if (effect::Effect* fire = unit->m_FireEffect.get()) {
            fire->m_Position = math::Vec3(x * ui::g_DispScale, y * ui::g_DispScale, z * ui::g_DispScale);
            unit->m_FireEffect->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
            unit->m_FireEffect.get()->m_Visible = !(unit->m_Attribute & STATUS_EFFECT_HIDE_ATTR);
        }
    }

    // Frozen: the ice block, after a delay of 30 frames.
    s32 freezeTurn = GetStatusTurn(unit, STATUS_FREEZE);
    if (!(unit->m_Attribute & unit::UNITATTR_NoStatusEffect)) {
        if (freezeTurn == 0) {
            BSE_FreezeDelete(unit);
        } else if (!unit->m_FreezeStarted) {
            unit->m_FreezeStarted = true;
            unit->m_FreezeDelay = 30.0f;
        } else if (unit->m_FreezeDelay <= 0.0f) {
            EntryEffect(unit->m_FreezeEffect, "Ice", "Eff_CMN_BTL_Condition_Ice_Loop");
            UNITPARTS* body = unit->getBodyParts();
            math::Vec3 pos = GetPartsPos(body);
            f32 scale = unit->m_Width / 20.0f;
            f32 scaleY = unit->m_Height / 36.0f;
            if (scaleY < scale) {
                scale = scaleY;
            }
            if (effect::Effect* ice = unit->m_FreezeEffect.get()) {
                scale *= unit->m_StatusMg;
                ice->m_Position = math::Vec3(
                    (pos.get_x() + unit->m_DispOffset.get_x() + unit->m_FreezeEffectOffset.get_x()) * ui::g_DispScale,
                    (pos.get_y() + unit->m_DispOffset.get_y() +
                     (unit->m_FreezeEffectOffset.get_y() + body->m_EffectOffsetY)) * ui::g_DispScale,
                    (pos.get_z() + (unit->m_FreezeEffectOffset.get_z() - 5.0f)) * ui::g_DispScale);
                unit->m_FreezeEffect.get()->m_Scale =
                    math::Vec3(scale * unit->m_FreezeEffectScale.get_x(), scale * unit->m_FreezeEffectScale.get_y(),
                               scale * unit->m_FreezeEffectScale.get_z());
                unit->m_FreezeBreak = true;
                bool shown = !(unit->m_Attribute & STATUS_EFFECT_HIDE_ATTR);
                unit->m_FreezeEffect.get()->m_Visible = shown;
                if (!shown) {
                    unit->m_FreezeBreak = false;
                }
            }
        } else {
            unit->m_FreezeDelay -= pouch::g_PouchData->fieldTimeStep;
        }
    } else {
        unit->m_FreezeBreak = false;
        BSE_FreezeDelete(unit);
    }

    // Hidden (Vivian's shadow): only removed here, when the battle does not hide the unit.
    if (!(g_BattleWork->m_BattleFlags2 & 1) || !(unit->m_Attribute & unit::UNITATTR_Hide)) {
        DeleteEffect(unit->m_HideEffect, false);
    }

    // Huge and tiny: smoke when the unit becomes big or small and when it is back to normal.
    if (GetStatusTurn(unit, STATUS_BIG) == 0) {
        if (unit->m_Big && !(unit->m_Attribute & unit::UNITATTR_NoStatusEffect)) {
            // The smoke of the change back to normal; its sound while the unit lives and the battle goes on.
            math::Vec3 pos = unit->m_Position * ui::g_DispScale;
            unit->m_BigSmokeEffect = effect::Entry(g_BattleWork->m_EffectManager, "big_smoke", "Eff_CMN_BTL_kpa_Smoke",
                                               pos, 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
            if (effect::Effect* smoke = unit->m_BigSmokeEffect.get()) {
                smoke->m_FollowUnit.assign(util::GetRegistered<util::HandlePtr>(unit));
                smoke->m_Follow = true;
                smoke->m_FollowScale = true;
            }
            if (unit->m_Hp > 0 && !(unit->m_UnitFlags & 0x800000) &&
                !g_BattleWork->m_Command->checkConcluded(true) && unit->m_BaseStatusMg == 1.0f) {
                unit->playSe("SE_EFF_Dekadeka_to_Normal", 0.0f, 1.0f, 0.0f);
            }
        }
        unit->m_Big = false;
    } else if (!unit->m_Big) {
        unit->m_Big = true;
        if (!(unit->m_Attribute & unit::UNITATTR_NoStatusEffect)) {
            SizeSmoke(unit, unit->m_BigSmokeEffect, "big_smoke");
        }
    }
    if (GetStatusTurn(unit, STATUS_SMALL) == 0) {
        if (unit->m_Small && !(unit->m_Attribute & unit::UNITATTR_NoStatusEffect)) {
            // The smoke of the change back to normal; its sound while the unit lives and the battle goes on.
            math::Vec3 pos = unit->m_Position * ui::g_DispScale;
            unit->m_SmallSmokeEffect = effect::Entry(g_BattleWork->m_EffectManager, "small_smoke",
                                                     "Eff_CMN_BTL_kpa_Smoke", pos, 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
            if (effect::Effect* smoke = unit->m_SmallSmokeEffect.get()) {
                smoke->m_FollowUnit.assign(util::GetRegistered<util::HandlePtr>(unit));
                smoke->m_Follow = true;
                smoke->m_FollowScale = true;
            }
            if (unit->m_Hp > 0 && !(unit->m_UnitFlags & 0x800000) &&
                !g_BattleWork->m_Command->checkConcluded(true) && unit->m_BaseStatusMg == 1.0f) {
                unit->playSe("SE_EFF_Minimini_to_Normal", 0.0f, 1.0f, 0.0f);
            }
        }
        unit->m_Small = false;
    } else if (!unit->m_Small) {
        unit->m_Small = true;
        if (!(unit->m_Attribute & unit::UNITATTR_NoStatusEffect)) {
            SizeSmoke(unit, unit->m_SmallSmokeEffect, "small_smoke");
        }
    }

    // Attack up and down: placed while the status lasts, removed with it.
    if (GetStatusTurn(unit, STATUS_TUYOTUYO) == 0) {
        if (unit->m_TuyotuyoEffect.get() != nullptr) {
            DeleteEffect(unit->m_TuyotuyoEffect, false);
            unit->m_TuyotuyoEffectTime = 0.0f;
        }
    } else {
        PlaceAttackEffect(unit, unit->m_TuyotuyoEffect, unit->m_TuyotuyoEffectTime);
    }
    if (GetStatusTurn(unit, STATUS_YOWAYOWA) == 0) {
        if (unit->m_YowayowaEffect.get() != nullptr) {
            DeleteEffect(unit->m_YowayowaEffect, false);
            unit->m_YowayowaEffectTime = 0.0f;
        }
    } else {
        PlaceAttackEffect(unit, unit->m_YowayowaEffect, unit->m_YowayowaEffectTime);
    }
}

// 0x71004bcf20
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

// 0x71004bd5a0
bool BSE_TurnFirstProcessEffectMain(BTLUNIT* unit) {
    s32 state = unit->m_BurnDamageFlameState;
    if (state == 0 || unit->m_BurnDamageFlameActive != 1) {
        return false;
    }
    switch (state) {
    case 1: {
        unit->m_BurnDamageFlameState = 2;
        unit->m_BurnDamageFlameScale = 1.0f;
        unit->m_BurnDamageFlameEffect =
            effect::Entry(g_BattleWork->m_EffectManager, "Burn", "Eff_CMN_BTL_Condition_Burn",
                          math::Vec3(0.0f, -1000.0f, 0.0f), 1.0f, math::Vec3(0.0f, 0.0f, 0.0f));
        unit->m_BurnDamageFlameTime = 0.0f;
        unit->m_BurnDamageSound =
            snd::se::PlayPos("", "SE_EFF_Fire_Damage", 0.0f, -1000.0f, 0.0f, snd::Fade(0.0f), 0.0f, 1.0f);
        break;
    }
    case 2: {
        f32 time = pouch::g_PouchData->fieldTimeStep + unit->m_BurnDamageFlameTime;
        unit->m_BurnDamageFlameTime = time;
        unit->m_BurnDamageFlameScale = nn::util::SinEst(nn::util::DegreeToRadian(time * 3.0f)) + 1.0f;
        if (time >= 60.0f) {
            unit->m_BurnDamageFlameState = 3;
        }
        break;
    }
    case 3: {
        if (effect::Effect* flame = unit->m_BurnDamageFlameEffect.get()) {
            flame->kill();
        }
        unit->m_BurnDamageFlameEffect.reset();
        unit->m_BurnDamageFlameState = 0;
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
        BattleDamageDirect(-5, unit, nullptr, damage, 0, 0, 0x119, 0, 0, 0, true, -5, 0);
        if (unit->m_Status.m_KindId == unit::KIND_ID_MARIO) {
            g_BattleWork->m_MarioFireDamageCount++;
            unit->m_BurnDamageVib = snd::se::PlayPos("", "VIB_EFF_Fire_Damage", 0.0f, -1000.0f, 0.0f,
                                                     snd::Fade(0.0f), 0.0f, 1.0f);
        } else if (unit->m_Status.m_KindId == unit::KIND_ID_PARTY) {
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

// The priority of a status change in the queues, -1 for a status without a message.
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

// The statuses whose messages show, by priority (BattleStatusChangeMsgMain sorts them by age).
const s32 s_StatusChangeMsgPriority[] = {
    STATUS_CHARGE, STATUS_POISON, STATUS_SLEEP, STATUS_STAN, STATUS_GURUGURU, STATUS_CONFUSION,
    STATUS_BIRIBIRI, STATUS_DODGE, STATUS_FIRE, STATUS_FREEZE, STATUS_BIG, STATUS_SMALL,
    STATUS_TUYOTUYO, STATUS_YOWAYOWA, STATUS_HARD, STATUS_SOFT, STATUS_ALLERGY, STATUS_TRANS,
    STATUS_QUICK, STATUS_SLOW, STATUS_COUNTER, STATUS_BOMB_COUNTER, STATUS_REGENERATION_HP,
    STATUS_REGENERATION_FP,
};
const s32 STATUS_CHANGE_MSG_SHOWN = sizeof(s_StatusChangeMsgPriority) / sizeof(s_StatusChangeMsgPriority[0]);

}  // namespace

// The order BattleStatusChangeMsgMain shows the waiting messages in (0x71025736a0).
static s32 s_StatusChangeMsgOrder[STATUS_CHANGE_MSG_MAX];
// The text of the message, as UTF-8 (0x7102604890).
static char s_StatusChangeMsgText[0xa00];
// The messages of each status: its Japanese name and the labels of its change and its recovery
// (0x7100ed1c20).
struct StatusChangeMsgDef {
    s32 m_Status;  // -1: the end
    const char* m_Name;
    const char* m_ChangeLabel;
    const char* m_RecoverLabel;
};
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

// 0x71004bdd90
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
        e[i].pad_10[0] = 0;
        e[i].pad_10[1] = 0;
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

// 0x71004be7e0
void BattleStatusChangeMsgSetAnnouce(BTLUNIT* unit, s32 index, s32 changed, s32 strength, s32 serial) {
    StatusChangeMsg* msg = &g_BattleWork->m_StatusChangeMsgs[index];
    msg->m_UnitId = unit->m_Id;
    msg->m_Type = index;
    msg->m_Timer = 0.0f;
    msg->m_Strength = strength;
    msg->m_Changed = changed;
    msg->m_Serial = serial;
    u32 flag;
    if (unit->m_KindId == unit::KIND_ID_MARIO) {
        flag = STATUS_CHANGE_MSG_MARIO;
    } else if (unit->m_KindId == unit::KIND_ID_PARTY && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
        flag = STATUS_CHANGE_MSG_PARTY;
    } else {
        flag = STATUS_CHANGE_MSG_OTHER;
    }
    msg->m_Flags |= flag;
}

// 0x71004be860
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

// Empties announcement `work` (as ui::Manager::clearWork does each).
static inline void ClearAnnounce(ui::Manager::Work& work) {
    work.m_Id = 0;
    for (s32 i = 0; i < 4; i++) {
        work.m_Values[i].m_Type = unit::UNITWORK_INT;
        work.m_Values[i].m_Value = 0;
    }
    memset(work.m_Text, 0, sizeof(work.m_Text) + sizeof(f32) * 3);
}

// 0x71004bea40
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
        if (g_BattleWork->m_UIManager->getUI<ui::UIMessage>()->m_Explains[0].m_State == 0) {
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
            info.pad_10[0] = 0;
            info.pad_10[1] = 0;
        }
        unit->m_StatusChangeSerial = 0;
    }
    return ret;
}

// 0x71004bf310
bool BattleStatusChangeMsgCheck() {
    BattleWork* wp = g_BattleWork;
    if (wp->m_BattleFlags2 & 8) {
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

// 0x71004bf20c
template <>
UIMessage* Manager::getUI<UIMessage>() {
    return DynamicCast<UIMessage>(m_UIs[UI_INDEX_MESSAGE].get());
}

}  // namespace ui

}  // namespace btl
}  // namespace wld
