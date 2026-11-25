// A partner's Stop state (wld::fld::party::state::Stop).

#include "wld/fld/party/state.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Stop::Stop(const char* name, s32 id) : State(name, id), m_SubAnime("") {}

void Stop::postCollision(Party* party) {}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
