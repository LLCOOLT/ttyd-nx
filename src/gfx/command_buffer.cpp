// gfx::CommandBuffer and gfx::GpuMemory.

#include "gfx/command_buffer.h"

#include <algorithm>
#include <cstdio>

#include "gfx/manager.h"
#include "mem/manager.h"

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
static inline __attribute__((always_inline)) void CopyName(char* dest, size_t size, const char* name) {
    const char* src = name ? name : "<noname>";
    size_t i = 0;
#pragma clang loop unroll(full)
    for (; i < size - 1 && src[i] != '\0'; i++) {
        dest[i] = src[i];
    }
    dest[i] = '\0';
    while (src[i] != '\0') {
        i++;
    }
}

// 0x7100248ed0
CommandBuffer::CommandBuffer(Manager* manager, const InitArg& arg)
    : m_Manager(manager),
      m_Name(),
      m_Type(arg.m_Type),
      m_CommandSize(arg.m_CommandSize),
      m_ControlSize(arg.m_ControlSize),
      m_Current(0),
      m_Memory() {
    CopyName(m_Name, sizeof(m_Name), arg.m_Name);
    for (s32 i = 0; i < BUFFER_COUNT; i++) {
        Memory& memory = m_Memory[i];
        memory.m_Commands.resize(1);
        memory.m_Controls.resize(1);
        memory.m_Used[0] = 0;
        memory.m_Used[1] = 0;

        nn::gfx::CommandBufferInfo info = {};
        info.SetDefault();
        info.SetQueueCapability(nn::gfx::QueueCapability_Graphics | nn::gfx::QueueCapability_Compute |
                                nn::gfx::QueueCapability_Copy);
        info.SetCommandBufferType(static_cast<nn::gfx::CommandBufferType>(m_Type));
        m_Buffers[i].Initialize(&m_Manager->m_Device, info);

        char name[0x20];
        snprintf(name, sizeof(name), "CmdBuf_%s%d", m_Name, i);
        GpuMemory::InitArg memoryArg = {};
        memoryArg.m_Name = name;
        memoryArg.m_Property = nn::gfx::MemoryPoolProperty_CpuUncached | nn::gfx::MemoryPoolProperty_GpuCached;
        memoryArg.m_Size = m_CommandSize;
        Manager* owner = m_Manager;
        GpuMemory* command = new GpuMemory(owner, memoryArg);
        owner->addGpuMemory(command);
        memory.m_Commands[0] = command;
        memory.m_Controls[0].reset(static_cast<u8*>(mem::g_Manager->Alloc(m_ControlSize, 0x100, Manager::HEAP)));

        size_t alignment = nn::gfx::CommandBuffer::GetCommandMemoryAlignment(&m_Manager->m_Device);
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

// 0x7100249aec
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

// 0x71002496e0
void CommandBuffer::outOfCommandMemory(nn::gfx::CommandBuffer* buffer, const nn::gfx::OutOfMemoryEventArg& arg) {
    CommandBuffer* self = static_cast<CommandBuffer*>(buffer->GetUserPtr());
    s32 current = self->m_Current;
    Memory& memory = self->m_Memory[current];
    u64 index = ++memory.m_Used[0];
    if (memory.m_Commands.size() <= index) {
        char name[0x20];
        snprintf(name, sizeof(name), "CmdBuf_%s%d_%zd", self->m_Name, current, index);
        GpuMemory::InitArg memoryArg;
        memoryArg.m_Name = name;
        memoryArg.m_Property = nn::gfx::MemoryPoolProperty_CpuUncached | nn::gfx::MemoryPoolProperty_GpuCached;
        memoryArg.m_Size = self->m_CommandSize;
        Manager* manager = self->m_Manager;
        GpuMemory* command = new GpuMemory(manager, memoryArg);
        manager->addGpuMemory(command);
        memory.m_Commands.push_back(command);
    }
    size_t alignment = nn::gfx::CommandBuffer::GetCommandMemoryAlignment(&self->m_Manager->m_Device);
    GpuMemory* block = memory.m_Commands[index];
    self->m_Buffers[self->m_Current].AddCommandMemory(&block->m_Pool, (block->m_Offset + alignment - 1) & -alignment,
                                                      block->m_Size);
}

// 0x7100249900
void CommandBuffer::outOfControlMemory(nn::gfx::CommandBuffer* buffer, const nn::gfx::OutOfMemoryEventArg& arg) {
    CommandBuffer* self = static_cast<CommandBuffer*>(buffer->GetUserPtr());
    Memory& memory = self->m_Memory[self->m_Current];
    u64 index = ++memory.m_Used[1];
    if (memory.m_Controls.size() <= index) {
        memory.m_Controls.emplace_back(
            static_cast<u8*>(mem::g_Manager->Alloc(self->m_ControlSize, 0x100, Manager::HEAP)));
    }
    self->m_Buffers[self->m_Current].AddControlMemory(memory.m_Controls[index].get(), self->m_ControlSize);
}

// 0x7100249db8
void CommandBuffer::destroy() {
    m_Manager->destroyCommandBuffer(this);
}

// 0x710024a1bc
GpuMemory::GpuMemory(Manager* manager, const InitArg& arg)
    : m_Manager(manager), m_Name(), m_Property(arg.m_Property), m_Size(arg.m_Size), m_Pool(), m_Memory() {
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
// FAKE: noinline (docs/FAKES.md).
__attribute__((noinline)) void GpuMemory::destroy() {
    std::vector<GpuMemory*>& memories = m_Manager->m_GpuMemories;
    memories.erase(std::remove_if(memories.begin(), memories.end(), Is<GpuMemory>{this}), memories.end());
    delete this;
}

}  // namespace gfx
