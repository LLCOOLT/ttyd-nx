#pragma once

// The states of a map object's state machine (RTTI wld::fld::mobj::state::*, each derived from
// wld::base::State<wld::fld::mobj::Mobj>). The state manager's constructor (0x710056acec) creates them;
// only the members their methods use are mapped.
//
// The first override declared in each class is one the state's file defines (an empty one where
// there is one): it is the key function, which emits the vtable and the deleting destructor there.

#include "types.h"
#include "wld/base/state.h"
#include "wld/fld/mobj/mobj.h"

namespace wld {
namespace fld {
namespace mobj {
namespace state {

class OutSideControl : public base::State<Mobj> {
public:
    OutSideControl(const char* name, s32 id);
    void enter(Mobj* mobj) override;  // 0x7100568218: empty
    void update(Mobj* mobj) override;  // 0x710056821c: empty
    void postCollision(Mobj* mobj) override;  // 0x7100568220: empty
    void exit(Mobj* mobj) override;  // 0x7100568224: empty
};

class Pause : public base::State<Mobj> {
public:
    Pause(const char* name, s32 id);
    void enter(Mobj* mobj) override;  // 0x710056828c: empty
    void update(Mobj* mobj) override;  // 0x7100568290: empty
    void postCollision(Mobj* mobj) override;  // 0x7100568294: empty
    void exit(Mobj* mobj) override;  // 0x7100568298: empty
};

class Prepare : public base::State<Mobj> {
public:
    Prepare(const char* name, s32 id);
    void exit(Mobj* mobj) override;  // 0x7100568440
    void update(Mobj* mobj) override;  // 0x71005682c4
};

class Reaction : public base::State<Mobj> {
public:
    Reaction(const char* name, s32 id);
    void postCollision(Mobj* mobj) override;  // 0x710056874c: empty
    void exit(Mobj* mobj) override;  // 0x7100568750: empty
    void enter(Mobj* mobj) override;  // 0x7100568474
    void update(Mobj* mobj) override;  // 0x7100568534
};

class Wait : public base::State<Mobj> {
public:
    Wait(const char* name, s32 id);
    void enter(Mobj* mobj) override;  // 0x710056877c: empty
    void update(Mobj* mobj) override;  // 0x7100568780: empty
    void exit(Mobj* mobj) override;  // 0x71005687c4: empty
    void postCollision(Mobj* mobj) override;  // 0x7100568784
};

class Zombie : public base::State<Mobj> {
public:
    Zombie(const char* name, s32 id);
    void enter(Mobj* mobj) override;  // 0x71005687f0: empty
    void postCollision(Mobj* mobj) override;  // 0x710056885c: empty
    void exit(Mobj* mobj) override;  // 0x7100568860: empty
    void update(Mobj* mobj) override;  // 0x71005687f4
};

}  // namespace state
}  // namespace mobj
}  // namespace fld
}  // namespace wld
