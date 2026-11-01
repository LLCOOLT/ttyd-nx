#pragma once

// The graphics library's worker tasks: a function the task manager's three worker threads run,
// with a light event that is signalled when the task is done. No RTTI names them; the names are
// invented (NAME_PROVENANCE.md).

#include <array>
#include <atomic>
#include <functional>

#include "nn/os/os_LightEvent.h"
#include "types.h"

namespace gfx {

// What a task runs: called with the index of the worker running it.
typedef std::function<void(int)> TaskFunction;

// A light event finalized with its owner (the shape of nn::os::LightEvent; include/nn here
// only declares the C functions).
class TaskEvent {
public:
    TaskEvent() { nn::os::InitializeLightEvent(&m_Event, false, nn::os::EventClearMode_ManualClear); }
    ~TaskEvent() { nn::os::FinalizeLightEvent(&m_Event); }

    void signal() { nn::os::SignalLightEvent(&m_Event); }
    void wait() { nn::os::WaitLightEvent(&m_Event); }
    void clear() { nn::os::ClearLightEvent(&m_Event); }

    nn::os::LightEventType m_Event;
};

// The work of one task.
struct TaskDesc {
    TaskDesc() : m_IsExclusive(false), m_IsIdle(true) {}

    bool m_IsExclusive;    // 0x00
    bool m_IsIdle;         // 0x01: set while the task holds no function
    TaskFunction m_Main;   // 0x10
    TaskFunction m_Sub;    // 0x40
};

class Task {
public:
    Task() : m_Started(0), m_Finished(0), m_Running(0), m_Waiting(0), m_Pending(0) { m_Done.signal(); }
    ~Task() { wait(); }

    // Waits for the task, then makes it run `function` (0x7100a8e050).
    void set(const TaskFunction& function);
    // The same, as an exclusive task (0x7100a8e214).
    void setExclusive(const TaskFunction& function);

    bool hasFunction() const { return m_Desc.m_Main != nullptr || m_Desc.m_Sub != nullptr; }

    // Makes the task ready to be queued again. The roles of the five counters are not traced.
    void reset() {
        m_Started = 0;
        m_Finished = 0;
        m_Running = 0;
        m_Waiting = 0;
        m_Pending = 0;
        m_Done.clear();
    }

    void wait() { m_Done.wait(); }

    TaskEvent m_Done;               // 0x00
    TaskDesc m_Desc;                // 0x10
    std::atomic<s32> m_Started;     // 0x80
    std::atomic<s32> m_Finished;    // 0x84
    std::atomic<s32> m_Running;     // 0x88
    std::atomic<s32> m_Waiting;     // 0x8c
    std::atomic<s32> m_Pending;     // 0x90
};

// The tasks of one render object (std::array's constructor 0x7100a8e5a4, destructor
// 0x7100a8e754).
typedef std::array<Task, 8> TaskArray;

// Queues tasks for the worker threads.
class TaskManager {
public:
    void push(Task* task);  // 0x7100a8dba8
};

// The manager in use (0x71025250b0). Defined in a unit not decompiled yet.
extern TaskManager* g_TaskManager;

}  // namespace gfx
