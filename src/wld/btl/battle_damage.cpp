// The battle's damage (unit ui/hud by the unit table; the GameCube release's battle_damage.c):
// the direct damage, the status damage, the hit checks, the counters and the attack
// declarations. The helpers these call are in src/wld/btl/damage.cpp. The six largest
// functions are drafted only in outline (TODO).

#include <cstring>
#include <random>
#include <string>

#include "math/random.h"
#include "pouch/pouch.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/stage.h"
#include "wld/btl/target.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/unit/parts.h"

namespace wld {
namespace btl {
namespace ui {

// 0x7100462640
template <>
UIDamage* Manager::getUI<UIDamage>() {
    return DynamicCast<UIDamage>(m_UIs[UI_INDEX_DAMAGE].get());
}

// 0x710046a378
template <>
UIAC* Manager::getUI<UIAC>() {
    return DynamicCast<UIAC>(m_UIs[UI_INDEX_AC].get());
}

}  // namespace ui

namespace {

// The index of the attack declaration in a unit's data table (BTLUNIT::getData).
const s32 BATTLEDATA_ATTACK_DECLARE = 9;

// A hundred-sided die: 0 to 99.
inline s32 Rand100() {
    std::uniform_int_distribution<s32> dist(0, 99);
    return dist(math::g_RandomEngine);
}

// The value of the battle parameter `name`.
inline f32 ParamValue(const char* name) { return data::GetParamData(name, 0)->m_Value; }

// Whether `unit` has status `status`.
inline bool HasStatus(unit::BTLUNIT* unit, s32 status) {
    s32 turn;
    s32 strength;
    unit->getStatus(status, &turn, &strength);
    return turn != 0;
}

// Whether `name` is the weapon `weapon` names.
inline bool IsWeapon(const data::WEAPON* weapon, const char* name) {
    return weapon->m_Name != nullptr && strcmp(weapon->m_Name, name) == 0;
}

// The unit with index `id`, or null.
inline unit::BTLUNIT* GetUnit(u32 id) { return g_BattleWork->getUnit(id); }

// Runs the attack declaration event of `unit`, unless its attack event still runs.
inline void RunAttackDeclare(unit::BTLUNIT* unit) {
    const char* func = reinterpret_cast<const char*>(unit->getData(BATTLEDATA_ATTACK_DECLARE));
    if (func == nullptr) {
        return;
    }
    as::ContextHandle handle =
        unit::RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id, "attackDeclare", func, 0);
    if (handle.get() == nullptr) {
        return;
    }
    handle->m_BattleUnitId = unit->m_Id;
    if (unit::IsEventRunning(unit->m_AttackEventContext)) {
        return;
    }
    unit->m_AttackEventContext = handle;
}

}  // namespace

// Damages part `part` of `target` by `damage` HP and `fpDamage` FP from the unit `attackerId`
// (-5 for none): the hit effects by the element of `result`, the numbers, the sounds
// (BattleDamageSound), the HP and FP, waking a sleeping target and the audience.
// 0x7100461150
void BattleDamageDirect(s32 attackerId, unit::BTLUNIT* target, unit::UNITPARTS* part, s32 damage, s32 fpDamage,
                        s32 fpLost, u32 result, u32 pattern, s32 unused, u32 soundKind, bool canWake, s32 sourceId,
                        u32 soundFlags) {
    (void)unused;
    unit::BTLUNIT* attacker = GetUnit(attackerId);
    unit::BTLUNIT* source = GetUnit(sourceId);
    (void)source;
    // TODO (5360 bytes): the GameCube flow with the Switch's additions:
    // - damage clamped to 99 ("MAX_DAMAGE"), the attacker's total, the target's current part and
    //   damage pattern (UNITATTR_NoSpin drops the slap patterns);
    // - unless absorbed: Eff_CMN_BTL_Hit_Fire/_Explosion (with Eff_chNACY_FLD_Smoke),
    //   _Thunder, _Ice (_Ice_Add), _Hanyou at the part's position; ui::UIDamage::damageHP and
    //   the FP number (0x710083ded4), heals by healHP/healFP for negative damage;
    // - BattleDamageSound(attacker, target, part, damage, fpDamage, fpLost, result, pattern,
    //   soundKind, soundFlags);
    // - the HP and FP (RunRecoverHpEvent, RunRecoverFpEvent), the flower damage
    //   (DAMAGE_FLOWER_EXEC_RATE, SE_EFF_Flower_Damage), the emergency mushroom
    //   (ITEM_USE_KINKYUU_KINOKO);
    // - waking: canWake and DAMAGE_WAKEUP_RATE (CHARGE_DAMAGE_WAKEUP_RATE while charged);
    // - the audience (AudienceWork::leaveBooing) and Eff_CMN_FLD_Fukidashi_Surprised.
    (void)attacker;
    (void)target;
    (void)part;
    (void)damage;
    (void)fpDamage;
    (void)fpLost;
    (void)result;
    (void)pattern;
    (void)soundKind;
    (void)canWake;
    (void)soundFlags;
}

// The sounds of a hit: the Pikkyoron badge's (SE_MAR_Badge_PikkyoronA to E), the element's
// (SE_CMN_Enemy_Damage_Fire, _Ice, _Thunder, _Death and the SE_CMN_Party_ ones, _Toge) or the
// target's own, named by MakeDamageSoundName and MakeDamageSoundExtra (damage.cpp).
// 0x7100462740
void BattleDamageSound(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part, s32 damage,
                       s32 fpDamage, s32 fpLost, u32 result, u32 pattern, u32 soundKind, u32 soundFlags) {
    // TODO (4356 bytes): by the target's KIND_ID (1 enemy, 6 partner, 4 Mario) and the element
    // of `result`; pattern 0x13 and 0x1b (pattern & ~8) play the Pikkyoron sound by the
    // badge count; snd::se::PlayPos at the part's position, each with snd::Fade(0).
    (void)attacker;
    (void)target;
    (void)part;
    (void)damage;
    (void)fpDamage;
    (void)fpLost;
    (void)result;
    (void)pattern;
    (void)soundKind;
    (void)soundFlags;
}

// Sets flag 0x800 in `flags` when the hit would let `unit` use an emergency mushroom: Mario
// and his partner (KIND_ID 6 and 4) when the pouch has one, an enemy when the item it holds
// is one.
// 0x7100463850
void CheckDamageCodeEmergencyRevival(unit::BTLUNIT* unit, u32* flags) {
    if (unit->m_KindId == 6 || unit->m_KindId == 4) {
        if (pouch::g_PouchData->checkItem("ITEM_USE_KINKYUU_KINOKO") < 1) {
            return;
        }
    } else {
        // TODO: the item the enemy holds (BTLUNIT::m_PossessionItem) is looked up in the item
        // table (fld::data's StringFind<ItemData> at 0x7102554c68) and its name compared.
        const char* item = unit->m_PossessionItem.c_str();
        if (strcmp(item, "ITEM_USE_KINKYUU_KINOKO") != 0) {
            return;
        }
    }
    *flags |= 0x800;
}

// Gives `target` the statuses of `weapon` (the charge badges, the confusion hammer, the soft
// stomp, the sleepy stomp, the ice smash, the tiny stomp; MAJINAI_UP_POWER, _DEFENCE) through
// BattleSetStatusDamage; the result flags.
// 0x7100463990
u32 BattleSetStatusDamageFromWeapon(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part,
                                    data::WEAPON* weapon, u32 flags) {
    // TODO (2600 bytes): the status of each kind the weapon gives (its rate, turns and
    // strength, raised by the badges above: ITEM_BADGE_CHARGE(_P), SUPER_CHARGE(_P),
    // CONFUSE_HAMMER, FUNYAFUNYA_JUMP, ICE_NAGURI, MINIMINI_FUMI, NEMURASE_FUMI), each passed
    // to BattleSetStatusDamage with the level difference of the units.
    (void)attacker;
    (void)target;
    (void)part;
    (void)weapon;
    (void)flags;
    return 0;
}

// Gives `unit` the status `type` with chance `rate` (lowered by its resistance and the level
// difference), for `turn` turns at `strength`; the effects (Eff_CMN_BTL_Condition_*), the
// announcements and the result flags in `result`.
// 0x71004643c0
s32 BattleSetStatusDamage(u32* result, unit::BTLUNIT* unit, unit::UNITPARTS* part, data::WEAPON* weapon,
                          u32 special, u32 type, s32 rate, s32 turn, s32 strength, u32 levelDiff) {
    // TODO (10108 bytes): the GameCube flow: resistance (GetRegistStatus), the status set
    // (BTLUNIT::setStatus), the miss effects (StatusMissEffectSet), the condition effects at the
    // part's position (UNITPARTS::getPosition), BattleStatusChangeInfoSetAnnouce and
    // BattleStatusChangeMsgSetAnnouce, ui::UIUpDown for the stat changes.
    (void)result;
    (void)unit;
    (void)part;
    (void)weapon;
    (void)special;
    (void)type;
    (void)rate;
    (void)turn;
    (void)strength;
    (void)levelDiff;
    return 0;
}

// Whether `weapon` would hit part `part` of `target`: 1 a hit, 2 a miss, 3 dodged by a lucky
// badge, 5 the part cannot be hit by it, 6 dodged; 1 without a target or part.
// 0x7100466b40
s32 BattlePreCheckDamage(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part,
                         data::WEAPON* weapon, u32 flags) {
    if (target == nullptr || part == nullptr) {
        return 1;
    }
    u32 special = weapon->m_SpecialFlags;
    if (special & 4) {
        attacker->m_Token |= 8;
        special = weapon->m_SpecialFlags;
    }
    if ((part->m_Attribute & 0x4000) && !(special & 0x40000)) {
        return 2;
    }
    if (special & 8) {
        // An attack that cannot miss.
        if (!(special & 0x8000) || !(target->m_Attribute & unit::UNITATTR_Hide)) {
            return 1;
        }
        // TODO: the path of an unmissable attack on a hidden unit (falls into the dodge checks).
    }
    if (HasStatus(target, STATUS_TRANS) || (target->m_Attribute & unit::UNITATTR_Trans)) {
        return 2;
    }
    u32 attr = target->m_Attribute;
    if (((attr & unit::UNITATTR_Dodge_All) && !(weapon->m_TargetFlags & 0x2000000)) ||
        ((attr & unit::UNITATTR_Dodge_Jump) &&
         ((weapon->m_AttackFlags & data::WEAPON_ATTACK_FLAG_JUMP) || IsWeapon(weapon, "PARTY_WEAPON_PWD_NORMAL"))) ||
        ((attr & unit::UNITATTR_Dodge_Hammer) &&
         ((weapon->m_AttackFlags & data::WEAPON_ATTACK_FLAG_HAMMER) || IsWeapon(weapon, "MARIO_WEAPON_JISHIN_HAMMER") ||
          IsWeapon(weapon, "MARIO_WEAPON_HAMMER_NAGERU") || IsWeapon(weapon, "MARIO_WEAPON_HAMMER_NAGERU_FAILED") ||
          IsWeapon(weapon, "MARIO_WEAPON_FIRE_NAGURI") || IsWeapon(weapon, "MARIO_WEAPON_FIRE_NAGURI_FAILED") ||
          IsWeapon(weapon, "PARTY_WEAPON_PNK_NORMAL_ATTACK") || IsWeapon(weapon, "PARTY_WEAPON_PNK_SYUBIBIN_KOURA") ||
          IsWeapon(weapon, "PARTY_WEAPON_PNK_LV3_TSURANUKI") ||
          IsWeapon(weapon, "PARTY_WEAPON_PNK_LV3_TSURANUKI_MISS") || IsWeapon(weapon, "PARTY_WEAPON_PWD_LV2") ||
          IsWeapon(weapon, "PARTY_WEAPON_PTR_NORMAL")))) {
        return 6;
    }
    if (attr & unit::UNITATTR_Hide) {
        return 2;
    }
    if ((part->m_CounterAttribute & 2) && !(weapon->m_CounterResistFlags & 4) && attacker->m_BadgeTogeWoGuard == 0) {
        return 5;
    }
    if (flags & 0x100000) {
        return 1;
    }
    // The lucky badges: each worn one dodges by its rate.
    for (s32 i = target->m_BadgeTamaNiLucky; i > 0; i--) {
        if (Rand100() >= 100 - (s32)ParamValue("AVOID_RATE_TAMANI_LUCKY")) {
            return 3;
        }
    }
    for (s32 i = target->m_BadgeKekkouLucky; i > 0; i--) {
        if (Rand100() >= 100 - (s32)ParamValue("AVOID_RATE_KEKKOU_LUCKY")) {
            return 3;
        }
    }
    if (target->m_Hp <= target->m_UnitData->m_DangerHp && target->m_BadgePinchDeLucky != 0) {
        f32 rate = ParamValue("AVOID_RATE_PINCH_LUCKY");
        for (s32 i = target->m_BadgePinchDeLucky; i > 0; i--) {
            if (Rand100() >= 100 - (s32)rate) {
                return 3;
            }
        }
    }
    if (HasStatus(target, STATUS_DODGE) && !HasStatus(target, STATUS_SLEEP) && !HasStatus(target, STATUS_STAN) &&
        !HasStatus(target, STATUS_FREEZE)) {
        if (Rand100() >= 100 - (s32)ParamValue("YOKEYOKE_AVOID_RATE")) {
            return 6;
        }
    }
    // The weapon's accuracy, lowered by the attacker's dizziness and the fog.
    s32 accuracy = weapon->m_Accuracy;
    if (HasStatus(attacker, STATUS_GURUGURU)) {
        accuracy = accuracy * (s32)ParamValue("GURUGURU_DOWN_RATE") / 100;
    }
    StageWork* stage = g_BattleWork->m_StageWork;
    if (stage->m_FogTurnCountP > 0 && (target->m_KindId | 2) == 6) {
        accuracy = accuracy * (s32)ParamValue("FOG_HIT_RATE") / 100;
    }
    if (stage->m_FogTurnCountE > 0 && target->m_KindId == 1) {
        accuracy = accuracy * (s32)ParamValue("FOG_HIT_RATE") / 100;
    }
    if (Rand100() >= accuracy) {
        return 2;
    }
    return 1;
}

// Hits part `part` of `target` with `weapon`: the checks of BattlePreCheckDamage, the guards,
// the damage (BattleCalculateDamage), the counters (BattleCheckCounter), the status damage
// (BattleSetStatusDamageFromWeapon) and the damage itself (BattleDamageDirect); the result.
// 0x71004670f0
s32 BattleCheckDamage(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part, data::WEAPON* weapon,
                      u32 flags) {
    // TODO (12936 bytes): the GameCube BattleCheckDamage with the Switch's additions
    // (MARIO_WEAPON_BAKUGAME, PARTY_WEAPON_PBM_LV2_COUNTER, COUNTER_DAMAGE_RATE, the bomb smoke
    // Eff_enBOMHY_BTL_Smoke and StageWork::dispellFogFromBomb, Eff_CMN_BTL_Recovery_Status,
    // ui::UIAC, CheckDamageCodeEmergencyRevival, data::GetDamageFunction).
    (void)attacker;
    (void)target;
    (void)part;
    (void)weapon;
    (void)flags;
    return 0;
}

// Fills `work` with the counter part `part` of `target` gives `attacker`'s attack with
// `weapon` (the spikes, fire, ice, electricity, poison, the payback statuses and badges);
// sets 0x100 in `flags` for one. The kind of counter by the table at 0x7100d27f10 (0 for none).
// 0x710046a480
s32 BattleCheckCounter(CounterWork* work, unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part,
                       data::WEAPON* weapon, u32* flags) {
    if (attacker == nullptr) {
        return 0;
    }
    work->m_Count = 0;
    u32 counter = part->m_CounterAttribute;
    u32 resist = weapon->m_CounterResistFlags;
    bool done = false;
    // The contact hazards stop the attack: the first that applies.
    if ((counter & 1) && attacker->m_BadgeTogeWoGuard == 0 && !(resist & 2)) {
        work->m_Type = 0x2d;
        work->m_Result = 0x12d;
        work->m_Count = 1;
        work->m_HitEvent = 0x21;
        done = true;
    } else if ((counter & 2) && attacker->m_BadgeTogeWoGuard == 0 && !(resist & 4)) {
        work->m_Type = 0x2e;
        work->m_Result = 0x12e;
        work->m_Count = 1;
        work->m_HitEvent = 0x22;
        done = true;
    } else if ((counter & 4) && attacker->m_BadgeTogeWoGuard == 0 && !(resist & 8)) {
        work->m_Type = 0x2f;
        work->m_Result = 0x12f;
        work->m_Count = 1;
        work->m_HitEvent = 0x23;
        done = true;
    }
    if (done) {
        *flags |= 0x100;
        work->m_AttackHits = false;
    } else {
        // TODO: the fire (0x30), ice (0x31), electricity (0x32, 0x36), poison (0x33, 0x35),
        // the counter statuses (STATUS_COUNTER 0x37, STATUS_BOMB_COUNTER 0x38), the Return
        // Postage badge (BTLUNIT + 0x1638) and the Prince Mash exception (0x3a).
    }
    // TODO: the table at 0x7100d27f10 by m_Type - 0x2d.
    return 0;
}

// The damage `attacker`'s `weapon` does to part `part` of `target`: the weapon's damage
// function, the attack and defence badges and statuses (ADD_DAMAGE_VALUE_WEAK,
// DEFEND_COMMAND_DF_VALUE, ICEBADGE_POWER_VALUE, KIKEN_POWER, PINCH_POWER, MAJINAI_UP_POWER,
// _DEFENCE, the poison mushroom); `result` gets the flags of `flags` and 0x20.
// 0x710046aa10
s32 BattleCalculateDamage(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part, data::WEAPON* weapon,
                          u32* result, u32 flags) {
    // TODO (2444 bytes): the GameCube BattleCalculateDamage on the Switch's data
    // (data::GetDamageFunction(weapon->m_DamageFunction), data::GetParamData, RegistEffectEntry).
    *result = flags | 0x20;
    (void)attacker;
    (void)target;
    (void)part;
    (void)weapon;
    return 0;
}

// Runs the attack declaration of the unit `*unitId` (its data event "attackDeclare").
// 0x710046b3a0
void BattleAttackDeclare(s32* unitId, s32* parts) {
    (void)parts;
    unit::BTLUNIT* unit = GetUnit(*unitId);
    if (unit == nullptr || unit->m_DataTable == nullptr) {
        return;
    }
    RunAttackDeclare(unit);
}

// Runs the attack declaration of every unit the weapon targets.
// 0x710046b570
void BattleAttackDeclareAll(s32 index) {
    (void)index;
    WeaponTargetWork& targets = g_WeaponTargetWork;
    for (s32 i = 0; i < targets.m_TargetCount; i++) {
        unit::BTLUNIT* unit = GetUnit(targets.m_Targets[targets.m_Order[i]].m_UnitId);
        if (unit == nullptr) {
            continue;
        }
        RunAttackDeclare(unit);
    }
    // TODO: the flag at + 0xc3 of what the first 8 bytes of the table point at (bit 0 kept
    // the current position).
    targets.m_Current = 0;
}

}  // namespace btl
}  // namespace wld
