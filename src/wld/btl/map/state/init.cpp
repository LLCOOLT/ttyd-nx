// The Init state of the battle map (wld::btl::map::state::Init).

#include "wld/btl/map/state.h"

namespace wld {
namespace btl {
namespace map {
namespace state {

Init::Init(const char* name, s32 id) : MapState(name, id), m_Step(0) {}

void Init::enter(Map* map) {
    m_Step = 0;
}

// Incomplete: the setup of the map and the change to the next state are not written yet.
void Init::update(Map* map) {}

void Init::postCollision(Map* map) {}

void Init::exit(Map* map) {
    map->m_InitDone = true;
}

}  // namespace state
}  // namespace map
}  // namespace btl
}  // namespace wld
