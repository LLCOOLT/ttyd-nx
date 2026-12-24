#pragma once

// The constants registered in script namespace btl::unit, in the original's order.

#include "types.h"

namespace wld {
namespace btl {
namespace unit {

const s32 BTLID_INVALID = -1;
const s32 BTLID_SELF = -2;
const s32 BTLID_MARIO = -3;
const s32 BTLID_PARTY = -4;
const s32 BTLID_SYSTEM = -5;
const s32 BTLID_LECTURE = -6;
const s32 UNITFLAG_HPDamageGaugeDisp = 1 << 0;
const s32 UNITFLAG_ColorLvChange = 1 << 1;
const s32 UNITFLAG_UnitKindChange = 1 << 2;
const s32 UNITFLAG_NoPartyCharactor = 1 << 3;
const s32 UNITFLAG_BattleEscapeDisable = 1 << 4;
const s32 UNITFLAG_HideShadow = 1 << 16;
const s32 UNITFLAG_DekaBounding = 1 << 17;
const s32 UNITFLAG_Float = 1 << 20;
const s32 UNITFLAG_FloatControl = 1 << 21;
const s32 UNITFLAG_PaperCraft = 1 << 24;
const s32 UNITFLAG_ItemForceDisp = 1 << 25;
const s32 UNITFLAG_Act_ItemNoDisp = 1 << 26;
const s32 UNITFLAG_Dead_ItemNoDisp = 1 << 27;
const s32 UNITFLAG_NoOutFieldBySAC = 1 << 29;
const s32 UNITFLAG_ItemStolen = 1 << 30;
const s32 UNITFLAG_Broken = 1 << 31;
const s32 UNITFLAG_DAMAGE_CANCEL_GUARD = 1 << 28;
const s32 UNITFLAG_LONG_DAMAGE_MOTION = 1 << 22;
const s32 UNITFLAG_PreDead = 1 << 23;
const s32 UNITFLAG_Drain_Pose = 1 << 8;
const s32 UNITTOKEN_DAMAGE = 1 << 0;
const s32 UNITTOKEN_CHARGE_USED = 1 << 3;
const s32 UNITTOKEN_CONFUSE_ACT = 1 << 4;
const s32 UNITTOKEN_HAMMER_BLOW = 1 << 5;
const s32 UNITTOKEN_HAMMER_BLOW_RETURN_READY = 1 << 6;
const s32 UNITTOKEN_HAMMER_BLOW_FINISH = 1 << 7;
const s32 UNITTOKEN_ACROBAT_ATTACK = 1 << 8;
const s32 UNITTOKEN_ACT = 1 << 12;
const s32 UNITTOKEN_HASTLE_ACT = 1 << 13;
const s32 UNITTOKEN_CLEARTOKEN = 0x7fffdfff;
const s32 UNITATTR_NULL = 0;
const s32 UNITATTR_MapObj = 1 << 0;
const s32 UNITATTR_Ceil = 1 << 1;
const s32 UNITATTR_Fly = 1 << 2;
const s32 UNITATTR_Trans = 1 << 3;
const s32 UNITATTR_Hide = 1 << 4;
const s32 UNITATTR_KouraGuard = 1 << 5;
const s32 UNITATTR_KouraGuardEnable = 1 << 6;
// Not registered, the name is invented: the Earth Tremor special move does not turn the unit while it is in the air.
const s32 UNITATTR_NoDekaSpin = 1 << 7;
const s32 UNITATTR_LimitSwitch = 1 << 8;
const s32 UNITATTR_Dodge_Jump = 1 << 9;
const s32 UNITATTR_Dodge_Hammer = 1 << 10;
const s32 UNITATTR_Dodge_All = 1 << 11;
const s32 UNITATTR_NoStatusEffect = 1 << 12;
const s32 UNITATTR_DontBlow = 1 << 14;
const s32 UNITATTR_Undead = 1 << 16;
const s32 UNITATTR_Corpse = 1 << 17;
const s32 UNITATTR_Leader = 1 << 18;
const s32 UNITATTR_RealTime = 1 << 19;
const s32 UNITATTR_HpFpTransDisable = 1 << 20;
const s32 UNITATTR_NoSpin = 1 << 21;
const s32 UNITATTR_NoDispDamage = 1 << 22;
const s32 UNITATTR_DispOff = 1 << 24;
const s32 UNITATTR_HPGaugeOff = 1 << 25;
const s32 UNITATTR_LookCamera = 1 << 26;
const s32 UNITATTR_Noncombatant = 1 << 28;
const s32 UNITATTR_NoShadow = 1 << 29;
const s32 UNITATTR_HPInfinity = 1 << 30;
const s32 PARTSATTR_Body = 1 << 0;
const s32 PARTSATTR_SecondBody = 1 << 1;
const s32 PARTSATTR_BombDamageBody = 1 << 2;
const s32 PARTSATTR_GuardBody = 0;
const s32 PARTSATTR_AntiBombDamageBody = 1 << 4;
const s32 PARTSATTR_Hole = 0;
const s32 PARTSATTR_DfReviseUnitwork1 = 1 << 7;
const s32 PARTSATTR_Fire = 1 << 8;
const s32 PARTSATTR_Ice = 1 << 9;
const s32 PARTSATTR_Thunder = 1 << 10;
const s32 PARTSATTR_Feather = 1 << 11;
const s32 PARTSATTR_Turn = 1 << 12;
const s32 PARTSATTR_Rock = 1 << 13;
const s32 PARTSATTR_MirageBody = 1 << 14;
const s32 PARTSATTR_DisablePaperAnim = 1 << 15;
const s32 PARTSATTR_NoSelect = 1 << 16;
const s32 PARTSATTR_MapObjScopeOff = 1 << 17;
const s32 PARTSATTR_BodyScopeOff = 1 << 18;
const s32 PARTSATTR_ResearchScopeOff = 1 << 19;
const s32 PARTSATTR_BootsScopeOff = 1 << 20;
const s32 PARTSATTR_HammerScopeOff = 1 << 21;
const s32 PARTSATTR_HighPosition = 1 << 22;
const s32 PARTSATTR_HPInfinity = 1 << 23;
const s32 PARTSATTR_DispOff = 1 << 24;
const s32 PARTSATTR_ShadowOff = 1 << 25;
const s32 PARTSATTR_BlurOn = 1 << 26;
const s32 PARTSATTR_ScaleIndependence = 1 << 27;
const s32 PARTSATTR_Independence = 1 << 28;
const s32 PARTSATTR_Invincible = 1 << 29;
const s32 PARTSATTR_Immunity = 1 << 30;
const s32 PARTSATTR_Allergy = 1 << 31;
const s32 PARTSATTRCOUNTER_NULL = 0;
const s32 PARTSATTRCOUNTER_ThornHead = 1 << 0;
const s32 PARTSATTRCOUNTER_ThornFront = 1 << 1;
const s32 PARTSATTRCOUNTER_ThornSide = 1 << 2;
const s32 PARTSATTRCOUNTER_Fire = 1 << 4;
const s32 PARTSATTRCOUNTER_Spread_Fire = 1 << 5;
const s32 PARTSATTRCOUNTER_Ice = 1 << 6;
const s32 PARTSATTRCOUNTER_Spread_Ice = 1 << 7;
const s32 PARTSATTRCOUNTER_Poison = 1 << 8;
const s32 PARTSATTRCOUNTER_Spread_Poison = 1 << 9;
const s32 PARTSATTRCOUNTER_Thunder = 1 << 10;
const s32 PARTSATTRCOUNTER_Spread_Thunder = 1 << 11;
const s32 PARTSATTRCOUNTER_Mine = 1 << 12;
const s32 PARTSATTRCOUNTER_Bomb = 1 << 13;
const s32 BTL_BELONG_PLAYER = 0;
const s32 BTL_BELONG_MONSTER = 1;
const s32 BTL_BELONG_NEUTRAL = 2;
const s32 SWALLOWATTR_NONE = 0;
const s32 SWALLOWATTR_INVOLVED = 1;
const s32 SWALLOWATTR_EXPLOSION = 2;
const s32 SWALLOWATTR_FUEL = 4;
const s32 SWALLOWATTR_SAMBO_BODY = 8;
const s32 STATUSFLAG_TURN = 1 << 0;
const s32 STATUSFLAG_PINCH = 1 << 28;
const s32 STATUSFLAG_DANGER = 1 << 29;
const s32 STATUSFLAG_DEFEND = 1 << 24;
const s32 STATUSFLAG_HUSTLE = 1 << 25;
const s32 HPGAUGEFLAG_LAST_ATTACK = 1;
const f32 MARIO_DEF_POS_X = -100.0f;
const f32 MARIO_DEF_POS_Y = 0.0f;
const f32 MARIO_DEF_POS_Z = -5.0f;
const f32 PARTY_DEF_POS_X = -140.0f;
const f32 PARTY_DEF_POS_Y = 0.0f;
const f32 PARTY_DEF_POS_Z = 5.0f;
const s32 PARTS_BLUR_MAX = 5;

}  // namespace unit
}  // namespace btl
}  // namespace wld
