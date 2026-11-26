#pragma once

// gfx::CommandBuffer, the double-buffered nn::gfx command buffer a render object records into
// (named in the lambda signatures of main, e.g. `void (gfx::CommandBuffer&, gfx::ModelShaderType)`).
// Member names are invented (NAME_PROVENANCE.md).

#include <stddef.h>

#include <vector>

#include "nn/gfx/gfx_CommandBuffer.h"
#include "nn/gfx/gfx_Nvn.h"
#include "types.h"

namespace gfx {

// The shader a model is drawn with in a pass (values not mapped yet). 64 bits wide: the draw
// lambdas load it with `ldr x` (DefaultObj::collect's) and element::Manager::drawPicked passes a
// u64.
enum ModelShaderType : u64;

// A block of GPU memory carved from a memory pool.
struct GpuMemory {
    // Removes the memory from the manager's list and frees it (0x710024a7fc).
    void destroy();

    // Takes `size` bytes at the next offset aligned to `alignment`; returns the offset.
    ptrdiff_t allocate(size_t alignment, size_t size) {
        ptrdiff_t offset = (m_Offset + alignment - 1) & -alignment;
        m_Offset = offset + size;
        return offset;
    }

    u8 pad_00[0x30];
    size_t m_Size;                    // 0x30
    nn::gfx::MemoryPool m_Pool;       // 0x38
    ptrdiff_t m_Offset;               // 0x160: the end of what has been taken from the pool
};

class Manager;

class CommandBuffer {
public:
    static const s32 BUFFER_COUNT = 2;

    // The memory one of the buffers records into.
    struct Memory {
        // The blocks of command and control memory; the buffer records into the first ones
        // (~CommandBuffer frees both lists).
        std::vector<GpuMemory*> m_Commands;  // 0x00
        std::vector<void*> m_Controls;       // 0x18
        u64 m_Used[2];         // 0x30
    };

    ~CommandBuffer();  // 0x7100249aec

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
    u8 pad_08[0x38 - 0x08];
    size_t m_ControlSize;       // 0x38
    s32 m_Current;              // 0x40
    u8 pad_44[0x48 - 0x44];
    nn::gfx::CommandBuffer m_Buffers[BUFFER_COUNT];  // 0x48
    NVNcommandBuffer* m_NvnBuffers[BUFFER_COUNT];     // 0x208: the NVN objects behind them
    Memory m_Memory[BUFFER_COUNT];  // 0x218
};

}  // namespace gfx
