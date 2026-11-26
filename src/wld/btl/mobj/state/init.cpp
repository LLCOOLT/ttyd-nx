// A battle map object's Init state (wld::btl::mobj::state::Init).

#include "wld/btl/mobj/state.h"

namespace wld {
namespace btl {
namespace mobj {
namespace state {

Init::Init(const char* name, s32 id) : MobjState(name, id) {}

void Init::enter(Mobj* mobj) {
    m_Step = 0;
}

// Incomplete: the setup of the map object (0x740, 0x710079eccc) and the change to the next state
// are not written yet.
void Init::update(Mobj* mobj) {}

void Init::postCollision(Mobj* mobj) {}

void Init::exit(Mobj* mobj) {
    mobj->m_StateReady = true;
}


}  // namespace state
}  // namespace mobj
}  // namespace btl
}  // namespace wld
