// The script namespace `btl::weapon`: natives for the battle's weapons (attack data). None of them is decompiled yet; this
// file holds the namespace's registration records.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "snd/fnd/crc32.h"
#include "snd/fnd/string_find.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/weapon/constants.h"

using namespace wld::btl;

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

static bool CheckWeaponPluralTarget(const as::string& name) {
    u32 flags = GetWeapon(name)->m_TargetFlags;
    as::Context::current()->done();
    return (flags & data::WEAPON_TARGET_FLAG_SINGLE) == 0;
}

static bool CheckWeaponJumpAttack(const as::string& name) {
    u32 flags = GetWeapon(name)->m_AttackFlags;
    as::Context::current()->done();
    return (flags & data::WEAPON_ATTACK_FLAG_JUMP) != 0;
}

static bool CheckWeaponHammerAttack(const as::string& name) {
    u32 flags = GetWeapon(name)->m_AttackFlags;
    as::Context::current()->done();
    return (flags & data::WEAPON_ATTACK_FLAG_HAMMER) != 0;
}

static s32 GetWeaponActionLv(const as::string& name) {
    s32 level = GetWeapon(name)->m_ActionLv;
    as::Context::current()->done();
    return level;
}

static s32 GetWeaponRawPower(const as::string& name, s32 index) {
    s64 power = GetWeapon(name)->m_RawPower[index];
    as::Context::current()->done();
    return power;
}

static void UpdateWeaponAddStatusGuruguruRate(const as::string& name, s32 value) {
    GetWeapon(name)->m_GuruguruRate = value;
    as::Context::current()->done();
}

static void UpdateWeaponAddStatusBlowRate(const as::string& name, s32 value) {
    GetWeapon(name)->m_BlowRate = value;
    as::Context::current()->done();
}

static void UpdateWeaponAddStatusYokeyokeTurn(const as::string& name, s32 value) {
    GetWeapon(name)->m_YokeyokeTurn = value;
    as::Context::current()->done();
}

static void UpdateWeaponAddStatusBombCounterTurn(const as::string& name, s32 value) {
    GetWeapon(name)->m_BombCounterTurn = value;
    as::Context::current()->done();
}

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

static void GetACParam(const as::string& name, s32 level, s32 index, s32& param) {
    s32* params = &GetWeaponAC(name)->m_Params[level][index];
    param = params[0];
    as::Context::current()->done();
}

static void GetACParam2(const as::string& name, s32 level, s32 index, s32& param1, s32& param2) {
    s32* params = &GetWeaponAC(name)->m_Params[level][index];
    param1 = params[0];
    param2 = params[1];
    as::Context::current()->done();
}

static void GetACParam3(const as::string& name, s32 level, s32 index, s32& param1, s32& param2, s32& param3) {
    s32* params = &GetWeaponAC(name)->m_Params[level][index];
    param1 = params[0];
    param2 = params[1];
    param3 = params[2];
    as::Context::current()->done();
}

static void GetACGaugeParam4(const as::string& name, s32& param1, s32& param2, s32& param3, s32& param4) {
    s32* params = GetWeaponAC(name)->m_GaugeParams;
    param1 = params[0];
    param2 = params[1];
    param3 = params[2];
    param4 = params[3];
    as::Context::current()->done();
}

// FAKE: natives not decompiled yet. They are declared with external linkage and hidden
// visibility, with stand-in definitions from data/lto_symbols.txt (`direct`), so that the
// records below take their addresses with adrp/add as in main.
__attribute__((visibility("hidden"))) void SamplingEnemy(s32, s32, const as::string&);
__attribute__((visibility("hidden"))) void ChoiceSamplingEnemy(const as::string&, s32&, s32&);
__attribute__((visibility("hidden"))) void Aftereffect(const as::string&);
__attribute__((visibility("hidden"))) s32 PreCheckDamage(s32, s32, s32, const as::string&, s32);
__attribute__((visibility("hidden"))) s32 PreCheckCounter(s32, s32, s32, const as::string&);
__attribute__((visibility("hidden"))) s32 CheckDamage(s32, s32, s32, const as::string&, s32);
__attribute__((visibility("hidden"))) bool CheckWeaponCost(s32, const as::string&);
__attribute__((visibility("hidden"))) void PayWeaponCost(s32, const as::string&);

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
static as::RegisterGlobalFunction s_SamplingEnemy("btl::weapon", asFUNCTION(SamplingEnemy), "void SamplingEnemy(int id, int belong, const string& weapon)");
static as::RegisterGlobalFunction s_ChoiceSamplingEnemy("btl::weapon", asFUNCTION(ChoiceSamplingEnemy), "void ChoiceSamplingEnemy(const string& weapon, as_s32& unit, as_s32& parts)");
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
