// The field map's Init state (wld::fld::gmap::state::Init).

#include "wld/fld/gmap/state.h"

#include "wld/fld/constants.h"

namespace wld {
namespace fld {
namespace gmap {
namespace state {

Init::Init(const char* name, GmapStateId id) : GmapState(name, id) {}

void Init::postCollision(Gmap* gmap) {}

void Init::exit(Gmap* gmap) {}

void Init::enter(Gmap* gmap) {
    gmap->m_ActionScripts.run(GMAP_ACTION_START, RUN_CTRL_FIELD_ENV);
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
