#pragma once

// Handles to sound objects. Every snd::HandlePtr registers itself in a global table of 0x2000
// entries; a snd::Handle names one entry by index and the serial number it had when the handle
// was taken, so a handle to a destroyed object reads as invalid. The script's VoiceHandle,
// SlotHandle, ActorHandle and EventHandle are such handles. The class name HandlePtr is from RTTI.

#include "snd/fnd/mutex.h"
#include "types.h"

namespace snd {

class HandlePtr {
public:
    // The index of an unregistered object, and the size of the handle table.
    static const u32 INVALID_INDEX = 0x2000;

    HandlePtr() : m_Index(INVALID_INDEX) { Register(); }
    virtual ~HandlePtr() { Unregister(); }

    // Takes a free table entry (0x710002c738).
    void Register();
    // Releases the entry (0x710002c7cc).
    void Unregister();

    u32 GetIndex() const { return m_Index; }

private:
    u32 m_Index;
};

class Handle {
public:
    struct FakeTag {};
    explicit Handle(FakeTag) : m_Index(HandlePtr::INVALID_INDEX) {}
    constexpr Handle() : m_Serial(0), m_Index(HandlePtr::INVALID_INDEX) {}
    Handle(const Handle& handle) : Handle() { *this = handle; }
    // A handle to `ptr`, empty for null.
    explicit Handle(const HandlePtr* ptr) : m_Serial(0), m_Index(HandlePtr::INVALID_INDEX) {
        if (ptr != nullptr) {
            Set(ptr);
        }
    }
    // The same from an object of a class derived from HandlePtr: the cast to the base comes after
    // the member initialisers (main stores the serial before it computes the base pointer).
    template <typename T>
    explicit Handle(T* obj) : m_Serial(0), m_Index(HandlePtr::INVALID_INDEX) {
        if (obj != nullptr) {
            Set(obj);
        }
    }
    Handle& operator=(const Handle& handle) {
        m_Serial = handle.m_Serial;
        m_Index = handle.m_Index;
        return *this;
    }

    // Whether the object still exists; forgets it if not (0x710002c55c).
    bool isValid() const;
    bool isInvalid() const { return !isValid(); }
    // Forgets the object.
    void clear() {
        m_Serial = 0;
        m_Index = HandlePtr::INVALID_INDEX;
    }
    // The same, writing the index first.
    // FAKE: the sound library's effects store the index before the serial (FxMultiBridge); the
    // game's code (ui::BindModel's destructor) needs the order of clear().
    void Invalidate() {
        m_Index = HandlePtr::INVALID_INDEX;
        m_Serial = 0;
    }
    // Points the handle at `ptr` (0x710002c610).
    void Set(const HandlePtr* ptr);
    // The object, or null if it is gone (0x710002c6a8).
    HandlePtr* GetPtr();
    // The object as a `T` (a class with HandlePtr as a base), or null if it is gone.
    template <typename T>
    T* Get() {
        HandlePtr* ptr = GetPtr();
        return ptr != nullptr ? static_cast<T*>(ptr) : nullptr;
    }
    // The object as a `T` if it is one or derives from one (by the sound library's type identity,
    // snd::fnd::RuntimeTypeInfo), or null.
    template <typename T>
    T* DynamicCast() {
        if (GetPtr() == nullptr) {
            return nullptr;
        }
        if (!Get<T>()->GetRuntimeTypeInfo()->IsDerivedFrom(T::GetRuntimeTypeInfoStatic())) {
            return nullptr;
        }
        return Get<T>();
    }

private:
    // FAKE: friend: RayVoice::Add copies a handle member by member.
    friend class RayVoice;

    u64 m_Serial;
    mutable u32 m_Index;
};

// The handle types of the script (snd::VoiceHandle, SlotHandle, ActorHandle, EventHandle): one
// class each, as their script constructors and assignments are separate functions.
//
// FAKE: their script `opEquals` (0x71004f0b08, 0x71004f0c48, 0x71004f0d28, 0x71004f0e08) is the same code as the field
// handles' opEquals, which reads the handle as a util::HandleBase. The operators are declared hidden, so that the snd
// registration takes their addresses with adrp/add as from the file that defines them.
class VoiceHandle : public Handle {
public:
    __attribute__((visibility("hidden"))) bool operator==(const VoiceHandle& handle) const;
};
class SlotHandle : public Handle {
public:
    // Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
    __attribute__((visibility("hidden"))) bool operator==(const SlotHandle& handle) const;
};
class ActorHandle : public Handle {
public:
    using Handle::Handle;
    __attribute__((visibility("hidden"))) bool operator==(const ActorHandle& handle) const;
};
class EventHandle : public Handle {
public:
    __attribute__((visibility("hidden"))) bool operator==(const EventHandle& handle) const;
};

struct HandleEntry {
    u64 serial;
    HandlePtr* ptr;
};

// The handle table and its lock (0x71024d4210, 0x71024d4230), and the last serial handed out
// (0x71024f4230).
extern fnd::Mutex g_HandleMutex;
extern HandleEntry g_HandleTable[HandlePtr::INVALID_INDEX];
extern u64 g_HandleSerial;

// Empties the handle table (0x710002c510).
void ClearHandles();

}  // namespace snd
