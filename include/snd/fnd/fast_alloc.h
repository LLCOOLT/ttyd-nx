#pragma once

#include <type_traits>

// snd::fnd::FastAlloc<T, N>: a fixed pool of T objects in the sound library's memory, with a
// table of free slot indices. The class names are from RTTI; `N` is the number of extra
// trailing bytes per slot (0 for every pool except snd::TargetFile's 32).

#include <new>

#include "nn/diag/diag_Abort.h"
#include "nn/os/os_Mutex.h"
#include "snd/proxy.h"
#include "types.h"

namespace snd {
namespace fnd {

// Unlocks `mutex` before a full pool stops the program (0x71003c03bc); the caller aborts after
// it with nn::diag::detail::AbortImpl.
void AbortFull(nn::os::MutexType* mutex);

template <typename T, u32 N>
class FastAlloc {
public:
    // The pool's storage: the objects and the index table, guarded by a recursive mutex.
    class List {
    public:
        List() : m_Buffer(nullptr), m_Indices(nullptr), m_Used(0), m_Capacity(0) {
            nn::os::InitializeMutex(&m_Mutex, true, 0);
        }
        virtual ~List() {
            Destroy();
            nn::os::FinalizeMutex(&m_Mutex);
        }

        // Frees the storage.
        void Destroy() {
            if (m_Indices != nullptr) {
                snd::Free(m_Buffer);
                snd::Free(m_Indices);
                m_Used = 0;
                m_Capacity = 0;
                m_Buffer = nullptr;
                m_Indices = nullptr;
            }
        }

        // Sets up `capacity` slots, each index free (the owners' constructors). The helpers
        // here are member templates so that the explicit instantiations of the pools do not
        // emit them.
        template <typename U = T>
        void Create(u16 capacity) {
            Destroy();
            m_Buffer = static_cast<U*>(snd::Alloc(capacity * sizeof(U), 0x20));
            m_Indices = static_cast<u16*>(snd::Alloc(capacity * sizeof(u16), 0x20));
            m_Used = 0;
            m_Capacity = capacity;
            for (u16 i = 0; i < capacity; i++) {
                m_Indices[i] = i;
            }
        }

        // Whether a slot is free.
        template <typename U = T>
        bool HasFree() {
            nn::os::LockMutex(&m_Mutex);
            bool result = m_Used < m_Capacity;
            nn::os::UnlockMutex(&m_Mutex);
            return result;
        }

        // Takes a free slot; aborts when none is left.
        // FAKE: noinline: main keeps List::Take out of line for its two callers in snd/manager.cpp.
        template <typename U = T>
        __attribute__((noinline)) U* Take() {
            nn::os::LockMutex(&m_Mutex);
            if (!HasFree()) {
                AbortFull(&m_Mutex);
                nn::diag::detail::AbortImpl();
            }
            u16 index = m_Indices[m_Used];
            m_Indices[m_Used++] = 0xffff;
            U* slot = reinterpret_cast<U*>(reinterpret_cast<u8*>(m_Buffer) + static_cast<size_t>(index) * (sizeof(U) + N));
            nn::os::UnlockMutex(&m_Mutex);
            return slot;
        }

        // Whether every slot is handed out.
        template <typename U = T>
        bool IsFull() {
            nn::os::LockMutex(&m_Mutex);
            bool full = m_Used >= m_Capacity;
            nn::os::UnlockMutex(&m_Mutex);
            return full;
        }

        // Gives the slot of `obj` back without destroying it.
        template <typename U = T>
        void Give(U* obj) {
            T* slot = obj;
            nn::os::LockMutex(&m_Mutex);
            u16 used = m_Used;
            used--;
            u16 index = static_cast<u16>((reinterpret_cast<uintptr_t>(slot) - reinterpret_cast<uintptr_t>(m_Buffer)) / (sizeof(T) + N));
            m_Used = used;
            m_Indices[used] = index;
            nn::os::UnlockMutex(&m_Mutex);
        }

