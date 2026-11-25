// A partner's Landing state (wld::fld::party::state::Landing).

#include "wld/fld/party/state.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Landing::Landing(const char* name, s32 id) : State(name, id) {}

void Landing::exit(Party* party) {}

void Landing::postCollision(Party* party) {
    party->postCollisionCommon();
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
