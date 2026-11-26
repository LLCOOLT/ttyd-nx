// A partner's Fall state (wld::fld::party::state::Fall).

#include <cstring>

#include "wld/fld/party/state.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Fall::Fall(const char* name, s32 id) : State(name, id), m_Time(0.0f), m_AnimeTime(0.0f), m_ChangeAnime(false) {}

void Fall::postCollision(Party* party) {
    if (!party->isDrawn()) {
        return;
    }
    party->changeState(std::strcmp(party->m_Name, "P_KPAO") == 0 ? STATE_LANDING : STATE_STAY);
}

void Fall::exit(Party* party) {
    if (!party->m_KeepHidden && m_AnimeTime > 4.0f && !party->m_StopRequest.get()) {
        party->updateDispModel(true);
    }
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
