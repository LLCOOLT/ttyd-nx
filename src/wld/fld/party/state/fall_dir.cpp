// A partner's FallDir state (wld::fld::party::state::FallDir).

#include "wld/fld/party/state.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

FallDir::FallDir(const char* name, s32 id) : State(name, id), m_Time(0.0f) {}

void FallDir::exit(Party* party) {
    if (party->m_KeepHidden) {
        return;
    }
    party->updateDispModel(true);
}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
