// A partner's BeginSlitMode state (wld::fld::party::state::BeginSlitMode).

#include "wld/fld/party/state.h"

namespace wld {
namespace fld {
namespace party {
namespace state {

BeginSlitMode::BeginSlitMode(const char* name, s32 id) : State(name, id), m_Finished(false) {}

}  // namespace state
}  // namespace party
}  // namespace fld
}  // namespace wld
