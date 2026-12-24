// Enemy item use: whether an enemy uses the item it holds this turn (after GameCube TTYD's
// battle_enemy_item.c).

#include <cstring>
#include <random>

#include "math/random.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/target.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/work.h"
#include "wld/fld/data/item_data.h"

namespace wld {
namespace btl {

namespace {

/** The one whose FP `u` uses: Mario for a partner. */
// FAKE: a copy of what BTLUNIT::getFp and getMaxFp do, without their test for a missing Mario.
inline unit::BTLUNIT* FpOwner(unit::BTLUNIT* u) {
    if (u->m_KindId != UNITKIND_PARTY) {
        return u;
    }
    return g_BattleWork->getMario();
}

/** Whether item `id` is one of the `count` names in `list`. */
inline bool IsAny(const char* id, const char* const* list, s32 count) {
    for (s32 i = 0; i < count; i++) {
        if (strcmp(id, list[i]) == 0) {
            return true;
        }
    }
    return false;
}

/** The items an enemy attacks with. */
const char* const s_AttackItems[] = {
    "ITEM_USE_KAMINARI_GOROGORO",
    "ITEM_USE_FIRE_FLOWER",
    "ITEM_USE_POW_BLOCK",
    "ITEM_USE_KAMINARI_DOKKAN",
    "ITEM_USE_KIRAKIRA_OTOSHI",
    "ITEM_USE_KOORINO_IBUKI",
    "ITEM_USE_YURAYURA_JISHIN",
    "ITEM_USE_SUITOORU",
};
/** The items that give the other side a bad status. */
const char* const s_StatusAttackItems[] = {
    "ITEM_USE_NEMURE_YOIKOYO",
    "ITEM_USE_STOP_WATCH",
    "ITEM_USE_GURUGURU_MEMAWASHI",
    "ITEM_USE_MINIMINI_KUN",
    "ITEM_USE_FUNYAFUNYA_KUN",
    "ITEM_USE_MADOWASENO_KONA",
};
/** The items that give the enemy a good status. */
const char* const s_StatusSupportItems[] = {
    "ITEM_USE_DEKADEKA_DRINK",
    "ITEM_USE_KATIKATI_KOURA",
    "ITEM_USE_TERESANO_FUKU",
    "ITEM_USE_BIRIBIRI_KINOKO",
    "ITEM_USE_TEKI_YOKEERU",
};

#define COUNT(a) static_cast<s32>(sizeof(a) / sizeof((a)[0]))

/**
 * Collects the targets `unit` could use item `itemName` on: the other side's units, or its own
 * side's, as the item asks (the two are swapped while the unit is confused).
 */
inline void SampleEnemyItemTargets(unit::BTLUNIT* unit, const char* itemName) {
    const fld::item::ItemData* item = fld::data::GetItemData(itemName);
    data::WEAPON* weapon = item->weapon != nullptr ? data::GetWeapon(item->weapon) : nullptr;
    s32 belong = unit->m_Belong;
    s32 attackUnitId = unit->m_Id;
    s32 targetBelong;
    switch (belong) {
    case unit::BTL_BELONG_MONSTER:
        targetBelong = unit::BTL_BELONG_PLAYER;
        break;
    case unit::BTL_BELONG_PLAYER:
        targetBelong = unit::BTL_BELONG_MONSTER;
        break;
    default:
        targetBelong = belong;
        break;
    }
    // FAKE: tells the compiler that a side is 0 to 2, which keeps the conversion to s8 below.
    if (targetBelong > unit::BTL_BELONG_NEUTRAL) {
        __builtin_unreachable();
    }
    s32 targetSide = static_cast<s8>(targetBelong);
    u32 targetFlags = weapon->m_TargetFlags;
    u32 attackFlags = weapon->m_AttackFlags;
    BattleWork* wp = g_BattleWork;
    s32 dir = static_cast<s8>(wp->m_Alliances[belong].m_FaceDirection);
    g_WeaponTargetWork.m_Weapon = weapon;
    g_WeaponTargetWork.m_AttackUnitId = attackUnitId;
    g_WeaponTargetWork.m_TargetBelong = targetSide;
    g_WeaponTargetWork.m_TargetFlags = targetFlags;
    g_WeaponTargetWork.m_AttackFlags = attackFlags;
    g_WeaponTargetWork.m_Dir = dir;
    if (wp->getUnit(attackUnitId)->m_Token & unit::UNITTOKEN_CONFUSE_ACT) {
        if ((targetFlags & data::WEAPON_TARGET_FLAG_SIDE_MASK) == data::WEAPON_TARGET_FLAG_SIDE_OWN) {
            g_WeaponTargetWork.m_TargetFlags = (targetFlags & ~data::WEAPON_TARGET_FLAG_SIDE_MASK) |
                                               data::WEAPON_TARGET_FLAG_SIDE_OTHER;
        } else if ((targetFlags & data::WEAPON_TARGET_FLAG_SIDE_MASK) == data::WEAPON_TARGET_FLAG_SIDE_OTHER) {
            g_WeaponTargetWork.m_TargetFlags = (targetFlags & ~data::WEAPON_TARGET_FLAG_SIDE_MASK) |
                                               data::WEAPON_TARGET_FLAG_SIDE_OWN;
        }
    }
    SamplingEnemy(&g_WeaponTargetWork);
}

}  // namespace

// Each check below collects the targets of the item `unit` holds, and returns the item's weapon when one of
// them is worth it, else null.

/**
 * Whether the unit can act at all: it is not asleep, stopped, frozen or out, and not marked by
 * STATUSFLAG_TURN.
 */
inline bool CanAct(unit::BTLUNIT* target) {
    return target->m_Status.m_SleepTurn == 0 && target->m_Status.m_StopTurn == 0 &&
           target->m_Status.m_FreezeTurn == 0 && target->m_Status.m_KoTurn == 0 &&
           !(target->m_StatusFlags & unit::STATUSFLAG_TURN);
}

/** Whether `target` is under status `type`. */
inline bool HasStatus(unit::BTLUNIT* target, s32 type) {
    s32 turn;
    s32 power;
    target->getStatus(type, &turn, &power);
    return turn != 0;
}

/** The unit at place `i` in the sorted list of targets last collected. */
inline unit::BTLUNIT* SampledTarget(s32 i) {
    return BattleGetUnitPtr(g_BattleWork, g_WeaponTargetWork.m_Targets[g_WeaponTargetWork.m_Order[i]].m_UnitId);
}

/**
 * Whether a Koops who cannot act is among the targets last collected (on his back a quake hits him well),
 * unless `unit` is a corpse.
 */
inline bool HasDownedKoops(unit::BTLUNIT* unit) {
    for (s32 i = 0; i < g_WeaponTargetWork.m_TargetCount; i++) {
        unit::BTLUNIT* target = SampledTarget(i);
        if (target->m_Kind == "UNITKIND_PARTY_NOKOTAROU" && !(unit->m_Attribute & unit::UNITATTR_Corpse) &&
            !CanAct(target)) {
            return true;
        }
    }
    return false;
}

/** Sleepy Sheep, Stopwatch, Dizzy Dial, Mini Mr. Mini, Mr. Softener, Ruin Powder. */
const char* _check_status_attack_item(unit::BTLUNIT* unit) {
    const char* itemName = unit->m_PossessionItem.c_str();
    SampleEnemyItemTargets(unit, itemName);
    for (s32 i = 0; i < g_WeaponTargetWork.m_TargetCount; i++) {
        unit::BTLUNIT* target = SampledTarget(i);
        if (!(unit->m_Attribute & unit::UNITATTR_Corpse)) {
            const char* id = fld::data::GetItemData(itemName)->id;
            if (strcmp(id, "ITEM_USE_NEMURE_YOIKOYO") == 0 || strcmp(id, "ITEM_USE_STOP_WATCH") == 0) {
                if (CanAct(target)) {
                    return fld::data::g_ItemFind.Get(itemName)->weapon;
                }
            } else if (strcmp(id, "ITEM_USE_MINIMINI_KUN") == 0) {
                if (CanAct(target) && !HasStatus(target, STATUS_SMALL)) {
                    return fld::data::g_ItemFind.Get(itemName)->weapon;
                }
            } else if (strcmp(id, "ITEM_USE_FUNYAFUNYA_KUN") == 0) {
                if (CanAct(target) && !HasStatus(target, STATUS_SOFT)) {
                    return fld::data::g_ItemFind.Get(itemName)->weapon;
                }
            } else if (strcmp(id, "ITEM_USE_MADOWASENO_KONA") == 0) {
                if (CanAct(target) && !HasStatus(target, STATUS_CONFUSION)) {
                    return fld::data::g_ItemFind.Get(itemName)->weapon;
                }
            } else if (strcmp(id, "ITEM_USE_GURUGURU_MEMAWASHI") == 0) {
                if (CanAct(target) && !HasStatus(target, STATUS_GURUGURU)) {
                    return fld::data::g_ItemFind.Get(itemName)->weapon;
                }
            }
        }
    }
    return nullptr;
}

/** Power Punch, Courage Shell, Boo's Sheet, Volt Shroom, Repel Cape: a target that has not the status yet. */
const char* _check_status_support_item(unit::BTLUNIT* unit) {
    const char* itemName = unit->m_PossessionItem.c_str();
    SampleEnemyItemTargets(unit, itemName);
    for (s32 i = 0; i < g_WeaponTargetWork.m_TargetCount; i++) {
        unit::BTLUNIT* target = SampledTarget(i);
        if (!(unit->m_Attribute & unit::UNITATTR_Corpse)) {
            const char* id = fld::data::GetItemData(itemName)->id;
            if (strcmp(id, "ITEM_USE_DEKADEKA_DRINK") == 0) {
                if (CanAct(target) && !HasStatus(target, STATUS_BIG)) {
                    return fld::data::GetItemData(itemName)->weapon;
                }
            } else if (strcmp(id, "ITEM_USE_KATIKATI_KOURA") == 0) {
                if (!HasStatus(target, STATUS_HARD)) {
                    return fld::data::GetItemData(itemName)->weapon;
                }
            } else if (strcmp(id, "ITEM_USE_TERESANO_FUKU") == 0) {
                if (!HasStatus(target, STATUS_TRANS)) {
                    return fld::data::GetItemData(itemName)->weapon;
                }
            } else if (strcmp(id, "ITEM_USE_BIRIBIRI_KINOKO") == 0) {
                if (!HasStatus(target, STATUS_BIRIBIRI) && target->m_BadgeBiribiri == 0) {
                    return fld::data::GetItemData(itemName)->weapon;
                }
            } else if (strcmp(id, "ITEM_USE_TEKI_YOKEERU") == 0) {
                if (!HasStatus(target, STATUS_DODGE)) {
                    return fld::data::GetItemData(itemName)->weapon;
                }
            }
        }
    }
    return nullptr;
}

/** Tasty Tonic: a target with a bad status. */
const char* _check_status_recover_item(unit::BTLUNIT* unit) {
    const char* itemName = unit->m_PossessionItem.c_str();
    SampleEnemyItemTargets(unit, itemName);
    for (s32 i = 0; i < g_WeaponTargetWork.m_TargetCount; i++) {
        unit::BTLUNIT* target = SampledTarget(i);
        if (!(unit->m_Attribute & unit::UNITATTR_Corpse)) {
            if (strcmp(fld::data::GetItemData(itemName)->id, "ITEM_USE_SUKKIRI_DRINK") == 0) {
                if (HasStatus(target, STATUS_SLEEP) || HasStatus(target, STATUS_STAN) ||
                    HasStatus(target, STATUS_GURUGURU) || HasStatus(target, STATUS_POISON) ||
                    HasStatus(target, STATUS_CONFUSION) || HasStatus(target, STATUS_BIRIBIRI) ||
                    target->m_BadgeBiribiri != 0 || HasStatus(target, STATUS_FIRE) ||
                    HasStatus(target, STATUS_FREEZE) || HasStatus(target, STATUS_SMALL) ||
                    HasStatus(target, STATUS_SOFT) || HasStatus(target, STATUS_SLOW)) {
                    return fld::data::GetItemData(itemName)->weapon;
                }
            }
        }
    }
    return nullptr;
}

/** Slow Shroom and the items that restore HP: a target missing HP. */
const char* _check_hp_recover_item(unit::BTLUNIT* unit) {
    const char* itemName = unit->m_PossessionItem.c_str();
    SampleEnemyItemTargets(unit, itemName);
    for (s32 i = 0; i < g_WeaponTargetWork.m_TargetCount; i++) {
        unit::BTLUNIT* target = SampledTarget(i);
        if (!(unit->m_Attribute & unit::UNITATTR_Corpse)) {
            if (target->m_Hp < target->m_MaxHp) {
                return fld::data::GetItemData(itemName)->weapon;
            }
        }
    }
    return nullptr;
}

/** Gradual Syrup and the items that restore FP: a target missing FP. */
const char* _check_fp_recover_item(unit::BTLUNIT* unit) {
    const char* itemName = unit->m_PossessionItem.c_str();
    SampleEnemyItemTargets(unit, itemName);
    for (s32 i = 0; i < g_WeaponTargetWork.m_TargetCount; i++) {
        unit::BTLUNIT* target = SampledTarget(i);
        if (!(unit->m_Attribute & unit::UNITATTR_Corpse)) {
            if (FpOwner(target)->m_Fp < FpOwner(target)->m_MaxFp) {
                return fld::data::GetItemData(itemName)->weapon;
            }
        }
    }
    return nullptr;
}

/**
 * Mystery and Spite Pouch: any target will do. (The look for a Koops with the quake items has no effect, as
 * they are never checked here.)
 */
const char* _check_other_attack_item(unit::BTLUNIT* unit) {
    const char* itemName = unit->m_PossessionItem.c_str();
    SampleEnemyItemTargets(unit, itemName);
    if (g_WeaponTargetWork.m_TargetCount > 0) {
        const char* id = fld::data::GetItemData(itemName)->id;
        if (strcmp(id, "ITEM_USE_POW_BLOCK") == 0 || strcmp(id, "ITEM_USE_YURAYURA_JISHIN") == 0) {
            HasDownedKoops(unit);
        }
        return fld::data::GetItemData(itemName)->weapon;
    }
    return nullptr;
}

/**
 * The attack items: with any target, by a chance of 20 in a hundred for each turn of the battle; a quake item
 * always when a Koops who cannot act is among the targets.
 */
inline const char* CheckAttackItem(unit::BTLUNIT* unit) {
    const char* itemName = unit->m_PossessionItem.c_str();
    SampleEnemyItemTargets(unit, itemName);
    if (g_WeaponTargetWork.m_TargetCount > 0) {
        const char* id = fld::data::GetItemData(itemName)->id;
        if (!((strcmp(id, "ITEM_USE_POW_BLOCK") == 0 || strcmp(id, "ITEM_USE_YURAYURA_JISHIN") == 0) &&
              HasDownedKoops(unit))) {
            std::uniform_int_distribution<s32> dist(0, 99);
            if (dist(math::g_RandomEngine) >= g_BattleWork->m_Turn * 20) {
                return nullptr;
            }
        }
        return fld::data::GetItemData(itemName)->weapon;
    }
    return nullptr;
}

/** The lower half of the pointer `weapon`. */
// FAKE: the original tests only this half of what the HP and FP checks return.
inline s32 LowWord(const char* weapon) {
    return static_cast<s32>(reinterpret_cast<intptr_t>(weapon));
}

/** The event of no item used. */
// Kept (possibly original): the name set before the kind, or the compiler merges this with the event of an
// item used.
inline EnemyItemEvent NoItemEvent() {
    EnemyItemEvent none;
    none.m_Name = nullptr;
    none.m_Kind = ENEMY_ITEM_EVENT_NONE;
    return none;
}

/** The event of the item `unit` holds if it uses it this turn, the none event otherwise. */
EnemyItemEvent BattleEnemyUseItemCheck(unit::BTLUNIT* unit) {
    const char* itemName = unit->m_PossessionItem.c_str();
    if (itemName == nullptr || strcmp(itemName, "ITEM_NULL") == 0) {
        return NoItemEvent();
    }
    const char* weaponName = fld::data::GetItemData(itemName)->weapon;
    data::WEAPON* weapon = weaponName != nullptr ? data::GetWeapon(weaponName) : nullptr;
    if (weapon == nullptr) {
        return NoItemEvent();
    }
    if ((unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT) &&
        !(weapon->m_SpecialFlags & data::WEAPON_SPECIAL_FLAG_CONFUSE)) {
        return NoItemEvent();
    }
    const fld::item::ItemData* item = fld::data::GetItemData(itemName);
    const char* id = item->id;
    // BUG: the item is used whatever the check of its list says: a null only leaves the test here and goes on
    // to the last line. Only the HP and FP checks at the end decide.
    if (IsAny(id, s_AttackItems, COUNT(s_AttackItems))) {
        if (CheckAttackItem(unit) != nullptr) {
            return EnemyItemEvent(ENEMY_ITEM_EVENT_USE, weapon->m_Name);
        }
    } else if (IsAny(id, s_StatusAttackItems, COUNT(s_StatusAttackItems))) {
        if (_check_status_attack_item(unit) != nullptr) {
            return EnemyItemEvent(ENEMY_ITEM_EVENT_USE, weapon->m_Name);
        }
    } else if (IsAny(id, s_StatusSupportItems, COUNT(s_StatusSupportItems))) {
        if (_check_status_support_item(unit) != nullptr) {
            return EnemyItemEvent(ENEMY_ITEM_EVENT_USE, weapon->m_Name);
        }
    } else if (strcmp(id, "ITEM_USE_SUKKIRI_DRINK") == 0) {
        if (_check_status_recover_item(unit) != nullptr) {
            return EnemyItemEvent(ENEMY_ITEM_EVENT_USE, weapon->m_Name);
        }
    } else if (strcmp(id, "ITEM_USE_JIWAJIWA_KINOKO") == 0) {
        if (_check_hp_recover_item(unit) != nullptr) {
            return EnemyItemEvent(ENEMY_ITEM_EVENT_USE, weapon->m_Name);
        }
    } else if (strcmp(id, "ITEM_USE_JIWAJIWA_SYRUP") == 0) {
        if (_check_fp_recover_item(unit) != nullptr) {
            return EnemyItemEvent(ENEMY_ITEM_EVENT_USE, weapon->m_Name);
        }
    } else if (strcmp(id, "ITEM_USE_NANIGA_OKORUKANA") == 0 || strcmp(id, "ITEM_USE_SHIKAESHINO_KONA") == 0) {
        if (_check_other_attack_item(unit) != nullptr) {
            return EnemyItemEvent(ENEMY_ITEM_EVENT_USE, weapon->m_Name);
        }
    } else if (!((item->hpGain != 0 && LowWord(_check_hp_recover_item(unit)) != 0) ||
                 (item->fpGain != 0 && LowWord(_check_fp_recover_item(unit)) != 0))) {
        return NoItemEvent();
    }
    return EnemyItemEvent(ENEMY_ITEM_EVENT_USE, weapon->m_Name);
}

}  // namespace btl
}  // namespace wld
