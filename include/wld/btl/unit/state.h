#pragma once

// The states of a battle unit's model's state machine (RTTI wld::btl::unit::state::*, each derived from
// wld::btl::unit::ModelState, a wld::base::State<wld::btl::unit::Model>). The state manager's constructor
// creates them; only the members their methods use are mapped.

#include "nn/os/os_Tick.h"
#include "types.h"
#include "wld/base/state.h"
#include "wld/btl/unit/model.h"

namespace wld {
namespace btl {
namespace unit {

/**
 * What the states of a battle unit's model derive from (RTTI wld::btl::unit::ModelState; it has no vtable
 * of its own).
 */
class ModelState : public base::State<Model> {
public:
    ModelState(const char* name, s32 id) : State(name, id) {}
};

// The tick the current frame started at.
extern nn::os::Tick g_FrameStartTick;
// The most models the battle sets up in a frame (units', items' and the map's), and the time of the frame in
// nanoseconds (10 ms) after which it sets up no more. Names invented.
const s32 MODEL_SETUP_MAX = 100;
const s64 MODEL_SETUP_TIME = 10000000;

namespace state {

/** Nothing yet: the model waits for Init. */
class Idle : public ModelState {
public:
    Idle(const char* name, s32 id);
    ~Idle() override;                           // empty
    void enter(Model* model) override;          // empty
    void update(Model* model) override;         // empty
    void postCollision(Model* model) override;  // empty
    void exit(Model* model) override;           // empty
};

/** Waits for the model's files, then sets it up and changes to Model::m_NextState. */
class Init : public ModelState {
public:
    Init(const char* name, s32 id);
    void enter(Model* model) override;
    void update(Model* model) override;
    void postCollision(Model* model) override;  // empty
    void exit(Model* model) override;

    s32 m_Step;  // 0x50: set to 0 by enter (the constructor leaves it)
};
static_assert(sizeof(Init) == 0x58, "Init layout");
static_assert(offsetof(Init, m_Step) == 0x50, "Init layout");

/** The model is shown and follows its part. */
class Main : public ModelState {
public:
    Main(const char* name, s32 id);
    void enter(Model* model) override;          // empty
    void update(Model* model) override;         // empty
    void postCollision(Model* model) override;  // empty
    void exit(Model* model) override;           // empty
};

}  // namespace state
}  // namespace unit
}  // namespace btl
}  // namespace wld
