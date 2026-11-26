#pragma once

// The tattle log's data: where each enemy is found. The lookups are the functions at 0x7100790090
// and 0x7100790e90, not decompiled yet; names after the "menu_monosiri_*" messages they return.

#include "types.h"

namespace ui {
namespace hud {

// What the tattle log shows for one kind of unit. Only what the sorts read is mapped.
struct MonosiriData {
    u8 pad_0[0x10];
    const char* kind;   // 0x10: the unit kind ("RAMPELL")
    const char* name;   // 0x18: the message of its name ("btl_un_rampell")
    u8 pad_20[0x40 - 0x20];
    const char* place;  // 0x40: the message of the place it is found in ("menu_monosiri_gor"), or null
    u8 pad_48[0x49 - 0x48];
    bool placeFixed;    // 0x49: the place is not looked up from the maps
};

// A place of the tattle log: its map code and the message of its name.
struct MonosiriPlace {
    const char* code;   // "gor"
    const char* label;  // "menu_monosiri_gor"
};

// The places, from index 1 on (0x7100ee0778).
extern __attribute__((visibility("hidden"))) const MonosiriPlace g_MonosiriPlaces[];

// The tattle data of the unit kind called `kind` ("UNITKIND_ENEMY_..."), or null (0x7100790090).
const MonosiriData* GetMonosiriData(const char* kind);
// The index in g_MonosiriPlaces of the place the unit kind was met in, or 0 (0x7100790e90).
s32 GetMonosiriPlaceIndex(const char* kind);

}  // namespace hud
}  // namespace ui
