#pragma once

// The script types item::HandleIterator and item::HandleList (RTTI wld::fld::item::HandleIterator,
// wld::fld::item::HandleList): wld::chr's, for the items of the field.

#include <list>

#include "types.h"
#include "wld/chr/handle_list.h"
#include "wld/fld/item/item.h"

namespace wld {
namespace fld {
namespace item {

/** The script type for a walk over a list of items. */
class HandleIterator : public chr::HandleIterator {
public:
    HandleIterator() {}
    Item* get() const override { return static_cast<Item*>(**this); }

    ItemHandle GetHandle() { return ItemHandle(get()); }
};

/** The script type for a list of items. */
class HandleList : public chr::HandleList {
public:
    explicit HandleList(const std::list<chr::Chr*>& list) : chr::HandleList(list) {}
    Item* getFront() const override { return static_cast<Item*>(front()); }
    Item* getBack() const override { return static_cast<Item*>(back()); }

    ItemHandle getFrontHandle() { return ItemHandle(getFront()); }
    ItemHandle getBackHandle() { return ItemHandle(getBack()); }
};

}  // namespace item
}  // namespace fld
}  // namespace wld
