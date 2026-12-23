#pragma once

// The states of the battle map's state machine (RTTI wld::btl::map::state::*, each derived from
// wld::btl::map::MapState, a wld::base::State<wld::btl::map::Map>). The state manager's
// constructor (0x71007a93f4) creates them; only the members their methods use are mapped.

#include "types.h"
#include "wld/base/state.h"
#include "wld/btl/map/map.h"

namespace wld {
namespace btl {
namespace map {

// What the states of the battle map derive from (RTTI wld::btl::map::MapState; it has no vtable
// of its own).
class MapState : public base::State<Map> {
public:
    MapState(const char* name, s32 id) : State(name, id) {}
};

namespace state {

class Idle : public MapState {
public:
    Idle(const char* name, s32 id);
    void enter(Map* map) override;              // 0x71007a7788: empty
    void update(Map* map) override;             // 0x71007a778c: empty
    void postCollision(Map* map) override;      // 0x71007a7790: empty
    void exit(Map* map) override;               // 0x71007a7794: empty
};

class Init : public MapState {
public:
    Init(const char* name, s32 id);
    void enter(Map* map) override;              // 0x71007a77c4
    void update(Map* map) override;             // 0x71007a77cc
    void postCollision(Map* map) override;      // 0x71007a7b64: empty
    void exit(Map* map) override;               // 0x71007a7b68

    s32 m_Step;  // 0x50: set to 0 by the constructor and by enter
};
static_assert(sizeof(Init) == 0x58, "Init layout");
static_assert(offsetof(Init, m_Step) == 0x50, "Init layout");

class Main : public MapState {
public:
    Main(const char* name, s32 id);
    void enter(Map* map) override;              // 0x71007a7ba0
    void update(Map* map) override;             // 0x71007a7bf0: empty
    void postCollision(Map* map) override;      // 0x71007a7bf4: empty
    void exit(Map* map) override;               // 0x71007a7bf8: empty
};

}  // namespace state
}  // namespace map
}  // namespace btl
}  // namespace wld
