// gfx::RenderObj: its update and draw tasks.

#include "gfx/render_obj.h"

#include "gfx/manager.h"

namespace gfx {

RenderObj::RenderObj(Manager& manager) : m_Manager(&manager) {
    // FAKE: the copy of the eight characters and the terminator are separate so that the
    // copy is a plain load, which lets LTO fold the string into the derived constructors.
    std::memcpy(m_Name, "<noname>", 8);
    m_Name[8] = '\0';
}

RenderObj::~RenderObj() {
    if (m_CommandBuffer != nullptr) {
        m_CommandBuffer->destroy();
        m_CommandBuffer = nullptr;
    }
}

void RenderObj::makeUpdateTask() {
    Task& task = m_Tasks[0];
    m_TaskCount = 0;
    if (m_UpdateMode == UPDATE_MODE_EXCLUSIVE_TASK) {
        m_TaskCount = 1;
        task.setExclusive([this](int) { calc(); });
    } else if (m_UpdateMode == UPDATE_MODE_TASK) {
        m_TaskCount = 1;
        task.set([this](int) { calc(); });
    }
    startTasks();
}

void RenderObj::makeDrawTask() {
    CommandBuffer* buffer = m_CommandBuffer;
    m_IsDrawn = false;
    m_IsDrawDone = false;
    m_TaskCount = 0;
    buffer->m_Current = (buffer->m_Current + 1) % CommandBuffer::BUFFER_COUNT;
    buffer->current().Reset();
    CommandBuffer::Memory& memory = buffer->m_Memory[buffer->m_Current];
    memory.m_Used[0] = 0;
    memory.m_Used[1] = 0;
    size_t alignment = nn::gfx::CommandBuffer::GetCommandMemoryAlignment(&buffer->m_Manager->m_Device);
    GpuMemory* command = buffer->m_Memory[buffer->m_Current].m_Command;
    buffer->current().AddCommandMemory(&command->m_Pool,
                                       (command->m_Offset + alignment - 1) & -alignment,
                                       command->m_Size);
    buffer->current().AddControlMemory(buffer->m_Memory[buffer->m_Current].m_Control,
                                       buffer->m_ControlSize);
    m_Tasks[m_TaskCount++].setExclusive([this](int taskIndex) {
        nn::gfx::CommandBuffer& commands = m_CommandBuffer->current();
        commands.Begin();
        m_IsDrawn = drawMain(*m_CommandBuffer, taskIndex);
        commands.End();
    });
    startTasks();
}

void RenderObj::waitUpdateTask() {
    for (s32 i = 0; i < m_TaskCount; i++) {
        m_Tasks[i].wait();
    }
}

}  // namespace gfx
