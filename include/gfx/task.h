#pragma once

// The graphics library's worker tasks: a function the task manager's three worker threads run,
// with a light event that is signalled when the task is done. No RTTI names them; the names are
// invented (NAME_PROVENANCE.md).

#include <array>
#include <atomic>
#include <cstddef>
#include <functional>
#include <memory>
#include <vector>

#include "mem/manager.h"
#include "nn/os/os_Event.h"
#include "nn/os/os_LightEvent.h"
#include "nn/os/os_Mutex.h"
#include "nn/os/os_Thread.h"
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
    TaskEvent(bool signaled, nn::os::EventClearMode clearMode) {
        nn::os::InitializeLightEvent(&m_Event, signaled, clearMode);
    }
    // Zeroed only; initialize() sets it up (the pool's workers, in their constructor's body).
    struct ZeroTag {};
    explicit TaskEvent(ZeroTag) : m_Event() {}
    ~TaskEvent() { nn::os::FinalizeLightEvent(&m_Event); }

    void initialize(bool signaled, nn::os::EventClearMode clearMode) {
        nn::os::InitializeLightEvent(&m_Event, signaled, clearMode);
    }

    void signal() { nn::os::SignalLightEvent(&m_Event); }
    void wait() { nn::os::WaitLightEvent(&m_Event); }
    bool tryWait() { return nn::os::TryWaitLightEvent(&m_Event); }
    void clear() { nn::os::ClearLightEvent(&m_Event); }

    nn::os::LightEventType m_Event;
};

// The work of one task.
struct TaskDesc {
    TaskDesc() : m_IsExclusive(false), m_IsParallel(true) {}
    TaskDesc(bool exclusive, bool parallel) : m_IsExclusive(exclusive), m_IsParallel(parallel) {}
    TaskDesc(bool exclusive, bool parallel, const TaskFunction& main)
        : m_IsExclusive(exclusive), m_IsParallel(parallel), m_Main(main) {}
    TaskDesc(bool exclusive, bool parallel, const ParallelTaskFunction& sub)
        : m_IsExclusive(exclusive), m_IsParallel(parallel), m_Sub(sub) {}

    // Only the worker that is not the last one runs an exclusive task.
    bool m_IsExclusive;    // 0x00
    // Every worker calls m_Sub with the task's counter, instead of one calling m_Main.
    bool m_IsParallel;     // 0x01
    TaskFunction m_Main;   // 0x10
    ParallelTaskFunction m_Sub;  // 0x40: the parallel function
};
static_assert(sizeof(TaskDesc) == 0x70, "TaskDesc layout");
static_assert(offsetof(TaskDesc, m_Sub) == 0x40, "TaskDesc layout");

class Task {
public:
    Task() : m_Counter(0), m_Entered(0), m_Completed(0), m_Begun(0), m_Finishers(0) { m_Done.signal(); }
    ~Task() { wait(); }

    // Waits for the task, then makes it run `function` (0x7100a8e050).
    void set(const TaskFunction& function);
    // The same, as an exclusive task (0x7100a8e214).
    void setExclusive(const TaskFunction& function);
    // The same, as an exclusive task that runs `function` in parallel (0x7100a8e3dc).
    void setParallel(const ParallelTaskFunction& function);

    bool hasFunction() const { return m_Desc.m_Main != nullptr || m_Desc.m_Sub != nullptr; }

    // Makes the task ready to be queued again.
    void reset() {
        m_Counter = 0;
        m_Entered = 0;
        m_Completed = 0;
        m_Begun = 0;
        m_Finishers = 0;
        m_Done.clear();
    }

    void wait() { m_Done.wait(); }
    // True when the task is done; does not block.
    bool tryWait() { return m_Done.tryWait(); }

    TaskEvent m_Done;               // 0x00
    TaskDesc m_Desc;                // 0x10
    // What the workers' calls of a parallel task take their item indices from.
    std::atomic<s32> m_Counter;     // 0x80
    std::atomic<s32> m_Entered;     // 0x84: the workers that took the task
    std::atomic<s32> m_Completed;   // 0x88: the calls that returned
    std::atomic<s32> m_Begun;       // 0x8c: set once the first call starts
    std::atomic<s32> m_Finishers;   // 0x90: the first to count itself here signals m_Done
};
static_assert(sizeof(Task) == 0xa0, "Task layout");
static_assert(offsetof(Task, m_Finishers) == 0x90, "Task layout");

