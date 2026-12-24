#pragma once

// util::FastAllocBase<T, N, Index> and its two forms (util::FastAllocLite<T, N> with u16 indices,
// util::FastAllocMini<T, N> with u8 indices): a fixed pool of T-sized slots with a free list of slot indices.
// The collision objects and hit records are its instances here; the field and battle managers use the same
// template (wld::fld::npc::Npc, wld::btl::unit::BTLUNIT, ...).

#include <stddef.h>

#include <memory>

#include "mem/manager.h"
#include "types.h"

namespace util {

template <class T, u32 N, class Index>
class FastAllocBase {
public:
    /**
     * The size of a slot: a T and N more bytes, so that one pool can hold any class derived from
     * T that adds at most N bytes (wld::res::Res's pool has 64, every other pool 0).
     * (A function, so that T may still be incomplete where the pool is declared.)
     */
    static constexpr size_t SlotSize() { return sizeof(T) + N; }

    /** The storage: slots of SlotSize() bytes and the indices of the free ones. */
    struct Pool {
        /** Called by the pool's owner after the pool was cleared. */
        // FAKE: noinline: the original calls it.
        __attribute__((noinline)) ~Pool() { Clear(); }

        /** Makes room for `capacity` objects, all of them free. */
        void Initialize(Index capacity, u32 alignment) {
            Clear();
            m_Buffer.reset(static_cast<u8*>(mem::g_Manager->Alloc(SlotSize() * capacity, alignment, 0)));
            m_FreeList.reset(new Index[capacity]);
            m_Used = 0;
            m_Capacity = capacity;
            for (Index i = 0; i < capacity; i++) {
                m_FreeList[i] = i;
            }
        }

        /** Frees the memory, if there is any. */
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

    /** Allocates room for `capacity` objects aligned to `alignment`. */
    void Initialize(Index capacity, u32 alignment) {
        m_Pool.Initialize(capacity, alignment);
        m_Initialized = true;
    }

    /** Frees the memory; the objects must have been destroyed. */
    void Finalize() {
        m_Pool.Clear();
        m_Initialized = false;
    }

    /** Takes a free slot (wld::res::Manager::load constructs the resource in it). */
    void* Alloc() {
        Index slot = m_Pool.m_FreeList[m_Pool.m_Used];
        m_Pool.m_FreeList[m_Pool.m_Used++] = static_cast<Index>(-1);
        return m_Pool.m_Buffer.get() + slot * SlotSize();
    }

    /** Gives the slot of `object` back (its destructor has run). */
    void Free(T* object) {
        Index slot = static_cast<size_t>(reinterpret_cast<u8*>(object) - m_Pool.m_Buffer.get()) / SlotSize();
        m_Pool.m_FreeList[--m_Pool.m_Used] = slot;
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
