#pragma once

// snd::fnd::FastAlloc<T, N>: a fixed pool of T objects in the sound library's memory, with a
// table of free slot indices. The class names are from RTTI; the template's second argument is
// 0 for every pool but snd::TargetFile's (32), and no code seen so far reads it.

#include "nn/os/os_Mutex.h"
#include "snd/proxy.h"
#include "types.h"

namespace snd {
namespace fnd {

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

    List m_List;
    bool m_Initialized;
};

}  // namespace fnd
}  // namespace snd
