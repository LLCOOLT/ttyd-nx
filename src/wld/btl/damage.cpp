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

// The suffixes of a partner's attack by the partner's level (the table at 0x7100d27f48).
// TODO: the three strings are read through a jump table; check them.
const char* const s_PartyLvSuffixes[] = {"_Lv1", "_Lv2", "_Lv3"};

// The level of a partner unit (KIND_ID 1, a stand-in, or KIND_ID_PARTY), -1 for another unit.
inline s32 PartyLv(unit::BTLUNIT* unit) {
    if (unit->m_KindId != 1 && unit->m_KindId != unit::KIND_ID_PARTY) {
        return -1;
    }
    s32 id = g_BattleWork->getPartyId(unit->m_Kind);
    return pouch::g_PouchData->party[id].lv;
}

// Whether `unit` is frozen: a hit on it plays the "_IceOutside" sound.
inline bool IsFrozen(unit::BTLUNIT* unit) {
    s32 turn;
    s32 strength;
    unit->getStatus(STATUS_FREEZE, &turn, &strength);
    return turn != 0;
}

}  // namespace

// The damage sound `name` for an attack of kind `kind` by `attacker` on `target`: the hammer's
// and the boots' levels, a partner's level and the ice are added to the name.
// 0x710046bb30
static void MakeDamageSoundName(std::string* out, unit::BTLUNIT* attacker, unit::BTLUNIT* target,
                                const char* name, s32 kind, s32 pattern) {
    *out = name;
    if (kind == DAMAGE_KIND_PARTY) {
        s32 lv = PartyLv(attacker);
        if (lv >= 0 && lv < 3) {
            out->append(s_PartyLvSuffixes[lv]);
        }
    } else if (kind == DAMAGE_KIND_JUMP) {
        switch (pouch::g_PouchData->getBootsLv()) {
        case 3:
            out->append("_Jump_Lv3");
            break;
        case 2:
            out->append("_Jump_Lv2");
            break;
        case 1:
            out->append("_Jump_Lv1");
            break;
        }
    } else if (kind == DAMAGE_KIND_HAMMER) {
        // FAKE: getHammerLv is inlined here.
        switch (pouch::g_PouchData->getHammerLv()) {
        case 3:
            out->append("_Hammer_Lv3");
            break;
        case 2:
            out->append("_Hammer_Lv2");
            break;
        case 1:
            out->append("_Hammer_Lv1");
            break;
        }
    }
    if (pattern != DAMAGE_PATTERN_NO_ICE && IsFrozen(target)) {
        out->append("_IceOutside");
    }
}

// The vibration of an attack of kind `kind` by `attacker`, empty unless bit 19 of `flags` is
// set.
// 0x710046bea0
static void MakeDamageSoundExtra(std::string* out, unit::BTLUNIT* attacker, s32 kind, u32 flags) {
    *out = std::string();
    if (!(flags & 0x80000)) {
        return;
    }
    if (kind == DAMAGE_KIND_PARTY) {
        s32 lv = PartyLv(attacker);
        if (lv == 2) {
            *out = "VIB_BTL_MAR_Attack_Party_Lv3";
        } else if (lv == 1) {
            *out = "VIB_BTL_MAR_Attack_Party_Lv2";
        } else if (lv == 0) {
            *out = "VIB_BTL_MAR_Attack_Party_Lv1";
        }
        // TODO: the "otsuyo" and "_EFF_Ice" names of this function are not placed yet.
        return;
    }
    if (kind == DAMAGE_KIND_JUMP) {
        switch (pouch::g_PouchData->getBootsLv()) {
        case 3:
            *out = "VIB_BTL_MAR_Attack_Jump_Lv3";
            break;
        case 2:
            *out = "VIB_BTL_MAR_Attack_Jump_Lv2";
            break;
        case 1:
            *out = "VIB_BTL_MAR_Attack_Jump_Lv1";
            break;
        }
    } else if (kind == DAMAGE_KIND_HAMMER) {
        switch (pouch::g_PouchData->getHammerLv()) {
        case 3:
            *out = "VIB_BTL_MAR_Attack_Hammer_Lv3";
            break;
        case 2:
            *out = "VIB_BTL_MAR_Attack_Hammer_Lv2";
            break;
        case 1:
            *out = "VIB_BTL_MAR_Attack_Hammer_Lv1";
            break;
        }
    }
}

// The sound `name` of a hit that does no damage on `target`, with "_IceOutside" on a frozen one.
// 0x710046c110
static void MakeNoDamageSoundName(std::string* out, unit::BTLUNIT* target, const char* name, s32 kind,
                                  s32 pattern) {
    (void)kind;
    *out = name;
    if (pattern != DAMAGE_PATTERN_NO_ICE && IsFrozen(target)) {
        out->append("_IceOutside");
    }
}

// Plays the miss effect of status `status` over `unit` (Eff_CMN_BTL_Condition_*_Miss, the _L
// ones for a large unit); the bats' effect is placed under them.
// 0x710046c250
static void StatusMissEffectSet(unit::BTLUNIT* unit, s32 status) {
    (void)unit;
    (void)status;
    // TODO: 4.5 KB. The position (m_Position plus the unit's offset at 0x3a0 scaled by 0x484,
    // below the bats UNITKIND_ENEMY_BASABASA, _CHURURU and _GREEN), then a switch on `status`
    // that plays the effect and its sound (snd::se::PlayPos).
}

// The resistance of a regist table (REGISTSTATUS, by its values) to status `status`, 100 for a
// status it has no value for.
// 0x710046d3f0
static s32 GetRegistStatus(const s32* regist, s32 status) {
    // The value of each status in the table, -1 for none.
    static const s8 s_Index[] = {
        14, 0, 1, 2, 3, 4, 5, 19, 6, 7, 8, 9, 10, 11, 12, 13, -1, -1, 20, 17, 18, -1, -1, -1, -1, 15, 16, 21,
    };
    if (status < 0 || status >= static_cast<s32>(sizeof(s_Index)) || s_Index[status] < 0) {
        return 100;
    }
    return regist[s_Index[status]];
}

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
        // TODO: 712 bytes. Looks up event 10 in the unit's data table (BTLUNIT 0x288; the
        // table ends at id 0, and the values -230000000, -260000000, -270000000 and -10000000
        // stand for no event) and, unless the unit's event script (the handle at 0x12a0) is
        // already running it, starts it.
    }
}

}  // namespace btl
}  // namespace wld
