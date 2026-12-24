#pragma once

// The world's handles: wld::HandlePtr derives from util::HandlePtr and is the base of every world object a
// handle can name (wld::Object, the battle UI, the field's cases and map links); wld::Handle<T> derives from
// util::Handle<T> and is the base of the script-visible handle types (wld::chr::ChrHandle,
// wld::fld::npc::NpcHandle, ...).

#include "types.h"
#include "util/handle.h"

namespace wld {

// The table of the world's objects.
const u32 HANDLE_TYPE_WORLD = 1;

class HandlePtr : public util::HandlePtr {
public:
    HandlePtr() = default;
    explicit HandlePtr(u32 type) : util::HandlePtr(type) {}
};

/** A world object that characters and the field's other objects are built on. */
class Object : public HandlePtr {};

template <class T>
class Handle : public util::Handle<T> {
public:
    Handle() {}
    explicit Handle(T* object) : util::Handle<T>(object) {}
    explicit Handle(util::HandleBase::NoInit fields) : util::Handle<T>(fields) {}
    Handle(T* object, typename util::Handle<T>::DeferredTag tag) : util::Handle<T>(object, tag) {}
    Handle(T* object, typename util::Handle<T>::SetTag tag) : util::Handle<T>(object, tag) {}

    /** Two handles are equal when they name the same live object. */
    bool operator==(const Handle& h) const { return get() == h.get(); }

    /**
     * The object, or null when the handle names none or its slot was reused. Every script function
     * that takes a handle starts with this lookup.
     */
    T* get() const {
        if (this->m_Index == util::HANDLE_INDEX_NONE) {
            return nullptr;
        }
        util::HandleSlot& slot = util::g_HandleSlots[this->m_Type][this->m_Index];
        if (slot.object == nullptr) {
            return nullptr;
        }
        return slot.serial == this->m_Serial ? static_cast<T*>(slot.object) : nullptr;
    }

    /**
     * The object, or null when its slot was reused, as operator->, reading the serial number first (the order of the
     * character script functions that store through the object: chr::FixAnime, DisableChrPush, ...).
     */
    T* unchecked() const {
        u64 serial = this->m_Serial;
        u32 index = this->m_Index;
        util::HandleSlot* slots = util::g_HandleSlots[this->m_Type];
        util::HandleSlot& slot = slots[index];
        T* object = static_cast<T*>(slot.object);
        return slot.serial == serial ? object : nullptr;
    }

    /** The same without testing for an empty handle or slot. */
    T* operator->() const {
        u32 index = this->m_Index;
        util::HandleSlot* slots = util::g_HandleSlots[this->m_Type];
        util::HandleSlot& slot = slots[index];
        T* object = static_cast<T*>(slot.object);
        return slot.serial == this->m_Serial ? object : nullptr;
    }
};

}  // namespace wld
