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
    u8 pad_40[0x158 - 0x40];
};

// The key of the collected-state lookup: the same three names in a smaller object.
struct CollectKey {
    const char* mapId;
    const char* disposId;
    u8 pad_10[0x38 - 0x10];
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
