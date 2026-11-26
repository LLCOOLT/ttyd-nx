// The battle map's state machine (wld::btl::map::MapStateManager).

#include <memory>

#include "wld/btl/map/state.h"

namespace wld {
namespace btl {
namespace map {

MapStateManager::MapStateManager(Map* map)
    : StateManager(map, MAP_STATE_NUM), m_Map(map) {
    m_States[MAP_STATE_IDLE] = std::make_unique<state::Idle>("Idle", MAP_STATE_IDLE);
    m_States[MAP_STATE_INIT] = std::make_unique<state::Init>("Init", MAP_STATE_INIT);
    m_States[MAP_STATE_MAIN] = std::make_unique<state::Main>("Main", MAP_STATE_MAIN);
    change(MAP_STATE_IDLE);
}

MapStateManager::~MapStateManager() {}

}  // namespace map
}  // namespace btl
}  // namespace wld
