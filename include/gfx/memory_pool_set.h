#pragma once

// gfx::MemoryPoolSet (named by the RTTI of wld::GfxObj::createMemoryPoolSet's deleter lambda and
// of `gfx::Manager::delayDelete<gfx::MemoryPoolSet>`): GPU memory pools a scene's render objects
// take their memory from, grown one pool at a time. Member names are invented
// (NAME_PROVENANCE.md).

#include <string>
#include <vector>

#include "types.h"

namespace gfx {

class Manager;
class MemoryPool;

class MemoryPoolSet {
public:
    explicit MemoryPoolSet(Manager* manager) : m_Manager(manager) {}

    // Adds a pool of `size` bytes, named after the set and the pool's index (0x71003af8b0).
    void addPool(size_t size);

    Manager* m_Manager;                // 0x00
    std::vector<MemoryPool*> m_Pools;  // 0x08
    // Set to 2 once the first pool is added (createMemoryPoolSet); not traced further.
    s32 m_Mode = 0;                    // 0x20
    std::string m_Name;                // 0x28: "fld" or "btl"
};

}  // namespace gfx
