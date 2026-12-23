// The script namespace `btl::weapon`: natives for the battle's weapons (attack data), and the
// namespace's registration records.

#include "as/context.h"
#include "as/manager.h"
#include "as/register.h"
#include "as/string.h"
#include "pouch/pouch.h"
#include "snd/fnd/crc32.h"
#include "snd/fnd/string_find.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/target.h"
#include "wld/btl/weapon/constants.h"

using namespace wld::btl;

// Always 0 in this version.
static s32 GetWeaponPower(const as::string& weapon) {
    as::Context::current()->done();
    return 0;
}

// The weapon called `name` (taken to exist).
static inline data::WEAPON* GetWeapon(const as::string& name) {
    const char* str = name.c_str();
    u32 hash = snd::fnd::CalcCrc32(str, 0);
    snd::fnd::StringFind<data::WEAPON>& table = data::g_WeaponTable;
    return (*snd::fnd::StringFind<data::WEAPON>::Search(table.m_Sorted, table.m_Count, hash, str, 0))->m_Data;
}

// Whether an attack hits more than one target.
static bool CheckWeaponPluralTarget(const as::string& name) {
    u32 flags = GetWeapon(name)->m_TargetFlags;
    as::Context::current()->done();
    return (flags & data::WEAPON_TARGET_FLAG_SINGLE) == 0;
}

// Whether an attack is a jump.
static bool CheckWeaponJumpAttack(const as::string& name) {
    u32 flags = GetWeapon(name)->m_AttackFlags;
    as::Context::current()->done();
    return (flags & data::WEAPON_ATTACK_FLAG_JUMP) != 0;
}

// Whether an attack is a hammer attack.
static bool CheckWeaponHammerAttack(const as::string& name) {
    u32 flags = GetWeapon(name)->m_AttackFlags;
    as::Context::current()->done();
    return (flags & data::WEAPON_ATTACK_FLAG_HAMMER) != 0;
}

// The level of an attack's action command.
static s32 GetWeaponActionLv(const as::string& name) {
    s32 level = GetWeapon(name)->m_ActionLv;
    as::Context::current()->done();
    return level;
}

// One of the power values in an attack's data, before badges and status effects.
static s32 GetWeaponRawPower(const as::string& name, s32 index) {
    s64 power = GetWeapon(name)->m_RawPower[index];
    as::Context::current()->done();
    return power;
}

// Sets the chance that an attack makes its target dizzy.
static void UpdateWeaponAddStatusGuruguruRate(const as::string& name, s32 value) {
    GetWeapon(name)->m_GuruguruRate = value;
    as::Context::current()->done();
}

// Sets the chance that an attack blows its target away.
static void UpdateWeaponAddStatusBlowRate(const as::string& name, s32 value) {
    GetWeapon(name)->m_BlowRate = value;
    as::Context::current()->done();
}

// Sets for how many turns an attack makes its target Dodgy.
static void UpdateWeaponAddStatusYokeyokeTurn(const as::string& name, s32 value) {
    GetWeapon(name)->m_YokeyokeTurn = value;
    as::Context::current()->done();
}

// Sets for how many turns an attack makes its target answer hits with an explosion.
static void UpdateWeaponAddStatusBombCounterTurn(const as::string& name, s32 value) {
    GetWeapon(name)->m_BombCounterTurn = value;
    as::Context::current()->done();
}

// Sets for how many turns an attack burns its target.
static void UpdateWeaponAddStatusFireTurn(const as::string& name, s32 value) {
    GetWeapon(name)->m_FireTurn = value;
    as::Context::current()->done();
}

// The action command parameters of weapon `name` (taken to exist).
static inline data::WeaponAC* GetWeaponAC(const as::string& name) {
    const char* str = name.c_str();
    u32 hash = snd::fnd::CalcCrc32(str, 0);
    snd::fnd::StringFind<data::WeaponAC>& table = data::g_WeaponACTable;
    return (*snd::fnd::StringFind<data::WeaponAC>::Search(table.m_Sorted, table.m_Count, hash, str, 0))->m_Data;
}