        // Give with the slot's index worked out before the count is read (the destructor of
        // snd::Slot).
        template <typename U = T>
        void GiveIndexFirst(U* obj) {
            T* slot = obj;
            nn::os::LockMutex(&m_Mutex);
            u16 index = static_cast<u16>((reinterpret_cast<uintptr_t>(slot) - reinterpret_cast<uintptr_t>(m_Buffer)) / (sizeof(T) + N));
            u16 used = m_Used;
            used--;
            m_Used = used;
            m_Indices[used] = index;
            nn::os::UnlockMutex(&m_Mutex);
        }

        T* m_Buffer;
        // The slot indices: the first m_Used are handed out (0xffff marks a taken entry), the
        // rest are free.
        u16* m_Indices;
        u16 m_Used;
        u16 m_Capacity;
        nn::os::MutexType m_Mutex;
    };

    FastAlloc() : m_Initialized(false) {}

    virtual ~FastAlloc() {
        if (m_Initialized) {
            m_List.Destroy();
            m_Initialized = false;
        }
    }

    // Sets up storage for `count` objects, every slot free (the owners' constructors). The
    // members that need a complete T are templates, so that the explicit instantiations of
    // pools of incomplete types still work.
    template <typename U = T>
    void Initialize(u32 count) {
        m_List.Destroy();
        m_List.m_Buffer = static_cast<T*>(snd::Alloc((sizeof(U) + N) * count, 0x20));
        m_List.m_Indices = static_cast<u16*>(snd::Alloc(sizeof(u16) * count, 0x20));
        m_List.m_Used = 0;
        m_List.m_Capacity = count;
        for (u32 i = 0; i < count; i++) {
            m_List.m_Indices[i] = i;
        }
        m_Initialized = true;
    }

    // Sets up storage for `count` objects through the list, with a 16-bit count and index
    // (snd::Manager's constructor).
    template <typename U = T>
    void Setup(u16 count) {
        m_List.Destroy();
        m_List.m_Buffer = static_cast<T*>(snd::Alloc(count * (sizeof(U) + N), 0x20));
        m_List.m_Indices = static_cast<u16*>(snd::Alloc(count * sizeof(u16), 0x20));
        m_List.m_Used = 0;
        m_List.m_Capacity = count;
        for (s32 i = 0; i < count; i++) {
            m_List.m_Indices[i] = i;
        }
        m_Initialized = true;
    }

    // Frees the storage, as the owners' destructors do before the members go.
    void Finalize() {
        m_List.Destroy();
        m_Initialized = false;
    }

    // Whether a slot is free.
    bool HasFree() {
        nn::os::LockMutex(&m_List.m_Mutex);
        bool free = m_List.m_Used < m_List.m_Capacity;
        nn::os::UnlockMutex(&m_List.m_Mutex);
        return free;
    }

    // Whether every slot is taken.
    bool IsFull() {
        nn::os::LockMutex(&m_List.m_Mutex);
        u16 used = m_List.m_Used;
        u16 capacity = m_List.m_Capacity;
        nn::os::UnlockMutex(&m_List.m_Mutex);
        return used >= capacity;
    }

    // Takes a free slot and builds a T in it (value-initialised, or with `args`); aborts when
    // the pool is full. Out of line for some types (snd::Env::Element, 0x710007a1a0; the voice
    // buffers, 0x7100033f50), inlined for the others. The compiler's instances are plain
    // members for no arguments and for two ints (the NX sound objects), a forwarding template
    // otherwise (evt::ActionSet and evt::Script).
    // (An explicit instantiation of the whole pool also instantiates these two: a type they
    // cannot build gets a null result instead of an error.)
    T* Alloc() {
        T* obj = TakeSlot();
        return Construct(std::is_default_constructible<T>(), obj);
    }
    T* Alloc(int a, int b) {
        T* obj = TakeSlot();
        return Construct(std::is_constructible<T, int, int>(), obj, a, b);
    }
    // Takes a slot with List::Take and builds a T in it from copies of `args`: the voice
    // fallbacks of snd::Manager::PlayVoiceIndex copy the PlayParam before taking the slot.
    template <typename... Args>
    T* New(Args... args) {
        T* obj = m_List.template Take<T>();
        return new (obj) T(args...);
    }
    template <typename... Args>
    T* Alloc(Args&&... args) {
        T* obj = TakeSlot();
        return new (obj) T(static_cast<Args&&>(args)...);
    }

