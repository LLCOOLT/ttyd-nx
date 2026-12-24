#pragma once

// Handles to the battle's objects, registered as the script types btl::ItemHandle, btl::MobjHandle,
// btl::EffectHandle, btl::ModelHandle and btl::UIHandle (0x20 bytes each).

#include "wld/btl/unit/model.h"
#include "wld/handle.h"

namespace wld {
namespace btl {

namespace item {

class Item;

/** A handle to a battle item. */
class ItemHandle : public Handle<Item> {
public:
    ItemHandle() {}
    /** Names `object` (defined inline where Item is complete). */
    explicit ItemHandle(Item* object);
    // FAKE: defined in src/wld/fld/mobj/mobj.cpp, which makes this file reach the vtable as the original
    // does.
    virtual ~ItemHandle();
    /** The script's ItemHandle::opAssign (member-wise). */
    ItemHandle& operator=(const ItemHandle& other) = default;
};

}  // namespace item

namespace mobj {

class Mobj;

/** A handle to a battle map object. */
class MobjHandle : public Handle<Mobj> {
public:
    MobjHandle() {}
    /** Names `object` (defined inline where Mobj is complete). */
    explicit MobjHandle(Mobj* object);
    // FAKE: defined in src/wld/fld/mobj/mobj.cpp, which makes this file reach the vtable as the original
    // does.
    virtual ~MobjHandle();
    /** The script's MobjHandle::opAssign (member-wise). */
    MobjHandle& operator=(const MobjHandle& other) = default;
};

}  // namespace mobj

namespace effect {

class Effect;

/** A handle to a battle effect. */
class EffectHandle : public Handle<Effect> {
public:
    EffectHandle() {}
    /** Names `object` (defined inline where Effect is complete). */
    explicit EffectHandle(Effect* object);
    // FAKE: defined in src/wld/fld/mobj/mobj.cpp, which makes this file reach the vtable as the original
    // does.
    virtual ~EffectHandle();
    /** The script's EffectHandle::opAssign (member-wise). */
    EffectHandle& operator=(const EffectHandle& other) = default;
};

}  // namespace effect

namespace ui {

class UIBase;

/** A handle to a part of the battle's UI. */
class UIHandle : public Handle<UIBase> {
public:
    UIHandle() {}
    /** Names `object` (defined inline where UIBase is complete). */
    explicit UIHandle(UIBase* object);
    /** The script's UIHandle::opAssign (member-wise). */
    UIHandle& operator=(const UIHandle& other) = default;
};

}  // namespace ui

}  // namespace btl
}  // namespace wld
