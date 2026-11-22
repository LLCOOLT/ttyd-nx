#pragma once

// as::FastAlloc<T, N> (RTTI name): the script manager's pools of scripts, contexts, variables
// and memory streams (as::Manager, 0x1360 onward). The same design as snd::fnd::FastAlloc: a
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
        ~List() {
            destroy();
            nn::os::FinalizeMutex(&m_Mutex);
        }

        // Frees the storage.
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

        // The manager is read before the null test.
        static void freeBlock(void* block) {
            mem::Manager* manager = mem::g_Manager;
            if (block != nullptr) {
                manager->GetAllocator(0)->Free(block);
            }
        }

        T* m_Buffer;
        // The slot indices: the first m_Used are handed out (-1 marks a taken entry), the rest
        // are free.
        s32* m_Indices;
        s32 m_Used;
        s32 m_Capacity;
        nn::os::MutexType m_Mutex;
    };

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
