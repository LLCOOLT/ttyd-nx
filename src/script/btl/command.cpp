// The script namespace `btl::command`: natives that read and steer the battle command menu
// (wld::btl::CommandWork).

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/btl/battle.h"
#include "wld/btl/target.h"
#include "wld/btl/command/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/seq_command.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/data.h"

using namespace wld::btl;

/** The kind of action chosen in the command menu. */
static s32 GetActKind() {
    CommandWork* command = g_BattleWork->m_Command;
    as::Context::current()->done();
    return command->m_ActKind;
}

/** Sets the cursor of Mario's row of action kinds. */
static void SetCommandActClassCursor(s32 pos) {
    g_BattleWork->m_Command->m_MarioActClass.m_Index = pos;
    as::Context::current()->done();
}

/** Selects the target the cursor is on and gives its unit and part, -1 without targets. */
static void GetSelectEnemy(s32& id, s32& parts) {
    WeaponTargetWork* work = &g_WeaponTargetWork;
    s32 current = work->m_Current;
    work->m_Selected = current;
    if (work->m_TargetCount <= 0) {
        id = -1;
        parts = -1;
    } else {
        WeaponTarget* target = &work->m_Targets[work->m_Order[current]];
        id = target->m_UnitId;
        parts = target->m_PartsId;
    }
    as::Context::current()->done();
}

/** The next unit and part of the targets, -1 after the last. */
static void GetSelectNextEnemy(s32& id, s32& parts) {
    WeaponTargetWork* work = &g_WeaponTargetWork;
    s32 current = ++work->m_Current;
    if (current < work->m_TargetCount) {
        WeaponTarget* target = &work->m_Targets[work->m_Order[current]];
        id = target->m_UnitId;
        parts = target->m_PartsId;
    } else {
        id = -1;
        parts = 0;
    }
    as::Context::current()->done();
}

/** How many targets the attack can reach. */
static s32 GetTargetEnemyNum() {
    as::Context::current()->done();
    return g_WeaponTargetWork.m_TargetCount;
}

/** The index of the target the cursor is on. */
static s32 GetTargetEnemySelectNo() {
    as::Context::current()->done();
    return g_WeaponTargetWork.m_Selected;
}

/** The unit and part of target `no`, -1 past the last. */
static void GetTargetEnemy(s32 no, s32& id, s32& parts) {
    WeaponTargetWork* work = &g_WeaponTargetWork;
    if (no < work->m_TargetCount) {
        WeaponTarget* target = &work->m_Targets[work->m_Order[no]];
        id = target->m_UnitId;
        parts = target->m_PartsId;
    } else {
        id = -1;
        parts = -1;
    }
    as::Context::current()->done();
}

/** Whether unit `id` is Mario or a partner. */
static bool CheckCommandUnit(s32 id) {
    unit::BTLUNIT* unit = GetUnit(id);
    bool result = unit != nullptr && (unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY);
    as::Context::current()->done();
    return result;
}

/**
 * Takes one of Mario's commands away for `turn` turns and gives its icon: `kind` 0 is the jump, 1 the hammer
 * and 2 the items.
 */
static as::string DisableMarioCommand(s32 kind, s32 turn) {
    as::string icon("ICON_ID_NONE");
    if (kind == 0) {
        g_BattleWork->m_MarioJumpDisableTurn = turn;
        icon = "JUMP";
    } else if (kind == 1) {
        g_BattleWork->m_MarioHammerDisableTurn = turn;
        icon = "HAMMER";
    } else if (kind == 2) {
        g_BattleWork->m_MarioItemDisableTurn = turn;
        icon = "ITEM";
    }
    as::Context::current()->done();
    return icon;
}

/**
 * Takes one of a partner's commands away for `turn` turns and gives its icon: `kind` 0 is the skills and 1 the
 * items.
 */
