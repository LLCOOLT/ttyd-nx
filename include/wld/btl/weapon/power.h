#pragma once

// The damage functions a weapon names (WEAPON::m_DamageFunction): each works out the power of
// an attack by `attacker` with `weapon` on `parts` of `target`. data::GetDamageFunction finds
// them by these names. Most sit in a unit of their own (0x71004011f0 onward,
// src/wld/btl/weapon/power.cpp); the special moves' are with the special moves (src/wld/btl/sac/power.cpp).

#include "types.h"

namespace wld {
namespace btl {
namespace data {
struct WEAPON;
}  // namespace data
namespace unit {
class BTLUNIT;
class UNITPARTS;
}  // namespace unit

namespace weapon {

typedef s32 (*DamageFunction)(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                              unit::UNITPARTS* parts);

s32 weaponGetPowerDefault(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);                     // 0x71004011f0
s32 weaponGetFPPowerDefault(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);                   // 0x7100401200
s32 weaponGetPowerFromMarioJumpLv(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);             // 0x7100401210
s32 weaponGetPowerFromMarioHammerLv(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);           // 0x7100401260
s32 weaponGetPowerOverlapJump1(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);                // 0x71004012b0
s32 weaponGetPowerOverlapHammer1(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);              // 0x71004014f0
s32 weaponGetPowerFromPartyAttackLv(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);           // 0x7100401730
s32 weaponGetPowerFromGulliblePartyAttackLv(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);   // 0x7100401800
s32 weaponGetACOutputParam(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);                    // 0x71004018d0
s32 weaponGetPowerHPHalf(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);                      // 0x7100401900
s32 weaponGetPowerHPHalf2(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);                     // 0x7100401920
s32 weaponGetFPPowerFPHalf(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);                    // 0x7100401940
s32 weaponGetPowerSlotPoisonKinokoHP(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);          // 0x7100401960
s32 weaponGetPowerSlotPoisonKinokoFP(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);          // 0x7100401a00
s32 weaponGetPowerTatsumaki(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);                   // 0x7100401aa0
s32 weaponGetPower_Deka(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);                       // 0x71004cb0a0
s32 weaponGetPower_Scissor(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);                    // 0x71004d3a10
s32 weaponGetPower_ZubaStar(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);                   // 0x71004d8bf0
s32 weaponGetPower_Gonbaba(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);                    // 0x71006f89e0

}  // namespace weapon
}  // namespace btl
}  // namespace wld
