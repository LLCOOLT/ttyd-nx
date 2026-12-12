#pragma once

// The graphics library's weak handles: gfx::HandlePtr, the part of a graphics object that owns
// its handle slot, and gfx::Handle<T> (RTTI names; derived from util::HandlePtr and
// util::Handle<T>). Both add a virtual that returns the class's runtime type node. Member names
// are invented (NAME_PROVENANCE.md).

#include "types.h"
#include "util/handle.h"

namespace gfx {

// A node of the graphics library's own runtime type tree: each class's node points to its base
// class's node, the roots to null. Every node is a function-local static of an inline function,
// so main reaches it through the GOT.
struct RuntimeTypeInfo {
    explicit RuntimeTypeInfo(const RuntimeTypeInfo* parent) : m_Parent(parent) {}

    const RuntimeTypeInfo* m_Parent;
};

class HandlePtr : public ::util::HandlePtr {
public:
    HandlePtr() = default;
    // Takes a slot of handle table `type` (the model objects take one of table 0).
    explicit HandlePtr(u32 type) : ::util::HandlePtr(type) {}
    // The root of the tree under gfx::HandlePtr (slot 2, 0x710026f16c).
    static const RuntimeTypeInfo* getRuntimeTypeInfoStatic() {
        static const RuntimeTypeInfo s_TypeInfo(nullptr);
        return &s_TypeInfo;
    }
    // Out of line (src/gfx/models/default_obj.cpp): main has the function and the class's vtable
    // with DefaultObj's code, which reaches the vtable directly.
    virtual const RuntimeTypeInfo* getRuntimeTypeInfo() const;
};

// A handle to a graphics object of type T.
template <class T>
class Handle : public ::util::Handle<T> {
public:
    Handle() {}
    explicit Handle(T* object) : ::util::Handle<T>(object) {}

    // Every Handle<T> is a root of its own (slot 2, e.g. 0x710024eef4 for gfx::ModelObj).
    static const RuntimeTypeInfo* getRuntimeTypeInfoStatic() {
        static const RuntimeTypeInfo s_TypeInfo(nullptr);
        return &s_TypeInfo;
    }
    virtual const RuntimeTypeInfo* getRuntimeTypeInfo() const { return getRuntimeTypeInfoStatic(); }

    // The object, or null when the handle names none or its slot was reused (HandleBase::get as a
    // T; the graphics objects keep their HandlePtr at the start, as operator-> assumes).
    T* get() const {
        if (this->m_Index == ::util::HANDLE_INDEX_NONE) {
            return nullptr;
        }
        ::util::HandleSlot& slot = ::util::g_HandleSlots[this->m_Type][this->m_Index];
        T* object = reinterpret_cast<T*>(slot.object);
        if (object == nullptr) {
            return nullptr;
        }
        return slot.serial == this->m_Serial ? object : nullptr;
    }

    // The object, without testing for an empty handle or slot (as wld::Handle::operator->).
    T* operator->() const {
        u32 index = this->m_Index;
        ::util::HandleSlot* slots = ::util::g_HandleSlots[this->m_Type];
        ::util::HandleSlot& slot = slots[index];
        T* object = reinterpret_cast<T*>(slot.object);
        return slot.serial == this->m_Serial ? object : nullptr;
    }
};

}  // namespace gfx
