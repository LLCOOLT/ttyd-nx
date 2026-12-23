#pragma once

// The kinds of contact and of touched objects, by the names the game gives them to the scripts
// (script namespace `hit`, src/script/hit.cpp).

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
    MATERIAL_LAVA = 24,
    MATERIAL_WATERDEEP = 99,
};

}  // namespace hit
}  // namespace collision
