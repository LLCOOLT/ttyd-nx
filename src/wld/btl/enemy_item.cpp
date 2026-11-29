// Enemy item use: whether an enemy uses the item it holds this turn (unit ui/hud by the unit
// table; GameCube TTYD's battle_enemy_item.c).

#include <cstring>

#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/fld/data/item_data.h"

namespace wld {
namespace btl {

namespace {

// The item held by `unit`, or null for none.
inline const fld::item::ItemData* HeldItem(unit::BTLUNIT* unit) {
    const char* id = unit->m_HeldItem.c_str();
    if (id == nullptr || strcmp(id, "ITEM_NULL") == 0) {
        return nullptr;
    }
    return fld::data::GetItemData(id);
}

inline bool IsAny(const char* id, const char* const* list, s32 count) {
    for (s32 i = 0; i < count; i++) {
        if (strcmp(id, list[i]) == 0) {
            return true;
        }
    }
    return false;
}

const char* const s_AttackItems[] = {
    "ITEM_USE_KAMINARI_GOROGORO", "ITEM_USE_FIRE_FLOWER",     "ITEM_USE_POW_BLOCK",
    "ITEM_USE_KAMINARI_DOKKAN",   "ITEM_USE_KIRAKIRA_OTOSHI", "ITEM_USE_KOORINO_IBUKI",
    "ITEM_USE_YURAYURA_JISHIN",   "ITEM_USE_SUITOORU",
};
const char* const s_StatusAttackItems[] = {
    "ITEM_USE_NEMURE_YOIKOYO", "ITEM_USE_STOP_WATCH",     "ITEM_USE_GURUGURU_MEMAWASHI",
    "ITEM_USE_MINIMINI_KUN",   "ITEM_USE_FUNYAFUNYA_KUN", "ITEM_USE_MADOWASENO_KONA",
};
const char* const s_StatusSupportItems[] = {
    "ITEM_USE_DEKADEKA_DRINK",  "ITEM_USE_KATIKATI_KOURA", "ITEM_USE_TERESANO_FUKU",
    "ITEM_USE_BIRIBIRI_KINOKO", "ITEM_USE_TEKI_YOKEERU",
};

#define COUNT(a) static_cast<s32>(sizeof(a) / sizeof((a)[0]))

}  // namespace

// Each check samples the targets of the item's weapon for `unit` and tells whether one is worth
// using the item on.

// Sleepy Sheep, Stopwatch, Dizzy Dial, Mini Mr. Mini, Mr. Softener, Ruin Powder.
// 0x710046ef60
static bool _check_status_attack_item(unit::BTLUNIT* unit) {
    (void)unit;
    // TODO: samples the targets (0x71004558c0) and checks each one's resistance to the status.
    return false;
}

// Power Punch, Courage Shell, Boo's Sheet, Volt Shroom, Repel Cape.
// 0x710046f380
static bool _check_status_support_item(unit::BTLUNIT* unit) {
    (void)unit;
    // TODO: samples the targets and checks that none has the status yet.
    return false;
}

// Tasty Tonic.
// 0x710046f710
static bool _check_status_recover_item(unit::BTLUNIT* unit) {
    (void)unit;
    // TODO: samples the targets and looks for one with a bad status.
    return false;
}

// Slow Shroom and the items that restore HP: a target missing HP.
// 0x710046fae0
static bool _check_hp_recover_item(unit::BTLUNIT* unit) {
    (void)unit;
    // TODO: as GameCube TTYD's (unit HP below its maximum).
    return false;
}

// Gradual Syrup and the items that restore FP: a target missing FP.
// 0x710046fd20
static bool _check_fp_recover_item(unit::BTLUNIT* unit) {
    (void)unit;
    // TODO: as GameCube TTYD's (unit FP below its maximum).
    return false;
}

// Mystery and Point Swap ("NANIGA_OKORUKANA", "SHIKAESHINO_KONA"): the attack items' check.
// 0x710046ffc0
static bool _check_other_attack_item(unit::BTLUNIT* unit) {
    (void)unit;
    // TODO: as the attack items' check at the end of BattleEnemyUseItemCheck (the quake items
    // are not used on a guarding Koops, UNITKIND_PARTY_NOKOTAROU).
    return false;
}

// The event of the item `unit` holds if it uses it this turn, the none event otherwise.
// 0x710046e890
EnemyItemEvent BattleEnemyUseItemCheck(unit::BTLUNIT* unit) {
    EnemyItemEvent none = {ENEMY_ITEM_EVENT_NONE, nullptr};
    const fld::item::ItemData* item = HeldItem(unit);
    if (item == nullptr || item->weapon == nullptr) {
        return none;
    }
    data::WEAPON* weapon = data::GetWeapon(item->weapon);
    if (weapon == nullptr) {
        return none;
    }
    // TODO: a confused unit uses only items whose weapon allows it (bit 0 of the byte at 0xd6).
    const char* id = item->id;
    bool use;
    if (IsAny(id, s_AttackItems, COUNT(s_AttackItems))) {
        // TODO: the attack items' check (the samples of the weapon's targets at 0x7102559ba0;
        // used at random by the battle's turn, 20 in a hundred a turn).
        use = false;
    } else if (IsAny(id, s_StatusAttackItems, COUNT(s_StatusAttackItems))) {
        use = _check_status_attack_item(unit);
    } else if (IsAny(id, s_StatusSupportItems, COUNT(s_StatusSupportItems))) {
        use = _check_status_support_item(unit);
    } else if (strcmp(id, "ITEM_USE_SUKKIRI_DRINK") == 0) {
        use = _check_status_recover_item(unit);
    } else if (strcmp(id, "ITEM_USE_JIWAJIWA_KINOKO") == 0) {
        use = _check_hp_recover_item(unit);
    } else if (strcmp(id, "ITEM_USE_JIWAJIWA_SYRUP") == 0) {
        use = _check_fp_recover_item(unit);
    } else if (strcmp(id, "ITEM_USE_NANIGA_OKORUKANA") == 0 || strcmp(id, "ITEM_USE_SHIKAESHINO_KONA") == 0) {
        use = _check_other_attack_item(unit);
    } else {
        use = (item->hpGain != 0 && _check_hp_recover_item(unit)) ||
              (item->fpGain != 0 && _check_fp_recover_item(unit));
    }
    if (!use) {
        return none;
    }
    EnemyItemEvent event = {ENEMY_ITEM_EVENT_USE, item->id};
    return event;
}

}  // namespace btl
}  // namespace wld
