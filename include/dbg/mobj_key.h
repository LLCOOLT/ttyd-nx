#pragma once

#include "types.h"

namespace dbg {
namespace mobj {

// What the `dbg::mobj` natives hand the map-object flag and switch lookups: the map, the
// object's dispos name and the flag group it is in.
struct ObjectKey {
    const char* mapId;
    const char* disposId;
    u8 pad_10[0x38 - 0x10];
    // Null when the script gives no group.
    const char* flagGroupId;
    u8 pad_40[0x60 - 0x40];
    // The item set the object gives (mobj::IsDisposItemSet), or null.
    const char* itemSetId;  // 0x60
    u8 pad_68[0x90 - 0x68];
    // The character the object follows, the locator it follows at and whether it keeps its
    // placement relative to it (Mobj::updateVisibility), or null.
    const char* followName;     // 0x90
    const char* followLocator;  // 0x98
    bool followKeepRelative;    // 0xa0
    u8 pad_a1[0xb0 - 0xa1];
    // Partners do not stand on the object (IsUnsafeGround in party.cpp).
    bool noPartyStand;  // 0xb0
    u8 pad_b1[0xc0 - 0xb1];
    // The locator items come out of (mobj::CheckItemAppearLct).
    const char* itemAppearLct;  // 0xc0
    u8 pad_c8[0xc9 - 0xc8];
    // The object is erased by the house the camera is in (Mobj::updateVisibility).
    bool distErase;  // 0xc9
    u8 pad_ca[0x108 - 0xca];
    // The start animation and whether it starts at a random frame (Mobj::runInit).
    const char* startAnime;  // 0x108
    bool startAnimeRandom;   // 0x110
    u8 pad_111[0x118 - 0x111];
    // The record's own script functions of the map object's init, main and action, or null
    // (wld::fld::mobj::Mobj::runInit, runMain, runAction look them up before the kind's).
    const char* funcInit;    // 0x118
    const char* funcMain;    // 0x120
    const char* funcAction;  // 0x128
    // The script functions called back at init, action start and action end (mobj::CallBack_*),
    // or null.
    const char* callBacks[3];  // 0x130
    u8 pad_148[0x158 - 0x148];
};

// The key of the collected-state lookup: the same three names in a smaller object.
struct CollectKey {
    const char* mapId;
    const char* disposId;
    u8 pad_10[0x30 - 0x10];
    // The item is placed hidden (item::IsDisposFirstInvisible).
    bool firstInvisible;  // 0x30
    u8 pad_31[0x38 - 0x31];
    const char* flagGroupId;
    u8 pad_40[0x98 - 0x40];
};

// The table of collected map objects (the global g_CollectedManager, 0x7102579ac8).
class CollectedManager {
public:
    // 0x7100558890
    void collect(const CollectKey* key);
};

// Hidden: defined by the unit that sets it up (not written yet), reached directly.
extern __attribute__((visibility("hidden"))) CollectedManager* g_CollectedManager;

// The lookups behind the natives (not decompiled yet).
// 0x7100569f00
bool GetFlag(const ObjectKey* key);
// 0x7100569ac0
void SetFlag(const ObjectKey* key, bool value);
// 0x710056a500
s32 GetSwitch(const ObjectKey* key);
// 0x710056a1b0
void SetSwitch(const ObjectKey* key, s32 value);

}  // namespace mobj
}  // namespace dbg
