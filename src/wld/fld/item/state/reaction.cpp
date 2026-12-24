// A field item's Reaction state (wld::fld::item::state::Reaction).

#include "gfx/anim/anim_set.h"
#include "sys/system.h"
#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

Reaction::Reaction(const char* name, s32 id) : ItemState(name, id) {}

/** Plays the get animation, unless the item has a get event. */
void Reaction::enter(Item* item) {
    if (!item->m_GetEventName.empty()) {
        return;
    }
    as::Context* event = item->m_GetEvent.get();
    if (event != nullptr && event->m_State == as::Context::STATE_RUNNING) {
        return;
    }
    item->changeAnime("取得", 0, 0.0f, false, false);
}

/** Ends the item once the animation is over, unless it has a get event. */
void Reaction::update(Item* item) {
    if (!item->m_GetEventName.empty()) {
        return;
    }
    gfx::ModelAnim* anim = item->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    if (anim != nullptr && !anim->isEnd() && item->isVisible()) {
        return;
    }
    item->m_StateManager->change(ITEM_STATE_ZOMBIE);
}

/** Removes the item once its get event is over. */
void Reaction::postCollision(Item* item) {
    if (item->m_GetEventName.empty()) {
        return;
    }
    as::Context* event = item->m_GetEvent.get();
    if (event != nullptr && event->m_State == as::Context::STATE_RUNNING) {
        return;
    }
    if (item->m_ItemGetFlagTaken) {
        item->m_ItemGetFlagTaken = false;
        sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_ITEMGET;
    }
    item->m_StatusFlags |= chr::STATUS_REMOVABLE;
}

void Reaction::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
