// A field item's state machine (wld::fld::item::ItemStateManager).

#include <memory>

#include "wld/fld/item/state.h"

// Kept (possibly original): instantiated here, the file that has the code in the game.
template class wld::base::StateManager<wld::fld::item::Item, wld::fld::item::ItemStateId>;

namespace wld {
namespace fld {
namespace item {

ItemStateManager::ItemStateManager(Item* item) : StateManager(item, ITEM_STATE_NUM) {
    m_Item = item;
    m_States[ITEM_STATE_ENTRY_WAIT] = std::make_unique<state::EntryWait>("EntryWait", ITEM_STATE_ENTRY_WAIT);
    m_States[ITEM_STATE_WAIT_ORDER] = std::make_unique<state::WaitOrder>("WaitOrder", ITEM_STATE_WAIT_ORDER);
    m_States[ITEM_STATE_ENTRY] = std::make_unique<state::Entry>("Entry", ITEM_STATE_ENTRY);
    m_States[ITEM_STATE_BOUND] = std::make_unique<state::Bound>("Bound", ITEM_STATE_BOUND);
    m_States[ITEM_STATE_ESCAPE_BOUND] = std::make_unique<state::EscapeBound>("EscapeBound", ITEM_STATE_ESCAPE_BOUND);
    m_States[ITEM_STATE_FALL] = std::make_unique<state::Fall>("Fall", ITEM_STATE_FALL);
    m_States[ITEM_STATE_RISE] = std::make_unique<state::Rise>("Rise", ITEM_STATE_RISE);
    m_States[ITEM_STATE_WATER_FALL] = std::make_unique<state::WaterFall>("WaterFall", ITEM_STATE_WATER_FALL);
    m_States[ITEM_STATE_WAIT] = std::make_unique<state::Wait>("Wait", ITEM_STATE_WAIT);
    m_States[ITEM_STATE_REACTION] = std::make_unique<state::Reaction>("Reaction", ITEM_STATE_REACTION);
    m_States[ITEM_STATE_AROUND_REACTION] = std::make_unique<state::AroundReaction>("AroundReaction", ITEM_STATE_AROUND_REACTION);
    m_States[ITEM_STATE_GET_ACTION] = std::make_unique<state::GetAction>("GetAction", ITEM_STATE_GET_ACTION);
    m_States[ITEM_STATE_GET_QUICK] = std::make_unique<state::GetQuick>("GetQuick", ITEM_STATE_GET_QUICK);
    m_States[ITEM_STATE_NO_TOUCH_GET_QUICK] = std::make_unique<state::NoTouchGetQuick>("NoTouchGetQuick", ITEM_STATE_NO_TOUCH_GET_QUICK);
    m_States[ITEM_STATE_PAUSE] = std::make_unique<state::Pause>("Pause", ITEM_STATE_PAUSE);
    m_States[ITEM_STATE_ZOMBIE] = std::make_unique<state::Zombie>("Zombie", ITEM_STATE_ZOMBIE);
    m_States[ITEM_STATE_OUT_SIDE_CONTROL] = std::make_unique<state::OutSideControl>("OutSideControl", ITEM_STATE_OUT_SIDE_CONTROL);
    change(ITEM_STATE_ENTRY_WAIT);
}

ItemStateManager::~ItemStateManager() {}

}  // namespace item
}  // namespace fld
}  // namespace wld
