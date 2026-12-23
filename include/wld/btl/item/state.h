#pragma once

// The states of a battle item's state machine (RTTI wld::btl::item::state::*, each derived from
// wld::btl::item::ItemState, a wld::base::State<wld::btl::item::Item>). The state manager's
// constructor (0x710079d4b0) creates them; only the members their methods use are mapped.

#include "types.h"
#include "wld/base/state.h"
#include "wld/btl/item/item.h"

namespace wld {
namespace btl {
namespace item {

// What the states of a battle item derive from (RTTI wld::btl::item::ItemState; it has no vtable
// of its own).
class ItemState : public base::State<Item> {
public:
    ItemState(const char* name, s32 id) : State(name, id) {}
};

namespace state {

class Bound : public ItemState {
public:
    Bound(const char* name, s32 id);
    void enter(Item* item) override;            // 0x7100799f58
    void update(Item* item) override;           // 0x7100799fd0
    void postCollision(Item* item) override;    // 0x710079a3c0: empty
    void exit(Item* item) override;             // 0x710079a3c4: empty
};

class Fall : public ItemState {
public:
    Fall(const char* name, s32 id);
    void enter(Item* item) override;            // 0x710079a3f4
    void update(Item* item) override;           // 0x710079a450
    void postCollision(Item* item) override;    // 0x710079a79c: empty
    void exit(Item* item) override;             // 0x710079a7a0: empty
};

class Get : public ItemState {
public:
    Get(const char* name, s32 id);
    void enter(Item* item) override;            // 0x710079a7cc
    void update(Item* item) override;           // 0x710079a82c
    void postCollision(Item* item) override;    // 0x710079a9e8: empty
    void exit(Item* item) override;             // 0x710079a9ec: empty
};

class Idle : public ItemState {
public:
    Idle(const char* name, s32 id);
    void enter(Item* item) override;            // 0x710079aa18: empty
    void update(Item* item) override;           // 0x710079aa1c: empty
    void postCollision(Item* item) override;    // 0x710079aa20: empty
    void exit(Item* item) override;             // 0x710079aa24: empty
};

class Init : public ItemState {
public:
    Init(const char* name, s32 id);
    void enter(Item* item) override;            // 0x710079aa50
    void update(Item* item) override;           // 0x710079aa58
    void postCollision(Item* item) override;    // 0x710079ac94: empty
    void exit(Item* item) override;             // 0x710079ac98

    s32 m_Step;  // 0x50: set to 0 by enter (the constructor leaves it)
};
static_assert(sizeof(Init) == 0x58, "Init layout");
static_assert(offsetof(Init, m_Step) == 0x50, "Init layout");

class Main : public ItemState {
public:
    Main(const char* name, s32 id);
    void enter(Item* item) override;            // 0x710079accc: empty
    void update(Item* item) override;           // 0x710079acd0: empty
    void postCollision(Item* item) override;    // 0x710079acd4: empty
    void exit(Item* item) override;             // 0x710079acd8: empty
};

}  // namespace state
}  // namespace item
}  // namespace btl
}  // namespace wld
