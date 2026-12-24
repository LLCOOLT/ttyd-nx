// gfx::CommandBuffer: the pair of nn::gfx command buffers a render object records into, one for each of two
// frames.

#include "gfx/command_buffer.h"

#include <algorithm>
#include <cstdio>

#include "gfx/manager.h"
#include "mem/manager.h"
#include "nn/util/util_StringUtil.h"

namespace gfx {

/** Copies `name` (or "<noname>") into `dest`, cut to its size. */
// FAKE: always_inline, so that it is inlined at every use.
static inline __attribute__((always_inline)) void CopyName(char* dest, size_t size, const char* name) {
    nn::util::Strlcpy(dest, name ? name : "<noname>", static_cast<int>(size));
}

CommandBuffer::CommandBuffer(Manager* manager, const InitArg& arg)
    : m_Manager(manager),
      m_Name(),
      m_Type(arg.m_Type),
      m_CommandSize(arg.m_CommandSize),
      m_ControlSize(arg.m_ControlSize),
      m_Current(0),
      m_Memory() {
    CopyName(m_Name, sizeof(m_Name), arg.m_Name);
    nn::gfx::Device* device = &m_Manager->m_Device;
    for (s32 i = 0; i < BUFFER_COUNT; i++) {
        Memory& memory = *(m_Memory.data() + i);
        memory.m_Commands.resize(1);
        memory.m_Controls.resize(1);
        memory.m_Used[0] = 0;
        memory.m_Used[1] = 0;

        nn::gfx::CommandBufferInfo info = {};
        info.SetDefault();
        info.SetQueueCapability(nn::gfx::QueueCapability_Graphics | nn::gfx::QueueCapability_Compute |
                                nn::gfx::QueueCapability_Copy);
        info.SetCommandBufferType(static_cast<nn::gfx::CommandBufferType>(m_Type));
        m_Buffers[i].Initialize(device, info);

        GpuMemory::InitArg memoryArg;
        memoryArg.m_Name = nullptr;
        memoryArg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuUncached | nn::gfx::MemoryPoolProperty_GpuCached;
        memoryArg.m_Size = 0;
        char name[0x20];
        snprintf(name, sizeof(name), "CmdBuf_%s%d", m_Name, i);
        memoryArg.m_Name = name;
        memoryArg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuUncached | nn::gfx::MemoryPoolProperty_GpuCached;
        memoryArg.m_Size = m_CommandSize;
        Manager* owner = m_Manager;
        GpuMemory* command = new GpuMemory(owner, memoryArg);
        owner->addGpuMemory(command);
        memory.m_Commands[0] = command;
        size_t controlSize = m_ControlSize;
        memory.m_Controls[0].reset(static_cast<u8*>(mem::g_Manager->Alloc(controlSize, 0x100, Manager::HEAP)));

        size_t alignment = nn::gfx::CommandBuffer::GetCommandMemoryAlignment(device);
        GpuMemory* block = memory.m_Commands[0];
        m_Buffers[i].AddCommandMemory(&block->m_Pool, (block->m_Offset + alignment - 1) & -alignment, block->m_Size);
        m_Buffers[i].AddControlMemory(memory.m_Controls[0].get(), m_ControlSize);
        m_Buffers[i].Begin();
        m_Buffers[i].End();
        nn::gfx::FenceInfo fenceInfo = {};
        fenceInfo.SetDefault();
        m_NvnBuffers[i] = m_Buffers[i].GetNvnCommandBuffer();
        m_Buffers[i].SetOutOfCommandMemoryEventCallback(outOfCommandMemory);
        m_Buffers[i].SetOutOfControlMemoryEventCallback(outOfControlMemory);
        m_Buffers[i].SetUserPtr(this);
    }
}

CommandBuffer::~CommandBuffer() {
    Manager* manager = m_Manager;
    for (s32 i = 0; i < BUFFER_COUNT; i++) {
        Memory& memory = m_Memory[i];
        for (std::unique_ptr<u8[]>& control : memory.m_Controls) {
            if (control) {
                mem::g_Manager->GetAllocator(Manager::HEAP)->Free(control.get());
            }
            control.release();
        }
        for (GpuMemory* command : memory.m_Commands) {
            command->destroy();
        }
        m_Buffers[i].Finalize(&manager->m_Device);
    }
}

/** The CommandBuffer a buffer's callbacks belong to (its user pointer). */
static CommandBuffer* GetOwner(nn::gfx::CommandBuffer* buffer) {
    return static_cast<CommandBuffer*>(buffer->GetUserPtr());
}

/**
 * Called by the graphics library when the frame's command memory is used up: hands it the next block,
 * allocated on first use and kept for later frames.
 */
void CommandBuffer::outOfCommandMemory(nn::gfx::CommandBuffer* buffer, const nn::gfx::OutOfMemoryEventArg& arg) {
    CommandBuffer* self = GetOwner(buffer);
    s32 current = self->m_Current;
    Memory& memory = self->m_Memory[current];
    u64 index = ++memory.m_Used[0];
    if (memory.m_Commands.size() <= index) {
        GpuMemory::InitArg memoryArg;
        memoryArg.m_Name = nullptr;
        memoryArg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuUncached | nn::gfx::MemoryPoolProperty_GpuCached;
        memoryArg.m_Size = 0;
        char name[0x20];
        snprintf(name, sizeof(name), "CmdBuf_%s%d_%zd", self->m_Name, current, index);
        memoryArg.m_Name = name;
        memoryArg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuUncached | nn::gfx::MemoryPoolProperty_GpuCached;
        memoryArg.m_Size = self->m_CommandSize;
        Manager* manager = self->m_Manager;
        GpuMemory* command = new GpuMemory(manager, memoryArg);
        manager->addGpuMemory(command);
        memory.m_Commands.push_back(command);
    }
    size_t alignment = nn::gfx::CommandBuffer::GetCommandMemoryAlignment(&self->m_Manager->m_Device);
    GpuMemory* block = memory.m_Commands[index];
    size_t offset = (block->m_Offset + alignment - 1) & -alignment;
    size_t size = block->m_Size;
    self->m_Buffers[self->m_Current].AddCommandMemory(&block->m_Pool, offset, size);
}

/**
 * Called when the control memory of a block runs out: hands `buffer` the next block, allocating it if needed.
 */
void CommandBuffer::outOfControlMemory(nn::gfx::CommandBuffer* buffer, const nn::gfx::OutOfMemoryEventArg& arg) {
    CommandBuffer* self = GetOwner(buffer);
    Memory& memory = self->m_Memory[self->m_Current];
    u64 index = ++memory.m_Used[1];
    if (memory.m_Controls.size() <= index) {
        size_t size = self->m_ControlSize;
        memory.m_Controls.emplace_back(static_cast<u8*>(mem::g_Manager->Alloc(size, 0x100, Manager::HEAP)));
    }
    s32 current = self->m_Current;
    u8* control = memory.m_Controls[index].get();
    self->m_Buffers[current].AddControlMemory(control, self->m_ControlSize);
}

/** Removes the buffer from the manager and frees it. */
void CommandBuffer::destroy() {
    m_Manager->destroyCommandBuffer(this);
}

}  // namespace gfx
