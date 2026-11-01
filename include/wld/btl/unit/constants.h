#pragma once

// The constants registered in script namespace btl::unit, in the order
// main stores them (.rodata).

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
const s32 UNITFLAG_HPDamageGaugeDisp = 1;
const s32 UNITFLAG_ColorLvChange = 2;
const s32 UNITFLAG_UnitKindChange = 4;
const s32 UNITFLAG_NoPartyCharactor = 8;
const s32 UNITFLAG_BattleEscapeDisable = 16;
const s32 UNITFLAG_HideShadow = 65536;
const s32 UNITFLAG_DekaBounding = 131072;
const s32 UNITFLAG_Float = 1048576;
const s32 UNITFLAG_FloatControl = 2097152;
const s32 UNITFLAG_PaperCraft = 16777216;
const s32 UNITFLAG_ItemForceDisp = 33554432;
const s32 UNITFLAG_Act_ItemNoDisp = 67108864;
const s32 UNITFLAG_Dead_ItemNoDisp = 134217728;
const s32 UNITFLAG_NoOutFieldBySAC = 536870912;
const s32 UNITFLAG_ItemStolen = 1073741824;
const s32 UNITFLAG_Broken = -2147483648;
const s32 UNITFLAG_DAMAGE_CANCEL_GUARD = 268435456;
const s32 UNITFLAG_LONG_DAMAGE_MOTION = 4194304;
const s32 UNITFLAG_PreDead = 8388608;
const s32 UNITFLAG_Drain_Pose = 256;
const s32 UNITTOKEN_DAMAGE = 1;
const s32 UNITTOKEN_CHARGE_USED = 8;
const s32 UNITTOKEN_CONFUSE_ACT = 16;
const s32 UNITTOKEN_HAMMER_BLOW = 32;
const s32 UNITTOKEN_HAMMER_BLOW_RETURN_READY = 64;
const s32 UNITTOKEN_HAMMER_BLOW_FINISH = 128;
const s32 UNITTOKEN_ACROBAT_ATTACK = 256;
const s32 UNITTOKEN_ACT = 4096;
const s32 UNITTOKEN_HASTLE_ACT = 8192;
const s32 UNITTOKEN_CLEARTOKEN = 2147475455;
const s32 UNITATTR_NULL = 0;
const s32 UNITATTR_MapObj = 1;
const s32 UNITATTR_Ceil = 2;
const s32 UNITATTR_Fly = 4;
const s32 UNITATTR_Trans = 8;
const s32 UNITATTR_Hide = 16;
const s32 UNITATTR_KouraGuard = 32;
const s32 UNITATTR_KouraGuardEnable = 64;
const s32 UNITATTR_LimitSwitch = 256;
const s32 UNITATTR_Dodge_Jump = 512;
const s32 UNITATTR_Dodge_Hammer = 1024;
const s32 UNITATTR_Dodge_All = 2048;
const s32 UNITATTR_NoStatusEffect = 4096;
const s32 UNITATTR_DontBlow = 16384;
const s32 UNITATTR_Undead = 65536;
const s32 UNITATTR_Corpse = 131072;
const s32 UNITATTR_Leader = 262144;
const s32 UNITATTR_RealTime = 524288;
const s32 UNITATTR_HpFpTransDisable = 1048576;
const s32 UNITATTR_NoSpin = 2097152;
const s32 UNITATTR_NoDispDamage = 4194304;
const s32 UNITATTR_DispOff = 16777216;
const s32 UNITATTR_HPGaugeOff = 33554432;
const s32 UNITATTR_LookCamera = 67108864;
const s32 UNITATTR_Noncombatant = 268435456;
const s32 UNITATTR_NoShadow = 536870912;
const s32 UNITATTR_HPInfinity = 1073741824;
const s32 PARTSATTR_Body = 1;
const s32 PARTSATTR_SecondBody = 2;
const s32 PARTSATTR_BombDamageBody = 4;
const s32 PARTSATTR_GuardBody = 0;
const s32 PARTSATTR_AntiBombDamageBody = 16;
const s32 PARTSATTR_Hole = 0;
const s32 PARTSATTR_DfReviseUnitwork1 = 128;
const s32 PARTSATTR_Fire = 256;
const s32 PARTSATTR_Ice = 512;
const s32 PARTSATTR_Thunder = 1024;
const s32 PARTSATTR_Feather = 2048;
const s32 PARTSATTR_Turn = 4096;
const s32 PARTSATTR_Rock = 8192;
const s32 PARTSATTR_MirageBody = 16384;
const s32 PARTSATTR_DisablePaperAnim = 32768;
const s32 PARTSATTR_NoSelect = 65536;
const s32 PARTSATTR_MapObjScopeOff = 131072;
const s32 PARTSATTR_BodyScopeOff = 262144;
const s32 PARTSATTR_ResearchScopeOff = 524288;
const s32 PARTSATTR_BootsScopeOff = 1048576;
const s32 PARTSATTR_HammerScopeOff = 2097152;
const s32 PARTSATTR_HighPosition = 4194304;
const s32 PARTSATTR_HPInfinity = 8388608;
const s32 PARTSATTR_DispOff = 16777216;
const s32 PARTSATTR_ShadowOff = 33554432;
const s32 PARTSATTR_BlurOn = 67108864;
const s32 PARTSATTR_ScaleIndependence = 134217728;
const s32 PARTSATTR_Independence = 268435456;
const s32 PARTSATTR_Invincible = 536870912;
const s32 PARTSATTR_Immunity = 1073741824;
const s32 PARTSATTR_Allergy = -2147483648;
const s32 PARTSATTRCOUNTER_NULL = 0;
const s32 PARTSATTRCOUNTER_ThornHead = 1;
const s32 PARTSATTRCOUNTER_ThornFront = 2;
const s32 PARTSATTRCOUNTER_ThornSide = 4;
const s32 PARTSATTRCOUNTER_Fire = 16;
const s32 PARTSATTRCOUNTER_Spread_Fire = 32;
const s32 PARTSATTRCOUNTER_Ice = 64;
const s32 PARTSATTRCOUNTER_Spread_Ice = 128;
const s32 PARTSATTRCOUNTER_Poison = 256;
const s32 PARTSATTRCOUNTER_Spread_Poison = 512;
const s32 PARTSATTRCOUNTER_Thunder = 1024;
const s32 PARTSATTRCOUNTER_Spread_Thunder = 2048;
const s32 PARTSATTRCOUNTER_Mine = 4096;
const s32 PARTSATTRCOUNTER_Bomb = 8192;
const s32 BTL_BELONG_PLAYER = 0;
const s32 BTL_BELONG_MONSTER = 1;
const s32 BTL_BELONG_NEUTRAL = 2;
const s32 SWALLOWATTR_NONE = 0;
const s32 SWALLOWATTR_INVOLVED = 1;
const s32 SWALLOWATTR_EXPLOSION = 2;
const s32 SWALLOWATTR_FUEL = 4;
const s32 SWALLOWATTR_SAMBO_BODY = 8;
const s32 STATUSFLAG_TURN = 1;
const s32 STATUSFLAG_PINCH = 268435456;
const s32 STATUSFLAG_DANGER = 536870912;
const s32 STATUSFLAG_DEFEND = 16777216;
const s32 STATUSFLAG_HUSTLE = 33554432;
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
