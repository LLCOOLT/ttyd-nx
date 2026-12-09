// Helpers of the battle's damage functions (unit ui/hud by the unit table; the damage functions
// themselves, 0x7100462740, 0x71004643c0 and 0x710046aa10, are not decompiled yet): the names of
// the damage sounds and vibrations, the status effects' miss effects, the resistance table and
// the resistance effects.

#include <string>

#include "pouch/pouch.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/effect.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/target.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {

namespace ui {

// TODO: UIUpDown has no class yet (DynamicCast needs it).
// 0x710046d4c8
template <>
UIUpDown* Manager::getUI<UIUpDown>() {
    return DynamicCast<UIUpDown>(m_UIs[UI_INDEX_UP_DOWN].get());
}

}  // namespace ui

namespace {

// The weapon kinds the sound names follow: the hammer, the boots, a partner's attack (the
// damage functions' own values).
const s32 DAMAGE_KIND_HAMMER = 5;
const s32 DAMAGE_KIND_JUMP = 6;
const s32 DAMAGE_KIND_PARTY = 7;
// The damage pattern of a hit that does not pass the ice (no "_IceOutside").
const s32 DAMAGE_PATTERN_NO_ICE = 0x1e;
const s32 BATTLEDATA_ATTACK_END = 10;

inline unit::UnitWork GetUnitData(unit::BTLUNIT* unit, s32 index) {
    const data::BATTLEDATA* entry = unit->m_DataTable;
    if (entry != nullptr) {
        for (; entry->m_Index != 0; entry++) {
            if (entry->m_Index == index) {
                return entry->m_Data;
            }
        }
    }
    return unit::UnitWork();
}

// Non-zero value for empty check.
inline u64 GetUnitWorkValue(const unit::UnitWork& work) {
    switch (work.m_Type) {
    case unit::UNITWORK_INT:
        return static_cast<u32>(work.m_Value.i);
    case unit::UNITWORK_FLOAT:
        return static_cast<u32>(static_cast<s32>(work.m_Value.f));
    case unit::UNITWORK_STRING:
        return reinterpret_cast<uintptr_t>(work.m_Value.str);
    case unit::UNITWORK_POINTER:
        return reinterpret_cast<uintptr_t>(work.m_Value.pointer);
    default:
        return 0;
    }
}

}  // namespace

// MakeDamageSoundName (0x710046bb30), MakeDamageSoundExtra (0x710046bea0),
// MakeNoDamageSoundName (0x710046c110), StatusMissEffectSet (0x710046c250) and
// GetRegistStatus (0x710046d3f0) live in src/wld/btl/battle_damage.cpp alongside
// BattleDamageSound and BattleSetStatusDamage.

namespace ui {
extern f32 g_DispScale;
}  // namespace ui

// Plays the effect of a resisted element (Eff_CMN_BTL_Res_Fire, _Ice, _Thunder, _Explosion) at
// part `parts` of `unit`.
// 0x710046d5d0
__attribute__((used)) static void RegistEffectEntry(unit::BTLUNIT* unit, unit::UNITPARTS* parts, s32 element) {
    f32 partZ;
    if ((parts->m_Attribute & unit::PARTSATTR_Independence) != 0) {
        partZ = parts->m_Position.get_z();
    } else {
        partZ = parts->m_Unit->m_Position.get_z() + parts->m_OffsetPos.get_z();
    }
    f32 x = unit->m_Position.get_x() + unit->m_StatusEffectOffset.get_x() * unit->m_StatusMg;
    f32 y;
    if ((unit->m_Attribute & 2) != 0 &&
        (unit->m_Kind == "UNITKIND_ENEMY_BASABASA" || unit->m_Kind == "UNITKIND_ENEMY_BASABASA_CHURURU" ||
         unit->m_Kind == "UNITKIND_ENEMY_BASABASA_GREEN")) {
        y = unit->m_Position.get_y() - unit->m_StatusEffectOffset.get_y() * unit->m_StatusMg;
    } else {
        y = unit->m_Position.get_y() + unit->m_StatusEffectOffset.get_y() * unit->m_StatusMg;
    }
    f32 z = (partZ + parts->m_HitBaseOffset.get_z() * unit->m_StatusMg +
             parts->m_HitOffset.get_z() * unit->m_StatusMg) +
            (unit->m_StatusEffectOffset.get_z() * unit->m_StatusMg + 20.0f);
    switch (element) {
    case unit::DEFENCE_FIRE: {
        math::Vec3 pos = math::Vec3(x, y, z + 10.0f) * ui::g_DispScale;
        effect::Entry(1.0f, g_BattleWork->m_EffectManager, "regist", "Eff_CMN_BTL_Res_Fire", pos,
                      math::Vec3(0.0f, 0.0f, 0.0f));
        break;
    }
    case unit::DEFENCE_ICE: {
        math::Vec3 pos = math::Vec3(x, y, z + 10.0f) * ui::g_DispScale;
        effect::Entry(1.0f, g_BattleWork->m_EffectManager, "regist", "Eff_CMN_BTL_Res_Ice", pos,
                      math::Vec3(0.0f, 0.0f, 0.0f));
        break;
    }
    case unit::DEFENCE_EXP: {
        math::Vec3 pos = math::Vec3(x, y, z + 10.0f) * ui::g_DispScale;
        effect::Entry(1.0f, g_BattleWork->m_EffectManager, "regist", "Eff_CMN_BTL_Res_Explosion", pos,
                      math::Vec3(0.0f, 0.0f, 0.0f));
        break;
    }
    case unit::DEFENCE_THUNDER: {
        math::Vec3 pos = math::Vec3(x, y, z + 10.0f) * ui::g_DispScale;
        effect::Entry(1.0f, g_BattleWork->m_EffectManager, "regist", "Eff_CMN_BTL_Res_Thunder", pos,
                      math::Vec3(0.0f, 0.0f, 0.0f));
        break;
    }
    }
}

// Ends the attack on every unit the weapon targets: runs each target's data event 10 (the
// end of being attacked; GameCube TTYD's BattleAttackDeclareAll has the declaring side).
// 0x710046b860
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void BattleAttackEndAll(s32 index) {
    (void)index;
    WeaponTargetWork& work = g_WeaponTargetWork;
    for (s32 i = 0; i < work.m_TargetCount; i++) {
        unit::BTLUNIT* unit = g_BattleWork->getUnit(work.m_Targets[work.m_Order[i]].m_UnitId);
        if (unit == nullptr) {
            continue;
        }
        unit::UnitWork data = GetUnitData(unit, BATTLEDATA_ATTACK_END);
        if (GetUnitWorkValue(data) == 0) {
            continue;
        }
        if (unit::IsEventRunning(unit->m_AttackEventContext)) {
            continue;
        }
        if (unit::IsEventRunning(unit->m_DamageEventContext)) {
            continue;
        }
        if (unit->m_Hp < 1) {
            continue;
        }
        const char* func = reinterpret_cast<const char*>(data.getPointer());
        as::ContextHandle handle =
            unit::RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id, "attackEnd", func, 0);
        handle->m_BattleUnitId = unit->m_Id;
        unit->m_AttackEventContext = handle;
    }
}

}  // namespace btl
}  // namespace wld
