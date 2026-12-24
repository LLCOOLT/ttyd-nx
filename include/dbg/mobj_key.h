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

// What notes the items taken from the maps. It has no data of its own.
class CollectedManager {
public:
    /**
     * Sets the flag that says the item placed in the map was taken: the item's own GSWF or LSWF, else one named
     * after the map and the item (src/wld/fld/item/manager.cpp).
     */
    void collect(const CollectKey* key);
};

// Kept (possibly original): hidden visibility: other files reach it directly.
extern __attribute__((visibility("hidden"))) CollectedManager* g_CollectedManager;

/** The flag saved for the map object `key` names, and setting it. */
bool GetFlag(const wld::fld::data::DisposMobj* key);
void SetFlag(const wld::fld::data::DisposMobj* key, bool value);
/** The number saved for the map object `key` names, and setting it. */
s32 GetSwitch(const wld::fld::data::DisposMobj* key);
void SetSwitch(const wld::fld::data::DisposMobj* key, s32 value);

}  // namespace mobj
}  // namespace dbg
