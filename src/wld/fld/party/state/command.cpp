// A partner's Command state (wld::fld::party::state::Command).

#include "wld/fld/party/state.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Command::Command(const char* name, s32 id) : State(name, id) {}

void Command::update(Party* party) {
    if (party->m_HitFootFlag & (1ull << 53)) {
        party->forceCancelAction();
    }
    bool running = player::Player::isRunning(party->m_Command);
    if (player::Player::isRunning(party->m_CancelAction)) {
        running = true;
    }
    if (!(player::GetMario()->m_Flags->action & (player::ACTION_NO_ACT | player::ACTION_PARTY_NO_CALL)) && !running &&
        !player::Player::isRunning(party->m_SubCommand)) {
        party->changeState(STATE_STAY);
    }
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
