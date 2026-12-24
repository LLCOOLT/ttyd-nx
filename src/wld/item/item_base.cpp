// The base of the field's and the battle's items (wld::item::ItemBase).

#include "wld/item/item_base.h"

namespace wld {
namespace item {

void ItemBase::updateModel() {
    if (m_UpdateEnabled) {
        Chr::updateModel();
    }
}

void ItemBase::updateMove() {
    if (m_UpdateEnabled) {
        Chr::updateMove();
    }
}

void ItemBase::updateHit() {
    if (m_UpdateEnabled) {
        Chr::updateHit();
    }
}

}  // namespace item
}  // namespace wld
