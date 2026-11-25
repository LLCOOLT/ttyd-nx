// A partner's Dash state (wld::fld::party::state::Dash).

#include "wld/fld/party/state.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Dash::Dash(const char* name, s32 id) : State(name, id) {}

void Dash::exit(Party* party) {}

void Dash::postCollision(Party* party) {
    party->postCollisionCommon();
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
