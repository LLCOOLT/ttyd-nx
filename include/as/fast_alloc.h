#pragma once

// as::FastAlloc<T, N> (RTTI name): the script manager's pools of scripts, contexts, variables
// and memory streams (as::Manager::m_StreamAlloc and the members after it). The same design as snd::fnd::FastAlloc: a
// buffer of T-sized slots and a table of slot indices, guarded by a recursive mutex.

#include "mem/manager.h"
#include "nn/os/os_Mutex.h"
#include "types.h"

namespace as {

template <class T, u32 N>
class FastAlloc {
public:
    class List {
    public:
        List() : m_Buffer(nullptr), m_Indices(nullptr), m_Used(0), m_Capacity(0) {
            nn::os::InitializeMutex(&m_Mutex, true, 0);
        }
        ~List() {
            destroy();
            nn::os::FinalizeMutex(&m_Mutex);
        }

        /** Frees the storage. */
        void destroy() {
            if (m_Indices != nullptr) {
                freeBlock(m_Buffer);
                freeBlock(m_Indices);
                m_Used = 0;
                m_Capacity = 0;
                m_Buffer = nullptr;
                m_Indices = nullptr;
            }
        }

        static void freeBlock(void* block) { mem::g_Manager->Free(block); }

        /** Takes a free slot. */
        T* alloc() {
            nn::os::LockMutex(&m_Mutex);
            s32 index = m_Indices[m_Used];
            m_Indices[m_Used++] = -1;
            nn::os::UnlockMutex(&m_Mutex);
            // FAKE: integer arithmetic: with `&m_Buffer[index]` the compiler computes the address again at each use.
            return reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(m_Buffer) + index * sizeof(T));
        }

        /** Gives a slot back. */
        void free(T* slot) {
            s32 index = (reinterpret_cast<uintptr_t>(slot) - reinterpret_cast<uintptr_t>(m_Buffer)) /
                        sizeof(T);
            nn::os::LockMutex(&m_Mutex);
            m_Indices[--m_Used] = index;
            nn::os::UnlockMutex(&m_Mutex);
        }

        T* m_Buffer;
        // The slot indices: the first m_Used are handed out (-1 marks a taken entry), the rest
        // are free.
        s32* m_Indices;
        s32 m_Used;
        s32 m_Capacity;
        nn::os::MutexType m_Mutex;
    };

    FastAlloc() : m_Initialized(false) {}

    /** Gives the pool `capacity` slots, every one free (as::Manager::initialize). */
    void initialize(s32 capacity) {
        m_List.destroy();
        m_List.m_Buffer = static_cast<T*>(mem::g_Manager->Alloc(capacity * sizeof(T), 0x20, 0));
        m_List.m_Indices = static_cast<s32*>(mem::g_Manager->Alloc(capacity * sizeof(s32), 0x20, 0));
        m_List.m_Used = 0;
        m_List.m_Capacity = capacity;
        for (s32 i = 0; i < capacity; i++) {
            m_List.m_Indices[i] = i;
        }
        m_Initialized = true;
    }

    /** Frees the slots (as::Manager::finalize). */
    void finalize() {
        m_List.destroy();
        m_Initialized = false;
    }

    virtual ~FastAlloc() {
        if (m_Initialized) {
            m_List.destroy();
            m_Initialized = false;
        }
    }

    List m_List;
    bool m_Initialized;
};

}  // namespace as
