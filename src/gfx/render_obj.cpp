// gfx::RenderObj, the base of everything the renderer updates and draws: its update and draw tasks. Its
// drawing goes into a command buffer of its own.

#include "gfx/render_obj.h"

#include "gfx/manager.h"

namespace gfx {

RenderObj::RenderObj(Manager& manager) : m_Manager(&manager) {
    nn::util::Strlcpy(m_Name, "<noname>", static_cast<int>(sizeof(m_Name)));
}

RenderObj::~RenderObj() {
    if (m_CommandBuffer != nullptr) {
        m_CommandBuffer->destroy();
        m_CommandBuffer = nullptr;
    }
}

/**
 * Starts the object's update as a worker task, in the way m_UpdateMode says. An object without an update task
 * starts none.
 */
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

/** Records drawMain into the next of the object's command buffers, as a task. */
void RenderObj::makeDrawTask() {
    CommandBuffer* buffer = m_CommandBuffer;
    m_IsDrawn = false;
    m_IsDrawDone = false;
    m_TaskCount = 0;
    buffer->reset();
    m_Tasks[m_TaskCount++].setExclusive([this](int taskIndex) {
        nn::gfx::CommandBuffer& commands = m_CommandBuffer->current();
        commands.Begin();
        m_IsDrawn = drawMain(*m_CommandBuffer, taskIndex);
        commands.End();
    });
    startTasks();
}

/** Waits for the update tasks. */
void RenderObj::waitUpdateTask() {
    for (s32 i = 0; i < m_TaskCount; i++) {
        m_Tasks[i].wait();
    }
}

}  // namespace gfx
