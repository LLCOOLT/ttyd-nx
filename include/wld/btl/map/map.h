#pragma once

// The battle map (RTTI wld::btl::map::Map, a wld::map::MapBase; that class is not mapped, so the map derives from the character here) and its state machine (RTTI
// wld::btl::map::MapStateManager). Only what the state machine uses is mapped.

#include "types.h"
#include "wld/base/state.h"
#include "util/handle.h"
#include "wld/chr/chr.h"

namespace wld {
namespace btl {
namespace map {

class Map;

// The ids the MapStateManager constructor stores each state at.
enum MapStateId {
    MAP_STATE_IDLE = 0,
    MAP_STATE_INIT = 1,
    MAP_STATE_MAIN = 2,
    MAP_STATE_NUM = 3,
};

// The state machine of the battle map (RTTI wld::btl::map::MapStateManager, 0x48 bytes).
class MapStateManager : public base::StateManager<Map, MapStateId> {
public:
    explicit MapStateManager(Map* owner);  // 0x71007a93f4
    ~MapStateManager() override;  // 0x71007a9618 (deleting)

    Map* m_Map;  // 0x40: the owner again
};

class Map : public chr::Chr {
public:
    virtual ~Map();

    u8 pad_f20[0xf88 - 0xf20];
    // What the Main state tests before it runs the map's action scripts (the object's class is not
    // known).
    util::HandleBase m_Handle;  // 0xf88
    u8 pad_fa8[0x10a0 - 0xfa8];
    bool m_InitDone;  // 0x10a0: set when the Init state is left
};

static_assert(offsetof(Map, m_Handle) == 0xf88, "Map layout");
static_assert(offsetof(Map, m_InitDone) == 0x10a0, "Map layout");

}  // namespace map
}  // namespace btl
}  // namespace wld

// Instantiated in src/wld/btl/map/map.cpp (the manager's destructor reaches the base's vtable
// through the GOT).
extern template class wld::base::StateManager<wld::btl::map::Map, wld::btl::map::MapStateId>;
