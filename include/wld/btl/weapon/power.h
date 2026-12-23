#pragma once

// The damage functions a weapon names (WEAPON::m_DamageFunction): each works out the power of an attack by
// `attacker` with `weapon` on `parts` of `target`. data::GetDamageFunction finds them by these names. The
// special moves' are in src/wld/btl/sac/power.cpp, the others in src/wld/btl/weapon/power.cpp.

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

s32 weaponGetPowerDefault(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetFPPowerDefault(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetPowerFromMarioJumpLv(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetPowerFromMarioHammerLv(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetPowerOverlapJump1(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetPowerOverlapHammer1(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetPowerFromPartyAttackLv(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetPowerFromGulliblePartyAttackLv(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetACOutputParam(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetPowerHPHalf(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetPowerHPHalf2(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetFPPowerFPHalf(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetPowerSlotPoisonKinokoHP(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetPowerSlotPoisonKinokoFP(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetPowerTatsumaki(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetPower_Deka(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetPower_Scissor(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetPower_ZubaStar(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);
s32 weaponGetPower_Gonbaba(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts);

}  // namespace weapon
}  // namespace btl
}  // namespace wld