// One number of an attack's action command at the difficulty `level`.
static void GetACParam(const as::string& name, s32 level, s32 index, s32& param) {
    s32* params = &GetWeaponAC(name)->m_Params[level][index];
    param = params[0];
    as::Context::current()->done();
}

// Two numbers in a row of an attack's action command at the difficulty `level`.
static void GetACParam2(const as::string& name, s32 level, s32 index, s32& param1, s32& param2) {
    s32* params = &GetWeaponAC(name)->m_Params[level][index];
    param1 = params[0];
    param2 = params[1];
    as::Context::current()->done();
}

// Three numbers in a row of an attack's action command at the difficulty `level`.
static void GetACParam3(const as::string& name, s32 level, s32 index, s32& param1, s32& param2, s32& param3) {
    s32* params = &GetWeaponAC(name)->m_Params[level][index];
    param1 = params[0];
    param2 = params[1];
    param3 = params[2];
    as::Context::current()->done();
}

// The four numbers of the gauge of an attack's action command.
static void GetACGaugeParam4(const as::string& name, s32& param1, s32& param2, s32& param3, s32& param4) {
    s32* params = GetWeaponAC(name)->m_GaugeParams;
    param1 = params[0];
    param2 = params[1];
    param3 = params[2];
    param4 = params[3];
    as::Context::current()->done();
}

// The weapon called `name`, or null.
static inline data::WEAPON* FindWeapon(const as::string& name) { return data::g_WeaponTable.Find(name.c_str()); }

// The part `id` of `unit`: its first part for a negative id, else the part with that id (the
// last part when none has it).
static inline unit::UNITPARTS* GetTargetParts(unit::BTLUNIT* unit, s32 id) {
    unit::UNITPARTS* parts = unit->m_Parts;
    if (id >= 0 && parts->m_Next != nullptr) {
        do {
            if (parts->getId() == id) {
                break;
            }
            parts = parts->m_Next;
        } while (parts != nullptr);
    }
    return parts;
}

// The target flags of the two sides: a confused unit's weapon aims at the other one.
static const u32 WEAPON_TARGET_SIDE_MASK = 0x300;
static const u32 WEAPON_TARGET_SIDE_OWN = 0x100;
static const u32 WEAPON_TARGET_SIDE_OTHER = 0x200;
// The attack flag that keeps the weapon facing the side's own way.
static const u32 WEAPON_ATTACK_FLAG_SAME_DIR = 0x10000000;

