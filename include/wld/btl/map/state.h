#pragma once

// The states of the battle map's state machine (RTTI wld::btl::map::state::*, each derived from
// wld::btl::map::MapState, a wld::base::State<wld::btl::map::Map>). The state manager's constructor creates
// them; only the members their methods use are mapped.

#include "types.h"
#include "wld/base/state.h"
#include "wld/btl/map/map.h"

namespace wld {
namespace btl {
namespace map {

/**
 * What the states of the battle map derive from (RTTI wld::btl::map::MapState; it has no vtable
 * of its own).
 */
class MapState : public base::State<Map> {
public:
    MapState(const char* name, s32 id) : State(name, id) {}
};

namespace state {

/** Nothing yet: the map waits for Init. */
class Idle : public MapState {
public:
    Idle(const char* name, s32 id);
    void enter(Map* map) override;              // empty
    void update(Map* map) override;             // empty
    void postCollision(Map* map) override;      // empty
    void exit(Map* map) override;               // empty
};

/** The map's model loads, then its "init" script runs. */
class Init : public MapState {
public:
    Init(const char* name, s32 id);
    void enter(Map* map) override;
    void update(Map* map) override;
    void postCollision(Map* map) override;      // empty
    void exit(Map* map) override;

    s32 m_Step;  // 0x50: set to 0 by the constructor and by enter
};
static_assert(sizeof(Init) == 0x58, "Init layout");
static_assert(offsetof(Init, m_Step) == 0x50, "Init layout");

/** The map is shown and its "main" script runs. */
class Main : public MapState {
public:
    Main(const char* name, s32 id);
    void enter(Map* map) override;
    void update(Map* map) override;             // empty
    void postCollision(Map* map) override;      // empty
    void exit(Map* map) override;               // empty
};

}  // namespace state
}  // namespace map
}  // namespace btl
}  // namespace wld