    // Destroys `obj` and gives its slot back. Free, Destroy and Delete are the same operation
    // under the names different callers use. FIXME: pick one name.
    template <typename U = T>
    void Free(U* obj) {
        obj->~U();
        m_List.Give(obj);
    }
    // Free with GiveIndexFirst.
    template <typename U = T>
    void FreeIndexFirst(U* obj) {
        obj->~U();
        m_List.GiveIndexFirst(obj);
    }
    template <typename U = T>
    void Destroy(U* obj) {
        Free(obj);
    }
    template <typename U = T>
    void Delete(U* obj) {
        Free(obj);
    }

    // Takes a free slot and constructs a T in it with `args`; aborts if the pool is full. The
    // instantiations are the manager's pool functions (0x7100030c68, 0x7100031a94, ...) and
    // compiler output (FastAlloc<evt::Trigger>: 0x7100094e08, FastAlloc<evt::TriggerSet>:
    // 0x7100095190).
    template <typename... Args>
    T* Create(Args... args) {
        nn::os::LockMutex(&m_List.m_Mutex);
        nn::os::LockMutex(&m_List.m_Mutex);
        u16 used = m_List.m_Used;
        u16 capacity = m_List.m_Capacity;
        nn::os::UnlockMutex(&m_List.m_Mutex);
        if (used >= capacity) {
            AbortFull(&m_List.m_Mutex);
            nn::diag::detail::AbortImpl();
        }
        u16 index = m_List.m_Indices[m_List.m_Used];
        m_List.m_Indices[m_List.m_Used++] = 0xffff;
        T* item = reinterpret_cast<T*>(reinterpret_cast<u8*>(m_List.m_Buffer) + static_cast<size_t>(index) * (sizeof(T) + N));
        nn::os::UnlockMutex(&m_List.m_Mutex);
        return new (item) T(args...);
    }

    // FAKE: Create forced inline, for snd::Manager::PlayVoiceData, where main inlines the voice
    // pools' instances that it keeps out of line elsewhere.
    template <typename... Args>
    __attribute__((always_inline)) T* CreateInline(Args... args) {
        nn::os::LockMutex(&m_List.m_Mutex);
        nn::os::LockMutex(&m_List.m_Mutex);
        u16 used = m_List.m_Used;
        u16 capacity = m_List.m_Capacity;
        nn::os::UnlockMutex(&m_List.m_Mutex);
        if (used >= capacity) {
            AbortFull(&m_List.m_Mutex);
            nn::diag::detail::AbortImpl();
        }
        u16 index = m_List.m_Indices[m_List.m_Used];
        m_List.m_Indices[m_List.m_Used++] = 0xffff;
        T* item = reinterpret_cast<T*>(reinterpret_cast<u8*>(m_List.m_Buffer) + static_cast<size_t>(index) * (sizeof(T) + N));
        nn::os::UnlockMutex(&m_List.m_Mutex);
        return new (item) T(args...);
    }

    List m_List;
    bool m_Initialized;

    // Without arguments the object is value-initialised (zeroed first).
    template <class U = T>
    static T* Construct(std::true_type, T* obj) {
        return new (obj) U();
    }
    template <class... A>
    static T* Construct(std::true_type, T* obj, A... args) {
        return new (obj) T(args...);
    }
    template <class... A>
    static T* Construct(std::false_type, T*, A...) {
        return nullptr;
    }

    // The slot of a new object: locks, aborts when no slot is free (unlocking first), unlocks.
    // FAKE: always_inline, so that it is inlined at every use, as in main.
    __attribute__((always_inline)) T* TakeSlot() {
        nn::os::LockMutex(&m_List.m_Mutex);
        if (!HasFree()) {
            AbortFull(&m_List.m_Mutex);
            nn::diag::detail::AbortImpl();
        }
        u16 index = m_List.m_Indices[m_List.m_Used];
        m_List.m_Indices[m_List.m_Used++] = 0xffff;
        T* obj = reinterpret_cast<T*>(reinterpret_cast<u8*>(m_List.m_Buffer) + static_cast<size_t>(index) * (sizeof(T) + N));
        nn::os::UnlockMutex(&m_List.m_Mutex);
        return obj;
    }
};

}  // namespace fnd
}  // namespace snd
