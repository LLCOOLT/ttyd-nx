// gfx::ChargeComponent, and the graphics worker tasks main has after it (gfx::TaskManager,
// gfx::Task).

#include "gfx/charge_component.h"

#include <cstring>

#include "gfx/chara_env_obj.h"
#include "gfx/manager.h"
#include "gfx/task.h"

namespace gfx {

ChargeComponent::ChargeComponent() : m_Model(nullptr) {}

ChargeComponent::~ChargeComponent() {}

// 0x7100a8d46c
void ChargeComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (!m_Enable || shaderType != 0x23) {
        return;
    }
    // An empty list stands for every shape.
    if (!m_Shapes.empty()) {
        std::vector<s32>::const_iterator it = m_Shapes.begin();
        while (*it != shapeIndex) {
            if (++it == m_Shapes.end()) {
                return;
            }
        }
    }
    CharaEnvObj* env = g_Manager->m_Renderer->find<CharaEnvObj>("CharaEnv");
    if (env == nullptr || !env->m_RainbowTexture.IsValid()) {
        return;
    }
    const nn::gfx::DescriptorSlot& texture = env->m_RainbowTexture;
    const nn::gfx::DescriptorSlot& sampler = env->m_GoldSampler.m_Slot;
    buffer.current().SetTextureAndSampler(5, nn::gfx::ShaderStage_Pixel, texture, sampler);
}

// 0x7100a8d574
TaskManagerSelf::TaskManagerSelf(TaskManager* manager) {
    g_TaskManager = manager;
}

TaskManagerSelf::~TaskManagerSelf() {
    g_TaskManager = nullptr;
}

TaskManager::TaskManager()
    : TaskManagerSelf(this), m_Threads(), m_Queue(), m_Count(), m_Remaining(), m_Next(), m_Shared(), m_Exit() {}

// 0x7100a8d6a8
TaskManager::~TaskManager() {
    kick();
    m_Exit.store(1, std::memory_order_release);
    for (Thread& thread : m_Threads) {
        nn::os::WaitThread(&thread.m_Thread);
        nn::os::DestroyThread(&thread.m_Thread);
    }
    nn::os::FinalizeEvent(&m_Flushed);
}

// 0x7100a8d870
void TaskManager::startThreads() {
    for (s32 i = 0; i < THREAD_COUNT; i++) {
        Thread& thread = m_Threads[i];
        thread.m_Index = i;
        thread.m_IsLast = i == THREAD_COUNT - 1;
        thread.m_Stack.reset(mem::g_Manager->Alloc(STACK_SIZE, 0x1000, 0));
        nn::os::CreateThread(&thread.m_Thread, ThreadMain, &thread, thread.m_Stack.get(), STACK_SIZE, 0x11, i);
        nn::os::SetThreadName(&thread.m_Thread, "gfx::ParallelManager");
        nn::os::StartThread(&thread.m_Thread);
    }
}

// 0x7100a8da40
void TaskManager::kick() {
    if (m_Count <= 0) {
        return;
    }
    nn::os::ClearEvent(&m_Flushed);
    for (Thread& thread : m_Threads) {
        thread.m_Wake.signal();
    }
    // Each wait gives up after 30 seconds.
    for (Thread& thread : m_Threads) {
        for (u32 i = 0; i < 30; i++) {
            if (nn::os::TimedWaitLightEvent(&thread.m_Idle.m_Event, nn::TimeSpan::FromNanoSeconds(1000000000))) {
                break;
            }
        }
    }
    m_Count = 0;
    m_Next = 0;
    std::memset(m_Queue, 0, sizeof(m_Queue));
    nn::os::SignalEvent(&m_Flushed);
    for (Thread& thread : m_Threads) {
        for (u32 i = 0; i < 30; i++) {
            if (nn::os::TimedWaitLightEvent(&thread.m_Resumed.m_Event, nn::TimeSpan::FromNanoSeconds(1000000000))) {
                break;
            }
        }
    }
}

// Queues a task for the graphics workers and wakes them. While the queue is full it starts what is waiting first.
// 0x7100a8dba8
void TaskManager::push(Task* task) {
    while (m_Count >= QUEUE_SIZE) {
        kick();
    }
    m_Queue[m_Count] = task;
    if (task->m_Desc.m_IsParallel || !task->m_Desc.m_IsExclusive) {
        m_Shared++;
    }
    m_Count++;
    m_Remaining++;
    nn::os::SignalEvent(&m_Flushed);
    for (Thread& thread : m_Threads) {
        if (thread.m_Index != 0) {
            thread.m_Wake.signal();
        }
    }
}

