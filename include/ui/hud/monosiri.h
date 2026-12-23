#pragma once

// The tattle log's data: where each enemy is found. The lookups are the functions at 0x7100790090
// and 0x7100790e90, not decompiled yet; names after the "menu_monosiri_*" messages they return.

#include <string>

#include "types.h"

namespace wld {
namespace btl {
namespace unit {
class BTLUNIT;
}  // namespace unit
}  // namespace btl
}  // namespace wld

namespace ui {
namespace hud {

// What the tattle log shows for one kind of unit. Only what the sorts read is mapped.
struct MonosiriData {
    // The picture's index in the tattle log, or -1 for none.
    s32 picture;  // 0x0
    // The attack and defence the log shows (999: "?", 888: "-").
    s32 attack;   // 0x4
    s32 defense;  // 0x8
    u8 pad_c[0x10 - 0xc];
    const char* kind;   // 0x10: the unit kind ("RAMPELL")
    const char* name;   // 0x18: the message of its name ("btl_un_rampell")
    const char* tattle;  // 0x20: the message of its tattle (Goombella's description)
    u8 pad_28[0x40 - 0x28];
    const char* place;  // 0x40: the message of the place it is found in ("menu_monosiri_gor"), or null
    // The place reads "and others".
    bool placeEtc;      // 0x48
    bool placeFixed;    // 0x49: the place is not looked up from the maps
};
static_assert(offsetof(MonosiriData, placeFixed) == 0x49, "MonosiriData layout");

// A place of the tattle log: its map code and the message of its name.
struct MonosiriPlace {
    const char* code;   // "gor"
    const char* label;  // "menu_monosiri_gor"
};

// The places, from index 1 on (0x7100ee0778).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) const MonosiriPlace g_MonosiriPlaces[];

// The tattle data of the unit kind called `kind` ("UNITKIND_ENEMY_..."), or null (0x7100790090).
const MonosiriData* GetMonosiriData(const char* kind);
// The index in g_MonosiriPlaces of the place the unit kind was met in, or 0 (0x7100790e90).
s32 GetMonosiriPlaceIndex(const char* kind);
// Marks the unit kind `kind` as tattled in the log (0x7100790560).
void SetMonosiriFlag(const std::string& kind);

// A map that counts for another area in the tattle log, and the code of that area.
struct MonosiriMapArea {
    const char* map;
    const char* code;
};

// The maps that count for another area in the tattle log (0x7100ee0668).
extern __attribute__((visibility("hidden"))) const MonosiriMapArea g_MonosiriMapAreas[];

// The index of the tattle data of the unit kind, or 0 (0x71007901b0).
s32 GetMonosiriDataIndex(const char* kind);
// The area map `map` counts for (`area`, its own, unless it is listed), or null (0x7100790940).
const char* GetMonosiriMapArea(const char* map, const char* area);
// The index in g_MonosiriPlaces of an area code, or 0 (0x7100790b60).
s32 GetMonosiriAreaIndex(const char* area);
// Stores the place index the unit kind was met in (its GSW; 0x7100791000).
void SetMonosiriPlaceIndex(const char* kind, s32 index);
// Whether the unit's kind has been tattled, in this battle or before (0x71007902e0).
bool IsMonosiriDone(wld::btl::unit::BTLUNIT* unit);

}  // namespace hud
}  // namespace ui
