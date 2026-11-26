// A battle map object's Main state (wld::btl::mobj::state::Main).

#include "wld/btl/mobj/state.h"

namespace wld {
namespace btl {
namespace mobj {
namespace state {

Main::Main(const char* name, s32 id) : MobjState(name, id) {}

void Main::enter(Mobj* mobj) {}

void Main::update(Mobj* mobj) {}

void Main::postCollision(Mobj* mobj) {}

void Main::exit(Mobj* mobj) {}


}  // namespace state
}  // namespace mobj
}  // namespace btl
}  // namespace wld
