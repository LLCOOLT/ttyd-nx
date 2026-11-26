// The Init state of a battle item (wld::btl::item::state::Init).

#include "wld/btl/item/state.h"

namespace wld {
namespace btl {
namespace item {
namespace state {

Init::Init(const char* name, s32 id) : ItemState(name, id) {}

void Init::enter(Item* item) {
    m_Step = 0;
}

// Incomplete: the setup of the item and the change to the next state are not written yet.
void Init::update(Item* item) {}

void Init::postCollision(Item* item) {}

void Init::exit(Item* item) {
    item->m_StateReady = true;
}

}  // namespace state
}  // namespace item
}  // namespace btl
}  // namespace wld
