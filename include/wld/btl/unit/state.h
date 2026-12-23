#pragma once

// The states of a battle unit's model's state machine (RTTI wld::btl::unit::state::*, each derived from
// wld::btl::unit::ModelState, a wld::base::State<wld::btl::unit::Model>). The state manager's
// constructor (0x71007a3324) creates them; only the members their methods use are mapped.

#include "nn/os/os_Tick.h"
#include "types.h"
#include "wld/base/state.h"
#include "wld/btl/unit/model.h"

namespace wld {
namespace btl {
namespace unit {

// What the states of a battle unit's model derive from (RTTI wld::btl::unit::ModelState; it has no vtable
// of its own).
class ModelState : public base::State<Model> {
public:
    ModelState(const char* name, s32 id) : State(name, id) {}
};

// The tick the current frame started at (0x7102557b40): the models' Init state sets up no more
// models once 10 ms of the frame have passed.
extern nn::os::Tick g_FrameStartTick;

namespace state {

class Idle : public ModelState {
public:
    Idle(const char* name, s32 id);
    ~Idle() override;                           // 0x71007a31ac: empty
    void enter(Model* model) override;          // 0x71007a3174: empty
    void update(Model* model) override;         // 0x71007a3178: empty
    void postCollision(Model* model) override;  // 0x71007a317c: empty
    void exit(Model* model) override;           // 0x71007a3180: empty
};

class Init : public ModelState {
public:
    Init(const char* name, s32 id);
    void enter(Model* model) override;          // 0x71007a31b0
    void update(Model* model) override;         // 0x71007a31b8
    void postCollision(Model* model) override;  // 0x71007a32b4: empty
    void exit(Model* model) override;           // 0x71007a32b8

    s32 m_Step;  // 0x50: set to 0 by enter (the constructor leaves it)
};
static_assert(sizeof(Init) == 0x58, "Init layout");
static_assert(offsetof(Init, m_Step) == 0x50, "Init layout");

class Main : public ModelState {
public:
    Main(const char* name, s32 id);
    void enter(Model* model) override;          // 0x71007a32ec: empty
    void update(Model* model) override;         // 0x71007a32f0: empty
    void postCollision(Model* model) override;  // 0x71007a32f4: empty
    void exit(Model* model) override;           // 0x71007a32f8: empty
};

}  // namespace state
}  // namespace unit
}  // namespace btl
}  // namespace wld
