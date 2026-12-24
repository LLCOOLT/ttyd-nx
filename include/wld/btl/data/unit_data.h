#pragma once

// The battle's fixed data tables (wld::btl::data, RTTI names from snd::fnd::StringFind
// instances): the unit kinds and their parts, the weapons, the items and the tables that find them by name.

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

/** The fixed data of a unit kind. */
struct UNITDATA {
    // The kind's name ("ENEMY_KURIBOO_BASIC_PARAM"); the table has the kind under it and under
    // m_ScriptName (SetupTables).
    const char* m_Name;
    s32 m_KindId;  // 0x08: UNITKIND_*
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

/** The fixed data of one part of a unit kind; a kind's parts are consecutive entries. */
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

/** One entry of a part's pose table (UNITPARTS::m_PoseTable). */
struct BATTLEPOSE {
    s32 m_Type;  // POSETYPE_*, or a STATUS_* for the status poses
    const char* m_Pose;
};

/** A weapon (the attack data the btl::weapon natives name by string). */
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
    // The number an item's message shows for the item's weapon (fld::data::GetMessageValue kind 6), and what
    // the command list shows as its cost.
    s32 m_ItemValue;  // 0x2c
    // The star power the weapon takes, in whole units (the pouch's ap counts hundredths;
    // CommandWork::checkWeaponTargetNum).
    s32 m_SpCost;  // 0x30
    // What a successful action command of the weapon puts in the audience's AP report
    // (BattleActionCommandDeclareACResult): its rate and a second value, each scaled by the result, and two
    // values copied.
    f32 m_AcSuccessRate;  // 0x34
    // What a stylish move of the weapon puts in the audience's AP report (the natives
    // DeclareAcrobatSuccess*): its rate, a second value and a count. Names invented.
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
    u32 m_Element;        // 0xc8: WEAPON_ELEMENT_*
    s32 m_DamagePattern;  // 0xcc: weapon::ATTACKPATTERN_* (BattleCheckDamage, BattleDamageDirect)
    // WEAPON_SUPERGUARD_*; 0 when the target cannot Superguard it (BattleActionCommandCheckDefence).
    s32 m_CounterAllowed;  // 0xd0
    u32 m_SpecialFlags;        // 0xd4: WEAPON_SPECIAL_FLAG_*
    u32 m_CounterResistFlags;  // 0xd8: WEAPON_COUNTER_RESIST_*
    // How ChoiceSamplingEnemy picks the weapon's target (btl::weapon::ChoiceSamplingEnemy).
    u32 m_ChoiceFlags;  // 0xdc: WEAPON_CHOICE_FLAG_*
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

// WEAPON::m_TargetFlags: the units and parts the weapon can hit (btl::SamplingEnemy). SIDE_OWN and SIDE_OTHER
// are swapped for a confused unit.
const u32 WEAPON_TARGET_FLAG_NO_MARIO = 1 << 0;        // not Mario or his UNITKIND_MARIO_ETC units
const u32 WEAPON_TARGET_FLAG_NO_PARTY = 1 << 1;
const u32 WEAPON_TARGET_FLAG_NO_ENEMY = 1 << 4;
const u32 WEAPON_TARGET_FLAG_NO_MAPOBJ = 1 << 5;
const u32 WEAPON_TARGET_FLAG_NO_NPC = 1 << 6;
const u32 WEAPON_TARGET_FLAG_SIDE_OWN = 1 << 8;        // only the attacker's own side
const u32 WEAPON_TARGET_FLAG_SIDE_OTHER = 1 << 9;      // only the other side
const u32 WEAPON_TARGET_FLAG_SIDE_MASK = WEAPON_TARGET_FLAG_SIDE_OWN | WEAPON_TARGET_FLAG_SIDE_OTHER;
const u32 WEAPON_TARGET_FLAG_NO_SELF = 1 << 12;
const u32 WEAPON_TARGET_FLAG_NO_SAME_KIND = 1 << 13;   // no other unit of the attacker's kind
const u32 WEAPON_TARGET_FLAG_ONLY_SELF = 1 << 14;
const u32 WEAPON_TARGET_FLAG_ONLY_MARIO = 1 << 16;
const u32 WEAPON_TARGET_FLAG_ONLY_MAPOBJ = 1 << 17;
const u32 WEAPON_TARGET_FLAG_ONLY_BODY = 1 << 20;      // one body part of each unit
const u32 WEAPON_TARGET_FLAG_ONLY_BODIES = 1 << 21;    // only body parts
const u32 WEAPON_TARGET_FLAG_SOUND_SOURCE = 1 << 22;   // PARTSATTR_SOUND_SOURCE parts count as body parts too
const u32 WEAPON_TARGET_FLAG_SINGLE = 1 << 24;         // one target
const u32 WEAPON_TARGET_FLAG_MULTIPLE = 1 << 25;       // all targets at once
const u32 WEAPON_TARGET_FLAG_COUNT_MASK = WEAPON_TARGET_FLAG_SINGLE | WEAPON_TARGET_FLAG_MULTIPLE;
const u32 WEAPON_TARGET_FLAG_NONE = 1u << 31;          // no target at all

// WEAPON::m_AttackFlags: what a target must be like for the weapon to reach it (btl::SamplingEnemy), and
// where the cursor starts.
const u32 WEAPON_ATTACK_FLAG_TATTLE = 1 << 0;          // only parts that can be tattled
const u32 WEAPON_ATTACK_FLAG_NO_FLY_2 = 1 << 1;        // no flying units; the same test as NO_FLY
const u32 WEAPON_ATTACK_FLAG_NO_CEIL = 1 << 2;         // no units on the ceiling
const u32 WEAPON_ATTACK_FLAG_NO_FLY = 1 << 3;          // no flying units
const u32 WEAPON_ATTACK_FLAG_NO_GROUND = 1 << 4;       // only flying units, units on the ceiling and high parts
const u32 WEAPON_ATTACK_FLAG_JUMP = 1 << 12;           // a jump attack
const u32 WEAPON_ATTACK_FLAG_HAMMER = 1 << 13;         // a hammer attack
const u32 WEAPON_ATTACK_FLAG_NO_HIGH = 1 << 14;        // no parts with PARTSATTR_HighPosition
const u32 WEAPON_ATTACK_FLAG_ONLY_HIGH = 1 << 15;      // only parts with PARTSATTR_HighPosition
const u32 WEAPON_ATTACK_FLAG_HAMMER_SELF = 1 << 20;    // a hammer attack that may target the attacker
const u32 WEAPON_ATTACK_FLAG_ONLY_FRONT = 1 << 24;     // only the nearest part of each side, no corpses
const u32 WEAPON_ATTACK_FLAG_NO_KOURA_GUARD = 1 << 25; // no units under the shell shield
const u32 WEAPON_ATTACK_FLAG_ONLY_SHADOW = 1 << 26;    // no parts with PARTSATTR_ShadowOff
// The cursor starts on the last target of the attacker's own side, or on the first of the other.
const u32 WEAPON_ATTACK_FLAG_SELECT_OWN_LAST = 1 << 28;
const u32 WEAPON_ATTACK_FLAG_SELECT_OTHER_FIRST = 1 << 29;
const u32 WEAPON_ATTACK_FLAG_SELECT_SIDE_MASK = WEAPON_ATTACK_FLAG_SELECT_OWN_LAST |
                                                WEAPON_ATTACK_FLAG_SELECT_OTHER_FIRST;

// WEAPON::m_Element.
const u32 WEAPON_ELEMENT_NONE = 0;
const u32 WEAPON_ELEMENT_FIRE = 1;
const u32 WEAPON_ELEMENT_COLD = 2;
const u32 WEAPON_ELEMENT_EXPLOSION = 3;
const u32 WEAPON_ELEMENT_THUNDER = 4;
// No element: which of the hit sounds the attack makes (names invented).
const u32 WEAPON_ELEMENT_HAMMER = 5;
const u32 WEAPON_ELEMENT_JUMP = 6;
const u32 WEAPON_ELEMENT_PARTY = 7;

// WEAPON::m_CounterAllowed: what a Superguard against the attack does (names invented). With 0 there is none.
const s32 WEAPON_SUPERGUARD_DAMAGE = 1;     // ends the attack and takes 1 HP from the attacker
const s32 WEAPON_SUPERGUARD_BLOCK = 2;      // blocks this hit only
const s32 WEAPON_SUPERGUARD_BLOCK_ALL = 3;  // ends the attack
const s32 WEAPON_SUPERGUARD_EVENT = 4;      // ends it and runs the attacker's m_CounteredEvent, else as 1

// WEAPON::m_SpecialFlags. The bits are those of the GameCube release's BattleWeapon.special.
const u32 WEAPON_SPECIAL_FLAG_BADGE_POWER = 1 << 0;         // the attacker's badges change the power
const u32 WEAPON_SPECIAL_FLAG_STATUS_POWER = 1 << 1;        // its statuses and Merlee's charm change the power
const u32 WEAPON_SPECIAL_FLAG_CHARGEABLE = 1 << 2;          // uses up a charge
const u32 WEAPON_SPECIAL_FLAG_CANNOT_MISS = 1 << 3;
const u32 WEAPON_SPECIAL_FLAG_DIMINISH_BY_HIT = 1 << 4;     // less power for each hit the target took in it
const u32 WEAPON_SPECIAL_FLAG_DIMINISH_BY_TARGET = 1 << 5;  // less power for each hit the attacker made in it
const u32 WEAPON_SPECIAL_FLAG_PIERCE_DEFENCE = 1 << 6;
const u32 WEAPON_SPECIAL_FLAG_CRUSH_ICE = 1 << 7;           // meant to break frozen targets
const u32 WEAPON_SPECIAL_FLAG_IGNORE_RESIST = 1 << 8;      // resistance does not lower a status's chance
const u32 WEAPON_SPECIAL_FLAG_IGNITABLE = 1 << 10;          // a fire attack while the attacker burns
const u32 WEAPON_SPECIAL_FLAG_PIKKYORO = 1 << 11;           // plays the sounds of the Attack FX badges
const u32 WEAPON_SPECIAL_FLAG_TURN = 1 << 12;               // turns over parts with PARTSATTR_Turn
const u32 WEAPON_SPECIAL_FLAG_TURN_ROCK = 1 << 13;          // turns over parts with PARTSATTR_Rock
const u32 WEAPON_SPECIAL_FLAG_LOSE_FEATHER = 1 << 14;       // takes the wings of parts with PARTSATTR_Feather
const u32 WEAPON_SPECIAL_FLAG_MISS_HIDDEN = 1 << 15;        // misses a hidden unit although it cannot miss
const u32 WEAPON_SPECIAL_FLAG_CONFUSE = 1 << 16;            // a confused unit may pick it
const u32 WEAPON_SPECIAL_FLAG_UNGUARDABLE = 1 << 17;
const u32 WEAPON_SPECIAL_FLAG_HIT_MIRAGE = 1 << 18;         // hits parts with PARTSATTR_MirageBody
const u32 WEAPON_SPECIAL_FLAG_VIBRATE = 1 << 19;            // its hits make the controller vibrate

// WEAPON::m_CounterResistFlags: the counters the weapon is safe from (btl::BattleCheckCounter).
const u32 WEAPON_COUNTER_RESIST_THUNDER = 1 << 0;
const u32 WEAPON_COUNTER_RESIST_THORN_HEAD = 1 << 1;
const u32 WEAPON_COUNTER_RESIST_THORN_FRONT = 1 << 2;
const u32 WEAPON_COUNTER_RESIST_THORN_SIDE = 1 << 3;
const u32 WEAPON_COUNTER_RESIST_FIRE = 1 << 4;
const u32 WEAPON_COUNTER_RESIST_ICE = 1 << 5;
const u32 WEAPON_COUNTER_RESIST_POISON = 1 << 6;
const u32 WEAPON_COUNTER_RESIST_MINE = 1 << 7;
const u32 WEAPON_COUNTER_RESIST_BOMB = 1 << 8;
const u32 WEAPON_COUNTER_RESIST_COUNTER = 1 << 9;        // STATUS_COUNTER and the badge that pays damage back
const u32 WEAPON_COUNTER_RESIST_BOMB_COUNTER = 1 << 10;  // STATUS_BOMB_COUNTER

// WEAPON::m_ChoiceFlags: which targets an enemy prefers (btl::ChoiceSamplingEnemy).
const u32 WEAPON_CHOICE_FLAG_MARIO = 1 << 0;
const u32 WEAPON_CHOICE_FLAG_PARTY = 1 << 1;
const u32 WEAPON_CHOICE_FLAG_FRONT = 1 << 2;          // those early in the order, the nearest
const u32 WEAPON_CHOICE_FLAG_BACK = 1 << 3;           // those late in the order
const u32 WEAPON_CHOICE_FLAG_SIDE_OWN = 1 << 4;
const u32 WEAPON_CHOICE_FLAG_SIDE_OTHER = 1 << 5;
const u32 WEAPON_CHOICE_FLAG_LOW_HP_RATE = 1 << 8;    // a small part of the most HP left
const u32 WEAPON_CHOICE_FLAG_HIGH_HP_RATE = 1 << 9;
const u32 WEAPON_CHOICE_FLAG_LOW_HP = 1 << 10;
const u32 WEAPON_CHOICE_FLAG_HIGH_HP = 1 << 11;
const u32 WEAPON_CHOICE_FLAG_PINCH = 1 << 12;
const u32 WEAPON_CHOICE_FLAG_RANDOM = 1u << 31;       // at random by weight, else the heaviest

/** The function a damage function name stands for, or null. */
weapon::DamageFunction GetDamageFunction(const char* name);

/** The places of the statuses in a REGISTSTATUS (GetRegistStatus). */
const s32 REGIST_SLEEP = 0;
const s32 REGIST_STAN = 1;
const s32 REGIST_GURUGURU = 2;
const s32 REGIST_POISON = 3;
const s32 REGIST_CONFUSION = 4;
const s32 REGIST_BIRIBIRI = 5;
const s32 REGIST_FIRE = 6;
const s32 REGIST_FREEZE = 7;
const s32 REGIST_BIG = 8;
const s32 REGIST_SMALL = 9;
const s32 REGIST_TUYOTUYO = 10;
const s32 REGIST_YOWAYOWA = 11;
const s32 REGIST_HARD = 12;
const s32 REGIST_SOFT = 13;
const s32 REGIST_ALLERGY = 14;
const s32 REGIST_TERROR = 15;
const s32 REGIST_BLOW = 16;
const s32 REGIST_QUICK = 17;
const s32 REGIST_SLOW = 18;
const s32 REGIST_DODGE = 19;
const s32 REGIST_TRANS = 20;
const s32 REGIST_DEAD = 21;
/** The number of values of a REGISTSTATUS. */
const s32 REGIST_NUM = 22;
/** A unit's resistances. */
struct REGISTSTATUS {
    union {
        // The resistance to each status, out of 100 by REGIST_*.
        s32 m_Values[REGIST_NUM];
        struct {
            u8 pad_0[0x40];
            s32 m_Blow;
        };
    };
};
static_assert(sizeof(REGISTSTATUS) == 0x58, "REGISTSTATUS layout");

// The tables, by name: the weapons, the defences and the defence attributes of the parts (five values each,
// by DEFENCE_*), the pose tables and the parts' fixed data.
// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its
// own file.
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<WEAPON> g_WeaponTable;
// The units' resistances.
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<REGISTSTATUS> g_RegistTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<s32> g_DefenceTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<s32> g_DefenceAttrTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<BATTLEPOSE> g_PoseTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<UNITPARTSFIXDATA> g_UnitPartsFixDataTable;

struct UNITFIXDATA;
/** One of the items a unit kind can hold or drop, with its odds. */
struct BtlUnitItemList {
    const char* itemName;
    s32 weight;      // for the item a unit holds (Npc::setBattleGroup)
    s32 dropWeight;  // for the item a battle drops (btl::DecideBattleRewards)
};
static_assert(sizeof(BtlUnitItemList) == 0x10, "BtlUnitItemList layout");
static_assert(offsetof(BtlUnitItemList, dropWeight) == 0xc, "BtlUnitItemList layout");
/** An action command's parameters (by weapon; btl::weapon GetACParam and the like). */
struct WeaponAC {
    const char* m_Name;
    // Eight parameters for each level.
    s32 m_Params[7][8];
    s32 m_GaugeParams[4];
    u8 pad_f8[0x108 - 0xf8];
};
static_assert(sizeof(WeaponAC) == 0x108, "WeaponAC layout (LoadData walks the AC tables with a 0x108 stride)");
struct ENTRYUNIT;

// The other tables: the unit kinds, their fixed data, the items, the units' item lists, the action commands'
// parameters and the entry units.
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<UNITDATA> g_UnitDataTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<UNITFIXDATA> g_UnitFixDataTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<fld::data::ItemData> g_ItemDataTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<BtlUnitItemList> g_UnitItemListTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<WeaponAC> g_WeaponACTable;
extern __attribute__((visibility("hidden"))) snd::fnd::StringFind<ENTRYUNIT> g_EntryUnitTable;

/**
 * Add an entry to a table unless one has the name already. The weapons and the action commands also store
 * `name` as the entry's name. The unit kinds are added under two names each.
 */
void AddWeapon(const char* name, WEAPON* weapon);
void AddWeaponAC(const char* name, WeaponAC* data);
void AddUnitPartsFixData(const char* name, UNITPARTSFIXDATA* data);
void AddDefence(const char* name, s32* data);
void AddDefenceAttr(const char* name, s32* data);
void AddRegistStatus(const char* name, REGISTSTATUS* data);
void AddUnitData(const char* name, UNITDATA* data);
void AddEntryUnit(const char* name, ENTRYUNIT* data);
/** Adds the unit tables that are part of the program, not of a data module. */
void AddMainUnitData();

/**
 * One of the battle's named parameters (wld::btl::data::s_Data, s_DataNum of the battle data
 * module): a named entry, then the entries without a name that belong to it.
 */
struct ParamData {
    const char* m_Name;
    f32 m_Value;
    u8 pad_c[0x10 - 0xc];
    const char* m_String;
};

// The handle of the module that holds the parameters.
extern __attribute__((visibility("hidden"))) res::ResHandle g_ParamDataRes;

/** The entry `index` places after the parameter called `name` (the named entry itself for 0), or null. */
ParamData* GetParamData(const char* name, s32 index);

/**
 * One enemy of the tattle data (wld::btl::data::s_Data, s_DataNum of the module at
 * g_EnemyDataRes; 0x50 bytes). Only what fld::data::GetMessageValue reads is mapped.
 */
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

// The handle of data_Nozzle, the stage's attack data by stage set (StageWork::init).
extern __attribute__((visibility("hidden"))) res::ResHandle g_NozzleDataRes;

// The handle of the module that holds the enemies' data.
extern __attribute__((visibility("hidden"))) res::ResHandle g_EnemyDataRes;

/** The enemy `id`, or with a non-empty `name` the enemy of unit `name`. */
const EnemyData* FindParamData(const char* id, const char* name);

// The handle of the module that holds the audience kinds' data.
extern __attribute__((visibility("hidden"))) res::ResHandle g_AudienceDataRes;

/**
 * One named table of the battle's drop data (wld::btl::data::s_Data of the module at
 * g_DropDataRes; a null name ends it).
 */
struct NamedTable {
    const char* m_Name;
    const void* m_Data;
};

// The handle of the module that holds the coin drop tables. Name invented.
extern __attribute__((visibility("hidden"))) res::ResHandle g_DropDataRes;

// The battle unit data modules that SetupTables reads, loaded with the battle: data_BattleUnit_enemy,
// _mapobj, _mario, _npc and _party (0x20 apart), data_BattleUnitParts and data_BattlePoseTable.
extern __attribute__((visibility("hidden"))) res::ResHandle g_UnitEnemyDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_UnitMapObjDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_UnitMarioDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_UnitNpcDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_UnitPartyDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_UnitPartsDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_PoseTableDataRes;
// The weapon modules (data_battle_weapon_enemy, _mario, _party, _item and _other, 0x20 apart) and
// data_ItemList, data_HeartParam and data_FallObj, loaded by LoadData.
extern __attribute__((visibility("hidden"))) res::ResHandle g_WeaponEnemyDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_WeaponMarioDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_WeaponPartyDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_WeaponItemDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_WeaponOtherDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_ItemListDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_HeartParamDataRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_FallObjDataRes;

/**
 * Loads the battle data modules into category 3, fills the tables from them (SetupTables) and loads the
 * battle's common scripts.
 */
void LoadData();

/**
 * Empties the unit, parts, pose, resistance, defence, data table and entry unit tables and fills them again:
 * the unit kinds' fixed data, then the loaded modules' entries, then the defences and resistances data.cpp
 * holds.
 */
void SetupTables();

// The battle placements of the current area ("contents:/data/battle/dispos/<area>"), the common ones
// ("dispos/bti") and the area LoadDispos last loaded.
extern __attribute__((visibility("hidden"))) res::ResHandle g_DisposRes;
extern __attribute__((visibility("hidden"))) res::ResHandle g_DisposCommonRes;
extern __attribute__((visibility("hidden"))) std::string g_DisposArea;

/**
 * Loads the battle placements (dispos) of `area` and the common ones into resource category 5 when the
 * pouch's battle entry flag is set, keeping the area, and those a battle setup table's area uses.
 */
void LoadDispos(const char* area);
void LoadDisposForSetupTable(const char* table);
/**
 * Loads the battle placements of `area` and the common ones whatever the flag, for the field's battle setup
 * (category 5) and the map preload (category 10); nothing for a null area.
 */
void LoadMapDispos(const char* area);
void PreloadDispos(const char* area);

/**
 * One battle stage (wld::btl::data::btlstage_tbl of the dispos modules, ended by a null name; 0xc0 bytes).
 * Laid out as BgSetAttackData; only the name and the objects are named here.
 */
struct BattleStageData {
    const char* m_Name;
    u8 pad_8[0x28 - 0x8];
    // The stage's objects (StageWork::init finds the stage's props among them by name).
    u32 m_ObjectNum;                 // 0x28
    StageObjectFixData* m_Objects;   // 0x30
    u8 pad_38[0xc0 - 0x38];
};
static_assert(sizeof(BattleStageData) == 0xc0, "BattleStageData layout");

/** The stage called `name`, from the area's placements and then the common ones, or null. */
BattleStageData* GetBattleStageData(const char* name);

// The audience settings, by the names of the battle data. 1 and 4 have no name.
const s32 AUDIENCE_SETTING_NORMAL = 0;
const s32 AUDIENCE_SETTING_STAGE2_BOSS = 2;
const s32 AUDIENCE_SETTING_FULL = 3;
const s32 AUDIENCE_SETTING_BOSS = 5;
const s32 AUDIENCE_SETTING_VARIETY_FULL = 6;
const s32 AUDIENCE_SETTING_VARIETY_FULL_NO_HEAVY_BOMB = 7;
const s32 AUDIENCE_SETTING_VARIETY_FULL_NO_HEAVY_BOMB_TERESA_PANSY = 8;
s32 GetAudienceSetting(const char* name);

/** The weapon called `name`, or null. */
WEAPON* GetWeapon(const char* name);

}  // namespace data
}  // namespace btl
}  // namespace wld