static as::string DisablePartyCommand(s32 id, s32 kind, s32 turn) {
    unit::BTLUNIT* unit = GetUnit(id);
    as::string icon("ICON_ID_NONE");
    if (unit != nullptr) {
        if (kind == 0) {
            unit->m_SkillDisableTurn = turn;
            icon = "SKILL";
        } else if (kind == 1) {
            unit->m_ItemDisableTurn = turn;
            icon = "ITEM";
        }
    }
    as::Context::current()->done();
    return icon;
}

/** The cursor of menu `kind` (CommandWork::m_ActKind) for the attacking unit, or null. */
static inline CommandCursor* GetCursor(CommandWork* command, s32 kind) {
    unit::BTLUNIT* unit = g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId);
    switch (kind) {
    case command::ACTCLASS_JUMP:
        return &command->m_JumpCursor;
    case command::ACTCLASS_HAMMER:
        return &command->m_HammerCursor;
    case command::ACTCLASS_ITEM:
        return &command->m_ItemCursor;
    case command::ACTCLASS_MULTI_ITEM:
        return &command->m_MultiItemCursor;
    case command::ACTCLASS_SUPER_ACTION:
        return &command->m_SuperActionCursor;
    case command::ACTCLASS_OPERATION:
        if (unit->m_KindId == UNITKIND_MARIO) {
            return &command->m_MarioOperation;
        }
        return &command->m_PartyOperation;
    case command::ACTCLASS_PARTY_TECH:
        return &command->m_PartyTechCursor;
    case command::ACTCLASS_CHANGE_PARTY:
        return &command->m_ChangePartyCursor;
    case ACTKIND_SELECT_ACT_CLASS:
        if (unit->m_KindId == UNITKIND_MARIO) {
            return &command->m_MarioActClass;
        }
        return &command->m_PartyActClass;
    case ACTKIND_SPECIAL:
        return &command->m_SpecialCursor;
    }
    return nullptr;
}

/** The weapon under the cursor of the menu the attacking unit has open, or null outside the weapon menus. */
static inline data::WEAPON* GetSelectWeapon() {
    CommandWork* command = g_BattleWork->m_Command;
    CommandCursor* cursor = GetCursor(command, command->m_ActKind);
    if (cursor == nullptr) {
        return nullptr;
    }
    return command->m_Weapons[cursor->m_Index].m_Weapon;
}

/** The difficulty of the chosen attack's action command. */
static s32 GetWeaponActionLv() {
    s32 level = GetSelectWeapon()->m_ActionLv;
    as::Context::current()->done();
    return level;
}

/** Whether the chosen attack hits more than one target. */
static bool CheckWeaponPluralTarget() {
    data::WEAPON* weapon = GetSelectWeapon();
    bool plural = weapon != nullptr && (weapon->m_TargetFlags & data::WEAPON_TARGET_FLAG_SINGLE) == 0;
    as::Context::current()->done();
    return plural;
}

/** Whether the chosen attack is a jump. */
static bool CheckWeaponJumpAttack() {
    data::WEAPON* weapon = GetSelectWeapon();
    bool jump = weapon != nullptr && (weapon->m_AttackFlags & data::WEAPON_ATTACK_FLAG_JUMP) != 0;
    as::Context::current()->done();
    return jump;
}

/** Whether the chosen attack is made with the hammer. */
static bool CheckWeaponHammerAttack() {
    u32 flags = GetSelectWeapon()->m_AttackFlags;
    as::Context::current()->done();
    return (flags & data::WEAPON_ATTACK_FLAG_HAMMER) != 0;
}

/** Whether `unit` is Mario or a partner. */
static inline bool IsCommandUnit(const unit::BTLUNIT* unit) {
    return unit->m_KindId == UNITKIND_MARIO || unit->m_KindId == UNITKIND_PARTY;
}

/** The weapon of the item an enemy holds (looked up without null checks). */
static inline data::WEAPON* GetPossessionItemWeapon(unit::BTLUNIT* unit) {
    const wld::fld::item::ItemData* item = wld::fld::data::GetItemData(unit->m_PossessionItem.c_str());
    return data::GetWeapon(item->weapon);
}

/**
 * Part `partsId` of `target`: its first part for a negative id, else the part with that id (the last part
 * when none has it).
 */
