#pragma once

// gfx::CommandBuffer, the double-buffered nn::gfx command buffer a render object records into
// (named in the lambda signatures of main, e.g. `void (gfx::CommandBuffer&, gfx::ModelShaderType)`).
// Member names are invented (NAME_PROVENANCE.md).

#include <stddef.h>

#include <array>
#include <deque>
#include <memory>
#include <vector>

#include "nn/gfx/gfx_CommandBuffer.h"
#include "nn/gfx/gfx_Nvn.h"
#include "types.h"

namespace gfx {

// The shader a model is drawn with in a pass (values not mapped yet). 64 bits wide: the draw
// lambdas load it with `ldr x` (DefaultObj::collect's) and element::Manager::drawPicked passes a
// u64.
enum ModelShaderType : u64;

class Manager;

// A block of GPU memory carved from a memory pool (0x1a0 bytes).
struct GpuMemory {
    // What a block is created from.
    struct InitArg {
        const char* m_Name;  // 0x00: "<noname>" when null
        // FIXME: one member under two names.
        union {
            s32 m_Property;      // 0x08: the pool's nn::gfx::MemoryPoolProperty bits
            s32 m_PoolProperty;
        };
        size_t m_Size;       // 0x10
    };
    // gfx::Manager::initialize creates "Pool_Uncached", "Pool_Cached" and "Pool_Invisible".

    // Allocates the memory (rounded up to the pool granularity) from heap 3 and makes the pool
    // over it (0x710024a1bc).
    GpuMemory(Manager* manager, const InitArg& arg);
    // Finalizes the pool and frees the memory (0x710024a5f4).
    ~GpuMemory();

    // Removes the memory from the manager's list and frees it (0x710024a7fc).
    void destroy();

    // Takes `size` bytes at the next offset aligned to `alignment`; returns the offset.
    ptrdiff_t allocate(size_t alignment, size_t size) {
        ptrdiff_t offset = (m_Offset + alignment - 1) & -alignment;
        m_Offset = offset + size;
        return offset;
    }

    // Goes back to the offset pushMemoryOffsets saved last.
    void popOffset() {
        m_Offset = m_SavedOffsets.back();
        m_SavedOffsets.pop_back();
    }

    Manager* m_Manager;               // 0x00
    char m_Name[0x20];                // 0x08
    s32 m_Property;                   // 0x28
    size_t m_Size;                    // 0x30
    nn::gfx::MemoryPool m_Pool;       // 0x38
    std::unique_ptr<u8[]> m_Memory;   // 0x158: from heap 3
    ptrdiff_t m_Offset = 0;           // 0x160: the end of what has been taken from the pool
    // The offsets gfx::Manager::pushMemoryOffsets saved, popped by popMemoryOffsets (emptied by
    // the destructor).
    std::deque<ptrdiff_t> m_SavedOffsets;  // 0x168
    // Set for the manager's three memories at the end of wld::GfxObj::initialize, after the
    // world's render objects took their memory; its reader is not traced (provisional name).
    bool m_IsSetUp;                        // 0x198
    u8 pad_199[0x1a0 - 0x199];
};
static_assert(sizeof(GpuMemory) == 0x1a0, "GpuMemory size");
static_assert(sizeof(GpuMemory::InitArg) == 0x18, "GpuMemory::InitArg layout");
static_assert(offsetof(GpuMemory::InitArg, m_Size) == 0x10, "GpuMemory::InitArg layout");

class CommandBuffer {
public:
    static const s32 BUFFER_COUNT = 2;

    // The memory one of the buffers records into.
    struct Memory {
        // The blocks of command and control memory; the buffer records into the first ones
        // (~CommandBuffer frees both lists).
        std::vector<GpuMemory*> m_Commands;  // 0x00
        std::vector<std::unique_ptr<u8[]>> m_Controls;  // 0x18: from heap 3
        // The index of the command and of the control block in use (the out-of-memory
        // callbacks move to the next, making it when there is none).
        u64 m_Used[2];         // 0x30
    };

    // What a command buffer is created from.
    struct InitArg {
        const char* m_Name;   // 0x00: "<noname>" when null
        s32 m_Type;           // 0x08: nn::gfx::CommandBufferType
        size_t m_CommandSize;  // 0x10: of each block of command memory
        size_t m_ControlSize;  // 0x18: of each block of control memory
    };

    // Makes both buffers, each with one block of command memory ("CmdBuf_<name><index>") and one
    // of control memory (0x7100248ed0).
    CommandBuffer(Manager* manager, const InitArg& arg);
    ~CommandBuffer();  // 0x7100249aec

    // The nn::gfx out-of-memory callbacks: they give the buffer the next block of its memory
    // (0x71002496e0, 0x7100249900).
    static void outOfCommandMemory(nn::gfx::CommandBuffer* buffer, const nn::gfx::OutOfMemoryEventArg& arg);
    static void outOfControlMemory(nn::gfx::CommandBuffer* buffer, const nn::gfx::OutOfMemoryEventArg& arg);

    nn::gfx::CommandBuffer& current() { return m_Buffers[m_Current]; }
    NVNcommandBuffer* currentNvn() { return m_NvnBuffers[m_Current]; }
    // Switches to the other buffer and gives it its first blocks of memory, before recording
    // (include/gfx/manager.h; only inlined copies exist).
    inline void reset();
    // Marks what the next commands of the current buffer draw, for a graphics debugger.
    void insertDebugMarker(const char* name) {
        nvnCommandBufferInsertDebugMarker(current().GetNvnCommandBuffer(), name);
    }

    // Removes the buffer from the manager and frees it (0x7100249db8; LTO inlines it into the
    // render objects' destructors, which then call the manager).
    void destroy();

    Manager* m_Manager;         // 0x00
    char m_Name[0x20];          // 0x08
    s32 m_Type;                 // 0x28
    size_t m_CommandSize;       // 0x30
    size_t m_ControlSize;       // 0x38
    s32 m_Current;              // 0x40
    u8 pad_44[0x48 - 0x44];
    nn::gfx::CommandBuffer m_Buffers[BUFFER_COUNT];  // 0x48
    NVNcommandBuffer* m_NvnBuffers[BUFFER_COUNT];     // 0x208: the NVN objects behind them
    // std::array: the destructor calls its out-of-line destructor (0x7100249c30).
    std::array<Memory, BUFFER_COUNT> m_Memory;  // 0x218
};
static_assert(sizeof(CommandBuffer) == 0x298, "CommandBuffer layout");
static_assert(offsetof(CommandBuffer, m_Memory) == 0x218, "CommandBuffer layout");
static_assert(sizeof(CommandBuffer::Memory) == 0x40, "CommandBuffer::Memory layout");
static_assert(offsetof(CommandBuffer::Memory, m_Used) == 0x30, "CommandBuffer::Memory layout");
static_assert(sizeof(CommandBuffer::InitArg) == 0x20, "CommandBuffer::InitArg layout");
static_assert(offsetof(CommandBuffer::InitArg, m_ControlSize) == 0x18, "CommandBuffer::InitArg layout");

}  // namespace gfx
