// The field map's Init state (wld::fld::gmap::state::Init).

#include "wld/fld/gmap/state.h"

namespace wld {
namespace fld {
namespace gmap {
namespace state {

Init::Init(const char* name, GmapStateId id) : State(name, id) {}

void Init::postCollision(Gmap* gmap) {}

void Init::exit(Gmap* gmap) {}

void Init::enter(Gmap* gmap) {
    gmap->m_ActionScripts.run(1, 0x10);
}

void Init::update(Gmap* gmap) {
    if (gmap->m_ActionScripts.isBusy()) {
        return;
    }
    gmap->m_StateManager->change(GMAP_STATE_MAIN);
}

}  // namespace state
}  // namespace gmap
}  // namespace fld
}  // namespace wld
