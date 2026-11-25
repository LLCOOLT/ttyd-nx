// A partner's Walk state (wld::fld::party::state::Walk).

#include "wld/fld/party/state.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Walk::Walk(const char* name, s32 id) : State(name, id) {}

void Walk::exit(Party* party) {}

void Walk::postCollision(Party* party) {
    party->postCollisionCommon();
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
