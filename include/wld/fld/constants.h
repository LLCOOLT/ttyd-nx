#pragma once

// Values the game registers for its scripts (src/script/chr.cpp and src/script/hit.cpp) that the field's code
// uses as well, under their script names.

#include "types.h"

namespace wld {
namespace fld {

// chr::ATTR_*: bits of Chr::m_AttributeFlags.
const u32 ATTR_MATERIAL_HARD = 0x10000;
const u32 ATTR_KAKURE_BLOCK = 0x80000;
const u32 ATTR_NO_KUSYA = 0x10000000;  // a hammer blow does not press it flat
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

// chr::AccessType_*: the kind of an access (Access::accessType). Access::disabledTypes turns a kind off with the bit
// of its number.
const s32 ACCESS_TYPE_NORMAL = 1;
const s32 ACCESS_TYPE_TALK = 2;
const s32 ACCESS_TYPE_MONOSIRI_ONLY = 4;  // only Goombella's tattle

// chr::AccessDirType_*: the sides a character's access can be taken from (Chr::m_AccessDirType).
const s32 ACCESS_DIR_TYPE_AROUND = 0;
const s32 ACCESS_DIR_TYPE_FRONT_BACK = 1;
const s32 ACCESS_DIR_TYPE_FRONT = 2;
const s32 ACCESS_DIR_TYPE_BACK = 3;
const s32 ACCESS_DIR_TYPE_LEFT_HAND = 4;
const s32 ACCESS_DIR_TYPE_RIGHT_HAND = 5;
const s32 ACCESS_DIR_TYPE_FRONT_BACK_TIGHT = 6;
const s32 ACCESS_DIR_TYPE_FRONT_TIGHT = 7;
const s32 ACCESS_DIR_TYPE_BACK_TIGHT = 8;
const s32 ACCESS_DIR_TYPE_LEFT_HAND_TIGHT = 9;
const s32 ACCESS_DIR_TYPE_RIGHT_HAND_TIGHT = 10;
const s32 ACCESS_DIR_TYPE_FRONT_LEFT_RIGHT = 11;
const s32 ACCESS_DIR_TYPE_NPC_LIKE = 12;           // any side, but Mario has to face it
const s32 ACCESS_DIR_TYPE_AROUND_OMOTE_OK = 13;    // the last three: in front, also with Mario's back to it
const s32 ACCESS_DIR_TYPE_FRONT_BACK_OMOTE_OK = 14;
const s32 ACCESS_DIR_TYPE_FRONT_OMOTE_OK = 15;

// chr::ModelCtrl::m_ModelKind of a paper character (0: a model in the round). The name is invented.
const s32 MODEL_KIND_PAPER = 1;

// hit::COL_FLAG_IGNORE_*: the attributes of the map's faces a test goes through, by what is moved.
const u64 COL_FLAG_IGNORE_OUTLINE = 1ull << 36;
const u64 COL_FLAG_IGNORE_KAKURE = 1ull << 21;
const u64 COL_FLAG_IGNORE_WATERSURFACE = 1ull << 31;
const u64 COL_FLAG_IGNORE_PLAYER_MASK = 0x0210b6e080110b1dull;
const u64 COL_FLAG_IGNORE_HAMMER_MASK = 0x0211b6f000118b1bull;
const u64 COL_FLAG_IGNORE_NPC_MASK = 0x0210b6c084318b15ull;
const u64 COL_FLAG_IGNORE_PARTY_MASK = 0x0212b6e080318b0dull;

// More kinds of faces, without a script constant. The names are invented.
const u64 COL_FLAG_TOGE_FALL = 1ull << 7;       // spikes to fall into (Player::startTogeFall)
const u64 COL_FLAG_KOOPA2D_BREAK = 1ull << 22;  // a large Bowser breaks through it with a ground pound (2D stages)
const u64 COL_FLAG_SLIT_GAP = 1ull << 25;       // a wall with a gap only Paper Mode gets through
const u64 COL_FLAG_JABARA_FALL = 1ull << 34;    // a ceiling that lets the spring jump fall back unhurt
const u64 COL_FLAG_OTOTO = 1ull << 44;          // a wall Mario teeters at as at an edge
const u64 COL_FLAG_NO_OTOTO = 1ull << 47;       // a wall past which no edge is looked for
const u64 COL_FLAG_KURURIN_FLOOR = 1ull << 60;  // the panels a ground pound turns over
const u64 COL_FLAG_PAPER_LANDING = 1ull << 61;  // the boat ends on it; the plane gets faster over it
const u64 COL_FLAG_BLOCK_LV1 = 1ull << 62;      // the biggest block for the super hammer (ブロックＬ１特大)
const u64 COL_FLAG_BLOCK_LV2 = 1ull << 63;      // the biggest block for the ultra hammer (ブロックＬ２特大)

// hit::COL_MATERIAL_*: what the ground is made of.
const u32 COL_MATERIAL_WATER = 10;
const u32 COL_MATERIAL_ICE = 11;
const u32 COL_MATERIAL_SNOW = 12;
const u32 COL_MATERIAL_LAVA = 24;
const u32 COL_MATERIAL_REALICE = 26;
const u32 COL_MATERIAL_OIL = 28;
const u32 COL_MATERIAL_THORN = 41;
const u32 COL_MATERIAL_REALOIL = 65;
const u32 COL_MATERIAL_MAGICCIRCLEICE = 67;
const u32 COL_MATERIAL_WATERDEEP = 99;
const u32 COL_MATERIAL_WATERSOAP = 102;

// The grounds a character slides on, the three kinds of ice: a bit for each material, counted from COL_MATERIAL_ICE.
const u32 ICE_MATERIAL_NUM = COL_MATERIAL_MAGICCIRCLEICE - COL_MATERIAL_ICE + 1;
const u64 ICE_MATERIALS = 1ull << (COL_MATERIAL_ICE - COL_MATERIAL_ICE) |
                          1ull << (COL_MATERIAL_REALICE - COL_MATERIAL_ICE) |
                          1ull << (COL_MATERIAL_MAGICCIRCLEICE - COL_MATERIAL_ICE);

// as::AS_RUNCTRL_*: what a script belongs to; the system flags in effect hold some of these kinds.
const s32 RUN_CTRL_FIELD_ENV = 0x10;
const s32 RUN_CTRL_PARTY = 0x20;
const s32 RUN_CTRL_MENU = 0x40;
const s32 RUN_CTRL_SYSTEM = 0x8000;  // no flag holds it; the name is invented

// chr::ModelCtrl::getObj()->m_DisplayType of Mario with a star, and hidden in Vivian's shadow. The names are invented.
const s32 DISPLAY_TYPE_STAR = 6;
const s32 DISPLAY_TYPE_VIVIAN_HIDE = 7;

// PouchData::entryMode: the mode Mario enters a map in. The names are invented.
const u8 ENTRY_MODE_NONE = 0;
const u8 ENTRY_MODE_PAPER = 1;
const u8 ENTRY_MODE_ROLL = 2;
const u8 ENTRY_MODE_SHIP = 3;
const u8 ENTRY_MODE_YOSHI = 4;

}  // namespace fld
}  // namespace wld
