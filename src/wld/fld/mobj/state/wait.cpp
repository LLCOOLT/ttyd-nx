// A map object's Wait state (wld::fld::mobj::state::Wait).

#include "wld/fld/mobj/state.h"

namespace wld {
namespace fld {
namespace mobj {
namespace state {

Wait::Wait(const char* name, s32 id) : MobjState(name, id) {}

void Wait::enter(Mobj* mobj) {}

void Wait::update(Mobj* mobj) {}

void Wait::postCollision(Mobj* mobj) {
    if (mobj->canReact()) {
        mobj->directReaction(mobj->m_HitPlaceFlags, false);
    }
}

void Wait::exit(Mobj* mobj) {}

}  // namespace state
}  // namespace mobj
}  // namespace fld
}  // namespace wld
