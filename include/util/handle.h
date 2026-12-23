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

// One table entry: the serial number of the object in it (0 when free) and the object.
struct HandleSlot {
    u64 serial;
    HandlePtr* object;
};

// The slot table of each handle type (0x710251c7a0) and how many objects each holds
// (0x710251c804). Defined in a unit not decompiled yet.
extern HandleSlot* g_HandleSlots[HANDLE_TYPE_COUNT];
extern s32 g_HandleCounts[HANDLE_TYPE_COUNT];
// Where the search for a free slot of each type starts (0x710251c7f0), the size of each table
// (0x7100ebeef0) and the serial number last given out for each type (0x710251c7c8).
extern u32 g_HandleNext[HANDLE_TYPE_COUNT];
extern u32 g_HandleCapacity[HANDLE_TYPE_COUNT];
extern u64 g_HandleSerials[HANDLE_TYPE_COUNT];

// The part of an object that owns its table slot.
class HandlePtr {
public:
    HandlePtr() = default;
    // Takes a free slot of the table `type`, searching from the slot taken last; the object has
    // no slot when the table is full.
    // Out of line: a constructor inline here would give every constructing unit a copy of the
    // vtable, and the vtable's own unit would then reach it through the GOT.
    explicit HandlePtr(u32 type);
    // Frees the slot, if it is still this object's.
    virtual ~HandlePtr();
    // An assigned object keeps its own slot (maplink::Manager's enter assigns a LinkNode).
    HandlePtr& operator=(const HandlePtr&) { return *this; }

    u32 m_Type;
    u32 m_Index;
};

// HandleBase's fields, in a base of their own, so a handle can be built with them stored before
// its vptr (HandleBase(FieldsFirst); main's order in MainCamera's constructor at 0x71003ca8fc).
struct HandleData {
    HandleData() : m_Serial(0), m_Index(HANDLE_INDEX_NONE), m_Type(HANDLE_TYPE_NONE), m_Object(nullptr) {}
    // Leaves the fields to the handle's own constructor (the copy constructor clears them after
    // the vptr, as main does).
    struct NoInit {};
    explicit HandleData(NoInit) {}

    u64 m_Serial;
    u32 m_Index;
    u32 m_Type;
    // The object, cached while the slot still holds it.
    HandlePtr* m_Object;
};

// A handle to an object of any type.
class HandleBase : public HandleData {
public:
    HandleBase() : HandleData(NoInit()) {
        m_Serial = 0;
        m_Index = HANDLE_INDEX_NONE;
        m_Type = HANDLE_TYPE_NONE;
        m_Object = nullptr;
    }
    // FAKE: the fields stored before the vptr (main's order in PouchData's constructor); the
    // default constructor stores them after it, as main does everywhere else. See docs/FAKES.md.
    struct FieldsFirst {};
    explicit HandleBase(FieldsFirst) {}
    // FAKE: the vptr only, for a caller that has stored the fields itself (docs/FAKES.md).
    explicit HandleBase(NoInit fields) : HandleData(fields) {}
    // Clears the new handle first, then copies (the script registrations' copy constructors
    // keep both).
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
// FAKE (docs/FAKES.md): a unit that defines TTYD_HANDLE_BASE_DTOR_INLINE sees the destructor inline, as
// main's units did; the rest keep it out of line (src/util/handle.cpp) for the vtable's GOT loads.
#ifdef TTYD_HANDLE_BASE_DTOR_INLINE
    virtual ~HandleBase() {}
#else
    virtual ~HandleBase();
#endif

    // True while the slot still holds the object (0x710057b494; not decompiled yet).
    bool isValid() const;

    // The object, or null when the handle names none or its slot was reused.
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

    // Names `object` (nothing when it is null or has no slot): cleared first, then set() when
    // `object` is not null.
    // FAKE: a name of ours for main's inlined clear + set (docs/FAKES.md); written out in full (not
    // calling set()) so every caller inlines it at compile time as before.
    void assign(HandlePtr* object);
    // Names `object`, which must not be null, if it still owns its slot; leaves the handle as it
    // is otherwise. Out of line (0x71002f0cf8, util/variance.cpp beside the tables).
    void set(HandlePtr* object);
    // FAKE: out-of-line copy selected via DeferredTag so ThinLTO inlines it at link time after
    // storing the intermediate Handle<T> vtable instead of dead-store eliminating it (docs/FAKES.md).
    void setLink(HandlePtr* object);

    // Names nothing again.
    void reset() {
        m_Index = HANDLE_INDEX_NONE;
        m_Serial = 0;
        m_Type = HANDLE_TYPE_NONE;
        m_Object = nullptr;
    }
};

// The object `handle` names, or null (HandleBase::get out of line; util/handle.cpp).
HandlePtr* GetHandleObject(const HandleBase& handle);

// `object`, or null when it is null or no longer owns its table slot.
template <class T>
T* GetRegistered(T* object) {
    if (object == nullptr || object->m_Index == HANDLE_INDEX_NONE ||
        g_HandleSlots[object->m_Type][object->m_Index].object != object) {
        return nullptr;
    }
    return object;
}

// A handle to an object of type T.
template <class T>
class Handle : public HandleBase {
public:
    Handle() {}
    explicit Handle(T* object) { assign(object); }
    explicit Handle(NoInit fields) : HandleBase(fields) {}
    // FAKE: a handle whose object reaches its HandlePtr base only through a private base (msg::Handle) names it
    // from the base constructor, with the out-of-line setLink(): main stores the vtable after the lookup.
    struct PtrTag {};
    Handle(HandlePtr* object, PtrTag) { setLink(object); }

public:
    // FAKE: tag selecting out-of-line setLink() for ThinLTO late-inlining callers.
    struct DeferredTag {};
    Handle(T* object, DeferredTag) { setLink(object); }
    // FAKE: names `object`, which must not be null, with the out-of-line set() from the base
    // constructor: main stores the vtable after the call (wld::chr::GetHandle).
    struct SetTag {};
    Handle(T* object, SetTag) {
        reset();
        set(object);
    }
};

// The object's own fields are read after the handle is cleared: the two may alias.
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

// A handle member that its owner never destroys: main's destructors of the owners are only a
// tail call to the base's, with no destruction of the handles, which have a virtual destructor
// that clang cannot skip. The handle lives in raw storage, constructed with its owner.
// FAKE: storage instead of the handle member.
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
