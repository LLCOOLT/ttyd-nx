#pragma once

// gfx::MemoryPoolSet, GPU memory for the models and objects of a scene. The game's type names have the class;
// its members are invented names.

#include <string>
#include <vector>

#include "gfx/command_buffer.h"
#include "gfx/manager.h"
#include "types.h"

namespace gfx {

class Manager;
struct GpuMemory;

/**
 * GPU memory pools that the models and objects of a scene share: one of a fixed size, or as many as it takes.
 */
class MemoryPoolSet {
public:
    /** What allocate does (the names are invented). */
    enum Mode : s32 {
        MODE_NONE = 0,
        MODE_ONE_POOL = 1,  // the one pool, as long as it has room
        MODE_GROWING = 2,   // the first pool with room, else a new one
    };

    /** Has no pools yet. */
    explicit MemoryPoolSet(Manager* manager) : m_Manager(manager) {}
    /** Gives each pool back to its manager. */
    ~MemoryPoolSet() {
        for (GpuMemory* pool : m_Pools) {
            pool->m_Manager->removeGpuMemory(pool);
        }
    }

    /** Where allocate placed a block. */
    struct Allocation {
        bool m_IsValid;                 // 0x00
        nn::gfx::MemoryPool* m_Pool;    // 0x08
        ptrdiff_t m_Offset;             // 0x10
    };

    /** Adds a pool of `size` bytes, named after the set and the pool's index. */
    void addPool(size_t size);
    /** Adds the one pool of `arg` and names the set after it (MODE_ONE_POOL). */
    void addPool(const GpuMemory::InitArg& arg);
    /**
     * Takes `size` bytes aligned to `alignment`: from the one pool, or with MODE_GROWING from the first pool
     * that has room, adding pools of 32 MiB while none has.
     */
    Allocation allocate(size_t size, size_t alignment);

    Manager* m_Manager;                // 0x00
    std::vector<GpuMemory*> m_Pools;  // 0x08
    s32 m_Mode = MODE_NONE;            // 0x20: a Mode; wld::GfxObj::createMemoryPoolSet sets MODE_GROWING
    std::string m_Name;                // 0x28: "fld", "btl" or the pool's
};
static_assert(sizeof(MemoryPoolSet) == 0x40, "MemoryPoolSet layout");
static_assert(offsetof(MemoryPoolSet, m_Name) == 0x28, "MemoryPoolSet layout");
static_assert(sizeof(MemoryPoolSet::Allocation) == 0x18, "MemoryPoolSet::Allocation layout");
static_assert(offsetof(MemoryPoolSet::Allocation, m_Offset) == 0x10, "MemoryPoolSet::Allocation layout");

}  // namespace gfx
