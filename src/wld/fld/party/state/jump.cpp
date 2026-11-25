// A partner's Jump state (wld::fld::party::state::Jump).

#include "wld/fld/party/state.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

Jump::Jump(const char* name, s32 id) : State(name, id) {}

void Jump::exit(Party* party) {}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