// The tasks of one render object (std::array's constructor 0x7100a8e5a4, destructor
// 0x7100a8e754).
typedef std::array<Task, 8> TaskArray;

// Queues tasks for the worker threads ("gfx::ParallelManager", one per core).
class TaskManager;
// Makes the manager the one in use (g_TaskManager) before its members are made, and clears it
// after they are destroyed.
struct TaskManagerSelf {
    explicit TaskManagerSelf(TaskManager* manager);
    ~TaskManagerSelf();
};

class TaskManager : private TaskManagerSelf {
public:
    static const s32 THREAD_COUNT = 3;
    static const s32 QUEUE_SIZE = 0x100;
    static const size_t STACK_SIZE = 0x80000;

    // A worker thread (0x1f8 bytes).
    struct Thread {
        // Frees a thread's stack.
        struct StackDeleter {
            void operator()(void* stack) const { mem::g_Manager->Free(stack); }
        };

        ~Thread() {
            nn::os::WaitThread(&m_Thread);
            nn::os::DestroyThread(&m_Thread);
        }

        nn::os::ThreadType m_Thread;                  // 0x000
        std::unique_ptr<void, StackDeleter> m_Stack;  // 0x1c0
        TaskEvent m_Wake{false, nn::os::EventClearMode_AutoClear};  // 0x1c8: work was pushed
        TaskEvent m_Idle{false, nn::os::EventClearMode_AutoClear};  // 0x1d4: the queue is empty
        TaskEvent m_Resumed{false, nn::os::EventClearMode_AutoClear};  // 0x1e0: after a flush
        s32 m_Index = 0;                              // 0x1ec: the core and the draw thread index
        // The last worker only helps with the parallel tasks the others started.
        bool m_IsLast = false;                        // 0x1f0
    };

    // Clears the manager and makes it the one in use (0x7100a8d574).
    TaskManager();
    // Flushes the queue and ends the threads (0x7100a8d6a8).
    ~TaskManager();
    // Starts the worker threads (0x7100a8d870).
    void startThreads();
    void push(Task* task);  // 0x7100a8dba8
    // Wakes the workers, waits until they have run everything pushed and empties the queue
    // (0x7100a8da40; provisional name).
    void kick();
    // A worker thread's loop (0x7100a8dc90).
    static void ThreadMain(void* arg);

    std::array<Thread, THREAD_COUNT> m_Threads;  // 0x000
    // The queue's mutex, made with the manager's members.
    struct QueueMutex : nn::os::MutexType {
        QueueMutex() { nn::os::InitializeMutex(this, false, 0); }
        ~QueueMutex() { nn::os::FinalizeMutex(this); }
    };
    // The flush event.
    struct FlushEvent : nn::os::EventType {
        FlushEvent() { nn::os::InitializeEvent(this, false, nn::os::EventClearMode_ManualClear); }
    };
    QueueMutex m_Mutex;                          // 0x5e8
    TaskEvent m_TaskDone{false, nn::os::EventClearMode_AutoClear};   // 0x608
    TaskEvent m_TaskDone2{false, nn::os::EventClearMode_AutoClear};  // 0x614
    FlushEvent m_Flushed;                        // 0x620: cleared while kick waits for the workers
    Task* m_Queue[QUEUE_SIZE];                   // 0x648
    std::atomic<s32> m_Count;                    // 0xe48: the tasks pushed
    std::atomic<s32> m_Remaining;                // 0xe4c: the tasks not run yet
    std::atomic<s32> m_Next;                     // 0xe50: the first task not run yet
    std::atomic<s32> m_Shared;                   // 0xe54: the tasks any worker may run
    std::atomic<s32> m_Exit;                     // 0xe58: set to end the threads
};
static_assert(offsetof(TaskManager, m_Mutex) == 0x5e8, "TaskManager layout");
static_assert(offsetof(TaskManager, m_Exit) == 0xe58, "TaskManager layout");
static_assert(sizeof(TaskManager::Thread) == 0x1f8, "TaskManager::Thread layout");
static_assert(offsetof(TaskManager::Thread, m_IsLast) == 0x1f0, "TaskManager::Thread layout");

