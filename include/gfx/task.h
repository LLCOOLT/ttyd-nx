#pragma once

// The graphics library's worker tasks: a function the task manager's three worker threads run,
// with a light event that is signalled when the task is done. No RTTI names them; the names are
// invented (NAME_PROVENANCE.md).

#include <array>
#include <atomic>
#include <functional>
#include <vector>

#include "nn/os/os_LightEvent.h"
#include "types.h"

namespace gfx {

// What a task runs: called with the index of the worker running it.
typedef std::function<void(int)> TaskFunction;
// What a parallel task runs: every worker that runs the task calls it with the task's shared
// counter, from which the calls take the indices of their items.
typedef std::function<void(std::atomic<int>&)> ParallelTaskFunction;

// A light event finalized with its owner (the shape of nn::os::LightEvent; include/nn here
// only declares the C functions).
class TaskEvent {
public:
    TaskEvent() { nn::os::InitializeLightEvent(&m_Event, false, nn::os::EventClearMode_ManualClear); }
    ~TaskEvent() { nn::os::FinalizeLightEvent(&m_Event); }

    void signal() { nn::os::SignalLightEvent(&m_Event); }
    void wait() { nn::os::WaitLightEvent(&m_Event); }
    bool tryWait() { return nn::os::TryWaitLightEvent(&m_Event); }
    void clear() { nn::os::ClearLightEvent(&m_Event); }

    nn::os::LightEventType m_Event;
};

// The work of one task.
struct TaskDesc {
    TaskDesc() : m_IsExclusive(false), m_IsIdle(true) {}

    bool m_IsExclusive;    // 0x00
    bool m_IsIdle;         // 0x01: set while the task holds no function
    TaskFunction m_Main;   // 0x10
    ParallelTaskFunction m_Sub;  // 0x40: the parallel function
};

class Task {
public:
    Task() : m_Started(0), m_Finished(0), m_Running(0), m_Waiting(0), m_Pending(0) { m_Done.signal(); }
    ~Task() { wait(); }

    // Waits for the task, then makes it run `function` (0x7100a8e050).
    void set(const TaskFunction& function);
    // The same, as an exclusive task (0x7100a8e214).
    void setExclusive(const TaskFunction& function);
    // The same, as an exclusive task that runs `function` in parallel (0x7100a8e3dc).
    void setParallel(const ParallelTaskFunction& function);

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
    // True when the task is done; does not block.
    bool tryWait() { return m_Done.tryWait(); }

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

// What the workers of a WorkerPool run: called by each with the run's shared counter, from
// which the calls take the indices of their items.
typedef std::function<void(std::atomic<int>*)> WorkerFunction;

// A thread of the worker pool. Only what WorkerPool::run uses is mapped.
class Worker {
public:
    u8 pad_000[0x1c8];
    TaskEvent m_Start;  // 0x1c8: signalled to make the worker run m_Function
    TaskEvent m_Idle;   // 0x1d4: set while the worker waits for work
    const WorkerFunction* m_Function;  // 0x1e0
    std::atomic<int>* m_Counter;       // 0x1e8
};

// The threads that run the scenes' parallel updates (SceneObj::_update).
class WorkerPool {
public:
    // Hands `function` and `counter` to every worker and wakes it. Only inlined copies exist.
    void start(const WorkerFunction* function, std::atomic<int>* counter) {
        size_t count = m_Workers.size();
        for (size_t i = 0; i < count; i++) {
            Worker* worker = m_Workers[i];
            worker->m_Idle.wait();
            worker->m_Function = function;
            worker->m_Counter = counter;
            worker->m_Idle.clear();
            worker->m_Start.signal();
        }
    }
    // Waits until every worker is idle again. Only inlined copies exist.
    void waitIdle() {
        size_t count = m_Workers.size();
        for (size_t i = 0; i < count; i++) {
            m_Workers[i]->m_Idle.wait();
        }
    }

    // Runs `function` on every worker of the pool in use and on the calling thread, and waits
    // for the workers (defined after g_WorkerPool). Only inlined copies exist.
    static void run(const WorkerFunction& function);

    u8 pad_00[0x10];
    std::vector<Worker*> m_Workers;  // 0x10
};

// The pool in use (0x710251c818). Defined in a unit not decompiled yet.
extern WorkerPool* g_WorkerPool;

// FAKE: always_inline; main inlines all three calls in SceneObj::_update, which clang keeps out of
// line as too costly (FAKES.md).
__attribute__((always_inline)) inline void WorkerPool::run(const WorkerFunction& function) {
    std::atomic<int> counter(0);
    g_WorkerPool->start(&function, &counter);
    function(&counter);
    g_WorkerPool->waitIdle();
}

}  // namespace gfx
