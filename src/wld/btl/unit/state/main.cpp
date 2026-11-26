// The Main state of a battle unit's model (wld::btl::unit::state::Main).

#include "wld/btl/unit/state.h"

namespace wld {
namespace btl {
namespace unit {
namespace state {

Main::Main(const char* name, s32 id) : ModelState(name, id) {}

void Main::enter(Model* model) {}

void Main::update(Model* model) {}

void Main::postCollision(Model* model) {}

void Main::exit(Model* model) {}

}  // namespace state
}  // namespace unit
}  // namespace btl
}  // namespace wld
