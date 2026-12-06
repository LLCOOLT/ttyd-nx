#pragma once

// The item types of the field (RTTI wld::fld::item::action::*, each derived from
// wld::fld::item::Action, declared in wld/fld/item/item.h). The item manager's getType keeps one
// of each as a function-local static: IconAction for the items used at once (coins, hearts and
// the like), KeyItemAction for the important things, PouchAction for the items and badges.

#include "types.h"
#include "wld/fld/item/item.h"

namespace wld {
namespace fld {
namespace item {
namespace action {

class IconAction : public Action {
public:
    bool isGettable(const ItemData* data, s32* unused) override;             // 0x7100554e6c: true
    bool canGet(const ItemData* data, Item* item) override;     // 0x7100554e74
    void onEntry(Item* item) override;                          // 0x7100554ff0
    void startGet(Item* item) override;                         // 0x710055509c
    void onGetFailed(Item* item) override;                      // 0x7100555138: empty
};

class KeyItemAction : public Action {
public:
    bool isGettable(const ItemData* data, s32* unused) override;             // 0x7100555174: true
    bool canGet(const ItemData* data, Item* item) override;     // 0x710055517c
    bool isHeld(const ItemData* data) override;                 // 0x7100555218
    void onEntry(Item* item) override;                          // 0x7100555244
    void startGet(Item* item) override;                         // 0x71005552f0
    void onGetFailed(Item* item) override;                      // 0x710055538c: empty
};

class PouchAction : public Action {
public:
    bool isGettable(const ItemData* data, s32* unused) override;             // 0x71005553b8
    bool canGet(const ItemData* data, Item* item) override;     // 0x71005553cc
    bool isHeld(const ItemData* data) override;                 // 0x7100555480
    void playGetSE(const ItemData* data, bool got, s32 arg2, s32 arg3) override;  // 0x71005556e0
    void onEntry(Item* item) override;                          // 0x71005554ac
    void startGet(Item* item) override;                         // 0x7100555558
    void onGetFailed(Item* item) override;                      // 0x71005555f4
};

}  // namespace action
}  // namespace item
}  // namespace fld
}  // namespace wld
