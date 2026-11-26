// A field item's Entry state (wld::fld::item::state::Entry).

#include "wld/fld/item/state.h"

#include "sys/system.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

Entry::Entry(const char* name, s32 id) : State(name, id) {}

void Entry::enter(Item* item) {
    item->show();
    item->m_EntryStarted = true;
    item->m_EntryStopped = true;
    item->setEntryJump();
    item->setCheckMapWaterSurface(true);
}

void Entry::update(Item* item) {
    if ((sys::GetActiveSystemFlags() & item->m_SystemFlag) != 0 || item->m_EntryStopped) {
        return;
    }
    item->moveForward();
    f32 y = item->m_Position.get_y();
    if (item->m_FallStartY - y > 10000.0f) {
        item->m_StatusFlags |= chr::STATUS_REMOVABLE;
    }
}

void Entry::exit(Item* item) {
    item->setCheckMapWaterSurface(false);
}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
