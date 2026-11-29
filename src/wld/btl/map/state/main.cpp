// The Main state of the battle map (wld::btl::map::state::Main).

#include "wld/btl/map/state.h"

namespace wld {
namespace btl {
namespace map {
namespace state {

Main::Main(const char* name, s32 id) : MapState(name, id) {}

void Main::enter(Map* map) {
    if (map->m_ScriptRes.get() != nullptr) {
        map->m_ActionScripts.run(MAP_ACTION_MAIN, 0x80);
    }
}

void Main::update(Map* map) {}

void Main::postCollision(Map* map) {}

void Main::exit(Map* map) {}

}  // namespace state
}  // namespace map
}  // namespace btl
}  // namespace wld