namespace {

// Run by one worker only, which takes it off the queue up front.
inline bool IsSingle(const TaskDesc& d) { return !d.m_IsParallel && d.m_IsExclusive; }
// Whether a task can run beside others.
inline bool IsShared(const TaskDesc& d) { return d.m_IsParallel || !d.m_IsExclusive; }

// Makes one call of `task` on worker `index`.
void RunTask(Task* task, s32 index) {
    if (!task->m_Desc.m_IsParallel) {
        task->m_Desc.m_Main(index);
    } else {
        task->m_Desc.m_Sub(task->m_Counter);
    }
}

}  // namespace

// 0x7100a8dc90
void TaskManager::ThreadMain(void* arg) {
    Thread* thread = static_cast<Thread*>(arg);
    TaskManager* manager = g_TaskManager;
    // The slot is taken before the call (main loads g_Manager and the index first).
    Manager* gfxManager = g_Manager;
    s32 index = thread->m_Index;
    gfxManager->m_DrawThreads[index] = nn::os::GetCurrentThread();
    while (manager->m_Exit == 0) {
        thread->m_Wake.wait();
        while (manager->m_Remaining > 0) {
            bool last = thread->m_IsLast;
            s32 next = manager->m_Next;
            s32 count = manager->m_Count;
            if (last) {
                if (next >= count) {
                    continue;
                }
                // The last worker only joins parallel tasks the others began.
                if (!manager->m_Queue[next]->m_Desc.m_IsParallel || manager->m_Queue[next]->m_Begun < 1) {
                    continue;
                }
                Task* task = manager->m_Queue[next];
                s32 entered = task->m_Entered++;
                if (task->m_Completed >= 1) {
                    task->m_Entered--;
                    continue;
                }
                if (!task->m_Desc.m_IsParallel && entered >= 1) {
                    task->m_Entered--;
                    continue;
                }
                task->m_Begun = 1;
                Task* run = manager->m_Queue[next];
                RunTask(run, thread->m_Index);
                run->m_Completed++;
            } else {
                if (next >= count) {
                    continue;
                }
                Task* task = manager->m_Queue[next];
                bool parallel = task->m_Desc.m_IsParallel;
                bool exclusive = task->m_Desc.m_IsExclusive;
                bool idle = !(parallel || exclusive);
                bool single = IsSingle(task->m_Desc);
                bool shared = IsShared(task->m_Desc);
                if (idle && thread->m_Index != 1) {
                    continue;
                }
                s32 entered = task->m_Entered++;
                if (task->m_Completed >= 1) {
                    task->m_Entered--;
                    continue;
                }
                if (!task->m_Desc.m_IsParallel && entered >= 1) {
                    task->m_Entered--;
                    continue;
                }
                task->m_Begun = 1;
                if (single) {
                    manager->m_Remaining--;
                    manager->m_Next++;
                }
                Task* run = manager->m_Queue[next];
                RunTask(run, thread->m_Index);
                run->m_Completed++;
                if (run->m_Finishers++ == 0) {
                    while (run->m_Completed < run->m_Entered) {
                    }
                    run->m_Done.signal();
                    if (shared) {
                        manager->m_Shared--;
                    }
                    if (!single) {
                        manager->m_Remaining--;
                        manager->m_Next++;
                    }
                    manager->m_TaskDone.signal();
                    manager->m_TaskDone2.signal();
                }
            }
        }
        if (!nn::os::TryWaitEvent(&manager->m_Flushed)) {
            thread->m_Idle.signal();
            nn::os::WaitEvent(&manager->m_Flushed);
            thread->m_Resumed.signal();
        }
    }
}

// 0x7100a8e050
void Task::set(const TaskFunction& function) {
    wait();
    TaskDesc desc(false, false, function);
    m_Desc = std::move(desc);
}

// 0x7100a8e214
void Task::setExclusive(const TaskFunction& function) {
    wait();
    TaskDesc desc(true, false, function);
    m_Desc = std::move(desc);
}

// 0x7100a8e3dc
void Task::setParallel(const ParallelTaskFunction& function) {
    wait();
    TaskDesc desc(true, true, function);
    m_Desc = std::move(desc);
}

}  // namespace gfx
