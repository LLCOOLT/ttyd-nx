#pragma once

// The states of a field item's state machine (RTTI wld::fld::item::state::*, each derived from
// wld::base::State<wld::fld::item::Item>). The state manager's constructor creates them.

#include "types.h"
#include "wld/base/state.h"
#include "wld/fld/item/item.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

/** Does nothing. */
class AroundReaction : public base::State<Item> {
public:
    AroundReaction(const char* name, s32 id);
    void enter(Item* item) override;  // empty
    void update(Item* item) override;  // empty
    void postCollision(Item* item) override;  // empty
    void exit(Item* item) override;  // empty
};

/** The item bounces on the floor. */
class Bound : public base::State<Item> {
public:
    Bound(const char* name, s32 id);
    void exit(Item* item) override;
    void enter(Item* item) override;
    void update(Item* item) override;
    void postCollision(Item* item) override;
};

/** The item jumps out of its block. */
class Entry : public base::State<Item> {
public:
    Entry(const char* name, s32 id);
    void exit(Item* item) override;
    void enter(Item* item) override;
    void update(Item* item) override;
    void postCollision(Item* item) override;
};

/** The item waits some frames before it appears. */
class EntryWait : public base::State<Item> {
public:
    EntryWait(const char* name, s32 id);
    void postCollision(Item* item) override;  // empty
    void exit(Item* item) override;  // empty
    void enter(Item* item) override;
    void update(Item* item) override;
};

/** The item bounces away from Mario and vanishes in time. */
class EscapeBound : public base::State<Item> {
public:
    EscapeBound(const char* name, s32 id);
    void exit(Item* item) override;  // empty
    void enter(Item* item) override;
    void update(Item* item) override;
    void postCollision(Item* item) override;
};

/** The item falls. */
class Fall : public base::State<Item> {
public:
    Fall(const char* name, s32 id);
    void exit(Item* item) override;
    void enter(Item* item) override;
    void update(Item* item) override;
    void postCollision(Item* item) override;

    f32 m_Time;  // 0x50: the time fallen, advanced by the frame time
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(Fall) == 0x58, "Fall layout");
static_assert(offsetof(Fall, m_Time) == 0x50, "Fall layout");

/** Mario holds the item up: waits for the get event. */
class GetAction : public base::State<Item> {
public:
    GetAction(const char* name, s32 id);
    void enter(Item* item) override;  // empty
    void update(Item* item) override;  // empty
    void postCollision(Item* item) override;
    void exit(Item* item) override;
};

/** The item was got: plays its get animation. */
class GetQuick : public base::State<Item> {
public:
    GetQuick(const char* name, s32 id);
    void postCollision(Item* item) override;  // empty
    void exit(Item* item) override;  // empty
    void enter(Item* item) override;
    void update(Item* item) override;
};

/** The item is got at once, without a touch. */
class NoTouchGetQuick : public base::State<Item> {
public:
    NoTouchGetQuick(const char* name, s32 id);
    void postCollision(Item* item) override;  // empty
    void exit(Item* item) override;  // empty
    void enter(Item* item) override;
    void update(Item* item) override;
};

/** A script moves the item. */
class OutSideControl : public base::State<Item> {
public:
    OutSideControl(const char* name, s32 id);
    void enter(Item* item) override;  // empty
    void update(Item* item) override;  // empty
    void postCollision(Item* item) override;  // empty
    void exit(Item* item) override;  // empty
};

/** Does nothing. */
class Pause : public base::State<Item> {
public:
    Pause(const char* name, s32 id);
    void enter(Item* item) override;  // empty
    void update(Item* item) override;  // empty
    void postCollision(Item* item) override;  // empty
    void exit(Item* item) override;  // empty
};

/** The item was got: plays its get animation, or leaves it to the get event. */
class Reaction : public base::State<Item> {
public:
    Reaction(const char* name, s32 id);
    void exit(Item* item) override;  // empty
    void enter(Item* item) override;
    void update(Item* item) override;
    void postCollision(Item* item) override;
};

/** Does nothing. */
class Rise : public base::State<Item> {
public:
    Rise(const char* name, s32 id);
    void enter(Item* item) override;  // empty
    void update(Item* item) override;  // empty
    void postCollision(Item* item) override;  // empty
    void exit(Item* item) override;  // empty
};

/** The item waits in its place. */
class Wait : public base::State<Item> {
public:
    Wait(const char* name, s32 id);
    void postCollision(Item* item) override;  // empty
    void exit(Item* item) override;  // empty
    void enter(Item* item) override;
    void update(Item* item) override;
};

/** Does nothing: the item waits until it is entered. */
class WaitOrder : public base::State<Item> {
public:
    WaitOrder(const char* name, s32 id);
    void enter(Item* item) override;  // empty
    void update(Item* item) override;  // empty
    void postCollision(Item* item) override;  // empty
    void exit(Item* item) override;  // empty
};

/** The item sinks in water. */
class WaterFall : public base::State<Item> {
public:
    WaterFall(const char* name, s32 id);
    void postCollision(Item* item) override;  // empty
    void enter(Item* item) override;
    void update(Item* item) override;
    void exit(Item* item) override;

    f32 m_StartY;  // 0x50: the height the item entered the state at
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(WaterFall) == 0x58, "WaterFall layout");
static_assert(offsetof(WaterFall, m_StartY) == 0x50, "WaterFall layout");

/** The item is over: it is removed once its event has ended. */
class Zombie : public base::State<Item> {
public:
    Zombie(const char* name, s32 id);
    void enter(Item* item) override;  // empty
    void postCollision(Item* item) override;  // empty
    void exit(Item* item) override;  // empty
    void update(Item* item) override;
};

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
