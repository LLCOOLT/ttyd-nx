// A partner's Init state (wld::fld::party::state::Init).

#include "wld/fld/party/state.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Init::Init(const char* name, s32 id) : State(name, id) {}

void Init::enter(Party* party) {}

void Init::postCollision(Party* party) {}

void Init::exit(Party* party) {}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
