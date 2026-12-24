#pragma once

// The item types of the field (RTTI wld::fld::item::action::*, each derived from
// wld::fld::item::Action, declared in wld/fld/item/item.h). The item manager's getAction keeps one
// of each as a function-local static: IconAction for the items used at once (coins, hearts and
// the like), KeyItemAction for the important things, PouchAction for the items and badges.

#include "types.h"
#include "wld/fld/item/item.h"

namespace wld {
namespace fld {
namespace item {
namespace action {

/** An item that works at once when it is touched: a heart, a flower, a coin. */
class IconAction : public Action {
public:
    bool isGettable(const ItemData* data, s32* unused) override;             // true
    bool canGet(const ItemData* data, Item* item) override;
    void onEntry(Item* item) override;
    void startGet(Item* item) override;
    void onGetFailed(Item* item) override;                      // empty
};

/** An important item. */
class KeyItemAction : public Action {
public:
    bool isGettable(const ItemData* data, s32* unused) override;             // true
    bool canGet(const ItemData* data, Item* item) override;
    bool isHeld(const ItemData* data) override;
    void onEntry(Item* item) override;
    void startGet(Item* item) override;
    void onGetFailed(Item* item) override;                      // empty
};

/** An item that goes into the pouch, if it has room. */
class PouchAction : public Action {
public:
    bool isGettable(const ItemData* data, s32* unused) override;
    bool canGet(const ItemData* data, Item* item) override;
    bool isHeld(const ItemData* data) override;
    void playGetSE(const ItemData* data, bool got, s32, s32) override;
    void onEntry(Item* item) override;
    void startGet(Item* item) override;
    void onGetFailed(Item* item) override;
};

}  // namespace action
}  // namespace item
}  // namespace fld
}  // namespace wld
