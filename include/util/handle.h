#pragma once

// Weak handles to game objects. An object that can be referred to embeds a util::HandlePtr, which
// owns a slot in the table of its handle type; a util::Handle<T> (from util::HandleBase) names the
// slot by index and serial number, so it reads as null once the object is gone.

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

// The part of an object that owns its table slot.
class HandlePtr {
public:
    // Frees the slot, if it is still this object's.
    virtual ~HandlePtr();

    u32 m_Type;
    u32 m_Index;
};

// A handle to an object of any type.
class HandleBase {
public:
    virtual ~HandleBase();

    u64 m_Serial;
    u32 m_Index;
    u32 m_Type;
};

// A handle to an object of type T; `m_Object` caches the object while the slot still holds it.
template <class T>
class Handle : public HandleBase {
public:
    T* m_Object;
};

}  // namespace util
