// gfx::WorkerPool's thread function: a unit of its own in main, between util/variance's throw stubs
// (0x71002f123c, 0x71002f1250) and its own __throw_bad_function_call stub (0x71002f12f0).

#include "gfx/task.h"

namespace gfx {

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
