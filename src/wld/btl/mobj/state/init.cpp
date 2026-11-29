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

// 0x710079d984
void Init::update(Mobj* mobj) {
    if (m_Step != 0) {
        return;
    }
    if (!mobj->m_ModelLoads.m_Set->isDone()) {
        return;
    }
    mobj->setup();
    mobj->show();
    mobj->m_StateManager.change(static_cast<MobjStateId>(mobj->m_NextState));
}

void Init::postCollision(Mobj* mobj) {}

void Init::exit(Mobj* mobj) {
    mobj->m_StateReady = true;
}


}  // namespace state
}  // namespace mobj
}  // namespace btl
}  // namespace wld
