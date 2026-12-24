// A field item's GetQuick state (wld::fld::item::state::GetQuick).

#include "gfx/anim/anim_set.h"
#include "wld/fld/item/state.h"
#include "wld/fld/item/state_inline.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

GetQuick::GetQuick(const char* name, s32 id) : ItemState(name, id) {}

void GetQuick::postCollision(Item* item) {}

void GetQuick::exit(Item* item) {}

/** Plays the get animation ("取得") without the collision, or hides an item that has none. */
void GetQuick::enter(Item* item) {
    // Without a get animation the item just disappears.
    if (!item->m_ModelLoads.hasAnime("取得", item->m_ModelLoads.m_ModelStyle, true)) {
        item->hide();
        return;
    }
    as::Context* event = item->m_GetEvent.get();
    if (event == nullptr || event->m_State != as::Context::STATE_RUNNING) {
        item->changeAnime("取得", 0, 0.0f, false, false);
    }
    item->show();
    item->m_HitShape->m_Enabled = false;
    item->setCheckToHitMap(false);
}

/** Ends the item once the animation is over. */
void GetQuick::update(Item* item) {
    gfx::ModelAnim* anim = item->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    if (anim != nullptr && !anim->isEnd() && item->isVisible()) {
        return;
    }
    item->m_StateManager->change(ITEM_STATE_ZOMBIE);
}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
