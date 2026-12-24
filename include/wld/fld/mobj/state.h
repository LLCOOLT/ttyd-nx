#pragma once

// The states of a map object's state machine (RTTI wld::fld::mobj::state::*, each derived from
// wld::fld::mobj::MobjState, a wld::base::State<wld::fld::mobj::Mobj>). The state manager's constructor creates them.

#include "types.h"
#include "wld/base/state.h"
#include "wld/fld/mobj/mobj.h"

namespace wld {
namespace fld {
namespace mobj {
/**
 * What the states of a map object derive from (RTTI wld::fld::mobj::MobjState; it has no vtable of its own).
 */
class MobjState : public base::State<Mobj> {
public:
    MobjState(const char* name, s32 id) : State(name, id) {}
};

namespace state {

/** A script moves the object. */
class OutSideControl : public MobjState {
public:
    OutSideControl(const char* name, s32 id);
    void enter(Mobj* mobj) override;  // empty
    void update(Mobj* mobj) override;  // empty
    void postCollision(Mobj* mobj) override;  // empty
    void exit(Mobj* mobj) override;  // empty
};

/** Does nothing. */
class Pause : public MobjState {
public:
    Pause(const char* name, s32 id);
    void enter(Mobj* mobj) override;  // empty
    void update(Mobj* mobj) override;  // empty
    void postCollision(Mobj* mobj) override;  // empty
    void exit(Mobj* mobj) override;  // empty
};

/** Runs the object's init and main functions, once none of its action scripts runs. */
class Prepare : public MobjState {
public:
    Prepare(const char* name, s32 id);
    void exit(Mobj* mobj) override;
    void update(Mobj* mobj) override;
};

/** Something hit the object: starts its reaction. */
class Reaction : public MobjState {
public:
    Reaction(const char* name, s32 id);
    void postCollision(Mobj* mobj) override;  // empty
    void exit(Mobj* mobj) override;  // empty
    void enter(Mobj* mobj) override;
    void update(Mobj* mobj) override;
};

/** The object waits to be hit or used. */
class Wait : public MobjState {
public:
    Wait(const char* name, s32 id);
    void enter(Mobj* mobj) override;  // empty
    void update(Mobj* mobj) override;  // empty
    void exit(Mobj* mobj) override;  // empty
    void postCollision(Mobj* mobj) override;
};

/** The object is over: it is removed or turns into the next kind. */
class Zombie : public MobjState {
public:
    Zombie(const char* name, s32 id);
    void enter(Mobj* mobj) override;  // empty
    void postCollision(Mobj* mobj) override;  // empty
    void exit(Mobj* mobj) override;  // empty
    void update(Mobj* mobj) override;
};

}  // namespace state
}  // namespace mobj
}  // namespace fld
}  // namespace wld
