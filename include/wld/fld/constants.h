#pragma once

// Values the game registers for its scripts (src/script/chr.cpp and src/script/hit.cpp) that the field's code
// uses as well, under their script names.

#include "types.h"

namespace wld {
namespace fld {

// chr::ATTR_*: bits of Chr::m_AttributeFlags.
const u32 ATTR_MATERIAL_HARD = 0x10000;
const u32 ATTR_KAKURE_BLOCK = 0x80000;
const u32 ATTR_FAST_MOVE_SHIFT = 29;  // the bit number of ATTR_FAST_MOVE
const u32 ATTR_MOVE_SPEED_UNLIMITED = 0x40000000;

// chr::HIT_MAP: the bit of Chr::m_HitResultFlags of a character that touched the map this frame.
const u32 HIT_MAP = 0x10000;

// chr::ActionBalloonType_*: the balloon of an access (Access::balloonType).
const s32 ACTION_BALLOON_TYPE_TALK = 2;
const s32 ACTION_BALLOON_TYPE_OPEN = 5;
const s32 ACTION_BALLOON_TYPE_IN = 8;
const s32 ACTION_BALLOON_TYPE_SHIPMODE = 11;
const s32 ACTION_BALLOON_TYPE_SHIPMODE_CANCEL = 12;
const s32 ACTION_BALLOON_TYPE_PLANEMODE = 13;

// chr::AccessType_*: the kind of an access (Access::balloonSubType). Access::state turns a kind off with the bit
// of its number.
const s32 ACCESS_TYPE_TALK = 2;
const s32 ACCESS_TYPE_MONOSIRI_ONLY = 4;  // only Goombella's tattle

// hit::COL_FLAG_IGNORE_*: the attributes of the map's faces a test goes through, by what is moved.
const u64 COL_FLAG_IGNORE_OUTLINE = 1ull << 36;
const u64 COL_FLAG_IGNORE_KAKURE = 1ull << 21;
const u64 COL_FLAG_IGNORE_WATERSURFACE = 1ull << 31;
const u64 COL_FLAG_IGNORE_PLAYER_MASK = 0x0210b6e080110b1dull;
const u64 COL_FLAG_IGNORE_NPC_MASK = 0x0210b6c084318b15ull;
const u64 COL_FLAG_IGNORE_PARTY_MASK = 0x0212b6e080318b0dull;

// hit::COL_MATERIAL_*: what the ground is made of.
const u32 COL_MATERIAL_ICE = 11;
const u32 COL_MATERIAL_LAVA = 24;
const u32 COL_MATERIAL_REALICE = 26;
const u32 COL_MATERIAL_OIL = 28;
const u32 COL_MATERIAL_THORN = 41;
const u32 COL_MATERIAL_REALOIL = 65;
const u32 COL_MATERIAL_MAGICCIRCLEICE = 67;

// The grounds a character slides on, the three kinds of ice: a bit for each material, counted from COL_MATERIAL_ICE.
const u32 ICE_MATERIAL_NUM = COL_MATERIAL_MAGICCIRCLEICE - COL_MATERIAL_ICE + 1;
const u64 ICE_MATERIALS = 1ull << (COL_MATERIAL_ICE - COL_MATERIAL_ICE) |
                          1ull << (COL_MATERIAL_REALICE - COL_MATERIAL_ICE) |
                          1ull << (COL_MATERIAL_MAGICCIRCLEICE - COL_MATERIAL_ICE);

}  // namespace fld
}  // namespace wld
