// A partner's Stay state (wld::fld::party::state::Stay).

#include "wld/fld/party/state.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Stay::Stay(const char* name, s32 id) : State(name, id) {}

void Stay::postCollision(Party* party) {
    party->postCollisionCommon();
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
