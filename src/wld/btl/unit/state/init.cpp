// The Init state of a battle unit's model (wld::btl::unit::state::Init).

#include "wld/btl/unit/state.h"

namespace wld {
namespace btl {
namespace unit {
namespace state {

Init::Init(const char* name, s32 id) : ModelState(name, id) {}

void Init::enter(Model* model) {
    m_Step = 0;
}

// Incomplete: the throttled setup of the model (0x740, 0x71007a0f78) and the change to the next state are not written yet.
void Init::update(Model* model) {}

void Init::postCollision(Model* model) {}

void Init::exit(Model* model) {
    model->m_StateReady = true;
}

}  // namespace state
}  // namespace unit
}  // namespace btl
}  // namespace wld
