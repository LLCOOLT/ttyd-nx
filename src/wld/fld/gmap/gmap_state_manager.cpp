// The field map's state machine (wld::fld::gmap::GmapStateManager, 0x71005158f8-0x7100515fc0).

#include "wld/fld/gmap/state.h"

// Kept (possibly original): instantiated here, the file that has the code in main.
template class wld::base::StateManager<wld::fld::gmap::Gmap, wld::fld::gmap::GmapStateId>;

namespace wld {
namespace fld {
namespace gmap {

GmapStateManager::GmapStateManager(Gmap* gmap) : StateManager(gmap, GMAP_STATE_NUM) {
    m_Gmap = gmap;
    m_States[GMAP_STATE_IDLE] = std::make_unique<state::Idle>("Idle", GMAP_STATE_IDLE);
    m_States[GMAP_STATE_PREPARE] = std::make_unique<state::Prepare>("Prepare", GMAP_STATE_PREPARE);
    m_States[GMAP_STATE_INIT] = std::make_unique<state::Init>("Init", GMAP_STATE_INIT);
    m_States[GMAP_STATE_MAIN] = std::make_unique<state::Main>("Main", GMAP_STATE_MAIN);
    change(GMAP_STATE_IDLE);
}

GmapStateManager::~GmapStateManager() {}

}  // namespace gmap
}  // namespace fld
}  // namespace wld
