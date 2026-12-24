// A map object's OutSideControl state (wld::fld::mobj::state::OutSideControl).

#include "wld/fld/mobj/state.h"

namespace wld {
namespace fld {
namespace mobj {
namespace state {

OutSideControl::OutSideControl(const char* name, s32 id) : MobjState(name, id) {}

void OutSideControl::enter(Mobj* mobj) {}

void OutSideControl::update(Mobj* mobj) {}

void OutSideControl::postCollision(Mobj* mobj) {}

void OutSideControl::exit(Mobj* mobj) {}

}  // namespace state
}  // namespace mobj
}  // namespace fld
}  // namespace wld
