// A field item's NoTouchGetQuick state (wld::fld::item::state::NoTouchGetQuick).

#include "gfx/anim/anim_set.h"
#include "wld/fld/item/state.h"
#include "wld/fld/item/state_inline.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

NoTouchGetQuick::NoTouchGetQuick(const char* name, s32 id) : ItemState(name, id) {}

void NoTouchGetQuick::postCollision(Item* item) {}

void NoTouchGetQuick::exit(Item* item) {}

/** Plays the get animation or hides the item, which is got at once without a touch. */
void NoTouchGetQuick::enter(Item* item) {
    if (item->m_ModelLoads.hasAnime("取得", item->m_ModelLoads.m_ModelStyle, true)) {
        item->changeAnime("取得", 0, 0.0f, false, false);
        item->show();
        item->m_HitShape->m_Enabled = false;
        item->setCheckToHitMap(false);
    } else {
        item->hide();
    }
    // The item is got at once, without Mario touching it.
    if (CanGetNow(item)) {
        GetByTouch(item);
    }
}

/** Ends the item with the get effect once the animation is over. */
void NoTouchGetQuick::update(Item* item) {
    gfx::ModelAnim* anim = item->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    if (anim != nullptr && !anim->isEnd() && item->isVisible()) {
        return;
    }
    item->playGetEffect(true, false);
    item->m_StateManager->change(ITEM_STATE_ZOMBIE);
}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
