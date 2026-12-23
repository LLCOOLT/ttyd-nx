// The damage functions the weapons name (unit wld/btl/weapon): the power of an attack from the weapon's raw
// powers (WEAPON::m_RawPower), the action command's result, the levels of Mario's boots and hammer, the
// partners' levels and the badges worn.

#include <string>

#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/weapon/power.h"

namespace wld {
namespace btl {
namespace weapon {

namespace {

// The highest index of the raw powers by level: two per level (a missed and a successful action
// command), three levels.
const s32 POWER_LV_INDEX_MAX = 5;

// The raw powers of the overlap and tornado weapons: the power by level, the badge that adds to
// it and the power each badge adds.
const s32 RAW_POWER_OVERLAP_BADGE = 6;
const s32 RAW_POWER_OVERLAP_BADGE_POWER = 7;

/** 1 for a successful action command (AC_RESULT_SUCCESS), 0 for a miss. */
inline s32 IsACSuccess() {
    return (g_BattleWork->m_AC->m_Result >> 1) & 1;
}

/**
 * The index of the raw power for a level: two per level (`index` is the first), the second for a
 * successful action command.
 */
inline s32 GetPowerLvIndex(s32 success, s32 index) {
    index += success;
    return index < POWER_LV_INDEX_MAX ? index : POWER_LV_INDEX_MAX;
}

/**
 * The first index of Mario's level `lv` (from 1) of his boots or hammer. The levels are signed
 * bytes (ldrsb; `char` is unsigned here).
 */
inline s32 GetMarioLvIndex(s8 lv) {
    return (lv - 1) * 2;
}

/** How many of badge `name` Mario wears. */
inline s32 CountEquipBadge(const char* name) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 count = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch->equipBadges[i] == name) {
            count++;
        }
    }
    return count;
}

/** The power of a partner's attack by its level. */
inline s32 GetPartyAttackPower(unit::BTLUNIT* attacker, data::WEAPON* weapon) {
    s32 id = g_BattleWork->getPartyId(attacker->m_Kind);
    return weapon->m_RawPower[GetPowerLvIndex(IsACSuccess(), pouch::g_PouchData->party[id].lv * 2)];
}

}  // namespace

/** The weapon's first raw power. */
s32 weaponGetPowerDefault(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                          unit::UNITPARTS* parts) {
    return weapon->m_RawPower[0];
}

/** The weapon's FP power. */
s32 weaponGetFPPowerDefault(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                            unit::UNITPARTS* parts) {
    return weapon->m_FPRawPower;
}

/** The power by the boots' level, plus the ITEM_BADGE_JUMP_ONLY (Jumpman) badges. */
s32 weaponGetPowerFromMarioJumpLv(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                                  unit::UNITPARTS* parts) {
    s32 index = GetPowerLvIndex(IsACSuccess(), GetMarioLvIndex(pouch::g_PouchData->bootsLv));
    return attacker->m_BadgeJumpOnly + weapon->m_RawPower[index];
}

/** The power by the hammer's level, plus the ITEM_BADGE_HAMMER_ONLY (Hammerman) badges. */
s32 weaponGetPowerFromMarioHammerLv(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                                    unit::UNITPARTS* parts) {
    s32 index = GetPowerLvIndex(IsACSuccess(), GetMarioLvIndex(pouch::g_PouchData->hammerLv));
    return attacker->m_BadgeHammerOnly + weapon->m_RawPower[index];
}

/**
 * The jump's power by level, plus the power of each badge of the weapon's kind (Power Bounce
 * and the like).
 */
s32 weaponGetPowerOverlapJump1(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                               unit::UNITPARTS* parts) {
    const char* badge = reinterpret_cast<const char*>(weapon->m_RawPower[RAW_POWER_OVERLAP_BADGE]);
    s32 power = weapon->m_RawPower[GetPowerLvIndex(IsACSuccess(), GetMarioLvIndex(pouch::g_PouchData->bootsLv))];
    s32 jumpOnly = attacker->m_BadgeJumpOnly;
    s32 badgePower = weapon->m_RawPower[RAW_POWER_OVERLAP_BADGE_POWER];
    s32 count;
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
        bool on = pouch::g_Switch->getGswf(("GSWF_" + std::string(badge)).c_str());
        count = on;
    } else {
        count = CountEquipBadge(badge);
    }
    return jumpOnly + power + count * badgePower;
}

