// A partner's Return state (wld::fld::party::state::Return).

#include "wld/fld/party/state.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Return::Return(const char* name, s32 id) : State(name, id) {}

void Return::postCollision(Party* party) {
    party->postCollisionCommon();
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
