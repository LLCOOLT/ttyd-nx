#pragma once

// The states of a field item's state machine (RTTI wld::fld::item::state::*, each derived from
// wld::base::State<wld::fld::item::Item>). The state manager's constructor (0x710055a6c8) creates them;
// only the members their methods use are mapped.
//
// The first override declared in each class is one the state's file defines (an empty one where
// there is one): it is the key function, which emits the vtable and the deleting destructor there.

#include "types.h"
#include "wld/base/state.h"
#include "wld/fld/item/item.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

class AroundReaction : public base::State<Item> {
public:
    AroundReaction(const char* name, s32 id);
    void enter(Item* item) override;  // 0x71005557b0: empty
    void update(Item* item) override;  // 0x71005557b4: empty
    void postCollision(Item* item) override;  // 0x71005557b8: empty
    void exit(Item* item) override;  // 0x71005557bc: empty
};

class Bound : public base::State<Item> {
public:
    Bound(const char* name, s32 id);
    void exit(Item* item) override;  // 0x7100555c68
    void enter(Item* item) override;  // 0x7100555824
    void update(Item* item) override;  // 0x71005558ac
    void postCollision(Item* item) override;  // 0x710055591c
};

class Entry : public base::State<Item> {
public:
    Entry(const char* name, s32 id);
    void exit(Item* item) override;  // 0x71005560c8
    void enter(Item* item) override;  // 0x7100555ca4
    void update(Item* item) override;  // 0x7100555cf4
    void postCollision(Item* item) override;  // 0x7100555d6c
};

class EntryWait : public base::State<Item> {
public:
    EntryWait(const char* name, s32 id);
    void postCollision(Item* item) override;  // 0x71005561c0: empty
    void exit(Item* item) override;  // 0x71005561c4: empty
    void enter(Item* item) override;  // 0x7100556104
    void update(Item* item) override;  // 0x7100556114
};

class EscapeBound : public base::State<Item> {
public:
    EscapeBound(const char* name, s32 id);
    void exit(Item* item) override;  // 0x71005565a4: empty
    void enter(Item* item) override;  // 0x71005561f0
    void update(Item* item) override;  // 0x71005562f4
    void postCollision(Item* item) override;  // 0x7100556364
};

class Fall : public base::State<Item> {
public:
    Fall(const char* name, s32 id);
    void exit(Item* item) override;  // 0x7100556934
    void enter(Item* item) override;  // 0x71005565d0
    void update(Item* item) override;  // 0x7100556660
    void postCollision(Item* item) override;  // 0x71005566d0

    f32 m_Time;  // 0x50: the time fallen, advanced by the frame time
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(Fall) == 0x58, "Fall layout");
static_assert(offsetof(Fall, m_Time) == 0x50, "Fall layout");

class GetAction : public base::State<Item> {
public:
    GetAction(const char* name, s32 id);
    void enter(Item* item) override;  // 0x7100556970: empty
    void update(Item* item) override;  // 0x7100556974: empty
    void postCollision(Item* item) override;  // 0x7100556978
    void exit(Item* item) override;  // 0x7100556ab8
};

class GetQuick : public base::State<Item> {
public:
    GetQuick(const char* name, s32 id);
    void postCollision(Item* item) override;  // 0x7100556d00: empty
    void exit(Item* item) override;  // 0x7100556d04: empty
    void enter(Item* item) override;  // 0x7100556b30
    void update(Item* item) override;  // 0x7100556c08
};

class NoTouchGetQuick : public base::State<Item> {
public:
    NoTouchGetQuick(const char* name, s32 id);
    void postCollision(Item* item) override;  // 0x7100556f94: empty
    void exit(Item* item) override;  // 0x7100556f98: empty
    void enter(Item* item) override;  // 0x7100556d30
    void update(Item* item) override;  // 0x7100556e8c
};

class OutSideControl : public base::State<Item> {
public:
    OutSideControl(const char* name, s32 id);
    void enter(Item* item) override;  // 0x7100556fc4: empty
    void update(Item* item) override;  // 0x7100556fc8: empty
    void postCollision(Item* item) override;  // 0x7100556fcc: empty
    void exit(Item* item) override;  // 0x7100556fd0: empty
};

class Pause : public base::State<Item> {
public:
    Pause(const char* name, s32 id);
    void enter(Item* item) override;  // 0x7100556ffc: empty
    void update(Item* item) override;  // 0x7100557000: empty
    void postCollision(Item* item) override;  // 0x7100557004: empty
    void exit(Item* item) override;  // 0x7100557008: empty
};

class Reaction : public base::State<Item> {
public:
    Reaction(const char* name, s32 id);
    void exit(Item* item) override;  // 0x7100557248: empty
    void enter(Item* item) override;  // 0x7100557034
    void update(Item* item) override;  // 0x71005570b4
    void postCollision(Item* item) override;  // 0x71005571c4
};

class Rise : public base::State<Item> {
public:
    Rise(const char* name, s32 id);
    void enter(Item* item) override;  // 0x7100557274: empty
    void update(Item* item) override;  // 0x7100557278: empty
    void postCollision(Item* item) override;  // 0x710055727c: empty
    void exit(Item* item) override;  // 0x7100557280: empty
};

class Wait : public base::State<Item> {
public:
    Wait(const char* name, s32 id);
    void postCollision(Item* item) override;  // 0x7100557540: empty
    void exit(Item* item) override;  // 0x7100557544: empty
    void enter(Item* item) override;  // 0x71005572ac
    void update(Item* item) override;  // 0x7100557374
};

class WaitOrder : public base::State<Item> {
public:
    WaitOrder(const char* name, s32 id);
    void enter(Item* item) override;  // 0x7100557570: empty
    void update(Item* item) override;  // 0x7100557574: empty
    void postCollision(Item* item) override;  // 0x7100557578: empty
    void exit(Item* item) override;  // 0x710055757c: empty
};

class WaterFall : public base::State<Item> {
public:
    WaterFall(const char* name, s32 id);
    void postCollision(Item* item) override;  // 0x7100aa6994: empty
    void enter(Item* item) override;  // 0x7100aa68ac
    void update(Item* item) override;  // 0x7100aa6928
    void exit(Item* item) override;  // 0x7100aa6998

    f32 m_StartY;  // 0x50: the height the item entered the state at
    u8 pad_54[0x58 - 0x54];
};
static_assert(sizeof(WaterFall) == 0x58, "WaterFall layout");
static_assert(offsetof(WaterFall, m_StartY) == 0x50, "WaterFall layout");

class Zombie : public base::State<Item> {
public:
    Zombie(const char* name, s32 id);
    void enter(Item* item) override;  // 0x71005575a8: empty
    void postCollision(Item* item) override;  // 0x7100557618: empty
    void exit(Item* item) override;  // 0x710055761c: empty
    void update(Item* item) override;  // 0x71005575ac
};

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