/** The hammer's power by level, plus the power of each badge of the weapon's kind. */
s32 weaponGetPowerOverlapHammer1(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                                 unit::UNITPARTS* parts) {
    const char* badge = reinterpret_cast<const char*>(weapon->m_RawPower[RAW_POWER_OVERLAP_BADGE]);
    s32 power = weapon->m_RawPower[GetPowerLvIndex(IsACSuccess(), GetMarioLvIndex(pouch::g_PouchData->hammerLv))];
    s32 hammerOnly = attacker->m_BadgeHammerOnly;
    s32 badgePower = weapon->m_RawPower[RAW_POWER_OVERLAP_BADGE_POWER];
    s32 count;
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
        bool on = pouch::g_Switch->getGswf(("GSWF_" + std::string(badge)).c_str());
        count = on;
    } else {
        count = CountEquipBadge(badge);
    }
    return hammerOnly + power + count * badgePower;
}

/** The partner's power by its level. */
s32 weaponGetPowerFromPartyAttackLv(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                                    unit::UNITPARTS* parts) {
    return GetPartyAttackPower(attacker, weapon);
}

/** The same for the attack the partner makes while confused. */
s32 weaponGetPowerFromGulliblePartyAttackLv(unit::BTLUNIT* attacker, data::WEAPON* weapon,
                                            unit::BTLUNIT* target, unit::UNITPARTS* parts) {
    return GetPartyAttackPower(attacker, weapon);
}

/**
 * One of the action command's output parameters (the first raw power is its index) plus the
 * second raw power, at least 0.
 */
s32 weaponGetACOutputParam(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                           unit::UNITPARTS* parts) {
    BattleWork* work = g_BattleWork;
    s32 index = weapon->m_RawPower[0];
    s32 add = weapon->m_RawPower[1];
    s32 power = work->m_AC->m_OutputParams[index] + add;
    return power < 0 ? 0 : power;
}

/** Half the target's HP, rounded up. */
s32 weaponGetPowerHPHalf(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                         unit::UNITPARTS* parts) {
    return (target->m_Hp & 1) + target->m_Hp / 2;
}

/** Half the target's HP, rounded down. */
s32 weaponGetPowerHPHalf2(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                          unit::UNITPARTS* parts) {
    return target->m_Hp / 2;
}

/** Half the target's FP, rounded up. */
s32 weaponGetFPPowerFPHalf(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                           unit::UNITPARTS* parts) {
    return (target->m_Fp & 1) + target->m_Fp / 2;
}

/**
 * The HP the poison mushrooms of the slots take (the battle data's BINGO_SLOT_DOKU_HP_DOWN_RATE
 * divides the target's HP).
 */
s32 weaponGetPowerSlotPoisonKinokoHP(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                                     unit::UNITPARTS* parts) {
    s32 rate = static_cast<s32>(data::GetParamData("BINGO_SLOT_DOKU_HP_DOWN_RATE", 0)->m_Value);
    return target->m_Hp / rate;
}

/** The FP the poison mushrooms of the slots take. */
s32 weaponGetPowerSlotPoisonKinokoFP(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                                     unit::UNITPARTS* parts) {
    s32 rate = static_cast<s32>(data::GetParamData("BINGO_SLOT_DOKU_FP_DOWN_RATE", 0)->m_Value);
    return target->m_Fp / rate;
}

/** The first raw power plus the second for each ITEM_BADGE_TATSUMAKI_JUMP (Tornado Jump) badge. */
s32 weaponGetPowerTatsumaki(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                            unit::UNITPARTS* parts) {
    return weapon->m_RawPower[0] + CountEquipBadge("ITEM_BADGE_TATSUMAKI_JUMP") * static_cast<s32>(weapon->m_RawPower[1]);
}

}  // namespace weapon
}  // namespace btl
}  // namespace wld
