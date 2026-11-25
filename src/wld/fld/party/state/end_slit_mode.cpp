// A partner's EndSlitMode state (wld::fld::party::state::EndSlitMode).

#include "wld/fld/party/state.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

EndSlitMode::EndSlitMode(const char* name, s32 id) : State(name, id), m_FacingLeft(false) {}

void EndSlitMode::postCollision(Party* party) {
    party->postCollisionCommon();
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
