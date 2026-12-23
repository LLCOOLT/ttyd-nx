#pragma once

#include <stddef.h>

#include "types.h"
#include "wld/fld/data.h"

namespace dbg {
namespace mobj {

// The key of the collected-state lookup: the same three names as a map object's placement in a smaller object.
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
bool GetFlag(const wld::fld::data::DisposMobj* key);
// 0x7100569ac0
void SetFlag(const wld::fld::data::DisposMobj* key, bool value);
// 0x710056a500
s32 GetSwitch(const wld::fld::data::DisposMobj* key);
// 0x710056a1b0
void SetSwitch(const wld::fld::data::DisposMobj* key, s32 value);

}  // namespace mobj
}  // namespace dbg
