// A partner's Stay state (wld::fld::party::state::Stay).

#include "as/manager.h"
#include "wld/fld/party/state.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Stay::Stay(const char* name, s32 id) : State(name, id) {}

void Stay::postCollision(Party* party) {
    party->postCollisionCommon();
}

void Stay::exit(Party* party) {
    party->m_StayCount = 0;
    party->m_ReturnCount = 0;
    if (player::Player::isRunning(party->m_StayEvent)) {
        as::g_Manager->stopContext(party->m_StayEvent, true);
        party->m_StayEvent.reset();
    }
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
