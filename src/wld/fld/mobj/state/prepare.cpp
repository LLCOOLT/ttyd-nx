// A map object's Prepare state (wld::fld::mobj::state::Prepare).

#include "wld/fld/mobj/state.h"

namespace wld {
namespace fld {
namespace mobj {
namespace state {

Prepare::Prepare(const char* name, s32 id) : MobjState(name, id) {}

/** Once no action script runs, runs the object's init and main functions and goes to Wait. */
void Prepare::update(Mobj* mobj) {
    if (mobj->m_ActionScripts.isBusy()) {
        return;
    }
    mobj->runInit();
    mobj->runMain();
    mobj->changeState(MOBJ_STATE_WAIT);
    mobj->changeState(MOBJ_STATE_WAIT);
}

void Prepare::exit(Mobj* mobj) {
    mobj->m_StateReady = true;
}

}  // namespace state
}  // namespace mobj
}  // namespace fld
}  // namespace wld
