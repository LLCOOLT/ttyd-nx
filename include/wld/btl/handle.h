#pragma once

// Handles to the battle's objects, registered as the script types btl::ItemHandle,
// btl::MobjHandle, btl::EffectHandle, btl::ModelHandle and btl::UIHandle (0x20 bytes each; RTTI
// names below). The objects themselves are not mapped yet.

#include "wld/btl/unit/model.h"
#include "wld/handle.h"

namespace wld {
namespace btl {

namespace item {

class Item;

class ItemHandle : public Handle<Item> {
public:
    // The script's ItemHandle::opAssign (0x7100659d9c, member-wise).
    // FAKE: only declared, with hidden visibility, until it is written (the registration takes
    // its address with adrp/add).
    __attribute__((visibility("hidden"))) ItemHandle& operator=(const ItemHandle& other);
};

}  // namespace item

namespace mobj {

class Mobj;

class MobjHandle : public Handle<Mobj> {
public:
    // The script's MobjHandle::opAssign (0x7100659f5c). FAKE: hidden declaration, as above.
    __attribute__((visibility("hidden"))) MobjHandle& operator=(const MobjHandle& other);
};

}  // namespace mobj

namespace effect {

class Effect;

class EffectHandle : public Handle<Effect> {
public:
    // The script's EffectHandle::opAssign (0x710065a17c). FAKE: hidden declaration, as above.
    __attribute__((visibility("hidden"))) EffectHandle& operator=(const EffectHandle& other);
};

}  // namespace effect

namespace ui {

class UIBase;

class UIHandle : public Handle<UIBase> {
public:
    // The script's UIHandle::opAssign (0x710065a37c). FAKE: hidden declaration, as above.
    __attribute__((visibility("hidden"))) UIHandle& operator=(const UIHandle& other);
};

}  // namespace ui

}  // namespace btl
}  // namespace wld
