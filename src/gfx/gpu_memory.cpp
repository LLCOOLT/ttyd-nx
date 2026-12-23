// gfx::GpuMemory: a block of GPU memory carved from a memory pool (its own file in main: its
// functions follow command_buffer's template instantiations, and the command buffer's
// constructor keeps the stores of the InitArg it passes, so the constructor's reference
// parameter was not known to the caller).

#include "gfx/command_buffer.h"

#include <algorithm>

#include "gfx/manager.h"
#include "mem/manager.h"
#include "nn/util/util_StringUtil.h"

namespace gfx {

namespace {

// The test the list removals pass to std::remove_if: whether an entry is `target`.
template <class T>
struct Is {
    T* target;
    bool operator()(T* entry) const { return entry == target; }
};

}  // namespace

// Copies `name` (or "<noname>") into `dest`, cut to its size.
// FAKE: always_inline, so that it is inlined at every use, as in main.
static inline __attribute__((always_inline)) void CopyName(char* dest, size_t size, const char* name) {
    nn::util::Strlcpy(dest, name ? name : "<noname>", static_cast<int>(size));
}

// 0x710024a1bc
GpuMemory::GpuMemory(Manager* manager, const InitArg& arg)
    : m_Manager(manager),
      m_Name(),
      m_Property(arg.m_Property),
      m_Size(arg.m_Size),
      m_Pool(),
      m_Memory(),
      m_IsSetUp(false) {
    CopyName(m_Name, sizeof(m_Name), arg.m_Name);
    nn::gfx::MemoryPoolInfo info = {};
    info.SetDefault();
    info.SetMemoryPoolProperty(m_Property);
    nn::gfx::Device* device = &m_Manager->m_Device;
    size_t alignment = nn::gfx::MemoryPool::GetPoolMemoryAlignment(device, info);
    size_t granularity = nn::gfx::MemoryPool::GetPoolMemorySizeGranularity(device, info);
    m_Size = (m_Size + granularity - 1) & -granularity;
    m_Memory.reset(static_cast<u8*>(mem::g_Manager->Alloc(m_Size, alignment, Manager::HEAP)));
    info.SetPoolMemory(m_Memory.get(), m_Size);
    m_Pool.Initialize(device, info);
}

// 0x710024a5f4
GpuMemory::~GpuMemory() {
    m_Pool.Finalize(&m_Manager->m_Device);
    if (m_Memory) {
        mem::g_Manager->GetAllocator(Manager::HEAP)->Free(m_Memory.get());
    }
    m_Memory.release();
}

// 0x710024a7fc
void GpuMemory::destroy() {
    std::vector<GpuMemory*>& memories = m_Manager->m_GpuMemories;
    memories.erase(std::remove_if(memories.begin(), memories.end(), Is<GpuMemory>{this}), memories.end());
    delete this;
}

}  // namespace gfx
