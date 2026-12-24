// A partner's Init state (wld::fld::party::state::Init).

#include "wld/fld/party/state.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Init::Init(const char* name, s32 id) : PartyState(name, id) {}

void Init::enter(Party* party) {}

/** Stands once the partner's first scripts are over. */
void Init::update(Party* party) {
    if (party->m_ActionScripts.isBusy()) {
        return;
    }
    party->changeState(STATE_STAY);
}

void Init::postCollision(Party* party) {}

void Init::exit(Party* party) {}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
