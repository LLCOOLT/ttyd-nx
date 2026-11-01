#pragma once

// gfx::RenderObj, the base of everything the renderer updates and draws (RTTI: 73 classes derive
// from it). An object can run its update and its drawing as worker tasks; drawing records into
// the object's own command buffer. Member and method names are invented except where noted
// (NAME_PROVENANCE.md).

#include "gfx/command_buffer.h"
#include "gfx/task.h"
#include "types.h"

namespace gfx {

class Manager;

// The part of an object that the manager's delayed deletion refers to.
class DelayDelete {
public:
    s64 m_Serial;  // -1 until the object is queued for deletion
};

class RenderObj : public DelayDelete {
public:
    // How the update runs.
    enum UpdateMode {
        UPDATE_MODE_TASK = 0,            // as a task
        UPDATE_MODE_EXCLUSIVE_TASK = 1,  // as an exclusive task
        UPDATE_MODE_NONE = 2,            // not as a task (the default)
    };

    virtual ~RenderObj();  // 0x71003580b8
    // Queues the object for deletion by the manager (slot 2).
    virtual bool destroy() = 0;
    // The per-frame update (slot 3); the update task calls it.
    virtual void calc() = 0;
    // Slot 4, empty in the base (0x7100255fd8); its callers are not traced.
    virtual void calcPost() {}
    virtual void makeUpdateTask();  // 0x71003580f8
    // Waits for the update tasks (0x71003583f8).
    virtual void waitUpdateTask();
    virtual void draw(CommandBuffer& buffer) = 0;
    // Called for each object before the draw tasks are made (slot 8, empty in the base).
    virtual void prepareDraw() {}
    // Records the object's drawing; `taskIndex` is the worker's, -1 outside a task. True when
    // something was drawn (slot 9).
    virtual bool drawMain(CommandBuffer& buffer, int taskIndex) { return false; }

    // Records drawMain into the next of the object's command buffers, as a task (0x710035823c).
    void makeDrawTask();

    // Queues every task that holds a function.
    void startTasks() {
        for (s32 i = 0; i < m_TaskCount; i++) {
            Task& task = m_Tasks[i];
            if (task.hasFunction()) {
                task.reset();
                g_TaskManager->push(&task);
            }
        }
    }

    char m_Name[0x40];   // 0x10: "<noname>" until named
    Manager* m_Manager;  // 0x50
    u8 pad_58[0x60 - 0x58];
    s32 m_UpdateMode;    // 0x60
    u8 pad_64[0x70 - 0x64];
    TaskArray m_Tasks;   // 0x70
    s32 m_TaskCount;     // 0x570
    u8 pad_574[0x588 - 0x574];
    CommandBuffer* m_CommandBuffer;  // 0x588
    bool m_IsDrawn;      // 0x590: what the last draw task's drawMain returned
    bool m_IsDrawDone;   // 0x591: set by the renderer once the object is drawn
    u8 pad_592[0x598 - 0x592];
};

}  // namespace gfx