static inline unit::UNITPARTS* GetTargetParts(unit::BTLUNIT* target, s32 partsId) {
    unit::UNITPARTS* parts = target->m_Parts;
    if (partsId >= 0 && parts->m_Next != nullptr) {
        do {
            if (parts->getId() == partsId) {
                break;
            }
            parts = parts->m_Next;
        } while (parts != nullptr);
    }
    return parts;
}

/** Keeps the command menu from putting the cursor back where it was. */
static void DisableRestoreCommandCursor() {
    BattleWork* wp = g_BattleWork;
    // The cursor is kept while the items of a Triple Dip or a Double Dip are chosen.
    unit::BTLUNIT* unit;
    if (wp->m_Command->m_EventStarted != 1 || (unit = wp->getUnit(wp->m_AttackUnitId)) == nullptr ||
        static_cast<u32>(unit->m_MultiItemState - UNIT_MOVE_STATE_TRIPLE_DIP_1) >= UNIT_MOVE_STATE_DIP_NUM) {
        wp->m_Command->m_RestoreCursor = 0;
        wp->m_Command->m_EventStarted = 0;
    }
    as::Context::current()->done();
}

/**
 * The name of the weapon unit `id` attacks with: the one under the menu's cursor for Mario and his partner,
 * the one of the item it holds for an enemy.
 */
static as::string GetWeaponAddress(s32 id) {
    unit::BTLUNIT* unit = GetUnit(id);
    as::string address("");
    if (unit != nullptr) {
        data::WEAPON* weapon;
        if (IsCommandUnit(unit)) {
            weapon = GetSelectWeapon();
        } else {
            const wld::fld::item::ItemData* item = wld::fld::data::GetItemData(unit->m_PossessionItem.c_str());
            weapon = item->weapon != nullptr ? data::GetWeapon(item->weapon) : nullptr;
        }
        if (weapon != nullptr) {
            address = weapon->m_Name;
        }
    }
    as::Context::current()->done();
    return address;
}

/**
 * The item unit `id` uses: the one under the menu's cursor for Mario and his partner, the item of the weapon
 * of the item it holds for an enemy ("ITEM_NULL" for none).
 */
static as::string GetWeaponItemId(s32 id) {
    unit::BTLUNIT* unit = GetUnit(id);
    as::string item("ITEM_NULL");
    if (unit != nullptr) {
        if (IsCommandUnit(unit)) {
            CommandWork* command = g_BattleWork->m_Command;
            item = command->m_Weapons[GetCursor(command, command->m_ActKind)->m_Index].m_ItemId;
        } else {
            data::WEAPON* weapon = GetPossessionItemWeapon(unit);
            if (weapon->m_ItemId != nullptr) {
                item = weapon->m_ItemId;
            }
        }
    }
    as::Context::current()->done();
    return item;
}

/** The item that belongs to the attack `name`, "ITEM_NULL" for none. */
static as::string GetWeaponItemId(const as::string& name) {
    data::WEAPON* weapon = data::g_WeaponTable.Find(name.c_str());
    as::string item("ITEM_NULL");
    if (weapon->m_ItemId != nullptr) {
        item = weapon->m_ItemId;
    }
    as::Context::current()->done();
    return item;
}

/**
 * The item unit `id` throws: the one under the item menu's cursor for Mario and his partner, the one it
 * holds for an enemy.
 */
static as::string GetFlyItem(s32 id) {
    unit::BTLUNIT* unit = GetUnit(id);
    as::string item("ITEM_NULL");
    if (unit != nullptr) {
        if (IsCommandUnit(unit)) {
            CommandWork* command = g_BattleWork->m_Command;
            item = command->m_Weapons[command->m_ItemCursor.m_Index].m_ItemId;
        } else {
            item = unit->m_PossessionItem.c_str();
        }
    }
    as::Context::current()->done();
    return item;
}

/** The item under the item menu's cursor. */
static as::string GetConsumeItem() {
    CommandWork* command = g_BattleWork->m_Command;
    s32 index = command->m_ItemCursor.m_Index;
    as::Context::current()->done();
    return as::string(command->m_Weapons[index].m_ItemId);
}

