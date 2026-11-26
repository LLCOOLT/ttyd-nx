#pragma once

// The battle's fixed data tables (wld::btl::data, RTTI names from snd::fnd::StringFind
// instances). Only the members the natives use are mapped.

#include "math/vector.h"
#include "snd/fnd/string_find.h"
#include "types.h"
#include "wld/btl/weapon/power.h"
#include "wld/res/res.h"

namespace wld {
namespace fld {
namespace data {
// The item data (RTTI wld::fld::data::ItemData); include/wld/fld/item/data.h maps the members
// the item natives use.
struct ItemData;
}  // namespace data
}  // namespace fld

namespace btl {
namespace data {

// The fixed data of a unit kind.
struct UNITDATA {
    u8 pad_0[0x10];
    // The name the unit's event contexts are called by ("<name>_<unit index>_<event>").
    const char* m_ScriptName;
    u8 pad_18[0x38 - 0x18];
    // The star points the unit gives at Mario's level (btl::unit::GetExp).
    s32 m_Exp;
    // The coins a defeated unit drops: m_CoinBase, plus one per roll of m_CoinRolls that
    // falls below m_CoinRate (out of 100).
    u32 m_CoinRolls;
    s32 m_CoinRate;
    s32 m_CoinBase;
    u8 pad_48[0x4c - 0x48];
    s32 m_RenzokuCount;
    u8 pad_50[0xc0 - 0x50];
    f32 m_KageNukeOffsetX;
    f32 m_KageNukeOffsetY;
    u8 pad_c8[0x11c - 0xc8];
    s32 m_ItemStealSuccessGaugeWidth;
    math::Vec3 m_StarPointDispOffset;
    u8 pad_130[0x158 - 0x130];
    const char* m_DeadSound;
};

// The fixed data of one part of a unit kind; a kind's parts are consecutive entries.
struct UNITPARTSFIXDATA {
    s32 m_Id;
    u8 pad_4[0x20 - 0x4];
    // The part's offsets (btl::unit::SetPosOffsetFromPartsData, SetHitOffsetFromPartsData).
    math::Vec3 m_PosOffset;
    math::Vec3 m_HitOffset;
    math::Vec3 m_HitCursorOffset;
    s32 m_JumpOffset;
    s32 m_HammerOffset;
    u8 pad_58[0x68 - 0x58];
    // The names of the part's entries in g_DefenceTable, g_DefenceAttrTable and g_PoseTable.
    const char* m_Defence;
    const char* m_DefenceAttr;
    u8 pad_78[0x80 - 0x78];
    const char* m_PoseTable;
    u8 pad_88[0x90 - 0x88];
};

// One entry of a part's pose table (UNITPARTS::m_PoseTable).
struct BATTLEPOSE {
    s32 m_Type;  // POSETYPE_*, or a STATUS_* for the status poses
    const char* m_Pose;
};

// A weapon (the attack data the btl::weapon natives name by string). Only its name is mapped.
struct WEAPON {
    const char* m_Name;
    u8 pad_8[0x50 - 0x8];
    // The name of the function that works out the damage ("weaponGetPowerDefault" and the like).
    const char* m_DamageFunction;
    // The weapon's raw powers (btl::weapon::GetWeaponRawPower): the damage function's
    // parameters, such as the power by action command level.
    s64 m_RawPower[8];
    u8 pad_98[0xa0 - 0x98];
    // The FP the weapon takes (weaponGetFPPowerDefault).
    s64 m_FPRawPower;
    u8 pad_a8[0xc0 - 0xa8];
    // WEAPON_TARGET_FLAG_*
    u32 m_TargetFlags;
    // WEAPON_ATTACK_FLAG_*
    u32 m_AttackFlags;
    u8 pad_c8[0xe0 - 0xc8];
    // The action command level (btl::weapon::GetWeaponActionLv).
    s32 m_ActionLv;
    u8 pad_e4[0x17c - 0xe4];
    // The status effects the weapon adds (the btl::weapon UpdateWeaponAddStatus* natives).
    s32 m_GuruguruRate;
    u8 pad_180[0x1a8 - 0x180];
    s32 m_YokeyokeTurn;
    u8 pad_1ac[0x1b0 - 0x1ac];
    s32 m_FireTurn;
    u8 pad_1b4[0x204 - 0x1b4];
    s32 m_BlowRate;
    u8 pad_208[0x20c - 0x208];
    s32 m_BombCounterTurn;
    u8 pad_210[0x288 - 0x210];
};

// WEAPON::m_TargetFlags: the weapon hits one target (CheckWeaponPluralTarget tests the bit clear).
const u32 WEAPON_TARGET_FLAG_SINGLE = 0x1000000;
// WEAPON::m_AttackFlags: the weapon is a jump attack, a hammer attack.
const u32 WEAPON_ATTACK_FLAG_JUMP = 0x1000;
const u32 WEAPON_ATTACK_FLAG_HAMMER = 0x2000;

// The function a damage function name stands for, or null (0x71004e3850).
weapon::DamageFunction GetDamageFunction(const char* name);

// A unit's resistances.
struct REGISTSTATUS {
    u8 pad_0[0x40];
    s32 m_Blow;
};

// The tables, by name: the weapons (0x7102573c00), the defences and the defence attributes of
// the parts (five values each, by DEFENCE_*; 0x7102573cc0, 0x7102573ce0), the pose tables
// (0x7102573d20) and the parts' fixed data (0x7102573d60). The file that defines them is not
// decompiled; the natives reach them with adrp/add.
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<WEAPON> g_WeaponTable;
// The units' resistances (0x7102573ca0).
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<REGISTSTATUS> g_RegistTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<s32> g_DefenceTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<s32> g_DefenceAttrTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<BATTLEPOSE> g_PoseTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<UNITPARTSFIXDATA> g_UnitPartsFixDataTable;

// Tables whose entries no decompiled code reads yet (class names from RTTI).
struct UNITFIXDATA;
struct BtlUnitItemList;
// An action command's parameters (by weapon; btl::weapon GetACParam and the like).
struct WeaponAC {
    const char* m_Name;
    // Eight parameters for each level.
    s32 m_Params[7][8];
    s32 m_GaugeParams[4];
};
struct ENTRYUNIT;

// The other tables: the unit kinds (0x7102573c20), their fixed data (0x7102573c40), the items
// (0x7102573c60), the units' item lists (0x7102573c80), the action commands' parameters
// (0x7102573d00) and the entry units (0x7102573d80).
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<UNITDATA> g_UnitDataTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<UNITFIXDATA> g_UnitFixDataTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<fld::data::ItemData> g_ItemDataTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<BtlUnitItemList> g_UnitItemListTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<WeaponAC> g_WeaponACTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<ENTRYUNIT> g_EntryUnitTable;

// Add an entry to a table unless one has the name already (0x71004e2930 onward). The weapons
// and the action commands also store `name` as the entry's name. The unit kinds are added under
// two names each.
void AddWeapon(const char* name, WEAPON* weapon);
void AddWeaponAC(const char* name, WeaponAC* data);
void AddUnitPartsFixData(const char* name, UNITPARTSFIXDATA* data);
void AddDefence(const char* name, s32* data);
void AddDefenceAttr(const char* name, s32* data);
void AddRegistStatus(const char* name, REGISTSTATUS* data);
void AddUnitData(const char* name, UNITDATA* data);
void AddEntryUnit(const char* name, ENTRYUNIT* data);

// One of the battle's named parameters (wld::btl::data::s_Data, s_DataNum of the battle data
// module): a named entry, then the entries without a name that belong to it.
struct ParamData {
    const char* m_Name;
    f32 m_Value;
    u8 pad_c[0x10 - 0xc];
    const char* m_String;
};

// The handle of the module that holds the parameters (0x7102573ac8).
extern __attribute__((visibility("hidden"))) res::ResHandle g_ParamDataRes;

// The entry `index` places after the parameter called `name` (the named entry itself for 0), or
// null (0x71004e3ad0).
ParamData* GetParamData(const char* name, s32 index);

// Loads the battle placements (dispos) of `area` (0x71004e3480; not decompiled yet), and those
// a battle setup table's area uses (0x71004e3180).
void LoadDispos(const char* area);
void LoadDisposForSetupTable(const char* table);

// The audience settings, by the names of the battle data (0x71004e3770). 1 and 4 have no name.
const s32 AUDIENCE_SETTING_NORMAL = 0;
const s32 AUDIENCE_SETTING_STAGE2_BOSS = 2;
const s32 AUDIENCE_SETTING_FULL = 3;
const s32 AUDIENCE_SETTING_BOSS = 5;
const s32 AUDIENCE_SETTING_VARIETY_FULL = 6;
const s32 AUDIENCE_SETTING_VARIETY_FULL_NO_HEAVY_BOMB = 7;
const s32 AUDIENCE_SETTING_VARIETY_FULL_NO_HEAVY_BOMB_TERESA_PANSY = 8;
s32 GetAudienceSetting(const char* name);

// The weapon called `name`, or null (0x71004e2e70).
WEAPON* GetWeapon(const char* name);

}  // namespace data
}  // namespace btl
}  // namespace wld
