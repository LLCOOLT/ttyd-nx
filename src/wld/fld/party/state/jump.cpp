// A partner's Jump state (wld::fld::party::state::Jump).

#include <cstring>

#include "wld/fld/party/state.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Jump::Jump(const char* name, s32 id) : State(name, id) {}

void Jump::exit(Party* party) {}

void Jump::postCollision(Party* party) {
    if (!party->isDrawn()) {
        return;
    }
    party->changeState(std::strcmp(party->m_Name, "P_KPAO") == 0 ? STATE_LANDING : STATE_STAY);
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