/** Takes the cost of the chosen attack from unit `id`. */
static void PayWeaponCost(s32 id) {
    unit::BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->payWeaponCost(GetSelectWeapon());
    }
    as::Context::current()->done();
}

/**
 * Whether the selected weapon of unit `id` would hit part `partsId` of `targetId` (BattlePreCheckDamage);
 * the script is stopped when it would not.
 */
static s32 PreCheckDamage(s32 id, s32 targetId, s32 partsId, s32 mode) {
    as::Context* context = as::Context::current();
    s32 attackerId = BattleTransID(context, id);
    unit::BTLUNIT* attacker = g_BattleWork->getUnit(attackerId);
    s32 targetUnitId = BattleTransID(context, targetId);
    unit::BTLUNIT* target = g_BattleWork->m_Units[static_cast<u32>(targetUnitId)];
    unit::UNITPARTS* parts = GetTargetParts(target, partsId);
    s32 result = BattlePreCheckDamage(attacker, target, parts, GetSelectWeapon(), mode);
    if (result < 0) {
        as::ContextHandle handle(context);
        as::g_Manager->stopContext(handle, true);
        return result;
    }
    if (context->m_State == as::Context::STATE_RUNNING) {
        as::Context::current()->done();
        return result;
    }
    as::ContextHandle handle(context);
    as::g_Manager->stopContext(handle, true);
    return result;
}

/**
 * The counter part `partsId` of `targetId` gives the selected weapon of unit `id` (BattleCheckCounter;
 * `code` is not read).
 */
static s32 PreCheckCounter(s32 id, s32 targetId, s32 partsId, s32 code) {
    as::Context* context = as::Context::current();
    CounterWork work = {};
    work.m_AttackHits = true;
    s32 attackerId = BattleTransID(context, id);
    unit::BTLUNIT* attacker = g_BattleWork->getUnit(attackerId);
    s32 targetUnitId = BattleTransID(context, targetId);
    unit::BTLUNIT* target = g_BattleWork->m_Units[static_cast<u32>(targetUnitId)];
    unit::UNITPARTS* parts = GetTargetParts(target, partsId);
    u32 flags;
    s32 result = BattleCheckCounter(&work, attacker, target, parts, GetSelectWeapon(), &flags);
    (void)code;
    if (context->m_State == as::Context::STATE_RUNNING) {
        as::Context::current()->done();
        return result;
    }
    as::ContextHandle handle(context);
    as::g_Manager->stopContext(handle, true);
    return result;
}

/**
 * Deals the selected weapon of unit `id` to part `partsId` of `targetId` (BattleCheckDamage); the script is
 * stopped when it misses.
 */
static s32 CheckDamage(s32 id, s32 targetId, s32 partsId, s32 mode) {
    as::Context* context = as::Context::current();
    s32 attackerId = BattleTransID(context, id);
    unit::BTLUNIT* attacker = g_BattleWork->getUnit(attackerId);
    s32 targetUnitId = BattleTransID(context, targetId);
    unit::BTLUNIT* target = g_BattleWork->m_Units[static_cast<u32>(targetUnitId)];
    unit::UNITPARTS* parts = GetTargetParts(target, partsId);
    s32 result = BattleCheckDamage(attacker, target, parts, GetSelectWeapon(), mode);
    if (result < 0) {
        as::ContextHandle handle(context);
        as::g_Manager->stopContext(handle, true);
        return result;
    }
    if (context->m_State == as::Context::STATE_RUNNING) {
        as::Context::current()->done();
        return result;
    }
    as::ContextHandle handle(context);
    as::g_Manager->stopContext(handle, true);
    return result;
}

/**
 * The tattle list entry under the special menu's cursor, for Mario and his partner (0 for any other unit).
 */
static s32 GetMonosiriListId(s32 id) {
    unit::BTLUNIT* unit = GetUnit(id);
    s32 list = 0;
    if (unit != nullptr && IsCommandUnit(unit)) {
        CommandWork* command = g_BattleWork->m_Command;
        list = command->m_MonosiriList[command->m_SpecialCursor.m_Index].m_Id;
    }
    as::Context::current()->done();
    return list;
}