// 0x710074b180
// Fills the battle's target table with the parts on side `belong` the weapon of unit `id` can
// target.
static void SamplingEnemy(s32 id, s32 belong, const as::string& weapon) {
    s32 index = BattleTransID(as::Context::current(), id);
    data::WEAPON* data = FindWeapon(weapon);
    WeaponTargetWork& work = g_WeaponTargetWork;
    s32 face = g_BattleWork->m_Alliances[belong].m_FaceDirection;
    u32 targetFlags = data->m_TargetFlags;
    u32 attackFlags = data->m_AttackFlags;
    s32 dir = (attackFlags & WEAPON_ATTACK_FLAG_SAME_DIR) ? face : -face;
    work.m_Weapon = data;
    unit::BTLUNIT* const* attacker = &g_BattleWork->m_Units[static_cast<u32>(index)];
    work.m_AttackUnitId = index;
    work.m_TargetBelong = belong;
    work.m_TargetFlags = targetFlags;
    work.m_AttackFlags = attackFlags;
    work.m_Dir = dir;
    if ((*attacker)->m_Token & unit::UNITTOKEN_CONFUSE_ACT) {
        u32 side = work.m_TargetFlags & WEAPON_TARGET_SIDE_MASK;
        if (side == WEAPON_TARGET_SIDE_OWN) {
            work.m_TargetFlags = (work.m_TargetFlags & ~WEAPON_TARGET_SIDE_MASK) | WEAPON_TARGET_SIDE_OTHER;
        } else if (side == WEAPON_TARGET_SIDE_OTHER) {
            work.m_TargetFlags = (work.m_TargetFlags & ~WEAPON_TARGET_SIDE_MASK) | WEAPON_TARGET_SIDE_OWN;
        }
    }
    wld::btl::SamplingEnemy(&work);
    as::Context::current()->done();
}
// 0x710074b390
// The unit and part to target from the table SamplingEnemy filled, by the weapon's choice flags.
static void ChoiceSamplingEnemy(const as::string& weapon, s32& unit, s32& parts) {
    s32 choice_unit;
    s32 choice_parts;
    wld::btl::ChoiceSamplingEnemy(&g_WeaponTargetWork, GetWeapon(weapon)->m_ChoiceFlags, &choice_unit,
                                  &choice_parts);
    unit = choice_unit;
    parts = choice_parts;
    as::Context::current()->done();
}
// Lets an attack shake the stage: it can knock over the backdrop, blow away fog, turn the nozzles
// or make things fall.
// 0x710074b4c0
static void Aftereffect(const as::string& weapon) {
    data::WEAPON* data = FindWeapon(weapon);
    g_BattleWork->m_StageWork->aftereffect(data);
    as::Context::current()->done();
}
// 0x710074b5e0
// Whether the weapon of unit `id` would hit part `t_parts` of `t_unit` (BattlePreCheckDamage);
// the script is stopped when it would not.
static s32 PreCheckDamage(s32 id, s32 t_unit, s32 t_parts, const as::string& weapon, s32 mode) {
    as::Context* context = as::Context::current();
    s32 attackerId = BattleTransID(context, id);
    unit::BTLUNIT* attacker = g_BattleWork->getUnit(attackerId);
    s32 targetId = BattleTransID(context, t_unit);
    unit::BTLUNIT* target = g_BattleWork->m_Units[static_cast<u32>(targetId)];
    unit::UNITPARTS* parts = GetTargetParts(target, t_parts);
    // FindWeapon written out, as in CheckDamage.
    data::WEAPON* found = nullptr;
    const char* name = weapon.c_str();
    if (name != nullptr && data::g_WeaponTable.m_Sorted != nullptr) {
        u32 hash = snd::fnd::CalcCrc32(name, 0);
        snd::fnd::StringFind<data::WEAPON>::SearchData** it = snd::fnd::StringFind<data::WEAPON>::Search(data::g_WeaponTable.m_Sorted, data::g_WeaponTable.m_Count, hash, name, 0);
        if (it != nullptr) found = (*it)->m_Data;
    }
    s32 result = BattlePreCheckDamage(attacker, target, parts, found, mode);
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
// 0x710074b880
// The counter part `t_parts` of `t_unit` gives the weapon of unit `id` (BattleCheckCounter).
static s32 PreCheckCounter(s32 id, s32 t_unit, s32 t_parts, const as::string& weapon) {
    as::Context* context = as::Context::current();
    CounterWork work = {};
    work.m_AttackHits = true;
    s32 attackerId = BattleTransID(context, id);
    unit::BTLUNIT* attacker = g_BattleWork->getUnit(attackerId);
    s32 targetId = BattleTransID(context, t_unit);
    unit::BTLUNIT* target = g_BattleWork->m_Units[static_cast<u32>(targetId)];
    unit::UNITPARTS* parts = GetTargetParts(target, t_parts);
    u32 flags;
    // FindWeapon written out: its hash local and the stop's ContextHandle are the function's last
    // locals (the lowest stack slots) in main, not the first as an inlined helper's would be.
    data::WEAPON* found = nullptr;
    const char* name = weapon.c_str();
    if (name != nullptr && data::g_WeaponTable.m_Sorted != nullptr) {
        u32 hash = snd::fnd::CalcCrc32(name, 0);
        snd::fnd::StringFind<data::WEAPON>::SearchData** it = snd::fnd::StringFind<data::WEAPON>::Search(data::g_WeaponTable.m_Sorted, data::g_WeaponTable.m_Count, hash, name, 0);
        if (it != nullptr) found = (*it)->m_Data;
    }
    s32 result = BattleCheckCounter(&work, attacker, target, parts, found, &flags);
    if (context->m_State == as::Context::STATE_RUNNING) {
        as::Context::current()->done();
        return result;
    }
    as::ContextHandle handle(context);
    as::g_Manager->stopContext(handle, true);
    return result;
}
// 0x710074bb00
// Deals the weapon of unit `id` to part `t_parts` of `t_unit` (BattleCheckDamage); the script is
// stopped when it misses.
static s32 CheckDamage(s32 id, s32 t_unit, s32 t_parts, const as::string& weapon, s32 mode) {
    as::Context* context = as::Context::current();
    s32 attackerId = BattleTransID(context, id);
    unit::BTLUNIT* attacker = g_BattleWork->getUnit(attackerId);
    s32 targetId = BattleTransID(context, t_unit);
    unit::BTLUNIT* target = g_BattleWork->m_Units[static_cast<u32>(targetId)];
    unit::UNITPARTS* parts = GetTargetParts(target, t_parts);
    // FindWeapon written out: its hash local and the stop's ContextHandle are the function's last
    // locals (the lowest stack slots) in main, not the first as an inlined helper's would be.
    data::WEAPON* found = nullptr;
    const char* name = weapon.c_str();
    if (name != nullptr && data::g_WeaponTable.m_Sorted != nullptr) {
        u32 hash = snd::fnd::CalcCrc32(name, 0);
        snd::fnd::StringFind<data::WEAPON>::SearchData** it = snd::fnd::StringFind<data::WEAPON>::Search(data::g_WeaponTable.m_Sorted, data::g_WeaponTable.m_Count, hash, name, 0);
        if (it != nullptr) found = (*it)->m_Data;
    }
    s32 result = BattleCheckDamage(attacker, target, parts, found, mode);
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
// 0x710074c0a0
// Whether the unit has the FP (Mario's for the partner) and the star power the weapon takes.
static bool CheckWeaponCost(s32 id, const as::string& weapon) {
    unit::BTLUNIT* unit = GetUnit(id);
    bool enough = false;
    if (unit != nullptr) {
        data::WEAPON* data = FindWeapon(weapon);
        unit::BTLUNIT* owner = unit->m_KindId == unit::KIND_ID_PARTY ? g_BattleWork->getMario() : unit;
        s32 fp = owner->m_Fp;
        if (fp >= unit->getWeaponCost(data)) {
            s32 ap = pouch::g_PouchData->ap;
            enough = data->m_SpCost * 100 <= ap;
        }
    }
    as::Context::current()->done();
    return enough;
}
// Makes a unit pay the cost of an attack (FP or star power).
// 0x710074c2c0
static void PayWeaponCost(s32 id, const as::string& weapon) {
    unit::BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        unit->payWeaponCost(FindWeapon(weapon));
    }
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("btl::weapon");
static as::RegisterGlobalProperty s_ATTACKPATTERN_NULL("btl::weapon", "const as_s32 ATTACKPATTERN_NULL", &wld::btl::weapon::ATTACKPATTERN_NULL);
static as::RegisterGlobalProperty s_ATTACKPATTERN_DAMAGE_SURPRISE("btl::weapon", "const as_s32 ATTACKPATTERN_DAMAGE_SURPRISE", &wld::btl::weapon::ATTACKPATTERN_DAMAGE_SURPRISE);
static as::RegisterGlobalProperty s_ATTACKPATTERN_DAMAGE_MOTION("btl::weapon", "const as_s32 ATTACKPATTERN_DAMAGE_MOTION", &wld::btl::weapon::ATTACKPATTERN_DAMAGE_MOTION);
static as::RegisterGlobalProperty s_ATTACKPATTERN_DAMAGE_MOTION_BLOW("btl::weapon", "const as_s32 ATTACKPATTERN_DAMAGE_MOTION_BLOW", &wld::btl::weapon::ATTACKPATTERN_DAMAGE_MOTION_BLOW);
static as::RegisterGlobalProperty s_ATTACKPATTERN_SWALLOW_FAILED("btl::weapon", "const as_s32 ATTACKPATTERN_SWALLOW_FAILED", &wld::btl::weapon::ATTACKPATTERN_SWALLOW_FAILED);
static as::RegisterGlobalProperty s_ATTACKPATTERN_SWALLOW_SPEW("btl::weapon", "const as_s32 ATTACKPATTERN_SWALLOW_SPEW", &wld::btl::weapon::ATTACKPATTERN_SWALLOW_SPEW);
static as::RegisterGlobalProperty s_ATTACKPATTERN_SWALLOW_SHOT("btl::weapon", "const as_s32 ATTACKPATTERN_SWALLOW_SHOT", &wld::btl::weapon::ATTACKPATTERN_SWALLOW_SHOT);
static as::RegisterGlobalProperty s_ATTACKPATTERN_SWALLOW_SAMBO_BODY("btl::weapon", "const as_s32 ATTACKPATTERN_SWALLOW_SAMBO_BODY", &wld::btl::weapon::ATTACKPATTERN_SWALLOW_SAMBO_BODY);
static as::RegisterGlobalProperty s_ATTACKPATTERN_SHELL_ATTACK("btl::weapon", "const as_s32 ATTACKPATTERN_SHELL_ATTACK", &wld::btl::weapon::ATTACKPATTERN_SHELL_ATTACK);
static as::RegisterGlobalProperty s_ATTACKPATTERN_ROTATE_SHELL_ATTACK("btl::weapon", "const as_s32 ATTACKPATTERN_ROTATE_SHELL_ATTACK", &wld::btl::weapon::ATTACKPATTERN_ROTATE_SHELL_ATTACK);
static as::RegisterGlobalProperty s_ATTACKPATTERN_PRESS("btl::weapon", "const as_s32 ATTACKPATTERN_PRESS", &wld::btl::weapon::ATTACKPATTERN_PRESS);
static as::RegisterGlobalProperty s_ATTACKPATTERN_PRESS_GONBABA("btl::weapon", "const as_s32 ATTACKPATTERN_PRESS_GONBABA", &wld::btl::weapon::ATTACKPATTERN_PRESS_GONBABA);
static as::RegisterGlobalProperty s_ATTACKPATTERN_PRESS_BATTENDER("btl::weapon", "const as_s32 ATTACKPATTERN_PRESS_BATTENDER", &wld::btl::weapon::ATTACKPATTERN_PRESS_BATTENDER);
static as::RegisterGlobalProperty s_ATTACKPATTERN_IKASUMI("btl::weapon", "const as_s32 ATTACKPATTERN_IKASUMI", &wld::btl::weapon::ATTACKPATTERN_IKASUMI);
static as::RegisterGlobalProperty s_ATTACKPATTERN_KAITEN_HAMMER("btl::weapon", "const as_s32 ATTACKPATTERN_KAITEN_HAMMER", &wld::btl::weapon::ATTACKPATTERN_KAITEN_HAMMER);
static as::RegisterGlobalProperty s_ATTACKPATTERN_KAITEN_HAMMER_INVOLVED("btl::weapon", "const as_s32 ATTACKPATTERN_KAITEN_HAMMER_INVOLVED", &wld::btl::weapon::ATTACKPATTERN_KAITEN_HAMMER_INVOLVED);
static as::RegisterGlobalProperty s_ATTACKPATTERN_ULTRA_HAMMER("btl::weapon", "const as_s32 ATTACKPATTERN_ULTRA_HAMMER", &wld::btl::weapon::ATTACKPATTERN_ULTRA_HAMMER);
static as::RegisterGlobalProperty s_ATTACKPATTERN_ULTRA_HAMMER_INVOLVED("btl::weapon", "const as_s32 ATTACKPATTERN_ULTRA_HAMMER_INVOLVED", &wld::btl::weapon::ATTACKPATTERN_ULTRA_HAMMER_INVOLVED);
static as::RegisterGlobalProperty s_ATTACKPATTERN_ULTRA_HAMMER_ACROBAT("btl::weapon", "const as_s32 ATTACKPATTERN_ULTRA_HAMMER_ACROBAT", &wld::btl::weapon::ATTACKPATTERN_ULTRA_HAMMER_ACROBAT);
static as::RegisterGlobalProperty s_ATTACKPATTERN_ULTRA_HAMMER_FINISH("btl::weapon", "const as_s32 ATTACKPATTERN_ULTRA_HAMMER_FINISH", &wld::btl::weapon::ATTACKPATTERN_ULTRA_HAMMER_FINISH);
static as::RegisterGlobalProperty s_ATTACKPATTERN_CHUCHURINA_ITEMSTEAL("btl::weapon", "const as_s32 ATTACKPATTERN_CHUCHURINA_ITEMSTEAL", &wld::btl::weapon::ATTACKPATTERN_CHUCHURINA_ITEMSTEAL);
static as::RegisterGlobalProperty s_ATTACKPATTERN_CHUCHURINA_BINTA_L("btl::weapon", "const as_s32 ATTACKPATTERN_CHUCHURINA_BINTA_L", &wld::btl::weapon::ATTACKPATTERN_CHUCHURINA_BINTA_L);
static as::RegisterGlobalProperty s_ATTACKPATTERN_CHUCHURINA_BINTA_R("btl::weapon", "const as_s32 ATTACKPATTERN_CHUCHURINA_BINTA_R", &wld::btl::weapon::ATTACKPATTERN_CHUCHURINA_BINTA_R);
static as::RegisterGlobalProperty s_ATTACKPATTERN_CHUCHURINA_BINTA_L_LAST("btl::weapon", "const as_s32 ATTACKPATTERN_CHUCHURINA_BINTA_L_LAST", &wld::btl::weapon::ATTACKPATTERN_CHUCHURINA_BINTA_L_LAST);
static as::RegisterGlobalProperty s_ATTACKPATTERN_CHUCHURINA_BINTA_R_LAST("btl::weapon", "const as_s32 ATTACKPATTERN_CHUCHURINA_BINTA_R_LAST", &wld::btl::weapon::ATTACKPATTERN_CHUCHURINA_BINTA_R_LAST);
static as::RegisterGlobalProperty s_ATTACKPATTERN_BLOW("btl::weapon", "const as_s32 ATTACKPATTERN_BLOW", &wld::btl::weapon::ATTACKPATTERN_BLOW);
static as::RegisterGlobalProperty s_ATTACKPATTERN_BG_FALL_DOWN("btl::weapon", "const as_s32 ATTACKPATTERN_BG_FALL_DOWN", &wld::btl::weapon::ATTACKPATTERN_BG_FALL_DOWN);
static as::RegisterGlobalProperty s_ATTACKPATTERN_NO_DAMAGE_FINISH("btl::weapon", "const as_s32 ATTACKPATTERN_NO_DAMAGE_FINISH", &wld::btl::weapon::ATTACKPATTERN_NO_DAMAGE_FINISH);
static as::RegisterGlobalFunction s_SamplingEnemy("btl::weapon", asFUNCTIONPR(SamplingEnemy, (s32, s32, const as::string&), void), "void SamplingEnemy(int id, int belong, const string& weapon)");
static as::RegisterGlobalFunction s_ChoiceSamplingEnemy("btl::weapon", asFUNCTIONPR(ChoiceSamplingEnemy, (const as::string&, s32&, s32&), void), "void ChoiceSamplingEnemy(const string& weapon, as_s32& unit, as_s32& parts)");
static as::RegisterGlobalFunction s_Aftereffect("btl::weapon", asFUNCTION(Aftereffect), "void Aftereffect(const string& weapon)");
static as::RegisterGlobalFunction s_PreCheckDamage("btl::weapon", asFUNCTION(PreCheckDamage), "as_s32 PreCheckDamage(as_s32 id, as_s32 t_unit, as_s32 t_parts, const string& weapon, as_s32 mode)");
static as::RegisterGlobalFunction s_PreCheckCounter("btl::weapon", asFUNCTION(PreCheckCounter), "as_s32 PreCheckCounter(as_s32 id, as_s32 t_unit, as_s32 t_parts, const string& weapon)");
static as::RegisterGlobalFunction s_CheckDamage("btl::weapon", asFUNCTION(CheckDamage), "as_s32 CheckDamage(as_s32 id, as_s32 t_unit, as_s32 t_parts, const string& weapon, as_s32 mode)");
static as::RegisterGlobalFunction s_CheckWeaponPluralTarget("btl::weapon", asFUNCTION(CheckWeaponPluralTarget), "bool CheckWeaponPluralTarget(const string& weapon)");
static as::RegisterGlobalFunction s_CheckWeaponJumpAttack("btl::weapon", asFUNCTION(CheckWeaponJumpAttack), "bool CheckWeaponJumpAttack(const string& weapon)");
static as::RegisterGlobalFunction s_CheckWeaponHammerAttack("btl::weapon", asFUNCTION(CheckWeaponHammerAttack), "bool CheckWeaponHammerAttack(const string& weapon)");
static as::RegisterGlobalFunction s_CheckWeaponCost("btl::weapon", asFUNCTION(CheckWeaponCost), "bool CheckWeaponCost(as_s32 id, const string& weapon)");
static as::RegisterGlobalFunction s_PayWeaponCost("btl::weapon", asFUNCTION(PayWeaponCost), "void PayWeaponCost(as_s32 id, const string& weapon)");
static as::RegisterGlobalFunction s_GetWeaponPower("btl::weapon", asFUNCTION(GetWeaponPower), "as_s32 GetWeaponPower(const string& weapon)");
static as::RegisterGlobalFunction s_GetWeaponRawPower("btl::weapon", asFUNCTION(GetWeaponRawPower), "as_s32 GetWeaponRawPower(const string& weapon, int level)");
static as::RegisterGlobalFunction s_GetWeaponActionLv("btl::weapon", asFUNCTION(GetWeaponActionLv), "as_s32 GetWeaponActionLv(const string& weapon)");
static as::RegisterGlobalFunction s_GetACParam("btl::weapon", asFUNCTION(GetACParam), "void GetACParam(const string& weapon, as_s32 lv, as_s32 no, as_s32& param)");
static as::RegisterGlobalFunction s_GetACParam2("btl::weapon", asFUNCTION(GetACParam2), "void GetACParam2(const string& weapon, as_s32 lv, as_s32 no, as_s32& param0, as_s32& param1)");
static as::RegisterGlobalFunction s_GetACParam3("btl::weapon", asFUNCTION(GetACParam3), "void GetACParam3(const string& weapon, as_s32 lv, as_s32 no, as_s32& param0, as_s32& param1, as_s32& param2)");
static as::RegisterGlobalFunction s_GetACGaugeParam4("btl::weapon", asFUNCTION(GetACGaugeParam4), "void GetACGaugeParam4(const string& weapon, as_s32& p0, as_s32& p1, as_s32& p2, as_s32& p3)");
static as::RegisterGlobalFunction s_UpdateWeaponAddStatusGuruguruRate("btl::weapon", asFUNCTION(UpdateWeaponAddStatusGuruguruRate), "void UpdateWeaponAddStatusGuruguruRate(const string& weapon, as_s32 rate)");
static as::RegisterGlobalFunction s_UpdateWeaponAddStatusBlowRate("btl::weapon", asFUNCTION(UpdateWeaponAddStatusBlowRate), "void UpdateWeaponAddStatusBlowRate(const string& weapon, as_s32 rate)");
static as::RegisterGlobalFunction s_UpdateWeaponAddStatusYokeyokeTurn("btl::weapon", asFUNCTION(UpdateWeaponAddStatusYokeyokeTurn), "void UpdateWeaponAddStatusYokeyokeTurn(const string& weapon, as_s32 turn)");
static as::RegisterGlobalFunction s_UpdateWeaponAddStatusBombCounterTurn("btl::weapon", asFUNCTION(UpdateWeaponAddStatusBombCounterTurn), "void UpdateWeaponAddStatusBombCounterTurn(const string& weapon, as_s32 turn)");
static as::RegisterGlobalFunction s_UpdateWeaponAddStatusFireTurn("btl::weapon", asFUNCTION(UpdateWeaponAddStatusFireTurn), "void UpdateWeaponAddStatusFireTurn(const string& weapon, as_s32 turn)");
