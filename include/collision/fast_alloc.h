#pragma once

// util::FastAllocBase<T, N, Index> and its two forms (RTTI: util::FastAllocLite<T, N> with u16
// indices, util::FastAllocMini<T, N> with u8 indices): a fixed pool of T-sized slots with a free
// list of slot indices. The collision objects and hit records are its instances here; the field
// and battle managers use the same template (wld::fld::npc::Npc, wld::btl::unit::BTLUNIT, ...).

#include <stddef.h>

#include <memory>

#include "mem/manager.h"
#include "types.h"

namespace util {

template <class T, u32 N, class Index>
class FastAllocBase {
public:
    // The storage: slots of sizeof(T) bytes and the indices of the free ones.
    struct Pool {
        // Called by the pool's owner after the pool was cleared (0x7100227570 for ObjRoot).
        // FAKE: main keeps it out of line where clang inlines it.
        __attribute__((noinline)) ~Pool() { Clear(); }

        void Initialize(Index capacity, u32 alignment) {
            Clear();
            m_Buffer.reset(static_cast<u8*>(mem::g_Manager->Alloc(sizeof(T) * capacity, alignment, 0)));
            m_FreeList.reset(new Index[capacity]);
            m_Used = 0;
            m_Capacity = capacity;
            for (Index i = 0; i < capacity; i++) {
                m_FreeList[i] = i;
            }
        }

        void Clear() {
            if (m_FreeList != nullptr) {
                m_Buffer.reset();
                m_FreeList.reset();
                m_Used = 0;
                m_Capacity = 0;
            }
        }

        std::unique_ptr<u8[]> m_Buffer;
        std::unique_ptr<Index[]> m_FreeList;
        Index m_Used;  // the slots handed out; m_FreeList[m_Used] is the next free one
        Index m_Capacity;
    };

    FastAllocBase() : m_Pool(), m_Initialized(false) {}
    virtual ~FastAllocBase() {
        if (m_Initialized) {
            Finalize();
        }
    }

    // Allocates room for `capacity` objects aligned to `alignment`.
    void Initialize(Index capacity, u32 alignment) {
        m_Pool.Initialize(capacity, alignment);
        m_Initialized = true;
    }

    void Finalize() {
        m_Pool.Clear();
        m_Initialized = false;
    }

    Pool m_Pool;
    bool m_Initialized;
};

template <class T, u32 N>
class FastAllocLite : public FastAllocBase<T, N, u16> {
public:
    virtual ~FastAllocLite() {}
};

template <class T, u32 N>
class FastAllocMini : public FastAllocBase<T, N, u8> {
public:
    virtual ~FastAllocMini() {}
};

}  // namespace util
