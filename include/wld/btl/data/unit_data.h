#pragma once

// The battle's fixed data tables (wld::btl::data, RTTI names from snd::fnd::StringFind
// instances). Only the members the natives use are mapped.

#include "math/vector.h"
#include "snd/fnd/string_find.h"
#include "types.h"
#include "wld/btl/weapon/power.h"
#include "wld/fld/item/data.h"
#include "wld/res/res.h"

namespace wld {
namespace btl {
struct StageObjectFixData;
namespace data {

// The fixed data of a unit kind.
struct UNITDATA {
    // The kind's name ("ENEMY_KURIBOO_BASIC_PARAM"); the table has the kind under it and under
    // m_ScriptName (SetupTables).
    const char* m_Name;
    s32 m_KindId;  // 0x08: KIND_ID_*
    u8 pad_c[0x10 - 0xc];
    // The name the unit's event contexts are called by ("<name>_<unit index>_<event>").
    const char* m_ScriptName;
    const char* m_UnitName;  // 0x18: the unit's message name suffix ("kuriboo")
    // The HP its tattle shows (fld::data::GetMessageValue).
    s32 m_MaxHp;  // 0x20
    s32 m_MaxFp;  // 0x24
    // At this HP or less the unit is in danger (btl::BattlePreCheckDamage's Pinch de Lucky).
    s32 m_DangerHp;  // 0x28
    // At this HP or less the unit has STATUSFLAG_DANGER (BTLUNIT::checkPinchStatus; m_DangerHp
    // gives STATUSFLAG_PINCH).
    s32 m_PinchHp;  // 0x2c
    // The kind's level (AudienceWork::requestTurnEvents weighs the enemies' levels with it).
    s32 m_Level;  // 0x30
    s32 m_FirstStrikeLevel;  // 0x34
    // The star points the unit gives at Mario's level (btl::unit::GetExp).
    s32 m_Exp;
    // The coins a defeated unit drops: m_CoinBase, plus one per roll of m_CoinRolls that
    // falls below m_CoinRate (out of 100).
    u32 m_CoinRolls;
    s32 m_CoinRate;
    s32 m_CoinBase;
    // The chance of escaping from a battle with the unit, in percent (100: always; btl::_get_escape_rate).
    s32 m_EscapeRate;  // 0x48
    s32 m_RenzokuCount;
    s32 m_Width;              // 0x50
    s32 m_Height;             // 0x54
    s32 m_StatusIconOffsetX;  // 0x58
    s32 m_StatusIconOffsetY;  // 0x5c
    math::Vec3 m_RotateOffsetCenter;  // 0x60
    s32 m_HpGaugeOffsetX;             // 0x70
    s32 m_HpGaugeOffsetY;             // 0x74
    u8 pad_78[0x80 - 0x78];
    // Where a battle message's tail points, added to the unit's own m_TogeOffset (msg::pm2::PrintCore).
    math::Vec3 m_TogeOffset;  // 0x80
    math::Vec3 m_PositionItemBaseOffset;  // 0x90
    // Where the burn flames sit on the body, scaled by the unit's status size
    // (BattleStatusEffectMain).
    math::Vec3 m_FireEffectOffset;  // 0xa0
    math::Vec3 m_StatusEffectOffset;  // 0xb0
    f32 m_KageNukeOffsetX;
    f32 m_KageNukeOffsetY;
    u8 pad_c8[0xd0 - 0xc8];
    math::Vec3 m_BintaHitOffset;  // 0xd0
    math::Vec3 m_KissHitOffset;   // 0xe0
    math::Vec3 m_CutBaseOffset;   // 0xf0
    f32 m_CutWidth;               // 0x100
    f32 m_CutHeight;              // 0x104
    // The unit's move priority each turn: this, plus or minus half the variance at random
    // (CommandWork::startTurn; GameCube TTYD's turn_order and turn_order_variance).
    s32 m_TurnOrder;          // 0x108
    s32 m_TurnOrderVariance;  // 0x10c
    s32 m_SwallowParam;       // 0x110
    s32 m_SwallowAttribute;   // 0x114
    // Blow-away chance rate in BattleCheckDamage (`Rand100() < m_BlowRate`).
    s32 m_BlowRate;           // 0x118
    s32 m_ItemStealSuccessGaugeWidth;
    math::Vec3 m_StarPointDispOffset;
    const char* m_JumpSound;      // 0x130
    const char* m_LandSound;      // 0x138
    const char* m_DamageSound;    // 0x140
    const char* m_NoDamageSound;  // 0x148
    // Sound played when this unit superguards an attack (BattleCheckDamage).
    const char* m_SuperGuardSound;  // 0x150
    const char* m_DeadSound;        // 0x158
    const char* m_TogeSound;        // 0x160
    const char* m_TalkSound;        // 0x168
    u8 pad_170[0x1f0 - 0x170];
    const char* m_ScriptDir;        // 0x1f0
    const char* m_ScriptFile;       // 0x1f8
};
static_assert(sizeof(UNITDATA) == 0x200, "UNITDATA layout");

// The fixed data of one part of a unit kind; a kind's parts are consecutive entries.
struct UNITPARTSFIXDATA {
    s32 m_Id;
    // The part's name and its model's (the GameCube release's BattleUnitKindPart partName and
    // modelName).
    const char* m_Name;       // 0x08
    const char* m_ModelName;  // 0x10
    // The part's offsets (btl::unit::SetPosOffsetFromPartsData, SetHitOffsetFromPartsData).
    math::Vec3 m_PosOffset;
    math::Vec3 m_HitOffset;
    math::Vec3 m_HitCursorOffset;
    s32 m_JumpOffset;
    s32 m_HammerOffset;
    s32 m_Width;       // 0x58
    s32 m_Height;      // 0x5c
    s32 m_BaseAlpha;   // 0x60
    // The names of the part's entries in g_DefenceTable, g_DefenceAttrTable and g_PoseTable.
    const char* m_Defence;
    const char* m_DefenceAttr;
    // PARTSATTR_* and PARTSATTRCOUNTER_*, copied to the part.
    u32 m_Attribute;         // 0x78
    u32 m_CounterAttribute;  // 0x7c
    const char* m_PoseTable;
};
static_assert(sizeof(UNITPARTSFIXDATA) == 0x90, "UNITPARTSFIXDATA layout");

// One entry of a part's pose table (UNITPARTS::m_PoseTable).
struct BATTLEPOSE {
    s32 m_Type;  // POSETYPE_*, or a STATUS_* for the status poses
    const char* m_Pose;
};

// A weapon (the attack data the btl::weapon natives name by string). Only its name is mapped.
struct WEAPON {
    const char* m_Name;
    const char* m_MsgName;     // 0x8: the message of its name (the party menu's moves)
    // The icon the command menu shows for it (CommandWeapon::m_Icon).
    const char* m_Icon;        // 0x10
    // The item the weapon belongs to, or null (btl::command GetWeaponItemId).
    const char* m_ItemId;      // 0x18
    const char* m_MsgExplain;  // 0x20: the message the party menu explains it with
    // The chance in a hundred that the weapon hits (btl::BattlePreCheckDamage).
    s32 m_Accuracy;  // 0x28
    // The number an item's message shows for the item's weapon (fld::data::GetMessageValue
    // kind 6; meaning not traced).
    s32 m_ItemValue;  // 0x2c
    // The star power the weapon takes, in whole units (the pouch's ap counts hundredths;
    // CommandWork::checkWeaponTargetNum).
    s32 m_SpCost;  // 0x30
    // What a successful action command of the weapon puts in the audience's AP report
    // (BattleActionCommandDeclareACResult): its rate and a second value, each scaled by the
    // result, and two values copied (meanings provisional).
    f32 m_AcSuccessRate;  // 0x34
    // What a stylish move of the weapon puts in the audience's AP report (the natives
    // DeclareAcrobatSuccess*): its rate, a second value and a count (meanings provisional).
    f32 m_AcrobatRate;   // 0x38
    f32 m_AcSuccessBonus;  // 0x3c
    f32 m_AcrobatBonus;  // 0x40
    s32 m_AcSuccessWork;  // 0x44
    s32 m_BingoRate;      // 0x48: the chance in a hundred that the break slot turns
    s32 m_AcrobatCount;  // 0x4c
    // The name of the function that works out the damage ("weaponGetPowerDefault" and the like).
    const char* m_DamageFunction;
    // The weapon's raw powers (btl::weapon::GetWeaponRawPower): the damage function's
    // parameters, such as the power by action command level.
    s64 m_RawPower[8];
    // The name of the function that works out the FP damage, or null (BattleCheckDamage).
    const char* m_FPDamageFunction;  // 0x98
    // The FP the weapon takes (weaponGetFPPowerDefault).
    s64 m_FPRawPower;
    u8 pad_a8[0xc0 - 0xa8];
    // WEAPON_TARGET_FLAG_*
    u32 m_TargetFlags;
    // WEAPON_ATTACK_FLAG_*
    u32 m_AttackFlags;
    // The weapon's element (btl::BattleCheckCounter: 1, 3 and 4 meet the electric counter).
    u32 m_Element;  // 0xc8
    // The weapon's damage pattern (BattleCheckDamage, BattleDamageDirect).
    s32 m_DamagePattern;  // 0xcc
    // Nonzero when the target can counter (superguard) it (BattleActionCommandCheckDefence).
    s32 m_CounterAllowed;  // 0xd0
    // What the weapon ignores or does (btl::BattlePreCheckDamage: 4 marks the attacker, 8
    // cannot miss, 0x40000 passes an untouchable part) and the counters it is safe from
    // (btl::BattleCheckCounter, by the part's PARTSATTRCOUNTER_* bit).
    u32 m_SpecialFlags;        // 0xd4
    u32 m_CounterResistFlags;  // 0xd8
    // How ChoiceSamplingEnemy picks the weapon's target (btl::weapon::ChoiceSamplingEnemy).
    u32 m_ChoiceFlags;  // 0xdc
    // The action command level (btl::weapon::GetWeaponActionLv).
    s32 m_ActionLv;
    u8 pad_e4[0xe8 - 0xe4];
    // The messages of the party menu's move picture window: its action command, its note.
    const char* m_MsgAc;    // 0xe8
    const char* m_MsgNote;  // 0xf0
    // The script function of the weapon's attack ("NULL" for none; the command menu runs it).
    const char* m_AttackEvent;  // 0xf8
    // The weights StageWork::aftereffect picks what the attack knocks over on the stage by
    // (GameCube TTYD's stageEffectRates; not all mapped yet).
    s32 m_StageEffectRates[8];  // 0x100
    // The weights of the back walls' falls once every A1 wall is down (P, E, both, none), of the
    // fog (types 0 to 2, none), of the nozzles' turn (left, right, both, none) and of their work
    // (left, right, the third kind, none), and the percent chances of the falling frame and of
    // the falling objects (StageWork::aftereffect).
    s32 m_StageBackEffectRates[4];  // 0x120
    s32 m_FogRates[4];              // 0x130
    s32 m_NozzleTurnRates[4];       // 0x140
    s32 m_NozzleWorkRates[4];       // 0x150
    s32 m_FallFrameRate;            // 0x160
    s32 m_ObjectFallRate;           // 0x164
    u8 pad_168[0x16c - 0x168];
    // The status effects the weapon adds (the btl::weapon UpdateWeaponAddStatus* natives), as
    // GameCube TTYD's _check_weapon_type_attack reads them: a chance, the turns and, for the
    // changes, the strength.
    s32 m_SleepRate;   // 0x16c
    s32 m_SleepTurn;
    s32 m_StopRate;    // 0x174
    s32 m_StopTurn;
    s32 m_GuruguruRate;  // 0x17c
    s32 m_GuruguruTurn;
    s32 m_PoisonRate;  // 0x184
    // The poison lasts a random number of turns from m_PoisonTurnMin to m_PoisonTurn.
    s32 m_PoisonTurnMin;  // 0x188
    s32 m_PoisonTurn;  // 0x18c
    s32 m_PoisonStrength;  // 0x190
    s32 m_KonranRate;  // 0x194
    s32 m_KonranTurn;
    s32 m_BiribiriRate;  // 0x19c
    s32 m_BiribiriTurn;
    s32 m_YokeyokeRate;  // 0x1a4
    s32 m_YokeyokeTurn;
    s32 m_FireRate;  // 0x1ac
    s32 m_FireTurn;
    s32 m_FreezeRate;  // 0x1b4
    s32 m_FreezeTurn;
    s32 m_SizeChangeRate;  // 0x1bc
    s32 m_SizeChangeTurn;
    s32 m_SizeChangeStrength;
    s32 m_AttackChangeRate;  // 0x1c8
    s32 m_AttackChangeTurn;
    s32 m_AttackChangeStrength;
    s32 m_DefenceChangeRate;  // 0x1d4
    s32 m_DefenceChangeTurn;
    s32 m_DefenceChangeStrength;
    s32 m_AllergyRate;  // 0x1e0
    s32 m_AllergyTurn;
    s32 m_KillRate;  // 0x1e8
    // The charge's turns (any non-zero value always charges).
    s32 m_ChargeTurn;  // 0x1ec
    s32 m_QuickRate;  // 0x1f0
    s32 m_QuickTurn;
    s32 m_SlowRate;  // 0x1f8
    s32 m_SlowTurn;
    s32 m_BikkuriRate;  // 0x200
    s32 m_BlowRate;
    // The counter's turns (any non-zero value always counters).
    s32 m_CounterTurn;  // 0x208
    s32 m_BombCounterTurn;
    s32 m_TransRate;  // 0x210
    s32 m_TransTurn;
    // The regenerations: turns (a positive value always regenerates) and the points a turn.
    s32 m_RegenerationHpTurn;  // 0x218
    s32 m_RegenerationHpStrength;
    s32 m_RegenerationFpTurn;  // 0x220
    s32 m_RegenerationFpStrength;
    // Charm / status cure rates checked by BattleCheckDamage and BattleSetStatusDamageFromWeapon.
    s32 m_MajinaiPowerUpRate;    // 0x228
    s32 m_MajinaiDefenseUpRate;  // 0x22c
    s32 m_CureSleepRate;         // 0x230
    s32 m_CureStopRate;          // 0x234
    s32 m_CureGuruguruRate;      // 0x238
    s32 m_CurePoisonRate;        // 0x23c
    s32 m_CureKonranRate;        // 0x240
    s32 m_CureFireRate;          // 0x244
    s32 m_CureFreezeRate;        // 0x248
    s32 m_CureBigRate;           // 0x24c
    s32 m_CureSmallRate;         // 0x250
    s32 m_CureTuyotuyoRate;      // 0x254
    s32 m_CureYowayowaRate;      // 0x258
    s32 m_CureHardRate;          // 0x25c
    s32 m_CureSoftRate;          // 0x260
    s32 m_CureAllergyRate;       // 0x264
    s32 m_CureSlowRate;          // 0x268
    s32 m_CureBiribiriRate;      // 0x26c
    // Chance to wake a sleeping target when taking damage.
    s32 m_WakeupRate;  // 0x270
    u8 pad_274[0x278 - 0x274];
    // The sub script an item's weapon borrows its attack event from (unit::LoadSubScript's
    // directory and name; null for none).
    const char* m_SubScript;      // 0x278
    const char* m_SubScriptFunc;  // 0x280
};
static_assert(offsetof(WEAPON, m_Element) == 0xc8, "WEAPON layout");
static_assert(offsetof(WEAPON, m_FallFrameRate) == 0x160, "WEAPON layout");
static_assert(offsetof(WEAPON, m_AllergyRate) == 0x1e0, "WEAPON layout");
static_assert(offsetof(WEAPON, m_CurePoisonRate) == 0x23c, "WEAPON layout");
static_assert(offsetof(WEAPON, m_SubScriptFunc) == 0x280, "WEAPON layout");

// WEAPON::m_TargetFlags: the weapon hits one target (CheckWeaponPluralTarget tests the bit clear).
const u32 WEAPON_TARGET_FLAG_SINGLE = 0x1000000;
// WEAPON::m_AttackFlags: the weapon is a jump attack, a hammer attack.
const u32 WEAPON_ATTACK_FLAG_JUMP = 0x1000;
const u32 WEAPON_ATTACK_FLAG_HAMMER = 0x2000;

// The function a damage function name stands for, or null (0x71004e3850).
weapon::DamageFunction GetDamageFunction(const char* name);

// A unit's resistances.
// The number of values of a REGISTSTATUS.
const s32 REGIST_NUM = 22;
struct REGISTSTATUS {
    union {
        // The resistance to each status, out of 100 (wld::btl::GetRegistStatus maps the status).
        s32 m_Values[REGIST_NUM];
        struct {
            u8 pad_0[0x40];
            s32 m_Blow;
        };
    };
};
static_assert(sizeof(REGISTSTATUS) == 0x58, "REGISTSTATUS layout");

// The tables, by name: the weapons (0x7102573c00), the defences and the defence attributes of
// the parts (five values each, by DEFENCE_*; 0x7102573cc0, 0x7102573ce0), the pose tables
// (0x7102573d20) and the parts' fixed data (0x7102573d60). The file that defines them is not
// decompiled; the natives reach them with adrp/add.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<WEAPON> g_WeaponTable;
// The units' resistances (0x7102573ca0).
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<REGISTSTATUS> g_RegistTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<s32> g_DefenceTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<s32> g_DefenceAttrTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<BATTLEPOSE> g_PoseTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<UNITPARTSFIXDATA> g_UnitPartsFixDataTable;

// Tables whose entries no decompiled code reads yet (class names from RTTI).
struct UNITFIXDATA;
struct BtlUnitItemList {
    const char* itemName;
    s32 weight;      // 0x8: for the item a unit holds (Npc::setBattleGroup)
    s32 dropWeight;  // 0xc: for the item a battle drops (btl::DecideBattleRewards)
};
static_assert(sizeof(BtlUnitItemList) == 0x10, "BtlUnitItemList layout");
static_assert(offsetof(BtlUnitItemList, dropWeight) == 0xc, "BtlUnitItemList layout");
// An action command's parameters (by weapon; btl::weapon GetACParam and the like).
struct WeaponAC {
    const char* m_Name;
    // Eight parameters for each level.
    s32 m_Params[7][8];
    s32 m_GaugeParams[4];
    u8 pad_f8[0x108 - 0xf8];
};
static_assert(sizeof(WeaponAC) == 0x108, "WeaponAC layout (LoadData walks the AC tables with a 0x108 stride)");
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
// Adds the unit tables main defines itself (0x71004702e0).
void AddMainUnitData();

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

// One enemy of the tattle data (wld::btl::data::s_Data, s_DataNum of the module at
// g_EnemyDataRes; 0x50 bytes). Only what fld::data::GetMessageValue reads is mapped.
struct EnemyData {
    u8 pad_0[0x4];
    s32 m_Attack;        // 0x4
    s32 m_Defence;       // 0x8
    u8 pad_c[0x10 - 0xc];
    const char* m_Unit;  // 0x10: the unit's name ("ENEMY_<unit>_BASIC_PARAM")
    u8 pad_18[0x20 - 0x18];
    const char* m_Id;    // 0x20
    u8 pad_28[0x50 - 0x28];
};
static_assert(sizeof(EnemyData) == 0x50, "EnemyData layout");

// The handle of data_Nozzle, the stage's attack data by stage set (0x7102573ae8; StageWork::init).
extern __attribute__((visibility("hidden"))) res::ResHandle g_NozzleDataRes;

// The handle of the module that holds the enemies' data (0x7102573a88).
extern __attribute__((visibility("hidden"))) res::ResHandle g_EnemyDataRes;

// The enemy `id`, or with a non-empty `name` the enemy of unit `name` (0x71003e1db0).
const EnemyData* FindParamData(const char* id, const char* name);

// The handle of the module that holds the audience kinds' data (0x7102573aa8).
extern __attribute__((visibility("hidden"))) res::ResHandle g_AudienceDataRes;

// One named table of the battle's drop data (wld::btl::data::s_Data of the module at
// g_DropDataRes; a null name ends it).
struct NamedTable {
    const char* m_Name;
    const void* m_Data;
};

// The handle of the module that holds the coin drop tables (0x71025739e8; FIXME: the name is
// ours).
extern __attribute__((visibility("hidden"))) res::ResHandle g_DropDataRes;

// The battle unit data modules that SetupTables reads, loaded with the battle (0x71004db670):
// data_BattleUnit_enemy, _mapobj, _mario, _npc and _party (0x7102573848-0x71025738c8, 0x20
// apart), data_BattleUnitParts (0x71025738e8) and data_BattlePoseTable (0x7102573908).
extern __attribute__((visibility("hidden"))) res::ResHandle g_UnitEnemyDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_UnitMapObjDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_UnitMarioDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_UnitNpcDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_UnitPartyDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_UnitPartsDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_PoseTableDataRes;
// The weapon modules (data_battle_weapon_enemy, _mario, _party, _item and _other;
// 0x7102573928-0x71025739a8, 0x20 apart) and data_ItemList, data_HeartParam and data_FallObj
// (0x71025739c8-0x7102573a08), loaded by LoadData.
extern __attribute__((visibility("hidden"))) res::ResHandle g_WeaponEnemyDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_WeaponMarioDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_WeaponPartyDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_WeaponItemDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_WeaponOtherDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_ItemListDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_HeartParamDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_FallObjDataRes;

// Loads the battle data modules into category 3, fills the tables from them (SetupTables) and
// loads the battle's common scripts (0x71004db670).
void LoadData();

// Empties the unit, parts, pose, resistance, defence, data table and entry unit tables and fills
// them again: the unit kinds' fixed data, then the loaded modules' entries, then the unit's own
// defences and resistances (0x71004dce10).
void SetupTables();

// The battle placements of the current area ("contents:/data/battle/dispos/<area>") and the
// common ones ("dispos/bti"), 0x7102573808 and 0x7102573828, and the area LoadDispos last loaded
// (0x7102573be8).
extern __attribute__((visibility("hidden"))) res::ResHandle g_DisposRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_DisposCommonRes;
extern __attribute__((visibility("hidden"))) std::string g_DisposArea;

// Loads the battle placements (dispos) of `area` and the common ones into resource category 5
// when the pouch's battle entry flag is set, keeping the area (0x71004e3480), and those a
// battle setup table's area uses (0x71004e3180).
void LoadDispos(const char* area);
void LoadDisposForSetupTable(const char* table);
// The same without the flag, for the field's battle setup (0x71004e2310, category 5) and the
// map preload (0x71004e2480, category 10); nothing is loaded for a null area.
void LoadMapDispos(const char* area);
void PreloadDispos(const char* area);

// One battle stage (wld::btl::data::btlstage_tbl of the dispos modules, ended by a null name;
// 0xc0 bytes; FIXME: the same layout as BgSetAttackData). Only the name and the objects are mapped.
struct BattleStageData {
    const char* m_Name;
    u8 pad_8[0x28 - 0x8];
    // The stage's objects (StageWork::init finds the stage's props among them by name).
    u32 m_ObjectNum;                 // 0x28
    StageObjectFixData* m_Objects;   // 0x30
    u8 pad_38[0xc0 - 0x38];
};
static_assert(sizeof(BattleStageData) == 0xc0, "BattleStageData layout");

// The stage called `name`, from the area's placements and then the common ones, or null
// (0x71004e3620).
BattleStageData* GetBattleStageData(const char* name);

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
