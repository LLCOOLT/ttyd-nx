// The handle tables' set-up and the worker pool (between ui::Layer and wld::Manager, in the middle of the
// as/context unit): start-up calls both before it makes the managers.

#include <string.h>

#include <memory>
#include <vector>

#include "gfx/task.h"
#include "mem/manager.h"
#include "nn/os/os_Thread.h"
#include "util/handle.h"

namespace util {

HandleSlot* g_HandleSlots[HANDLE_TYPE_COUNT];
u64 g_HandleSerials[HANDLE_TYPE_COUNT];
u32 g_HandleNext[HANDLE_TYPE_COUNT];
s32 g_HandleCounts[HANDLE_TYPE_COUNT];
u32 g_HandleCapacity[HANDLE_TYPE_COUNT] = {0x2000, 0x2000, 0xc00, 0x400, 0x4000};

// Makes every type's table, with no slot taken (0x71002f0b38). Main unrolls the loop over the
// five types.
// 0x71002f0b38
void InitializeHandles() {
    for (u32 type = 0; type < HANDLE_TYPE_COUNT; type++) {
        u32 capacity = g_HandleCapacity[type];
        size_t bytes = capacity * sizeof(HandleSlot);
        HandleSlot* slots = static_cast<HandleSlot*>(mem::g_Manager->Alloc(bytes, 0x10, 0));
        if (capacity != 0) {
            memset(slots, 0, capacity * sizeof(HandleSlot));
        }
        g_HandleSlots[type] = slots;
        for (u32 i = 0; i < capacity; i++) {
            g_HandleSlots[type][i].serial = 0;
        }
        g_HandleSerials[type] = 0;
        g_HandleNext[type] = 0;
        g_HandleCounts[type] = 0;
    }
}

}  // namespace util

namespace gfx {

WorkerPool* g_WorkerPool;

// 0x71002f0f70
WorkerPool::WorkerPool()
    : m_Core(nn::os::GetCurrentCoreNumber()), m_CoreMask(nn::os::GetThreadAvailableCoreMask()) {
    for (u32 core = 0; core < 64; core++) {
        if (core == static_cast<u32>(m_Core) || ((m_CoreMask >> core) & 1) == 0) {
            continue;
        }
        Worker* worker = new (mem::g_Manager->Alloc(sizeof(Worker), 0x10, 0)) Worker();
        nn::os::CreateThread(&worker->m_Thread, WorkerMain, worker, worker->m_Stack.get(),
                             Worker::STACK_SIZE, 0x10, core);
        nn::os::SetThreadName(&worker->m_Thread, "UTIL_Variance");
        nn::os::StartThread(&worker->m_Thread);
        m_Workers.push_back(std::unique_ptr<Worker>(worker));
    }
}

// 0x71002f125c
void WorkerPool::WorkerMain(void* arg) {
    Worker* worker = static_cast<Worker*>(arg);
    if (worker == nullptr) {
        return;
    }
    for (;;) {
        worker->m_Start.wait();
        if (worker->m_Function == nullptr) {
            break;
        }
        (*worker->m_Function)(worker->m_Counter);
        worker->m_Function = nullptr;
        worker->m_Counter = nullptr;
        worker->m_Idle.signal();
    }
}

}  // namespace gfx
