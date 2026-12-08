// Helpers of the battle's damage functions (unit ui/hud by the unit table; the damage functions
// themselves, 0x7100462740, 0x71004643c0 and 0x710046aa10, are not decompiled yet): the names of
// the damage sounds and vibrations, the status effects' miss effects, the resistance table and
// the resistance effects.

#include <string>

#include "pouch/pouch.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/unit/btlunit.h"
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

// Plays the effect of a resisted element (Eff_CMN_BTL_Res_Fire, _Ice, _Thunder, _Explosion) at
// part `parts` of `unit`.
// 0x710046d5d0
static void RegistEffectEntry(unit::BTLUNIT* unit, unit::UNITPARTS* parts, s32 element) {
    (void)unit;
    (void)parts;
    (void)element;
    // TODO: the position (the part's own, or its unit's plus its offset; the bats below), and
    // the effect by `element` ("regist" is the effect's group).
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