// The manager in use (0x71025250b0). Defined in a unit not decompiled yet.
extern TaskManager* g_TaskManager;

// What the workers of a WorkerPool run: called by each with the run's shared counter, from
// which the calls take the indices of their items.
typedef std::function<void(std::atomic<int>*)> WorkerFunction;

// A thread of the worker pool (0x1f0 bytes, made by the pool's constructor).
class Worker {
public:
    static const size_t STACK_SIZE = 0x40000;

    // Frees a worker's stack.
    struct StackDeleter {
        void operator()(void* stack) const { mem::g_Manager->Free(stack); }
    };

    // Inline in the pool's constructor.
    // The events are zeroed with the other members and set up in the body.
    Worker() : m_Stack(mem::g_Manager->Alloc(STACK_SIZE, 0x1000, 0)) {
        // FAKE: main keeps the second event's address in a saved register across the first call.
        TaskEvent* idle = &m_Idle;
        FAKE_VALUE_VOLATILE(idle);
        m_Start.initialize(false, nn::os::EventClearMode_AutoClear);
        idle->initialize(true, nn::os::EventClearMode_ManualClear);
    }
    // Wakes the thread with no function, which ends it; the events and the stack go with the
    // members. Inline in the pool's constructor (the vector's reallocation).
    ~Worker() {
        m_Start.signal();
        nn::os::WaitThread(&m_Thread);
        nn::os::DestroyThread(&m_Thread);
    }

    nn::os::ThreadType m_Thread{};                    // 0x000
    std::unique_ptr<void, StackDeleter> m_Stack;      // 0x1c0
    TaskEvent m_Start{TaskEvent::ZeroTag()};  // 0x1c8: signalled to make the worker run m_Function (auto clear)
    TaskEvent m_Idle{TaskEvent::ZeroTag()};   // 0x1d4: set while the worker waits for work (manual clear)
    const WorkerFunction* m_Function = nullptr;  // 0x1e0
    std::atomic<int>* m_Counter = nullptr;       // 0x1e8
};
static_assert(sizeof(Worker) == 0x1f0, "Worker layout");
static_assert(offsetof(Worker, m_Counter) == 0x1e8, "Worker layout");

// The threads that run the scenes' parallel updates (SceneObj::_update).
class WorkerPool {
public:
    // Starts a worker on every core the thread may run on other than the current one
    // (0x71002f0f70; the threads are named "UTIL_Variance").
    WorkerPool();

    // A worker's thread: runs the function it is handed until it is woken with none
    // (0x71002f125c).
    // Hidden: main's pool constructor (another unit) takes its address with adrp/add.
    // Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
    __attribute__((visibility("hidden"))) static void WorkerMain(void* arg);

    // Hands `function` and `counter` to every worker and wakes it. Only inlined copies exist.
    void start(const WorkerFunction* function, std::atomic<int>* counter) {
        size_t count = m_Workers.size();
        for (size_t i = 0; i < count; i++) {
            Worker* worker = m_Workers[i].get();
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

    // The core the pool was made on, which runs no worker, and the cores the thread may use.
    s32 m_Core;         // 0x00
    u64 m_CoreMask;     // 0x08
    std::vector<std::unique_ptr<Worker> > m_Workers;  // 0x10
};
static_assert(sizeof(WorkerPool) == 0x28, "WorkerPool layout");
static_assert(offsetof(WorkerPool, m_Workers) == 0x10, "WorkerPool layout");

// The pool in use (0x710251c818). Defined in a unit not decompiled yet.
extern WorkerPool* g_WorkerPool;

// FAKE: always_inline; main inlines all three calls in SceneObj::_update, which clang keeps out of
// line as too costly.
__attribute__((always_inline)) inline void WorkerPool::run(const WorkerFunction& function) {
    std::atomic<int> counter(0);
    g_WorkerPool->start(&function, &counter);
    function(&counter);
    g_WorkerPool->waitIdle();
}

}  // namespace gfx