static as::RegisterNamespace s_Namespace("btl::command");
static as::RegisterGlobalProperty s_ACTCLASS_JUMP("btl::command", "const as_s32 ACTCLASS_JUMP", &wld::btl::command::ACTCLASS_JUMP);
static as::RegisterGlobalProperty s_ACTCLASS_HAMMER("btl::command", "const as_s32 ACTCLASS_HAMMER", &wld::btl::command::ACTCLASS_HAMMER);
static as::RegisterGlobalProperty s_ACTCLASS_ITEM("btl::command", "const as_s32 ACTCLASS_ITEM", &wld::btl::command::ACTCLASS_ITEM);
static as::RegisterGlobalProperty s_ACTCLASS_MULTI_ITEM("btl::command", "const as_s32 ACTCLASS_MULTI_ITEM", &wld::btl::command::ACTCLASS_MULTI_ITEM);
static as::RegisterGlobalProperty s_ACTCLASS_SUPER_ACTION("btl::command", "const as_s32 ACTCLASS_SUPER_ACTION", &wld::btl::command::ACTCLASS_SUPER_ACTION);
static as::RegisterGlobalProperty s_ACTCLASS_OPERATION("btl::command", "const as_s32 ACTCLASS_OPERATION", &wld::btl::command::ACTCLASS_OPERATION);
static as::RegisterGlobalProperty s_ACTCLASS_PARTY_TECH("btl::command", "const as_s32 ACTCLASS_PARTY_TECH", &wld::btl::command::ACTCLASS_PARTY_TECH);
static as::RegisterGlobalProperty s_ACTCLASS_CHANGE_POSITION("btl::command", "const as_s32 ACTCLASS_CHANGE_POSITION", &wld::btl::command::ACTCLASS_CHANGE_POSITION);
static as::RegisterGlobalProperty s_ACTCLASS_CHANGE_PARTY("btl::command", "const as_s32 ACTCLASS_CHANGE_PARTY", &wld::btl::command::ACTCLASS_CHANGE_PARTY);
static as::RegisterGlobalProperty s_ACTCLASS_ATTACK_AUDIENCE("btl::command", "const as_s32 ACTCLASS_ATTACK_AUDIENCE", &wld::btl::command::ACTCLASS_ATTACK_AUDIENCE);
static as::RegisterGlobalProperty s_ACTCLASS_AUDIENCE_MOVE("btl::command", "const as_s32 ACTCLASS_AUDIENCE_MOVE", &wld::btl::command::ACTCLASS_AUDIENCE_MOVE);
static as::RegisterGlobalProperty s_ACTCLASS_AUDIENCE_LOOK("btl::command", "const as_s32 ACTCLASS_AUDIENCE_LOOK", &wld::btl::command::ACTCLASS_AUDIENCE_LOOK);
static as::RegisterGlobalProperty s_ACTCLASS_LECTURE_END("btl::command", "const as_s32 ACTCLASS_LECTURE_END", &wld::btl::command::ACTCLASS_LECTURE_END);
static as::RegisterGlobalFunction s_DisableRestoreCommandCursor("btl::command", asFUNCTION(DisableRestoreCommandCursor), "void DisableRestoreCommandCursor()");
static as::RegisterGlobalFunction s_GetSelectEnemy("btl::command", asFUNCTION(GetSelectEnemy), "void GetSelectEnemy(as_s32& t_unit, as_s32& t_parts)");
static as::RegisterGlobalFunction s_GetSelectNextEnemy("btl::command", asFUNCTION(GetSelectNextEnemy), "void GetSelectNextEnemy(as_s32& t_unit, as_s32& t_parts)");
static as::RegisterGlobalFunction s_GetTargetEnemyNum("btl::command", asFUNCTION(GetTargetEnemyNum), "as_s32 GetTargetEnemyNum()");
static as::RegisterGlobalFunction s_GetTargetEnemySelectNo("btl::command", asFUNCTION(GetTargetEnemySelectNo), "as_s32 GetTargetEnemySelectNo()");
static as::RegisterGlobalFunction s_GetTargetEnemy("btl::command", asFUNCTION(GetTargetEnemy), "void GetTargetEnemy(as_s32 index, as_s32& t_unit, as_s32& t_parts)");
static as::RegisterGlobalFunction s_GetWeaponAddress("btl::command", asFUNCTION(GetWeaponAddress), "string GetWeaponAddress(as_s32 id)");
static as::RegisterGlobalFunction s_GetWeaponItemId("btl::command", asFUNCTIONPR(GetWeaponItemId, (s32), as::string), "string GetWeaponItemId(as_s32 id)");
static as::RegisterGlobalFunction s_GetWeaponItemId2("btl::command", asFUNCTIONPR(GetWeaponItemId, (const as::string&), as::string), "string GetWeaponItemId(const string& weapon)");
static as::RegisterGlobalFunction s_GetWeaponActionLv("btl::command", asFUNCTION(GetWeaponActionLv), "as_s32 GetWeaponActionLv()");
static as::RegisterGlobalFunction s_CheckCommandUnit("btl::command", asFUNCTION(CheckCommandUnit), "as_s32 CheckCommandUnit(as_s32 id)");
static as::RegisterGlobalFunction s_GetFlyItem("btl::command", asFUNCTION(GetFlyItem), "string GetFlyItem(as_s32 id)");
static as::RegisterGlobalFunction s_GetConsumeItem("btl::command", asFUNCTION(GetConsumeItem), "string GetConsumeItem()");
static as::RegisterGlobalFunction s_PayWeaponCost("btl::command", asFUNCTION(PayWeaponCost), "void PayWeaponCost(as_s32 id)");
static as::RegisterGlobalFunction s_CheckWeaponPluralTarget("btl::command", asFUNCTION(CheckWeaponPluralTarget), "bool CheckWeaponPluralTarget()");
static as::RegisterGlobalFunction s_CheckWeaponJumpAttack("btl::command", asFUNCTION(CheckWeaponJumpAttack), "bool CheckWeaponJumpAttack()");
static as::RegisterGlobalFunction s_CheckWeaponHammerAttack("btl::command", asFUNCTION(CheckWeaponHammerAttack), "bool CheckWeaponHammerAttack()");
static as::RegisterGlobalFunction s_PreCheckDamage("btl::command", asFUNCTION(PreCheckDamage), "as_s32 PreCheckDamage(as_s32 id, as_s32 t_unit, as_s32 t_parts, as_s32 mode)");
static as::RegisterGlobalFunction s_PreCheckCounter("btl::command", asFUNCTION(PreCheckCounter), "as_s32 PreCheckCounter(as_s32 id, as_s32 t_unit, as_s32 t_parts, as_s32 code)");
static as::RegisterGlobalFunction s_CheckDamage("btl::command", asFUNCTION(CheckDamage), "as_s32 CheckDamage(as_s32 id, as_s32 t_unit, as_s32 t_parts, as_s32 mode)");
static as::RegisterGlobalFunction s_GetActKind("btl::command", asFUNCTION(GetActKind), "as_s32 GetActKind()");
static as::RegisterGlobalFunction s_SetCommandActClassCursor("btl::command", asFUNCTION(SetCommandActClassCursor), "void SetCommandActClassCursor(as_s32 pos)");
static as::RegisterGlobalFunction s_DisableMarioCommand("btl::command", asFUNCTION(DisableMarioCommand), "as::string DisableMarioCommand(as_s32 kind, as_s32 turn)");
static as::RegisterGlobalFunction s_DisablePartyCommand("btl::command", asFUNCTION(DisablePartyCommand), "as::string DisablePartyCommand(as_s32 partyId, as_s32 kind, as_s32 turn)");
static as::RegisterGlobalFunction s_GetMonosiriListId("btl::command", asFUNCTION(GetMonosiriListId), "as_s32 GetMonosiriListId(as_s32 id)");
