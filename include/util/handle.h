#pragma once

// Weak handles to game objects. An object that can be referred to embeds a util::HandlePtr, which
// owns a slot in the table of its handle type; a util::Handle<T> (from util::HandleBase) names the
// slot by index and serial number, so it reads as null once the object is gone.

#include <new>

#include "types.h"

namespace util {

class HandlePtr;

// Handle types (the tables in g_HandleSlots).
const u32 HANDLE_TYPE_COUNT = 5;
// The type of a handle that names no table.
const u32 HANDLE_TYPE_NONE = HANDLE_TYPE_COUNT;
// The index of a handle that names no slot.
const u32 HANDLE_INDEX_NONE = 0x4000;

/** One table entry: the serial number of the object in it (0 when free) and the object. */
struct HandleSlot {
    u64 serial;
    HandlePtr* object;
};

// The slot table of each handle type and how many objects each holds. Defined in a unit.
extern HandleSlot* g_HandleSlots[HANDLE_TYPE_COUNT];
extern s32 g_HandleCounts[HANDLE_TYPE_COUNT];
// Where the search for a free slot of each type starts, the size of each table and the serial number
// last given out for each type.
extern u32 g_HandleNext[HANDLE_TYPE_COUNT];
extern u32 g_HandleCapacity[HANDLE_TYPE_COUNT];
extern u64 g_HandleSerials[HANDLE_TYPE_COUNT];

/** The part of an object that owns its table slot. */
class HandlePtr {
public:
    HandlePtr() = default;
    /**
     * Takes a free slot of the table `type`, searching from the slot taken last; the object has no
     * slot when the table is full.
     */
    explicit HandlePtr(u32 type);
    /** Frees the slot, if it is still this object's. */
    virtual ~HandlePtr();
    // An assigned object keeps its own slot (maplink::Manager's enter assigns a LinkNode).
    HandlePtr& operator=(const HandlePtr&) { return *this; }

    u32 m_Type;
    u32 m_Index;
};

/** A handle to an object of any type. */
class HandleBase {
public:
    /** Leaves the fields to the caller (HandleBase(NoInit)). */
    struct NoInit {};

    HandleBase() {
        m_Serial = 0;
        m_Index = HANDLE_INDEX_NONE;
        m_Type = HANDLE_TYPE_NONE;
        m_Object = nullptr;
    }
    // FAKE: leaves the fields alone, for a caller that has set them itself.
    explicit HandleBase(NoInit) {}
    /** A handle to the same object. */
    HandleBase(const HandleBase& h) : HandleBase() {
        m_Serial = h.m_Serial;
        m_Index = h.m_Index;
        m_Type = h.m_Type;
        m_Object = h.m_Object;
    }
    HandleBase& operator=(const HandleBase& h) {
        m_Serial = h.m_Serial;
        m_Index = h.m_Index;
        m_Type = h.m_Type;
        m_Object = h.m_Object;
        return *this;
    }
// FAKE: files that define TTYD_HANDLE_BASE_DTOR_INLINE have the destructor in place, the others call the one in
// src/util/handle.cpp. Both do nothing.
#ifdef TTYD_HANDLE_BASE_DTOR_INLINE
    virtual ~HandleBase() {}
#else
    virtual ~HandleBase();
#endif

    /** True while the slot still holds the object. */
    bool isValid() const;

    /** The object, or null when the handle names none or its slot was reused. */
    HandlePtr* get() const {
        if (m_Index == HANDLE_INDEX_NONE) {
            return nullptr;
        }
        HandleSlot& slot = g_HandleSlots[m_Type][m_Index];
        if (slot.object == nullptr) {
            return nullptr;
        }
        return slot.serial == m_Serial ? slot.object : nullptr;
    }

    /** Makes the handle name `object`, or nothing when that is null or has no slot. */
    // FAKE: a function of our own for what the original does in place: reset(), then set().
    void assign(HandlePtr* object);
    /** Makes the handle name `object`, which must not be null, if that still owns its slot; else leaves it as it is. */
    void set(HandlePtr* object);
    // FAKE: the same as assign(), but in another file than its callers, so that their code is joined only at the last
    // step of the build.
    void setLink(HandlePtr* object);

    /** Names nothing again. */
    void reset() {
        m_Index = HANDLE_INDEX_NONE;
        m_Serial = 0;
        m_Type = HANDLE_TYPE_NONE;
        m_Object = nullptr;
    }

    u64 m_Serial;  // 0x08
    u32 m_Index;   // 0x10
    u32 m_Type;    // 0x14
    // The object, cached while the slot still holds it.
    HandlePtr* m_Object;  // 0x18
};
static_assert(sizeof(HandleBase) == 0x20, "HandleBase layout");

/** The object `handle` names, or null. */
HandlePtr* GetHandleObject(const HandleBase& handle);

/** `object`, or null when it is null or no longer owns its table slot. */
template <class T>
T* GetRegistered(T* object) {
    if (object == nullptr || object->m_Index == HANDLE_INDEX_NONE ||
        g_HandleSlots[object->m_Type][object->m_Index].object != object) {
        return nullptr;
    }
    return object;
}

/** A handle to an object of type T. */
template <class T>
class Handle : public HandleBase {
public:
    Handle() {}
    explicit Handle(T* object) { assign(object); }
    explicit Handle(NoInit fields) : HandleBase(fields) {}
    // FAKE: marks the constructor for an object that is a HandlePtr only inside its own class (msg::Handle). It uses
    // setLink().
    struct PtrTag {};
    Handle(HandlePtr* object, PtrTag) { setLink(object); }

public:
    // FAKE: marks the constructor that uses setLink().
    struct DeferredTag {};
    Handle(T* object, DeferredTag) { setLink(object); }
    // FAKE: marks the constructor that uses set(), for an `object` that is not null (wld::chr::GetHandle).
    struct SetTag {};
    Handle(T* object, SetTag) {
        reset();
        set(object);
    }
};

inline void HandleBase::assign(HandlePtr* object) {
    m_Index = HANDLE_INDEX_NONE;
    m_Serial = 0;
    m_Type = HANDLE_TYPE_NONE;
    m_Object = nullptr;
    if (object != nullptr) {
        u32 index = object->m_Index;
        if (index != HANDLE_INDEX_NONE) {
            HandleSlot& slot = g_HandleSlots[object->m_Type][index];
            if (slot.object == object) {
                m_Index = index;
                m_Serial = slot.serial;
                m_Type = object->m_Type;
                m_Object = object;
            }
        }
    }
}

/** A handle that is a member of an object but is not destroyed with it. */
// FAKE: plain memory in place of a handle: the original does not destroy these members.
template <class H>
class Unowned {
public:
    Unowned() { new (m_Storage) H(); }
    H* operator->() { return reinterpret_cast<H*>(m_Storage); }
    H& operator*() { return *reinterpret_cast<H*>(m_Storage); }

private:
    alignas(H) u8 m_Storage[sizeof(H)];
};

}  // namespace util
