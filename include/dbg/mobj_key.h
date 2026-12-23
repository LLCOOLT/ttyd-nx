#pragma once

#include <stddef.h>

#include "types.h"

namespace dbg {
namespace mobj {

// What the `dbg::mobj` natives hand the map-object flag and switch lookups: the map, the
// object's dispos name and the flag group it is in.
struct ObjectKey {
    const char* mapId;
    const char* disposId;
    u8 pad_10[0x30 - 0x10];
    // The object starts hidden, its hit shape off (Mobj::init).
    bool hidden;  // 0x30
    u8 pad_31[0x38 - 0x31];
    // Null when the script gives no group.
    const char* flagGroupId;
    // What Mobj::init reads: the house the object is in (Chr::m_HouseId), or null.
    const char* houseId;  // 0x40
    // Null for a stencil shadow, else the model casts a plain shadow (provisional).
    const void* shadowModel;  // 0x48
    // The stencil shadows' length (0 keeps the model's) and darkness (negative keeps it).
    f32 shadowLength;    // 0x50
    f32 shadowDarkness;  // 0x54
    bool noShadow;  // 0x58
    u8 pad_59[0x60 - 0x59];
    // The item sets the object gives (mobj::IsDisposItemSet; Mobj::getItemSet reads them as
    // wld::fld::mobj::MobjItemSet), the first id null for none.
    struct ItemSet {
        const char* id;
        s32 count;
    };
    ItemSet itemSets[3];  // 0x60
    // The character the object follows, the locator it follows at and whether it keeps its
    // placement relative to it (Mobj::updateVisibility), or null.
    const char* followName;     // 0x90
    const char* followLocator;  // 0x98
    bool followKeepRelative;    // 0xa0
    u8 pad_a1[0xb0 - 0xa1];
    // Partners do not stand on the object (IsUnsafeGround in party.cpp).
    bool noPartyStand;  // 0xb0
    u8 pad_b1[0xb4 - 0xb1];
    // Mobj::m_ItemDir, m_ItemDirRange and m_ItemSpd.
    f32 itemDir;       // 0xb4
    f32 itemDirRange;  // 0xb8
    f32 itemSpd;       // 0xbc
    // The locator items come out of (mobj::CheckItemAppearLct).
    const char* itemAppearLct;  // 0xc0
    u8 pad_c8[0xc9 - 0xc8];
    // The object is erased by the house the camera is in (Mobj::updateVisibility).
    bool distErase;  // 0xc9
    u8 pad_ca[0xd0 - 0xca];
    // Chr::m_DistEraseParent, or null.
    const char* distEraseParent;  // 0xd0
    f32 cameraFadeNear;  // 0xd8: Chr::m_CameraFadeNear, with the fade component
    u8 pad_dc[0xe0 - 0xdc];
    // Non-null hides the object while off screen (sets Chr::m_ScreenCull, which Chr::updateHit
    // tests; provisional).
    const char* screenCull;  // 0xe0
    f32 hideDistance;  // 0xe8: Chr::m_DistanceHideLength when positive (with the fade component)
    f32 lod1Dist;      // 0xec: Chr::m_LOD1Dist
    f32 lod2Dist;      // 0xf0: Chr::m_LOD2Dist
    u8 pad_f4[0xf8 - 0xf4];
    // The model options, separated by commas: "reflection", "lod", "fade_apply_gi",
    // "layerd_groupid=<n>", "translucency_render_order=<n>"; or null.
    const char* options;  // 0xf8
    bool dynamicBounding;  // 0x100: the model's bounding type is 3
    u8 pad_101[0x108 - 0x101];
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
    // The sound trigger and action, before the kind's (Mobj::init), or null.
    const char* soundTrigger;  // 0x148
    const char* soundAction;   // 0x150
};
static_assert(sizeof(ObjectKey) == 0x158 && offsetof(ObjectKey, houseId) == 0x40 &&
                  offsetof(ObjectKey, itemDir) == 0xb4 && offsetof(ObjectKey, options) == 0xf8 &&
                  offsetof(ObjectKey, soundTrigger) == 0x148,
              "ObjectKey layout");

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
static_assert(sizeof(CollectKey) == 0x98, "CollectKey layout");
static_assert(offsetof(CollectKey, firstInvisible) == 0x30, "CollectKey layout");

// The table of collected map objects (the global g_CollectedManager, 0x7102579ac8).
class CollectedManager {
public:
    // 0x7100558890
    void collect(const CollectKey* key);
};

// Hidden: defined by the unit that sets it up (not written yet), reached directly.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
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
