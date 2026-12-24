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

/** A pointer that a handle table can invalidate: the slot index is kept at 0x8. */
class HandlePtr {
public:
    // The index of an unregistered object, and the size of the handle table.
    static const u32 INVALID_INDEX = 0x2000;

    /**
     * Takes the first free entry of the table, with the next serial number; the object stays
     * unregistered if the table is full.
     */
    HandlePtr();
    virtual ~HandlePtr();

    u32 m_HandleIndex;
};

struct HandleEntry {
    u64 serial;
    HandlePtr* ptr;
};

// The handle table.
extern HandleEntry g_HandleTable[HandlePtr::INVALID_INDEX];
// The serial number of the last entry taken.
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

    /** A handle to `ptr`; it stays empty if `ptr` is not registered. */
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

    /** Copies the slot and serial; the cached pointer is looked up again. */
    Handle& operator=(const Handle& handle);
    /** Whether both name the same live object (or none). */
    bool operator==(const Handle& handle) const;

    void reset() {
        m_Index = HandlePtr::INVALID_INDEX;
        m_Serial = 0;
        m_Ptr = nullptr;
    }

    /** The object, or null if the handle is empty or the object is gone. */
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

    /**
     * get() for as::Manager's script loaders (the name is invented).
     */
    // FAKE: a second form of get() that casts the pointer before the null test, which only changes how the compiler
    // keeps the pointer.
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

    /** The same without the tests of an empty handle, for a handle known to be set. */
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

    /**
     * ScriptHandle(script), for the loop of Manager::destroyScripts.
     */
    // FAKE: defined in another file (src/as/handle/handle.cpp), so that it is inlined only at the link: the compiler
    // would see that the loop never ends for a script outside the handle table.
    static ScriptHandle Make(Script* script);
};

class ContextHandle : public Handle<Context> {
public:
    ContextHandle() {}
    explicit ContextHandle(Context* context) : Handle<Context>(context) {}
    ContextHandle(const ContextHandle&) = default;
    /** A moved handle is made again from the live context (StopRestart's move, vector growth). */
    ContextHandle(ContextHandle&& other) noexcept : Handle<Context>(other.get()) {}
    ContextHandle& operator=(const ContextHandle&) = default;

    /**
     * The live context in slot `index` with serial `serial`, or null (the scenes keep a thread as
     * its serial and slot).
     */
    static Context* Find(u32 index, u64 serial) {
        ContextHandle handle;
        handle.m_Index = index;
        handle.m_Serial = serial;
        return handle.get();
    }

    /** The context's local work variable `no` (the script's lw). */
    Variable& getLW_Var(s32 no) const;
};

/**
 * A new handle to the object `handle` names: `H(handle.get())`.
 */
// FAKE: written out with an empty asm, so that all failed tests end in one place. Used where the original has them so.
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
    // FAKE: keeps the failed tests in one place (see above).
    FAKE_BARRIER();
    result.m_Ptr = ptr;
    return result;
}

}  // namespace as
