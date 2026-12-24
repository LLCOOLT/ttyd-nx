#pragma once

// The states of a battle item's state machine (RTTI wld::btl::item::state::*, each derived from
// wld::btl::item::ItemState, a wld::base::State<wld::btl::item::Item>). The state manager's constructor
// creates them; only the members their methods use are mapped.

#include "types.h"
#include "wld/base/state.h"
#include "wld/btl/item/item.h"

namespace wld {
namespace btl {
namespace item {

/**
 * What the states of a battle item derive from (RTTI wld::btl::item::ItemState; it has no vtable
 * of its own).
 */
class ItemState : public base::State<Item> {
public:
    ItemState(const char* name, s32 id) : State(name, id) {}
};

namespace state {

/** The item is thrown off, bounces until it settles, and is then got if m_GetOnLand. */
class Bound : public ItemState {
public:
    Bound(const char* name, s32 id);
    void enter(Item* item) override;
    void update(Item* item) override;
    void postCollision(Item* item) override;    // empty
    void exit(Item* item) override;             // empty
};

/** The coin falls, bounces until it settles, and is then got if m_GetOnLand. */
class Fall : public ItemState {
public:
    Fall(const char* name, s32 id);
    void enter(Item* item) override;
    void update(Item* item) override;
    void postCollision(Item* item) override;    // empty
    void exit(Item* item) override;             // empty
};

/** The coin that was got hops up and goes away. */
class Get : public ItemState {
public:
    Get(const char* name, s32 id);
    void enter(Item* item) override;
    void update(Item* item) override;
    void postCollision(Item* item) override;    // empty
    void exit(Item* item) override;             // empty
};

/** Nothing yet: the item waits for Init. */
class Idle : public ItemState {
public:
    Idle(const char* name, s32 id);
    void enter(Item* item) override;            // empty
    void update(Item* item) override;           // empty
    void postCollision(Item* item) override;    // empty
    void exit(Item* item) override;             // empty
};

/** The item's model loads. */
class Init : public ItemState {
public:
    Init(const char* name, s32 id);
    void enter(Item* item) override;
    void update(Item* item) override;
    void postCollision(Item* item) override;    // empty
    void exit(Item* item) override;

    s32 m_Step;  // 0x50: INIT_STEP_*, set by enter (the constructor leaves it)
};
static_assert(sizeof(Init) == 0x58, "Init layout");
static_assert(offsetof(Init, m_Step) == 0x50, "Init layout");

/** The item is shown. */
class Main : public ItemState {
public:
    Main(const char* name, s32 id);
    void enter(Item* item) override;            // empty
    void update(Item* item) override;           // empty
    void postCollision(Item* item) override;    // empty
    void exit(Item* item) override;             // empty
};

}  // namespace state
}  // namespace item
}  // namespace btl
}  // namespace wld
