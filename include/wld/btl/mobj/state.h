#pragma once

// The states of a battle map object's state machine (RTTI wld::btl::mobj::state::*, each derived
// from wld::btl::mobj::MobjState, a wld::base::State<wld::btl::mobj::Mobj>). The state manager's
// constructor (0x71007a0364) creates them; only the members their methods use are mapped.

#include "types.h"
#include "wld/base/state.h"
#include "wld/btl/mobj/mobj.h"

namespace wld {
namespace btl {
namespace mobj {

// What the states of a battle map object derive from (RTTI wld::btl::mobj::MobjState; it has no
// vtable of its own).
class MobjState : public base::State<Mobj> {
public:
    MobjState(const char* name, s32 id) : State(name, id) {}
};

namespace state {

class Idle : public MobjState {
public:
    Idle(const char* name, s32 id);
    ~Idle() override;                         // 0x710079d950: empty
    void enter(Mobj* mobj) override;          // 0x710079d940: empty
    void update(Mobj* mobj) override;         // 0x710079d944: empty
    void postCollision(Mobj* mobj) override;  // 0x710079d948: empty
    void exit(Mobj* mobj) override;           // 0x710079d94c: empty
};

class Init : public MobjState {
public:
    Init(const char* name, s32 id);
    void enter(Mobj* mobj) override;          // 0x710079d97c
    void update(Mobj* mobj) override;         // 0x710079d984
    void postCollision(Mobj* mobj) override;  // 0x710079da34: empty
    void exit(Mobj* mobj) override;           // 0x710079da38

    s32 m_Step;  // 0x50: set to 0 by enter (the constructor leaves it)
};
static_assert(sizeof(Init) == 0x58, "Init layout");
static_assert(offsetof(Init, m_Step) == 0x50, "Init layout");

class Main : public MobjState {
public:
    Main(const char* name, s32 id);
    void enter(Mobj* mobj) override;          // 0x710079da6c: empty
    void update(Mobj* mobj) override;         // 0x710079da70: empty
    void postCollision(Mobj* mobj) override;  // 0x710079da74: empty
    void exit(Mobj* mobj) override;           // 0x710079da78: empty
};

}  // namespace state
}  // namespace mobj
}  // namespace btl
}  // namespace wld
