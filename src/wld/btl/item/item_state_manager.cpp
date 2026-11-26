// A battle item's state machine (wld::btl::item::ItemStateManager).

#include <memory>

#include "wld/btl/item/state.h"

namespace wld {
namespace btl {
namespace item {

ItemStateManager::ItemStateManager(Item* item)
    : StateManager(item, ITEM_STATE_NUM), m_Item(item) {
    m_States[ITEM_STATE_IDLE] = std::make_unique<state::Idle>("Idle", ITEM_STATE_IDLE);
    m_States[ITEM_STATE_INIT] = std::make_unique<state::Init>("Init", ITEM_STATE_INIT);
    m_States[ITEM_STATE_MAIN] = std::make_unique<state::Main>("Main", ITEM_STATE_MAIN);
    m_States[ITEM_STATE_FALL] = std::make_unique<state::Fall>("Fall", ITEM_STATE_FALL);
    m_States[ITEM_STATE_GET] = std::make_unique<state::Get>("Get", ITEM_STATE_GET);
    m_States[ITEM_STATE_BOUND] = std::make_unique<state::Bound>("Bound", ITEM_STATE_BOUND);
    change(ITEM_STATE_IDLE);
}

ItemStateManager::~ItemStateManager() {}

}  // namespace item
}  // namespace btl
}  // namespace wld
