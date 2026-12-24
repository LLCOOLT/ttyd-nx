#pragma once

// The kinds of contact, of touched objects and of collision faces, by the names the game gives them to the
// scripts (script namespace `hit`, src/script/hit.cpp; HIT_MAP* are in the namespace `chr`).

#include "types.h"

namespace collision {
namespace hit {

/** How or where a character was touched: HitContact::m_Place and the lists of RelayTable. */
enum HitPlace {
    HIT_PLACE_NONE = -1,
    HIT_PLACE_FOOT = 0,
    HIT_PLACE_HEAD = 1,
    HIT_PLACE_FRONT = 2,
    HIT_PLACE_BACK = 3,
    HIT_PLACE_ONGROUND = 7,
    HIT_PLACE_ONWALL = 8,
    HIT_PLACE_ONCEIL = 9,
    HIT_PLACE_STAMP = 10,
    HIT_PLACE_KNOCKUP = 11,
    HIT_PLACE_ACCESS_RANGE = 12,
    HIT_PLACE_BUTTON = 13,
    HIT_PLACE_BUTTON_FRONT = 14,
    HIT_PLACE_HAMMER = 15,
    HIT_PLACE_HAMMER_IMPACT_RANGE = 16,
    HIT_PLACE_HAMMER_SHAKE_RANGE = 17,
    HIT_PLACE_HAMMER_KAITEN = 18,
    HIT_PLACE_PRESSED = 19,
    HIT_PLACE_ALL_FOOT = 20,
    HIT_PLACE_HIPATTACK = 21,
    HIT_PLACE_HIPATTACK_IMPACT_RANGE = 22,
    HIT_PLACE_HIPATTACK_SHAKE_RANGE = 23,
    HIT_PLACE_JABARAJUMP_HEAD = 24,
    HIT_PLACE_KOOPABREATH = 25,
    HIT_PLACE_KOURAHIT = 26,
    HIT_PLACE_NOKOTAROHIT = 27,
    HIT_PLACE_WINDHIT = 28,
    HIT_PLACE_BLASTHIT = 29,
    HIT_PLACE_KOOPA2D_BODYHIT = 30,
    HIT_PLACE_KOOPA2D_HEADHIT = 31,
};

// The bit of a HitPlace in wld::chr::Chr::m_HitPlaceFlags (where the character was touched this frame) and
// m_ReactionFlags (the touches it reacts to).
const unsigned int HIT_PLACE_FLAG_FOOT = 1u << HIT_PLACE_FOOT;
const unsigned int HIT_PLACE_FLAG_HEAD = 1u << HIT_PLACE_HEAD;
const unsigned int HIT_PLACE_FLAG_FRONT = 1u << HIT_PLACE_FRONT;
const unsigned int HIT_PLACE_FLAG_BACK = 1u << HIT_PLACE_BACK;
const unsigned int HIT_PLACE_FLAG_ONGROUND = 1u << HIT_PLACE_ONGROUND;
const unsigned int HIT_PLACE_FLAG_ONWALL = 1u << HIT_PLACE_ONWALL;
const unsigned int HIT_PLACE_FLAG_ONCEIL = 1u << HIT_PLACE_ONCEIL;
const unsigned int HIT_PLACE_FLAG_STAMP = 1u << HIT_PLACE_STAMP;
const unsigned int HIT_PLACE_FLAG_KNOCKUP = 1u << HIT_PLACE_KNOCKUP;
const unsigned int HIT_PLACE_FLAG_ACCESS_RANGE = 1u << HIT_PLACE_ACCESS_RANGE;
const unsigned int HIT_PLACE_FLAG_BUTTON = 1u << HIT_PLACE_BUTTON;
const unsigned int HIT_PLACE_FLAG_BUTTON_FRONT = 1u << HIT_PLACE_BUTTON_FRONT;
const unsigned int HIT_PLACE_FLAG_HAMMER = 1u << HIT_PLACE_HAMMER;
const unsigned int HIT_PLACE_FLAG_HAMMER_IMPACT_RANGE = 1u << HIT_PLACE_HAMMER_IMPACT_RANGE;
const unsigned int HIT_PLACE_FLAG_HAMMER_SHAKE_RANGE = 1u << HIT_PLACE_HAMMER_SHAKE_RANGE;
const unsigned int HIT_PLACE_FLAG_HAMMER_KAITEN = 1u << HIT_PLACE_HAMMER_KAITEN;
const unsigned int HIT_PLACE_FLAG_PRESSED = 1u << HIT_PLACE_PRESSED;
const unsigned int HIT_PLACE_FLAG_ALL_FOOT = 1u << HIT_PLACE_ALL_FOOT;
const unsigned int HIT_PLACE_FLAG_HIPATTACK = 1u << HIT_PLACE_HIPATTACK;
const unsigned int HIT_PLACE_FLAG_HIPATTACK_IMPACT_RANGE = 1u << HIT_PLACE_HIPATTACK_IMPACT_RANGE;
const unsigned int HIT_PLACE_FLAG_HIPATTACK_SHAKE_RANGE = 1u << HIT_PLACE_HIPATTACK_SHAKE_RANGE;
const unsigned int HIT_PLACE_FLAG_JABARAJUMP_HEAD = 1u << HIT_PLACE_JABARAJUMP_HEAD;
const unsigned int HIT_PLACE_FLAG_KOOPABREATH = 1u << HIT_PLACE_KOOPABREATH;
const unsigned int HIT_PLACE_FLAG_KOURAHIT = 1u << HIT_PLACE_KOURAHIT;
const unsigned int HIT_PLACE_FLAG_NOKOTAROHIT = 1u << HIT_PLACE_NOKOTAROHIT;
const unsigned int HIT_PLACE_FLAG_WINDHIT = 1u << HIT_PLACE_WINDHIT;
const unsigned int HIT_PLACE_FLAG_BLASTHIT = 1u << HIT_PLACE_BLASTHIT;
const unsigned int HIT_PLACE_FLAG_KOOPA2D_BODYHIT = 1u << HIT_PLACE_KOOPA2D_BODYHIT;
const unsigned int HIT_PLACE_FLAG_KOOPA2D_HEADHIT = 1u << HIT_PLACE_KOOPA2D_HEADHIT;

/** What kind of object the other side of a contact is (RelayPoint::getObjType). */
enum HitObjType {
    HITOBJTYPE_NOOBJ = -1,
    HITOBJTYPE_MOBJ = 0,
    HITOBJTYPE_NPC = 1,
    HITOBJTYPE_ENEMY = 2,
    HITOBJTYPE_ITEM = 3,
    HITOBJTYPE_PARTY = 4,
    HITOBJTYPE_MAP = 5,
    HITOBJTYPE_AREA = 6,
};

/** The materials of the faces the collision tests for; src/script/hit.cpp has the whole list (COL_MATERIAL_*). */
enum Material {
    MATERIAL_TURF = 1,
    MATERIAL_SAND = 9,
    MATERIAL_SOIL = 18,
    MATERIAL_LAVA = 24,
    MATERIAL_WATERDEEP = 99,
};

/**
 * A face has an attribute of 64 bits, its kinds. These are the kinds a test leaves out: water surfaces alone, and
 * the sets the scripts pass for an NPC, for a thing an NPC throws and for an item.
 */
const u64 COL_FLAG_IGNORE_WATERSURFACE = 1ull << 31;
const u64 COL_FLAG_IGNORE_NPC_MASK = 0x0210b6c084318b15;
const u64 COL_FLAG_IGNORE_NPCWEAPON_MASK = 0x021196f084318b1f;
const u64 COL_FLAG_IGNORE_ITEM_MASK = 0x0210b6c080298b1d;
/** The faces over an abyss, where Mario falls out of the map (Player::startAbyssFall; the name is invented). */
const u64 COL_FLAG_ABYSS = 1ull << 53;

/** Bits of Chr::m_HitResultFlags that MoveOnCollision sets: what the character met in its last move. */
const u32 HIT_MAP = 0x10000;         // it stands on the ground
const u32 HIT_MAP_CEILING = 0x80000;
const u32 HIT_MAP_WALL = 0x100000;
// The names of these three are invented.
const u32 HIT_MAP_LANDED = 0x20000;  // on the ground now, not the frame before
const u32 HIT_MAP_LEFT = 0x40000;    // off the ground now, on it the frame before
const u32 HIT_MAP_FLOOR_TESTED = 0x1000000;  // the floor was tested since the character last left a ride

}  // namespace hit
}  // namespace collision
