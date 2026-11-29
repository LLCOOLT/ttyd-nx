// The base of the field's and the battle's items (wld::item::ItemBase).

#include "wld/item/item_base.h"

namespace wld {
namespace item {

// 0x710055b3e8
void ItemBase::updateChildren() {
    if (m_UpdateEnabled) {
        Chr::updateChildren();
    }
}

// 0x710055b3f8
void ItemBase::updateMove() {
    if (m_UpdateEnabled) {
        Chr::updateMove();
    }
}

// 0x710055b408
void ItemBase::updateHit() {
    if (m_UpdateEnabled) {
        Chr::updateHit();
    }
}

}  // namespace item
}  // namespace wld
