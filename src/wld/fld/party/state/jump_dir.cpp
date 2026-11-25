// A partner's JumpDir state (wld::fld::party::state::JumpDir).

#include "wld/fld/party/state.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

JumpDir::JumpDir(const char* name, s32 id) : State(name, id) {}

void JumpDir::exit(Party* party) {}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
