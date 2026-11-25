// A map object's Prepare state (wld::fld::mobj::state::Prepare).

#include "wld/fld/mobj/state.h"

namespace wld {
namespace fld {
namespace mobj {
namespace state {

Prepare::Prepare(const char* name, s32 id) : State(name, id) {}

void Prepare::exit(Mobj* mobj) {
    mobj->m_StateReady = true;
}

}  // namespace state
}  // namespace mobj
}  // namespace fld
}  // namespace wld
