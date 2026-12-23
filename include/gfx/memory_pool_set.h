#pragma once

// gfx::MemoryPoolSet (named by the RTTI of wld::GfxObj::createMemoryPoolSet's deleter lambda and
// of `gfx::Manager::delayDelete<gfx::MemoryPoolSet>`): GPU memory pools a scene's render objects
// take their memory from, grown one pool at a time. Member names are invented
// (NAME_PROVENANCE.md).

#include <string>
#include <vector>

#include "gfx/command_buffer.h"
#include "gfx/manager.h"
#include "types.h"

namespace gfx {

class Manager;
struct GpuMemory;

class MemoryPoolSet {
public:
    explicit MemoryPoolSet(Manager* manager) : m_Manager(manager) {}
    // Gives each pool back to its manager (inlined into Manager::delayDelete's DelayT::exec).
    ~MemoryPoolSet() {
        for (GpuMemory* pool : m_Pools) {
            pool->m_Manager->removeGpuMemory(pool);
        }
    }

    // Where allocate placed a block.
    struct Allocation {
        bool m_IsValid;                 // 0x00
        nn::gfx::MemoryPool* m_Pool;    // 0x08
        ptrdiff_t m_Offset;             // 0x10
    };

    // Adds a pool of `size` bytes, named after the set and the pool's index (0x71003af8b0).
    void addPool(size_t size);
    // Adds the one pool of `arg` and names the set after it (mode 1; 0x71003af750).
    void addPool(const GpuMemory::InitArg& arg);
    // Takes `size` bytes aligned to `alignment`: from the one pool in mode 1, else from the first
    // pool with room, adding 32 MiB pools while none has (0x71003afad0).
    Allocation allocate(size_t size, size_t alignment);

    Manager* m_Manager;                // 0x00
    std::vector<GpuMemory*> m_Pools;  // 0x08
    // Set to 2 once the first pool is added (createMemoryPoolSet); not traced further.
    s32 m_Mode = 0;                    // 0x20
    std::string m_Name;                // 0x28: "fld" or "btl"
};
static_assert(sizeof(MemoryPoolSet) == 0x40, "MemoryPoolSet layout");
static_assert(offsetof(MemoryPoolSet, m_Name) == 0x28, "MemoryPoolSet layout");
static_assert(sizeof(MemoryPoolSet::Allocation) == 0x18, "MemoryPoolSet::Allocation layout");
static_assert(offsetof(MemoryPoolSet::Allocation, m_Offset) == 0x10, "MemoryPoolSet::Allocation layout");

}  // namespace gfx
