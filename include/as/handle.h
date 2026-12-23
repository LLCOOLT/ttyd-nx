#pragma once

// Handles to scripts and running script threads (script types as::ScriptHandle and
// as::ContextHandle, 0x18 bytes each). Every as::HandlePtr (as::Script, as::Context) registers
// itself in a table of 0x2000 entries; a handle names one entry by index and the serial number
// the entry had when the handle was taken, so a handle to a destroyed object reads as null.
// Natives take and return handles by value.

#include "types.h"

namespace as {

class Context;
class Script;
class Variable;

// A pointer that a handle table can invalidate: the slot index is kept at 0x8.
class HandlePtr {
public:
    // The index of an unregistered object, and the size of the handle table.
    static const u32 INVALID_INDEX = 0x2000;

    // Takes the first free entry of the table, with the next serial number; the object stays
    // unregistered if the table is full.
    HandlePtr();
    virtual ~HandlePtr();

    u32 m_HandleIndex;
};

struct HandleEntry {
    u64 serial;
    HandlePtr* ptr;
};

// The handle table (0x71025251b8).
extern HandleEntry g_HandleTable[HandlePtr::INVALID_INDEX];
// The serial number of the last entry taken (0x71025451b8).
extern u64 g_HandleSerial;

inline HandlePtr::HandlePtr() {
    m_HandleIndex = INVALID_INDEX;
    HandleEntry* entry = g_HandleTable;
    for (u32 i = 0; i < INVALID_INDEX; i++, entry++) {
        if (entry->serial == 0) {
            entry->serial = ++g_HandleSerial;
            entry->ptr = this;
            m_HandleIndex = i;
            break;
        }
    }
}

template <class T>
class Handle {
public:
    Handle() : m_Serial(0), m_Index(HandlePtr::INVALID_INDEX), m_Ptr(nullptr) {}

    // A handle to `ptr`; it stays empty if `ptr` is not registered (0x7100208408).
    explicit Handle(T* ptr) {
        m_Index = HandlePtr::INVALID_INDEX;
        m_Serial = 0;
        m_Ptr = nullptr;
        if (ptr != nullptr) {
            u32 index = ptr->m_HandleIndex;
            if (index != HandlePtr::INVALID_INDEX && g_HandleTable[index].ptr == ptr) {
                m_Index = index;
                m_Serial = g_HandleTable[index].serial;
            }
            m_Ptr = ptr;
        }
    }

    // Copies the slot and serial; the cached pointer is looked up again. Defined out of line
    // (src/as/handle/handle.cpp): callers inline it only at link time, after their own
    // optimisation, so they reload the handle after every call.
    Handle& operator=(const Handle& handle);
    // Whether both name the same live object (or none). Out of line like the assignment.
    bool operator==(const Handle& handle) const;

    void reset() {
        m_Index = HandlePtr::INVALID_INDEX;
        m_Serial = 0;
        m_Ptr = nullptr;
    }

    // The object, or null if the handle is empty or the object is gone.
    T* get() const {
        if (m_Index == HandlePtr::INVALID_INDEX) {
            return nullptr;
        }
        HandleEntry& entry = g_HandleTable[m_Index];
        if (entry.ptr == nullptr) {
            return nullptr;
        }
        return entry.serial == m_Serial ? static_cast<T*>(entry.ptr) : nullptr;
    }

    // The same with the cast before the null test (as::Manager's script loaders). The pointer is then
    // loaded as a T*; get() loads a HandlePtr* and casts it, one more copy for MachineSink, which then
    // splits a block edge main does not split. The name is invented.
    T* lookup() const {
        if (m_Index == HandlePtr::INVALID_INDEX) {
            return nullptr;
        }
        HandleEntry& entry = g_HandleTable[m_Index];
        T* ptr = static_cast<T*>(entry.ptr);
        if (ptr == nullptr) {
            return nullptr;
        }
        return entry.serial == m_Serial ? ptr : nullptr;
    }

    // The same without the tests of an empty handle, for a handle known to be set.
    T* operator->() const {
        HandleEntry& entry = g_HandleTable[m_Index];
        T* ptr = static_cast<T*>(entry.ptr);
        return entry.serial == m_Serial ? ptr : nullptr;
    }

    u64 m_Serial;
    u32 m_Index;
    T* m_Ptr;
};

class ScriptHandle : public Handle<Script> {
public:
    ScriptHandle() {}
    explicit ScriptHandle(Script* script) : Handle<Script>(script) {}

    // ScriptHandle(script), out of line (src/as/handle/handle.cpp): ThinLTO inlines it into
    // other units only at the link, so the caller's own optimisation cannot see that a loop
    // that takes a handle to an unregistered script never ends (Manager::destroyScripts).
    // FAKE: no symbol of its own in main.
    static ScriptHandle Make(Script* script);
};

class ContextHandle : public Handle<Context> {
public:
    ContextHandle() {}
    explicit ContextHandle(Context* context) : Handle<Context>(context) {}
    ContextHandle(const ContextHandle&) = default;
    // A moved handle is made again from the live context (StopRestart's move, vector growth).
    ContextHandle(ContextHandle&& other) noexcept : Handle<Context>(other.get()) {}
    ContextHandle& operator=(const ContextHandle&) = default;

    // The live context in slot `index` with serial `serial`, or null (the scenes keep a thread as
    // its serial and slot).
    static Context* Find(u32 index, u64 serial) {
        ContextHandle handle;
        handle.m_Index = index;
        handle.m_Serial = serial;
        return handle.get();
    }

    // The context's local work variable `no` (the script's lw; 0x71003bcdf4).
    Variable& getLW_Var(s32 no) const;
};

// A new handle to the object `handle` names: the same as `H(handle.get())`, but every failed test
// (get's and the constructor's) ends in one block, as in the game's copies of this lookup (the
// plain form lets AArch64RedundantCopyElimination split off the slot-null exit).
// FAKE: the empty asm keeps that block. Only where the game has the shared block: the plain
// constructor stays everywhere else.
template <class H>
inline H Retake(const H& handle) {
    H result;
    auto* ptr = handle.get();
    if (ptr != nullptr) {
        u32 index = ptr->m_HandleIndex;
        if (index != HandlePtr::INVALID_INDEX && g_HandleTable[index].ptr == ptr) {
            result.m_Index = index;
            result.m_Serial = g_HandleTable[index].serial;
            result.m_Ptr = ptr;
            return result;
        }
    }
    // FAKE: an empty asm, so that the code before and after it is not merged or moved.
    FAKE_BARRIER();
    result.m_Ptr = ptr;
    return result;
}

}  // namespace as
